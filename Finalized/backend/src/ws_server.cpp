#include "voltiq/ws_server.hpp"

#include <boost/asio.hpp>
#include <boost/beast.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <deque>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <thread>
#include <utility>

#include "voltiq/log.hpp"

namespace voltiq {

namespace beast = boost::beast;
namespace websocket = beast::websocket;
namespace net = boost::asio;
using tcp = net::ip::tcp;
using error_code = boost::system::error_code;

namespace {

// One connected WebSocket client. Everything here runs on the server's single
// I/O thread, so no locking is needed.
class Session : public std::enable_shared_from_this<Session> {
 public:
  using ClosedCallback = std::function<void(const std::shared_ptr<Session>&)>;

  Session(tcp::socket socket, std::size_t maxQueue, ClosedCallback onClosed)
      : ws_(std::move(socket)),
        maxQueue_(std::max<std::size_t>(maxQueue, 2)),
        onClosed_(std::move(onClosed)) {}

  void run() {
    error_code ec;
    auto& socket = beast::get_lowest_layer(ws_).socket();
    const auto ep = socket.remote_endpoint(ec);
    if (!ec) peer_ = ep.address().to_string() + ":" + std::to_string(ep.port());
    socket.set_option(tcp::no_delay(true), ec);

    // Beast's own timeouts replace the tcp_stream ones.
    beast::get_lowest_layer(ws_).expires_never();
    websocket::stream_base::timeout timeouts{};
    timeouts.handshake_timeout = std::chrono::seconds(10);
    timeouts.idle_timeout = std::chrono::seconds(30);
    timeouts.keep_alive_pings = true;
    ws_.set_option(timeouts);
    ws_.set_option(websocket::stream_base::decorator([](websocket::response_type& res) {
      res.set(beast::http::field::server, "voltiq-backend");
    }));
    ws_.read_message_max(4096);
    ws_.text(true);

    ws_.async_accept(beast::bind_front_handler(&Session::onAccept, shared_from_this()));
  }

  // Queue a frame for this client. Drops the oldest waiting frame when the
  // client can't keep up, so memory stays bounded.
  void send(const std::shared_ptr<const std::string>& msg) {
    if (!open_ || closing_ || finished_) return;
    if (queue_.size() >= maxQueue_) {
      // queue_.front() may be mid-write, so drop the oldest one behind it.
      queue_.erase(queue_.begin() + 1);
      ++dropped_;
    }
    queue_.push_back(msg);
    if (!writing_) doWrite();
  }

  // Graceful shutdown (server stopping).
  void close() {
    if (finished_ || closing_) return;
    closing_ = true;
    if (!open_) {
      finish();  // still handshaking: just drop it
    } else if (!writing_) {
      startClose();
    }
    // else: onWrite() starts the close when the in-flight write completes.
  }

 private:
  void onAccept(error_code ec) {
    if (ec) {
      if (ec != net::error::operation_aborted) {
        log::warn("handshake with " + peer_ + " failed: " + ec.message());
      }
      finish();
      return;
    }
    open_ = true;
    log::info("client connected: " + peer_);
    if (closing_) {
      if (!writing_) startClose();
      return;
    }
    doRead();
  }

  void doRead() {
    ws_.async_read(buffer_, beast::bind_front_handler(&Session::onRead, shared_from_this()));
  }

  void onRead(error_code ec, std::size_t) {
    if (ec) {
      fail("read", ec);
      return;
    }
    buffer_.consume(buffer_.size());  // clients are not expected to send; ignore
    doRead();
  }

  void doWrite() {
    writing_ = true;
    ws_.async_write(net::buffer(*queue_.front()),
                    beast::bind_front_handler(&Session::onWrite, shared_from_this()));
  }

  void onWrite(error_code ec, std::size_t) {
    writing_ = false;
    if (ec) {
      fail("write", ec);
      return;
    }
    queue_.pop_front();
    if (closing_) {
      startClose();
    } else if (!queue_.empty()) {
      doWrite();
    }
  }

  void startClose() {
    queue_.clear();
    ws_.async_close(websocket::close_code::going_away,
                    beast::bind_front_handler(&Session::onClose, shared_from_this()));
  }

  void onClose(error_code) { finish(); }

  void fail(const char* what, error_code ec) {
    if (finished_) return;
    if (ec == websocket::error::closed || ec == net::error::eof) {
      log::info("client disconnected: " + peer_);
    } else if (ec != net::error::operation_aborted) {
      log::warn("client " + peer_ + " dropped (" + what + "): " + ec.message());
    }
    finish();
  }

  void finish() {
    if (finished_) return;
    finished_ = true;
    open_ = false;
    if (dropped_ > 0) {
      log::info("client " + peer_ + ": dropped " + std::to_string(dropped_) + " frame(s) (slow client)");
    }
    beast::get_lowest_layer(ws_).close();  // cancels any pending operations
    if (onClosed_) onClosed_(shared_from_this());
  }

  websocket::stream<beast::tcp_stream> ws_;
  beast::flat_buffer buffer_;
  std::deque<std::shared_ptr<const std::string>> queue_;
  std::size_t maxQueue_;
  ClosedCallback onClosed_;
  std::string peer_ = "?";
  std::size_t dropped_ = 0;
  bool open_ = false;      // handshake done
  bool writing_ = false;   // async_write in flight
  bool closing_ = false;   // server-initiated close requested
  bool finished_ = false;  // socket closed, removed from registry
};

}  // namespace

struct WsServer::Impl {
  explicit Impl(WsServerConfig c) : cfg(std::move(c)), acceptor(ioc), acceptTimer(ioc), shutdownTimer(ioc) {}

