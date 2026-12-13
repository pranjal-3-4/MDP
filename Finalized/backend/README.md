# VoltIQ backend

C++17 WebSocket server that streams energy readings to the VoltIQ Flutter app. No cloud, no Python backend, works offline.

Two sources, chosen at start-up and never mixed:

| `--source` | Data | Banner in the app |
|---|---|---|
| `demo` (default) | built-in simulated generator, 5-10 updates/s | SIMULATED · DEMO GENERATOR |
| `bridge` | the Wokwi ESP32 simulation, relayed by `voltiq-bridge`, about 1 update/s | SIMULATED · WOKWI ESP32 |

Setting up the Wokwi path: see [`../docs/WOKWI_INTEGRATION.md`](../docs/WOKWI_INTEGRATION.md).

## Arch Linux setup

```bash
sudo pacman -Syu --needed base-devel cmake ninja boost
```

Optional, for poking at the stream by hand and for the USB fallback:

```bash
sudo pacman -S --needed websocat android-tools
```

If pacman can't find `websocat`, use `cargo install websocat` instead.

## Build, test, run

```bash
cd voltiq-backend
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/voltiq-backend                    # demo data (default)
./build/voltiq-backend --source bridge    # Wokwi data, needs voltiq-bridge running
```

Watch the stream from another terminal:

```bash
websocat ws://127.0.0.1:8765
```

On start, the backend prints the `ws://IP:8765` URLs the phone can use.

### Options

| Option | Default | Notes |
|---|---|---|
| `--source` | demo | `demo` or `bridge` (Wokwi) |
| `--port` | 8765 | WebSocket port for the app, 1-65535 |
| `--ingest-port` | 8766 | bridge mode only; always listens on 127.0.0.1 |
| `--rate` | 10 | updates per second, 5-10, demo only |
| `--bind` | 0.0.0.0 | use 127.0.0.1 to keep it local |
| `--max-clients` | 16 | 1-256 |
| `--seed` | random | fixed seed = repeatable simulation, demo only |

Exit codes: 0 clean, 1 runtime error (e.g. port busy), 2 bad arguments. Ctrl+C or SIGTERM shuts down cleanly.

## Message format

One JSON text frame per reading. Every client gets every frame, nothing to subscribe to.

```json
{"voltage":231.4,"current":0.212,"power":46.6,"energy":0.4821,"powerFactor":0.95,"frequency":50.02,"simulated":true,"timestampMs":1760250000123}
```

| Field | Unit | Notes |
|---|---|---|
| `voltage` | V | 180-260 in the simulation |
| `current` | A | 0-0.5 in the simulation |
| `power` | W | `voltage x current x powerFactor` |
| `energy` | Wh | cumulative since the source started (demo: backend start; Wokwi: simulator boot). Divide by 1000 for kWh |
| `powerFactor` | 0-1 | |
| `frequency` | Hz | around 50 |
| `simulated` | bool | `true` for this source, always show it in the app |
| `timestampMs` | ms | Unix epoch, set when the sample is taken (bridge mode: when the backend receives it) |
| `source` | object | `{"kind":"demo"\|"wokwi"\|"pzem","label":"..."}`. Where the reading came from |

Example from the Wokwi source:

```json
{"voltage":231.4,"current":0.212,"power":46.6,"energy":0.4821,"powerFactor":0.95,"frequency":50.0,"simulated":true,"timestampMs":1760250000123,"source":{"kind":"wokwi","label":"Wokwi ESP32 (simulated)"}}
```

`source` is additive: the first eight fields are the original frame. `simulated` is `false` only when the measurement and the source both say real hardware. No such source exists yet, and the demo and Wokwi sources always report `true`, so their frames can never read as live.

Heads up: this flat format is simpler than the envelope in `architecture.md` (no `hello`, `status`, `source` or `ping`). Those can come back later without breaking this shape.

## How energy is computed

Energy is power integrated over real elapsed time, using a monotonic clock, not "power x nominal interval". Between two samples it adds `(P_prev + P_now) / 2 x dt / 3600` Wh. So it stays right even if the loop jitters.

If two samples are more than 2 s apart, that gap is treated as an outage and skipped, so a stalled process can't invent consumption.

