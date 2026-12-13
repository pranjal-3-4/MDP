// Integration test: start the real server, connect a real WebSocket client.

#include <boost/asio.hpp>
#include <boost/beast.hpp>

#include <atomic>
#include <chrono>
#include <functional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "voltiq/ws_server.hpp"

namespace beast = boost::beast;
namespace websocket = beast::websocket;
namespace net = boost::asio;
using tcp = net::ip::tcp;
using namespace voltiq;

namespace {

bool waitFor(const std::function<bool()>& cond, int timeoutMs) {
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
  while (std::chrono::steady_clock::now() < deadline) {
    if (cond()) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  return cond();
}

struct Client {
  net::io_context ioc;
  websocket::stream<tcp::socket> ws{ioc};

  explicit Client(std::uint16_t port) {
    tcp::resolver resolver(ioc);
    const auto results = resolver.resolve("127.0.0.1", std::to_string(port));
    net::connect(ws.next_layer(), results);
    ws.handshake("127.0.0.1:" + std::to_string(port), "/");
  }

  std::string read() {
    beast::flat_buffer buf;
    ws.read(buf);
    return beast::buffers_to_string(buf.data());
  }
};

void testBroadcast() {
  WsServerConfig cfg;
  cfg.bindAddress = "127.0.0.1";
  cfg.port = 0;
  WsServer server(cfg);
  server.start();
  CHECK(server.port() != 0);

  Client a(server.port());
  Client b(server.port());
  CHECK(waitFor([&] { return server.clientCount() == 2; }, 2000));

  // Keep broadcasting while the clients block on read, so timing can't race.
  std::atomic<bool> stop{false};
  std::thread sender([&] {
    int i = 0;
    while (!stop) {
      server.broadcast("{\"n\":" + std::to_string(i++) + "}");
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
  });

  const std::string ma = a.read();
  const std::string mb = b.read();
  CHECK(ma.rfind("{\"n\":", 0) == 0);
  CHECK(mb.rfind("{\"n\":", 0) == 0);
  CHECK(a.ws.got_text());

  // Disconnect one client; the server notices and keeps serving the other.
  beast::error_code ec;
  a.ws.close(websocket::close_code::normal, ec);
  CHECK(waitFor([&] { return server.clientCount() == 1; }, 3000));
  CHECK(b.read().rfind("{\"n\":", 0) == 0);

  stop = true;
  sender.join();
  server.stop();
  server.stop();  // idempotent
  CHECK(server.clientCount() == 0);
}

void testPortInUse() {
  WsServerConfig cfg;
  cfg.bindAddress = "127.0.0.1";
  cfg.port = 0;
  WsServer first(cfg);
  first.start();

  WsServerConfig clash = cfg;
  clash.port = first.port();
  WsServer second(clash);
  bool threw = false;
  try {
    second.start();
  } catch (const std::runtime_error&) {
    threw = true;
  }
  CHECK(threw);

  WsServerConfig badAddr = cfg;
  badAddr.bindAddress = "not-an-address";
  WsServer third(badAddr);
  threw = false;
  try {
    third.start();
  } catch (const std::runtime_error&) {
    threw = true;
  }
  CHECK(threw);
}

void testMaxClients() {
  WsServerConfig cfg;
  cfg.bindAddress = "127.0.0.1";
  cfg.port = 0;
  cfg.maxClients = 1;
  WsServer server(cfg);
  server.start();

  Client a(server.port());
  CHECK(waitFor([&] { return server.clientCount() == 1; }, 2000));

  bool rejected = false;
  try {
    Client b(server.port());  // handshake must fail
  } catch (const std::exception&) {
    rejected = true;
  }
  CHECK(rejected);
  CHECK(server.clientCount() == 1);
  server.stop();
}

void testStopWithClientsConnected() {
  WsServerConfig cfg;
  cfg.bindAddress = "127.0.0.1";
  cfg.port = 0;
  WsServer server(cfg);
  server.start();
  Client a(server.port());
  CHECK(waitFor([&] { return server.clientCount() == 1; }, 2000));

  const auto t0 = std::chrono::steady_clock::now();
  server.stop();
  const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
  CHECK(ms < 1500);
  CHECK(server.clientCount() == 0);
}

}  // namespace

int main() {
  testBroadcast();
  testPortInUse();
  testMaxClients();
  testStopWithClientsConnected();
  return finish("ws_server");
}
