#!/bin/bash
set -u

ROOT_DIR="$(cd "$(dirname "$0")" && pwd)"
APP_DIR="$ROOT_DIR/app"
BACKEND_DIR="$ROOT_DIR/backend"
WOKWI_DIR="$ROOT_DIR/firmware/wokwi"
BACKEND="$BACKEND_DIR/build/voltiq-backend"
BRIDGE="$BACKEND_DIR/build/voltiq-bridge"
FLUTTER=""
VSCODE_CLI=""
BACKEND_PID=0
BRIDGE_PID=0

fail() {
  printf '\nVoltIQ could not start: %s\n' "$1"
  printf 'Press Return to close this window. '
  read -r
  exit 1
}
cleanup() {
  if (( BRIDGE_PID > 0 )); then kill "$BRIDGE_PID" 2>/dev/null || true; wait "$BRIDGE_PID" 2>/dev/null || true; fi
  if (( BACKEND_PID > 0 )); then kill "$BACKEND_PID" 2>/dev/null || true; wait "$BACKEND_PID" 2>/dev/null || true; fi
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

if command -v flutter >/dev/null 2>&1; then
  FLUTTER="$(command -v flutter)"
elif [[ -x "$HOME/Downloads/flutter/bin/flutter" ]]; then
  FLUTTER="$HOME/Downloads/flutter/bin/flutter"
else
  fail "Flutter was not found. Put flutter on PATH or install it at ~/Downloads/flutter."
fi
for candidate in \
  "/Applications/Visual Studio Code.app/Contents/Resources/app/bin/code" \
  "/Volumes/VS Code/Visual Studio Code.app/Contents/Resources/app/bin/code" \
  "$(command -v code 2>/dev/null || true)"; do
  if [[ -n "$candidate" && -x "$candidate" ]]; then
    VSCODE_CLI="$candidate"
    break
  fi
done
[[ -n "$VSCODE_CLI" ]] || fail "Visual Studio Code was not found in /Applications, /Volumes/VS Code, or PATH."
[[ -d "$APP_DIR" && -d "$WOKWI_DIR" ]] || fail "The app or Wokwi project folder is missing from Finalized."

if ! "$VSCODE_CLI" --list-extensions 2>/dev/null | grep -Eqi '^wokwi\.wokwi-vscode(@|$)'; then
  fail "The Wokwi Simulator extension was not found in the VS Code installation this launcher selected. Install it from Extensions in that same VS Code, then try again."
fi
if /usr/sbin/lsof -nP -iTCP:8765 -sTCP:LISTEN >/dev/null 2>&1 || /usr/sbin/lsof -nP -iTCP:8766 -sTCP:LISTEN >/dev/null 2>&1; then
  fail "VoltIQ ports 8765 or 8766 are already in use. Close the other VoltIQ launcher first."
fi

if [[ ! -x "$BACKEND" || ! -x "$BRIDGE" ]]; then
  command -v cmake >/dev/null 2>&1 || fail "CMake is required to build the backend. Install CMake and Boost, then retry."
  printf 'Building VoltIQ backend and bridge…\n'
  cmake -S "$BACKEND_DIR" -B "$BACKEND_DIR/build" -DCMAKE_BUILD_TYPE=Release || fail "The backend could not be built. Check that CMake and Boost headers are installed."
  cmake --build "$BACKEND_DIR/build" || fail "The backend or bridge build failed."
fi
if [[ ! -f "$WOKWI_DIR/build/voltiq_wokwi.ino.bin" || ! -f "$WOKWI_DIR/build/voltiq_wokwi.ino.elf" ]]; then
  printf 'Building the ESP32 firmware for Wokwi…\n'
  bash "$WOKWI_DIR/build.sh" || fail "The firmware build failed. Install Arduino CLI, the ESP32 core, and LiquidCrystal I2C."
fi
if [[ ! -f "$APP_DIR/.dart_tool/package_config.json" ]]; then
  printf 'Preparing Flutter packages…\n'
  (cd "$APP_DIR" && "$FLUTTER" pub get) || fail "Flutter could not prepare app packages."
fi

printf 'Opening the Wokwi project and starting the simulator…\n'
"$VSCODE_CLI" --new-window --extensionDevelopmentPath="$ROOT_DIR/tools/wokwi-autostart" "$WOKWI_DIR" >/dev/null 2>&1 || fail "VS Code could not open the Wokwi project."
sleep 2
printf 'Starting the local backend and serial bridge…\n'
"$BACKEND" --source bridge --bind 127.0.0.1 &
BACKEND_PID=$!
sleep 1
kill -0 "$BACKEND_PID" 2>/dev/null || fail "The backend stopped during startup."
"$BRIDGE" &
BRIDGE_PID=$!
printf 'Opening VoltIQ in Chrome. It will connect to the backend automatically.\n'
printf 'Turn the Wokwi GPIO34 current knob or GPIO35 voltage knob to change readings.\n'
printf 'Keep this Terminal window open; closing it stops the backend and bridge.\n\n'
cd "$APP_DIR" || fail "Could not open the app folder."
"$FLUTTER" run -d chrome --dart-define=VOLTIQ_AUTO_CONNECT=true
