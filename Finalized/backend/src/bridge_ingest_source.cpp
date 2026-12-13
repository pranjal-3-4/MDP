#include "voltiq/bridge_ingest_source.hpp"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <chrono>
#include <cstring>
#include <exception>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <utility>

#include "voltiq/device_frame.hpp"
#include "voltiq/line_splitter.hpp"
#include "voltiq/log.hpp"
#include "voltiq/measurement.hpp"

namespace voltiq {

const char* ingestStateName(IngestState s) {
  switch (s) {
    case IngestState::Idle: return "idle";
    case IngestState::Live: return "live";
    case IngestState::Stale: return "stale";
  }
  return "idle";
}

namespace {

using SteadyClock = std::chrono::steady_clock;

void closeFd(int& fd) {
  if (fd >= 0) {
    ::close(fd);
    fd = -1;
  }
}

bool setNonBlocking(int fd) {
  const int flags = ::fcntl(fd, F_GETFL, 0);
  return flags >= 0 && ::fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

bool setCloseOnExec(int fd) {
  const int flags = ::fcntl(fd, F_GETFD, 0);
  return flags >= 0 && ::fcntl(fd, F_SETFD, flags | FD_CLOEXEC) == 0;
}

std::string errnoText(int e) { return std::strerror(e); }

}  // namespace

struct BridgeIngestSource::Impl {
  explicit Impl(const BridgeIngestConfig& c) : cfg(c) {}

  BridgeIngestConfig cfg;

  int listenFd = -1;
  int wakeRead = -1;
  int wakeWrite = -1;
  std::uint16_t boundPort = 0;

  std::mutex mutex;  // guards thread / running (lifecycle only)
  std::thread thread;
  bool running = false;

  std::atomic<bool> stopRequested{false};
  std::atomic<std::uint64_t> accepted{0};
  std::atomic<std::uint64_t> dropped{0};
  std::atomic<bool> bridgeConnected{false};
  std::atomic<int> state{static_cast<int>(IngestState::Idle)};
  // steady-clock nanoseconds of the last accepted frame; -1 = none yet.
  std::atomic<std::int64_t> lastFrameNs{-1};

  static std::int64_t nowNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(SteadyClock::now().time_since_epoch())
        .count();
  }

  void setState(IngestState next, const std::string& why) {
    const auto prev = static_cast<IngestState>(state.exchange(static_cast<int>(next)));
    if (prev != next) {
      log::info(std::string("wokwi source ") + ingestStateName(next) + (why.empty() ? "" : " (" + why + ")"));
    }
  }

  void noteDropped(const std::string& why) {
    const std::uint64_t n = ++dropped;
    if (n <= 5 || n % 100 == 0) {
      log::warn("dropped bridge frame (" + why + "), total dropped: " + std::to_string(n));
    }
  }

  // ---- per-connection state (touched only on the worker thread) -----------
  struct Client {
    int fd = -1;
    bool hello = false;
    std::int64_t connectedNs = 0;  // when this connection was accepted
    LineSplitter splitter{kMaxFrameBytes};
  };

  void closeClient(Client& c, const std::string& why) {
    if (c.fd < 0) return;
    closeFd(c.fd);
    c.hello = false;
    c.splitter.reset();
    bridgeConnected = false;
    log::info("bridge disconnected (" + why + ")");
  }

