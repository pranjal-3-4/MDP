#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace voltiq {

struct WsServerConfig {
  std::string bindAddress = "0.0.0.0";
  std::uint16_t port = 8765;           // 0 = let the OS pick (used by tests)
  std::size_t maxClients = 16;
  std::size_t maxQueuePerClient = 32;  // slow clients lose their oldest frames
};

// Broadcast-only WebSocket server (Boost.Beast, one I/O thread).
//
//  - Any path is accepted; clients just connect and receive text frames.
//  - Messages sent by clients are read and ignored.
//  - Dead or stuck peers are dropped by Beast's idle timeout + keep-alive pings.
//  - broadcast() never blocks the caller.
class WsServer {
 public:
  explicit WsServer(WsServerConfig cfg);
  ~WsServer();

  WsServer(const WsServer&) = delete;
  WsServer& operator=(const WsServer&) = delete;

  // Bind, listen and start the I/O thread.
  // Throws std::runtime_error if the address is invalid or the port is busy.
  void start();

  // Close clients gracefully and join the I/O thread. Safe to call twice.
  void stop();

  // Thread-safe, non-blocking. Sends `text` to every connected client.
  void broadcast(std::string text);

  // Number of connected clients (including ones still in the handshake).
  std::size_t clientCount() const;

  // The port actually bound (differs from the config only when it was 0).
  std::uint16_t port() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace voltiq
