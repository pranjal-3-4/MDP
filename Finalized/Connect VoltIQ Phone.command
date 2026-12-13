#!/bin/bash
set -u

ROOT_DIR="$(cd "$(dirname "$0")" && pwd)"
APP_DIR="$ROOT_DIR/app"
FLUTTER=""
ADB="$(command -v adb || true)"
DEVICE=""

fail() {
  printf '\nVoltIQ phone could not start: %s\n' "$1"
  printf 'Press Return to close this window. '
  read -r
  exit 1
}
cleanup() {
  if [[ -n "$DEVICE" && -n "$ADB" ]]; then "$ADB" -s "$DEVICE" reverse --remove tcp:8765 >/dev/null 2>&1 || true; fi
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

if [[ -z "$ADB" && -x /opt/homebrew/bin/adb ]]; then ADB=/opt/homebrew/bin/adb; fi
if command -v flutter >/dev/null 2>&1; then
  FLUTTER="$(command -v flutter)"
elif [[ -x "$HOME/Downloads/flutter/bin/flutter" ]]; then
  FLUTTER="$HOME/Downloads/flutter/bin/flutter"
else
  fail "Flutter was not found. Put flutter on PATH or install it at ~/Downloads/flutter."
fi
[[ -n "$ADB" && -x "$ADB" ]] || fail "Android Debug Bridge (adb) was not found. Install Android platform tools."
JAVA_VERSION="$(java -version 2>&1 | awk -F '"' '/version/ {print $2; exit}')"
JAVA_MAJOR="${JAVA_VERSION%%.*}"
if [[ "$JAVA_MAJOR" == "1" ]]; then JAVA_MAJOR="$(printf '%s' "$JAVA_VERSION" | cut -d. -f2)"; fi
[[ "$JAVA_MAJOR" =~ ^[0-9]+$ && "$JAVA_MAJOR" -ge 17 ]] || fail "This Android project needs Java 17 or newer; this Mac currently has Java ${JAVA_VERSION:-unknown}. Install Android Studio (which includes a compatible Java runtime), then run the launcher again."
/usr/sbin/lsof -nP -iTCP:8765 -sTCP:LISTEN >/dev/null 2>&1 || fail "First double-click Start VoltIQ Simulation.command and leave it running."
while IFS= read -r device; do DEVICE="$device"; break; done < <("$ADB" devices | awk 'NR > 1 && $2 == "device" {print $1}')
[[ -n "$DEVICE" ]] || fail "Connect and unlock your Android phone by USB, enable USB debugging, and accept the phone prompt."
"$ADB" -s "$DEVICE" reverse tcp:8765 tcp:8765 || fail "USB forwarding could not be enabled. Reconnect the phone and retry."
if [[ ! -f "$APP_DIR/.dart_tool/package_config.json" ]]; then
  printf 'Preparing Flutter packages…\n'
  (cd "$APP_DIR" && "$FLUTTER" pub get) || fail "Flutter could not prepare app packages."
fi
printf 'Opening the same VoltIQ app on your phone. Keep the Mac simulation launcher running.\n'
cd "$APP_DIR" || fail "Could not open the app folder."
"$FLUTTER" run -d "$DEVICE" --dart-define=VOLTIQ_AUTO_CONNECT=true
