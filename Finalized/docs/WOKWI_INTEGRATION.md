# Wokwi data path

The Wokwi VS Code extension runs the ESP32 simulation on this Mac and exposes its UART through RFC2217. `voltiq-bridge` reads the UART stream, keeps firmware JSON readings, and forwards them to the backend. The Flutter app receives those readings over a local WebSocket.

```text
Wokwi ESP32 --RFC2217 :4000--> voltiq-bridge --NDJSON :8766--> backend --WebSocket :8765--> VoltIQ app
```

`firmware/wokwi/wokwi.toml` points to `build/voltiq_wokwi.ino.bin` and `.elf`; the same folder contains `diagram.json`. The source sketch is `firmware/wokwi/voltiq_wokwi/voltiq_wokwi.ino`. Wokwi does not compile the sketch: the click launcher runs `build.sh` only if the firmware files are missing.

The current knobs are **GPIO34 = current** and **GPIO35 = voltage**. The firmware emits one JSON line per second. The backend accepts only the Wokwi bridge in bridge mode and does not replace a missing sensor stream with demo data. If the simulator is stopped or quiet, the app waits for data.

The simulator's **embedded board view** needs to render in VS Code. The `Pause / Restart / Stop` controls alone only confirm that the extension session exists; if the center Wokwi tab is blank, the view did not load and there are no knobs to turn.
