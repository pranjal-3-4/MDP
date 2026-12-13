# VoltIQ Flutter app

This one Flutter project is shared by Chrome, macOS, and Android. `lib/main.dart` contains the VoltIQ UI and the WebSocket client. The regular start page offers a five-appliance preview. The connected-demo launcher opens the dashboard directly, disables generated preview readings, and connects to the local backend at `127.0.0.1:8765`.

For Android over USB, the phone launcher sets up `adb reverse tcp:8765 tcp:8765` before starting this app. The Android manifest enables Internet access and local `ws://` traffic for the prototype backend.