  void handleLine(Client& c, std::string_view line, const MeasurementCallback& cb) {
    std::string err;
    const auto obj = parseFlatObject(line, &err);
    if (!obj) {
      noteDropped(err);
      return;
    }
    const auto typeIt = obj->find("type");
    if (typeIt == obj->end() || typeIt->second.type != JsonScalar::Type::String) {
      noteDropped("missing \"type\"");
      return;
    }
    const std::string& type = typeIt->second.string;

    if (type == "bridge_hello") {
      const auto srcIt = obj->find("source");
      const std::string source =
          (srcIt != obj->end() && srcIt->second.type == JsonScalar::Type::String) ? srcIt->second.string : "";
      if (source != "wokwi") {
        log::error("bridge announced source \"" + source +
                   "\"; only \"wokwi\" is supported (real PZEM input is not implemented). Disconnecting it.");
        closeClient(c, "unsupported source");
        return;
      }
      c.hello = true;
      log::info("bridge connected, source: wokwi");
      return;
    }

    if (type != "reading") return;  // unknown message types are ignored

    if (!c.hello) {
      noteDropped("reading before bridge_hello");
      return;
    }
    const auto sample = sampleFromObject(*obj, &err);
    if (!sample) {
      noteDropped(err);
      return;
    }

    Measurement m;
    m.voltage = sample->voltage_v;
    m.current = sample->current_a;
    m.power = sample->power_w;
    m.energy = sample->energy_wh;  // device-cumulative, passed through untouched
    m.powerFactor = sample->power_factor;
    m.frequency = sample->frequency_hz;
    m.simulated = true;            // Wokwi is never real hardware
    m.timestampMs = nowEpochMs();  // set on receipt: the sim has no wall clock

    std::string why;
    if (!validate(m, &why)) {
      noteDropped(why);
      return;
    }

    ++accepted;
    lastFrameNs = nowNs();
    setState(IngestState::Live, "");
    try {
      cb(m);
    } catch (const std::exception& e) {
      log::warn(std::string("measurement callback failed: ") + e.what());
    } catch (...) {
      log::warn("measurement callback failed with an unknown error");
    }
  }

  void readClient(Client& c, const MeasurementCallback& cb) {
    char buf[4096];
    for (;;) {
      const ssize_t n = ::read(c.fd, buf, sizeof buf);
      if (n > 0) {
        const std::uint64_t before = c.splitter.overflows();
        c.splitter.feed(std::string_view(buf, static_cast<std::size_t>(n)),
                        [&](std::string_view line) {
                          if (c.fd >= 0) handleLine(c, line, cb);
                        });
        for (std::uint64_t k = before; k < c.splitter.overflows(); ++k) noteDropped("line too long");
        if (c.fd < 0) return;  // handleLine closed us
        continue;
      }
      if (n == 0) {
        closeClient(c, "closed by bridge");
        return;
      }
      if (errno == EINTR) continue;
      if (errno == EAGAIN || errno == EWOULDBLOCK) return;
      closeClient(c, errnoText(errno));
      return;
    }
  }

  void acceptPending(Client& c) {
    for (;;) {
      const int fd = ::accept(listenFd, nullptr, nullptr);
      if (fd < 0) {
        if (errno == EINTR) continue;
        if (errno != EAGAIN && errno != EWOULDBLOCK) {
          log::warn("accept failed: " + errnoText(errno));
        }
        return;
      }
      if (!setNonBlocking(fd) || !setCloseOnExec(fd)) {
        const int e = errno;
        ::close(fd);
        log::warn("could not configure accepted socket: " + errnoText(e));
        continue;
      }
      int one = 1;
      ::setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
      if (c.fd >= 0) closeClient(c, "replaced by a new bridge connection");
      c.fd = fd;
      c.hello = false;
      c.connectedNs = nowNs();
      c.splitter.reset();
      bridgeConnected = true;
      // The state stays Idle until the first valid reading arrives; a bridge
      // that connects and then says nothing turns Stale after staleAfterSeconds.
    }
  }

  void updateState(const Client& c) {
    if (c.fd < 0) {
      setState(IngestState::Idle, "no bridge connected");
      return;
    }
    // Silence is measured from the later of "last frame" and "bridge connected".
    const std::int64_t ref = std::max(lastFrameNs.load(), c.connectedNs);
    const double ageS = static_cast<double>(nowNs() - ref) / 1e9;
    if (ageS > cfg.staleAfterSeconds) {
      {
      char secs[32];
      std::snprintf(secs, sizeof secs, "%.1f", cfg.staleAfterSeconds);
      setState(IngestState::Stale, std::string("no data for ") + secs + " s");
    }
    }
  }

