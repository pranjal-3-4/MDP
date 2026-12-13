// voltiq-bridge: host-side relay between the simulated ESP32 and the backend.
//
//   Wokwi (VS Code) --RFC2217/TCP :4000--> voltiq-bridge --NDJSON/TCP :8766--> voltiq-backend
//   wokwi-cli stdout ------ (--stdin) ---> voltiq-bridge
//
// Why this exists: the Wokwi browser simulator cannot reach localhost or your
// LAN. Wokwi for VS Code runs on this machine and can forward the simulated
// UART to a local TCP port (wokwi.toml: rfc2217ServerPort). This program reads
// that port, keeps only the firmware's JSON lines, and relays them to the
// backend's ingest port. It never invents data: no input means no output.

#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>

#include "voltiq/device_frame.hpp"
#include "voltiq/line_splitter.hpp"
#include "voltiq/log.hpp"
#include "voltiq/telnet_filter.hpp"

namespace {

using Clock = std::chrono::steady_clock;
using namespace voltiq;

volatile std::sig_atomic_t g_stop = 0;
void onSignal(int) { g_stop = 1; }

struct Endpoint {
  std::string host;
  std::uint16_t port = 0;
};

struct Options {
  Endpoint serial{"127.0.0.1", 4000};
  Endpoint backend{"127.0.0.1", 8766};
  bool useStdin = false;
  bool help = false;
};

bool setNonBlocking(int fd) {
  const int flags = ::fcntl(fd, F_GETFL, 0);
  return flags >= 0 && ::fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

bool setCloseOnExec(int fd) {
  const int flags = ::fcntl(fd, F_GETFD, 0);
  return flags >= 0 && ::fcntl(fd, F_SETFD, flags | FD_CLOEXEC) == 0;
}

void printUsage(std::FILE* out) {
  std::fputs(
      "Usage: voltiq-bridge [options]\n"
      "\n"
      "Reads the simulated ESP32's serial output, keeps the JSON reading lines,\n"
      "and relays them to voltiq-backend (started with --source bridge).\n"
      "\n"
      "Input (pick one):\n"
      "  --serial-tcp HOST:PORT  Wokwi for VS Code serial forwarding (RFC2217).\n"
      "                          Default 127.0.0.1:4000 = rfc2217ServerPort in wokwi.toml\n"
      "  --stdin                 Read lines from stdin, e.g. `wokwi-cli . | voltiq-bridge --stdin`\n"
      "\n"
      "Output:\n"
      "  --backend HOST:PORT     Backend ingest port (default 127.0.0.1:8766)\n"
      "\n"
      "  -h, --help              Show this help\n",
      out);
}

bool parseEndpoint(const std::string& text, Endpoint& out, std::string& err) {
  const auto colon = text.rfind(':');
  if (colon == std::string::npos || colon == 0 || colon + 1 >= text.size()) {
    err = "expected HOST:PORT, got \"" + text + "\"";
    return false;
  }
  char* end = nullptr;
  errno = 0;
  const unsigned long p = std::strtoul(text.c_str() + colon + 1, &end, 10);
  if (errno != 0 || *end != '\0' || p < 1 || p > 65535) {
    err = "port must be 1-65535 in \"" + text + "\"";
    return false;
  }
  out.host = text.substr(0, colon);
  out.port = static_cast<std::uint16_t>(p);
  return true;
}

bool parseArgs(int argc, char** argv, Options& opt, std::string& err) {
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    auto value = [&](std::string& out) {
      const auto eq = arg.find('=');
      if (arg.rfind("--", 0) == 0 && eq != std::string::npos) {
        out = arg.substr(eq + 1);
        return true;
      }
      if (i + 1 >= argc) {
        err = "missing value for " + arg;
        return false;
      }
      out = argv[++i];
      return true;
    };
    const std::string name = arg.substr(0, arg.find('='));
    std::string v;
    if (arg == "-h" || arg == "--help") {
      opt.help = true;
      return true;
    } else if (arg == "--stdin") {
      opt.useStdin = true;
    } else if (name == "--serial-tcp") {
      if (!value(v) || !parseEndpoint(v, opt.serial, err)) return false;
    } else if (name == "--backend") {
      if (!value(v) || !parseEndpoint(v, opt.backend, err)) return false;
    } else {
      err = "unknown option: " + arg;
      return false;
    }
  }
  return true;
}

// Connect with a timeout. Tries every address "localhost" resolves to (IPv4
// and IPv6), because the Wokwi extension may listen on either.
int connectTcp(const Endpoint& ep, int timeoutMs, std::string& err) {
  addrinfo hints{};
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  addrinfo* list = nullptr;
  const int rc = ::getaddrinfo(ep.host.c_str(), std::to_string(ep.port).c_str(), &hints, &list);
  if (rc != 0) {
    err = std::string("cannot resolve ") + ep.host + ": " + ::gai_strerror(rc);
    return -1;
  }
  int result = -1;
  err = "no address to try";
  for (const addrinfo* a = list; a && result < 0; a = a->ai_next) {
    const int fd = ::socket(a->ai_family, a->ai_socktype, a->ai_protocol);
    if (fd < 0) continue;
    if (!setNonBlocking(fd) || !setCloseOnExec(fd)) {
      err = std::strerror(errno);
      ::close(fd);
      continue;
    }
    int c = ::connect(fd, a->ai_addr, a->ai_addrlen);
    if (c != 0 && errno == EINPROGRESS) {
      pollfd p{fd, POLLOUT, 0};
      if (::poll(&p, 1, timeoutMs) == 1) {
        int soErr = 0;
        socklen_t len = sizeof soErr;
        ::getsockopt(fd, SOL_SOCKET, SO_ERROR, &soErr, &len);
        if (soErr == 0) {
          c = 0;
        } else {
          errno = soErr;
        }
      } else {
        errno = ETIMEDOUT;
      }
    }
    if (c == 0) {
      result = fd;
    } else {
      err = std::strerror(errno);
      ::close(fd);
    }
  }
  ::freeaddrinfo(list);
  if (result >= 0) {
    // Back to blocking mode with a send timeout: reads are always preceded by
    // poll(), and a stuck backend must not freeze the bridge.
    const int flags = ::fcntl(result, F_GETFL, 0);
    ::fcntl(result, F_SETFL, flags & ~O_NONBLOCK);
    timeval tv{1, 0};
    ::setsockopt(result, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
    int one = 1;
    ::setsockopt(result, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
  }
  return result;
}

bool sendAll(int fd, const std::string& data) {
  std::size_t off = 0;
  while (off < data.size()) {
    const ssize_t n = ::send(fd, data.data() + off, data.size() - off, MSG_NOSIGNAL);
    if (n > 0) {
      off += static_cast<std::size_t>(n);
    } else if (n < 0 && errno == EINTR) {
      continue;
    } else {
      return false;
    }
  }
  return true;
}

void closeFd(int& fd) {
  if (fd >= 0) ::close(fd);
  fd = -1;
}

}  // namespace

int main(int argc, char** argv) {
  Options opt;
  std::string err;
  if (!parseArgs(argc, argv, opt, err)) {
    std::fprintf(stderr, "error: %s\n\n", err.c_str());
    printUsage(stderr);
    return 2;
  }
  if (opt.help) {
    printUsage(stdout);
    return 0;
  }

  struct sigaction sa;
  std::memset(&sa, 0, sizeof sa);
  sa.sa_handler = onSignal;
  sigemptyset(&sa.sa_mask);
  sigaction(SIGINT, &sa, nullptr);
  sigaction(SIGTERM, &sa, nullptr);
  std::signal(SIGPIPE, SIG_IGN);

  if (opt.useStdin) {
    log::info("input: stdin");
  } else {
    log::info("input: Wokwi serial at " + opt.serial.host + ":" + std::to_string(opt.serial.port));
  }
  log::info("output: backend ingest at " + opt.backend.host + ":" + std::to_string(opt.backend.port));

  int backendFd = -1;
  int inputFd = opt.useStdin ? STDIN_FILENO : -1;
  LineSplitter splitter(kMaxFrameBytes);
  TelnetFilter telnet;

  std::uint64_t forwarded = 0, malformed = 0, debugLines = 0, noBackend = 0;
  auto lastBackendTry = Clock::now() - std::chrono::seconds(10);
  auto lastInputTry = Clock::now() - std::chrono::seconds(10);
  auto lastInputData = Clock::now();
  auto lastReport = Clock::now();
  bool silentWarned = false;
  bool warnedBackendDown = false, warnedInputDown = false;

  auto handleLine = [&](std::string_view line) {
    if (line.empty() || line[0] != '{') {
      // Firmware debug text and boot logs. Show the first few so problems are visible.
      if (++debugLines <= 20) log::info("device: " + std::string(line.substr(0, 120)));
      return;
    }
    std::string why;
    const auto sample = parseDeviceLine(line, &why);
    if (!sample) {
      if (++malformed <= 5 || malformed % 100 == 0) {
        log::warn("ignored malformed device line (" + why + "), total: " + std::to_string(malformed));
      }
      return;
    }
    lastInputData = Clock::now();
    silentWarned = false;
    if (backendFd < 0) {
      ++noBackend;  // nothing is buffered: stale data would be worse than a gap
      return;
    }
    if (!sendAll(backendFd, encodeBridgeReading(*sample) + "\n")) {
      log::warn("lost connection to the backend while sending");
      closeFd(backendFd);
      return;
    }
    ++forwarded;
  };

  while (!g_stop) {
    const auto now = Clock::now();

    if (backendFd < 0 && now - lastBackendTry >= std::chrono::seconds(1)) {
      lastBackendTry = now;
      std::string e;
      backendFd = connectTcp(opt.backend, 1000, e);
      if (backendFd >= 0) {
        if (sendAll(backendFd, encodeBridgeHello("wokwi") + "\n")) {
          log::info("connected to backend");
          warnedBackendDown = false;
        } else {
          closeFd(backendFd);
        }
      } else if (!warnedBackendDown) {
        log::warn("backend not reachable (" + e + "). Start it with: voltiq-backend --source bridge. Retrying...");
        warnedBackendDown = true;
      }
    }

    if (inputFd < 0 && !opt.useStdin && now - lastInputTry >= std::chrono::seconds(1)) {
      lastInputTry = now;
      std::string e;
      inputFd = connectTcp(opt.serial, 1000, e);
      if (inputFd >= 0) {
        log::info("connected to Wokwi serial");
        telnet.reset();
        splitter.reset();
        lastInputData = Clock::now();
        warnedInputDown = false;
      } else if (!warnedInputDown) {
        log::warn("Wokwi serial not reachable (" + e +
                  "). Is the simulator running in VS Code, with rfc2217ServerPort set in wokwi.toml? Retrying...");
        warnedInputDown = true;
      }
    }

    pollfd fds[2];
    nfds_t count = 0;
    int inputIdx = -1, backendIdx = -1;
    if (inputFd >= 0) {
      inputIdx = static_cast<int>(count);
      fds[count++] = {inputFd, POLLIN, 0};
    }
    if (backendFd >= 0) {
      backendIdx = static_cast<int>(count);
      fds[count++] = {backendFd, POLLIN, 0};
    }
    const int rc = ::poll(fds, count, 500);  // with count == 0 this is just a sleep
    if (rc < 0 && errno != EINTR) {
      log::error(std::string("poll failed: ") + std::strerror(errno));
      return 1;
    }

    if (rc > 0 && backendIdx >= 0 && fds[backendIdx].revents != 0) {
      // The backend never sends anything; readable means closed (or junk to discard).
      char junk[256];
      const ssize_t n = ::read(backendFd, junk, sizeof junk);
      if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR)) {
        log::warn("backend closed the connection; will reconnect");
        closeFd(backendFd);
      }
    }

    if (rc > 0 && inputIdx >= 0 && fds[inputIdx].revents != 0) {
      char buf[4096];
      const ssize_t n = ::read(inputFd, buf, sizeof buf);
      if (n > 0) {
        if (opt.useStdin) {
          splitter.feed(std::string_view(buf, static_cast<std::size_t>(n)), handleLine);
        } else {
          const std::string payload = telnet.feed(buf, static_cast<std::size_t>(n));
          splitter.feed(payload, handleLine);
        }
      } else if (n == 0 || (errno != EAGAIN && errno != EINTR)) {
        if (opt.useStdin) {
          log::info("stdin closed, exiting");
          break;
        }
        log::warn("Wokwi serial closed; will reconnect");
        closeFd(inputFd);
      }
    }

    const auto t = Clock::now();
    if (inputFd >= 0 && !silentWarned && t - lastInputData > std::chrono::seconds(5)) {
      log::warn(
          "connected, but no readings for 5 s. Wokwi pauses the simulation when its VS Code tab is not "
          "visible; bring the simulator tab to the front.");
      silentWarned = true;
    }
    if (t - lastReport >= std::chrono::seconds(10)) {
      lastReport = t;
      log::info("forwarded: " + std::to_string(forwarded) + ", malformed: " + std::to_string(malformed) +
                ", dropped (backend down): " + std::to_string(noBackend));
    }
  }

  if (inputFd != STDIN_FILENO) closeFd(inputFd);
  closeFd(backendFd);
  log::info("bridge stopped");
  return 0;
}