  void doAccept() {
    acceptor.async_accept([this](error_code ec, tcp::socket socket) { onAccept(ec, std::move(socket)); });
  }

  void onAccept(error_code ec, tcp::socket socket) {
    if (ec == net::error::operation_aborted) return;
    if (ec) {
      // e.g. out of file descriptors. Back off briefly instead of spinning.
      log::warn("accept failed: " + ec.message());
      acceptTimer.expires_after(std::chrono::milliseconds(200));
      acceptTimer.async_wait([this](error_code e) {
        if (!e) doAccept();
      });
      return;
    }

    if (sessions.size() >= cfg.maxClients) {
      log::warn("rejecting connection: max clients (" + std::to_string(cfg.maxClients) + ") reached");
      error_code ignored;
      socket.close(ignored);
    } else {
      auto session = std::make_shared<Session>(
          std::move(socket), cfg.maxQueuePerClient,
          [this](const std::shared_ptr<Session>& s) { removeSession(s); });
      sessions.insert(session);
      clients.store(sessions.size());
      session->run();
    }
    doAccept();
  }

  void removeSession(const std::shared_ptr<Session>& s) {
    sessions.erase(s);
    clients.store(sessions.size());
    if (stopping.load() && sessions.empty()) ioc.stop();
  }

  void runLoop() {
    for (;;) {
      try {
        ioc.run();
        break;  // stopped or out of work
      } catch (const std::exception& e) {
        log::error(std::string("unexpected error in WebSocket I/O thread: ") + e.what());
        if (ioc.stopped()) break;
      }
    }
  }

  WsServerConfig cfg;
  net::io_context ioc{1};  // single I/O thread
  tcp::acceptor acceptor;
  net::steady_timer acceptTimer;
  net::steady_timer shutdownTimer;
  std::optional<net::executor_work_guard<net::io_context::executor_type>> guard;
  std::thread thread;

  std::set<std::shared_ptr<Session>> sessions;  // touched only on the I/O thread
  std::atomic<std::size_t> clients{0};
  std::atomic<std::uint16_t> boundPort{0};
  std::atomic<bool> running{false};
  std::atomic<bool> stopping{false};
};

WsServer::WsServer(WsServerConfig cfg) : impl_(std::make_unique<Impl>(std::move(cfg))) {}

WsServer::~WsServer() { stop(); }

void WsServer::start() {
  Impl& d = *impl_;
  if (d.running.exchange(true)) throw std::logic_error("WsServer already started");

  error_code ec;
  const auto address = net::ip::make_address(d.cfg.bindAddress, ec);
  if (ec) {
    d.running = false;
    throw std::runtime_error("invalid bind address '" + d.cfg.bindAddress + "': " + ec.message());
  }

  const tcp::endpoint endpoint(address, d.cfg.port);
  auto bail = [&](const char* step, const error_code& e) {
    error_code ignored;
    d.acceptor.close(ignored);
    d.running = false;
    throw std::runtime_error("cannot listen on " + d.cfg.bindAddress + ":" + std::to_string(d.cfg.port) +
                             " (" + step + "): " + e.message());
  };

  d.acceptor.open(endpoint.protocol(), ec);
  if (ec) bail("open", ec);
  d.acceptor.set_option(net::socket_base::reuse_address(true), ec);
  if (ec) bail("reuse_address", ec);
  d.acceptor.bind(endpoint, ec);
  if (ec) bail("bind", ec);
  d.acceptor.listen(net::socket_base::max_listen_connections, ec);
  if (ec) bail("listen", ec);

  d.boundPort.store(d.acceptor.local_endpoint().port());
  d.stopping = false;
  d.guard.emplace(net::make_work_guard(d.ioc));
  d.doAccept();
  d.thread = std::thread([&d] { d.runLoop(); });

  log::info("WebSocket server listening on " + d.cfg.bindAddress + ":" + std::to_string(d.boundPort.load()));
}

void WsServer::stop() {
  Impl& d = *impl_;
  if (!d.running.exchange(false)) return;
  d.stopping = true;

  net::post(d.ioc, [&d] {
    error_code ignored;
    d.acceptor.close(ignored);
    d.acceptTimer.cancel();
    d.guard.reset();

    if (d.sessions.empty()) {
      d.ioc.stop();
      return;
    }
    const auto copy = d.sessions;  // close() can modify the registry
    for (const auto& s : copy) s->close();

    // Backstop: don't wait forever for unresponsive clients.
    d.shutdownTimer.expires_after(std::chrono::seconds(1));
    d.shutdownTimer.async_wait([&d](error_code) { d.ioc.stop(); });
  });

  if (d.thread.joinable()) d.thread.join();
  d.sessions.clear();
  d.clients.store(0);
  log::info("WebSocket server stopped");
}

void WsServer::broadcast(std::string text) {
  Impl& d = *impl_;
  if (!d.running.load() || d.clients.load() == 0) return;
  auto msg = std::make_shared<const std::string>(std::move(text));
  net::post(d.ioc, [&d, msg = std::move(msg)] {
    for (const auto& s : d.sessions) s->send(msg);
  });
}

std::size_t WsServer::clientCount() const { return impl_->clients.load(); }

std::uint16_t WsServer::port() const { return impl_->boundPort.load(); }

}  // namespace voltiq
