// VoltIQ backend: streams energy readings to WebSocket clients.
// Source is either the built-in demo generator or readings relayed from the
// Wokwi ESP32 simulation by voltiq-bridge. The two are never mixed.

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>

#include <atomic>
#include <chrono>
#include <cerrno>
#include <cmath>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <thread>

#include "voltiq/bridge_ingest_source.hpp"
#include "voltiq/log.hpp"
#include "voltiq/measurement.hpp"
#include "voltiq/protocol.hpp"
#include "voltiq/simulated_source.hpp"
#include "voltiq/source.hpp"
#include "voltiq/ws_server.hpp"

namespace {

volatile std::sig_atomic_t g_stop = 0;
void onSignal(int) { g_stop = 1; }

struct Options {
  std::string source = "demo";  // demo | bridge
  std::uint16_t port = 8765;
  std::uint16_t ingestPort = 8766;
  double rate = 10.0;  // updates per second (demo only)
  bool rateGiven = false;
  std::string bind = "0.0.0.0";
  std::size_t maxClients = 16;
  std::optional<std::uint64_t> seed;  // demo only
  bool help = false;
};

void printUsage(std::FILE* out) {
  std::fputs(
      "Usage: voltiq-backend [options]\n"
      "\n"
      "Options:\n"
      "  --source <demo|bridge>  demo   = built-in simulated data generator (default)\n"
      "                          bridge = readings from the Wokwi ESP32 via voltiq-bridge\n"
      "  --port <1-65535>     WebSocket port (default 8765)\n"
      "  --ingest-port <n>    Bridge ingest port on 127.0.0.1, bridge mode only (default 8766)\n"
      "  --rate <5-10>        Updates per second, demo only (default 10)\n"
      "  --bind <address>     Address to listen on (default 0.0.0.0)\n"
      "  --max-clients <n>    Max simultaneous clients, 1-256 (default 16)\n"
      "  --seed <n>           Fixed random seed for a repeatable simulation (demo only)\n"
      "  -h, --help           Show this help\n",
      out);
}

bool parseUnsigned(const std::string& s, unsigned long long max, unsigned long long& out) {
  if (s.empty() || s[0] == '-' || s[0] == '+') return false;
  errno = 0;
  char* end = nullptr;
  const unsigned long long v = std::strtoull(s.c_str(), &end, 10);
  if (errno != 0 || end == s.c_str() || *end != '\0' || v > max) return false;
  out = v;
  return true;
}

bool parseArgs(int argc, char** argv, Options& opt, std::string& err) {
  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (arg == "-h" || arg == "--help") {
      opt.help = true;
      return true;
    }

    std::string name = arg;
    std::optional<std::string> value;
    const auto eq = arg.find('=');
    if (arg.rfind("--", 0) == 0 && eq != std::string::npos) {
      name = arg.substr(0, eq);
      value = arg.substr(eq + 1);
    }

    auto need = [&]() -> bool {
      if (value) return true;
      if (i + 1 >= argc) {
        err = "missing value for " + name;
        return false;
      }
      value = argv[++i];
      return true;
    };

    unsigned long long n = 0;
    if (name == "--source") {
      if (!need()) return false;
      if (*value != "demo" && *value != "bridge") {
        err = "--source must be \"demo\" or \"bridge\"";
        return false;
      }
      opt.source = *value;
    } else if (name == "--ingest-port") {
      if (!need()) return false;
      if (!parseUnsigned(*value, 65535, n) || n == 0) {
        err = "--ingest-port must be an integer from 1 to 65535";
        return false;
      }
      opt.ingestPort = static_cast<std::uint16_t>(n);
    } else if (name == "--port") {
      if (!need()) return false;
      if (!parseUnsigned(*value, 65535, n) || n == 0) {
        err = "--port must be an integer from 1 to 65535";
        return false;
      }
      opt.port = static_cast<std::uint16_t>(n);
    } else if (name == "--rate") {
      if (!need()) return false;
      char* end = nullptr;
      errno = 0;
      const double r = std::strtod(value->c_str(), &end);
      if (errno != 0 || end == value->c_str() || *end != '\0' || !std::isfinite(r) || r < 5.0 || r > 10.0) {
        err = "--rate must be a number from 5 to 10";
        return false;
      }
      opt.rate = r;
      opt.rateGiven = true;
    } else if (name == "--bind") {
      if (!need()) return false;
      if (value->empty()) {
        err = "--bind needs an address";
        return false;
      }
      opt.bind = *value;
    } else if (name == "--max-clients") {
      if (!need()) return false;
      if (!parseUnsigned(*value, 256, n) || n == 0) {
        err = "--max-clients must be an integer from 1 to 256";
        return false;
      }
      opt.maxClients = static_cast<std::size_t>(n);
    } else if (name == "--seed") {
      if (!need()) return false;
      if (!parseUnsigned(*value, ~0ULL, n)) {
        err = "--seed must be a non-negative integer";
        return false;
      }
      opt.seed = static_cast<std::uint64_t>(n);
    } else {
      err = "unknown option: " + arg;
      return false;
    }
  }
  return true;
}