## Wokwi data path

```
Wokwi (VS Code) --RFC2217 :4000--> voltiq-bridge --NDJSON :8766--> voltiq-backend --WS :8765--> app
```

- `voltiq-bridge` reads the simulator's serial port (or stdin), keeps the firmware's JSON lines, and relays them to the ingest port. It never makes data up.
- The backend only trusts the ingest port on `127.0.0.1`, requires a `bridge_hello` with source `wokwi` first, validates every reading (V 0-300, I 0-10, P 0-3000, PF 0-1, f 40-70), and drops and counts anything else.
- Device energy is passed through; the backend does not re-integrate it. A decrease means the simulator restarted.
- **No silent fallback.** If the bridge or simulator goes quiet, nothing is sent and the app shows "No data" after 3 s. Demo data is never substituted.
- A bridge that announces any source other than `wokwi` (for example `pzem`) is disconnected, so nothing can fake a LIVE label.

`tools/fake_wokwi_serial.py` imitates Wokwi's serial port so you can test the bridge and backend without Wokwi.

## Layout

```
include/voltiq/
  measurement.hpp        Measurement struct + validate()
  protocol.hpp           toJson(measurement, source)
  device_frame.hpp       strict flat-JSON parser, device/bridge frames
  telnet_filter.hpp      strips Telnet/RFC2217 control bytes
  line_splitter.hpp      bytes -> lines, bounded
  bridge_ingest_source.hpp  IMeasurementSource fed by voltiq-bridge
  energy_accumulator.hpp time-based Wh integration
  source.hpp             IMeasurementSource interface
  simulation_model.hpp   pure, deterministic load simulation
  simulated_source.hpp   runs the model on a thread at a steady rate
  ws_server.hpp          broadcast-only WebSocket server
  log.hpp
src/                     implementations + main.cpp + bridge_main.cpp (voltiq-bridge)
tests/                   core tests, bridge/ingest tests, a real WebSocket client test
tools/                   fake_wokwi_serial.py (dev tool)
```

Data flows `IMeasurementSource -> validate -> toJson(m, sourceInfo) -> WsServer::broadcast`. The server knows nothing about sources, and sources know nothing about the network.

### Swapping in another source

Implement `IMeasurementSource` (for example a PZEM-004T Modbus reader), set `simulated` correctly (`false` only for real hardware), and add a branch where `main.cpp` chooses the source (`--source`). `BridgeIngestSource` is the worked example. It deliberately rejects any source other than `wokwi` until a real hardware path exists.

Validation limits in `measurement.hpp` are already sized for the 10 A PZEM.

## Error handling

- Invalid arguments, bad bind address, port in use: clear message, non-zero exit.
- Invalid readings (NaN, out of range) are dropped and counted, never sent.
- A throwing callback doesn't kill the source thread.
- Slow clients: each has a bounded queue and loses its oldest frames first, so they can't eat memory or stall others.
- Dead peers are dropped by a 30 s idle timeout with keep-alive pings.
- Over `--max-clients`: new connections are refused.
- SIGPIPE is ignored; an accept failure (e.g. out of file descriptors) backs off instead of spinning.

## Connecting the phone

**USB tethering:** turn it on in Android settings, then run `ip -4 addr` and look for the new interface. The backend also prints it on startup. Use `ws://<that-ip>:8765` in the app.

**adb reverse (no tethering):** with USB debugging on:

```bash
adb reverse tcp:8765 tcp:8765
```

Then the phone connects to `ws://127.0.0.1:8765`.

If the connection hangs, check the firewall:

```bash
ss -ltnp | grep 8765
sudo ufw allow 8765/tcp     # if you use ufw; otherwise add an equivalent nftables rule
```

## Known limits

- There is no real-hardware (PZEM) source yet. The ingest port accepts only `wokwi`.
- Wokwi's simulated clock can run slower than real time, so device energy can drift from wall-clock time.
- The bridge needs Wokwi for VS Code (local simulator with serial forwarding); the browser simulator cannot reach this machine.
- No auth and no TLS (`ws://` only). Fine for a local USB link, not for open networks.
- Energy resets when the backend restarts. It isn't persisted.
- A real PZEM reports energy in whole Wh; the simulation is finer.