  void run(MeasurementCallback cb) {
    Client client;
    while (!stopRequested) {
      pollfd fds[3];
      nfds_t count = 0;
      fds[count++] = {wakeRead, POLLIN, 0};
      fds[count++] = {listenFd, POLLIN, 0};
      if (client.fd >= 0) fds[count++] = {client.fd, POLLIN, 0};

      const int rc = ::poll(fds, count, 250);
      if (rc < 0) {
        if (errno == EINTR) continue;
        log::error("poll failed: " + errnoText(errno));
        break;
      }
      if (fds[0].revents & POLLIN) break;  // stop requested
      if (fds[1].revents & POLLIN) acceptPending(client);
      if (client.fd >= 0 && count == 3 && fds[2].revents != 0) readClient(client, cb);
      updateState(client);
    }
    closeClient(client, "shutting down");
  }
};

BridgeIngestSource::BridgeIngestSource(const BridgeIngestConfig& cfg) : impl_(std::make_unique<Impl>(cfg)) {
  if (!(cfg.staleAfterSeconds > 0.0)) {
    throw std::invalid_argument("BridgeIngestSource: staleAfterSeconds must be > 0");
  }
}

BridgeIngestSource::~BridgeIngestSource() { stop(); }

SourceInfo BridgeIngestSource::info() const {
  return {SourceKind::Wokwi, true, "Wokwi ESP32 (simulated)"};
}

void BridgeIngestSource::start(MeasurementCallback onMeasurement) {
  if (!onMeasurement) throw std::invalid_argument("BridgeIngestSource: callback is empty");

  std::lock_guard<std::mutex> lock(impl_->mutex);
  if (impl_->running) throw std::logic_error("BridgeIngestSource: already started");

  Impl& im = *impl_;
  auto fail = [&](const std::string& what) {
    const int e = errno;
    closeFd(im.listenFd);
    closeFd(im.wakeRead);
    closeFd(im.wakeWrite);
    throw std::runtime_error(what + ": " + errnoText(e));
  };

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(im.cfg.port);
  if (::inet_pton(AF_INET, im.cfg.bindAddress.c_str(), &addr.sin_addr) != 1) {
    throw std::runtime_error("invalid ingest bind address: " + im.cfg.bindAddress);
  }

  im.listenFd = ::socket(AF_INET, SOCK_STREAM, 0);
  if (im.listenFd < 0) fail("socket");
  if (!setCloseOnExec(im.listenFd)) fail("fcntl close-on-exec");
  int one = 1;
  ::setsockopt(im.listenFd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  if (::bind(im.listenFd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) {
    if (errno == EADDRINUSE) {
      closeFd(im.listenFd);
      throw std::runtime_error("ingest port " + std::to_string(im.cfg.port) +
                               " is already in use (is another voltiq-backend running?)");
    }
    fail("bind " + im.cfg.bindAddress + ":" + std::to_string(im.cfg.port));
  }
  if (::listen(im.listenFd, 4) != 0) fail("listen");
  if (!setNonBlocking(im.listenFd)) fail("fcntl");

  sockaddr_in bound{};
  socklen_t len = sizeof bound;
  if (::getsockname(im.listenFd, reinterpret_cast<sockaddr*>(&bound), &len) != 0) fail("getsockname");
  im.boundPort = ntohs(bound.sin_port);

  int pipeFds[2];
  if (::pipe(pipeFds) != 0) fail("pipe");
  im.wakeRead = pipeFds[0];
  im.wakeWrite = pipeFds[1];
  if (!setNonBlocking(im.wakeRead) || !setNonBlocking(im.wakeWrite) ||
      !setCloseOnExec(im.wakeRead) || !setCloseOnExec(im.wakeWrite)) {
    fail("fcntl pipe");
  }

  im.stopRequested = false;
  im.running = true;
  im.thread = std::thread([this, cb = std::move(onMeasurement)]() mutable { impl_->run(std::move(cb)); });
}

void BridgeIngestSource::stop() {
  std::thread worker;
  {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (!impl_->running) return;
    impl_->stopRequested = true;
    worker = std::move(impl_->thread);
  }
  const char byte = 1;
  [[maybe_unused]] const ssize_t ignored = ::write(impl_->wakeWrite, &byte, 1);
  if (worker.joinable()) worker.join();
  {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    closeFd(impl_->listenFd);
    closeFd(impl_->wakeRead);
    closeFd(impl_->wakeWrite);
    impl_->running = false;
    impl_->bridgeConnected = false;
  }
}

std::uint16_t BridgeIngestSource::port() const { return impl_->boundPort; }

BridgeIngestStats BridgeIngestSource::stats() const {
  BridgeIngestStats s;
  s.state = static_cast<IngestState>(impl_->state.load());
  s.bridgeConnected = impl_->bridgeConnected.load();
  s.accepted = impl_->accepted.load();
  s.dropped = impl_->dropped.load();
  const std::int64_t last = impl_->lastFrameNs.load();
  if (last >= 0) s.msSinceLastFrame = (Impl::nowNs() - last) / 1000000;
  return s;
}

}  // namespace voltiq