// Print the URLs a phone could use, so you don't have to dig through `ip addr`.
void printReachableUrls(std::uint16_t port) {
  ifaddrs* list = nullptr;
  if (getifaddrs(&list) != 0) return;
  for (const ifaddrs* a = list; a; a = a->ifa_next) {
    if (!a->ifa_addr || a->ifa_addr->sa_family != AF_INET) continue;
    if (!(a->ifa_flags & IFF_UP) || (a->ifa_flags & IFF_LOOPBACK)) continue;
    char ip[INET_ADDRSTRLEN];
    const auto* sin = reinterpret_cast<const sockaddr_in*>(a->ifa_addr);
    if (!inet_ntop(AF_INET, &sin->sin_addr, ip, sizeof ip)) continue;
    voltiq::log::info(std::string("  ws://") + ip + ":" + std::to_string(port) + "  (" + a->ifa_name + ")");
  }
  freeifaddrs(list);
}

}  // namespace

int main(int argc, char** argv) {
  using namespace voltiq;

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

  try {
    WsServerConfig serverCfg;
    serverCfg.bindAddress = opt.bind;
    serverCfg.port = opt.port;
    serverCfg.maxClients = opt.maxClients;
    WsServer server(serverCfg);
    server.start();

    if (opt.source == "bridge" && opt.port == opt.ingestPort) {
      throw std::runtime_error("--port and --ingest-port must differ");
    }
    if (opt.source == "bridge" && (opt.rateGiven || opt.seed)) {
      log::warn("--rate and --seed only apply to --source demo; ignoring them");
    }

    // The ONLY place a source is chosen. Everything after this point sees an
    // IMeasurementSource and a SourceInfo, so demo and Wokwi data can't be mixed.
    std::unique_ptr<IMeasurementSource> source;
    BridgeIngestSource* bridge = nullptr;  // non-owning, for stats in bridge mode
    if (opt.source == "bridge") {
      BridgeIngestConfig ingestCfg;
      ingestCfg.port = opt.ingestPort;
      auto b = std::make_unique<BridgeIngestSource>(ingestCfg);
      bridge = b.get();
      source = std::move(b);
    } else {
      SimulatedSourceConfig srcCfg;
      srcCfg.rateHz = opt.rate;
      srcCfg.model.seed = opt.seed;
      source = std::make_unique<SimulatedSource>(srcCfg);
    }
    const SourceInfo info = source->info();

    std::atomic<std::uint64_t> sent{0};
    std::atomic<std::uint64_t> rejected{0};

    source->start([&](const Measurement& m) {
      std::string why;
      if (!validate(m, &why)) {
        const std::uint64_t n = ++rejected;
        if (n <= 5 || n % 100 == 0) {
          log::warn("dropped invalid measurement (" + why + "), total dropped: " + std::to_string(n));
        }
        return;
      }
      server.broadcast(toJson(m, info));
      ++sent;
    });

    log::info("source: " + info.label + " [" + sourceKindName(info.kind) + "]" +
              (info.simulated ? " (simulated=true)" : ""));
    if (bridge) {
      log::info("waiting for voltiq-bridge on 127.0.0.1:" + std::to_string(bridge->port()) +
                ". Only Wokwi readings are sent; there is NO fallback to demo data.");
    } else {
      char rateText[32];
      std::snprintf(rateText, sizeof rateText, "%.1f", opt.rate);
      log::info(std::string("streaming demo data at ") + rateText + " updates/s on port " +
                std::to_string(server.port()));
    }
    if (opt.bind == "0.0.0.0") {
      log::info("connect from another device using one of:");
      printReachableUrls(server.port());
    }
    log::info("press Ctrl+C to stop");

    auto lastReport = std::chrono::steady_clock::now();
    while (!g_stop) {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
      const auto now = std::chrono::steady_clock::now();
      if (now - lastReport >= std::chrono::seconds(10)) {
        lastReport = now;
        std::string line = "clients: " + std::to_string(server.clientCount()) +
                           ", readings sent: " + std::to_string(sent.load()) +
                           ", dropped: " + std::to_string(rejected.load());
        if (bridge) {
          const BridgeIngestStats st = bridge->stats();
          line += std::string(", source state: ") + ingestStateName(st.state) +
                  ", bridge: " + (st.bridgeConnected ? "connected" : "not connected") +
                  ", bridge frames dropped: " + std::to_string(st.dropped);
        }
        log::info(line);
      }
    }

    log::info("shutting down");
    source->stop();
    server.stop();
  } catch (const std::exception& e) {
    log::error(std::string("fatal: ") + e.what());
    return 1;
  }
  return 0;
}
