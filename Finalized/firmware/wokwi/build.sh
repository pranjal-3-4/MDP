#!/usr/bin/env bash
# Compile the sketch with arduino-cli so Wokwi for VS Code can load it.
# One-time setup (ESP32 core + LCD library) needs internet; builds after that don't.
set -euo pipefail
cd "$(dirname "$0")"

if ! command -v arduino-cli >/dev/null 2>&1; then
  echo "arduino-cli not found. Install Arduino CLI from its official instructions, then retry" >&2
  exit 1
fi

ESP32_INDEX="https://espressif.github.io/arduino-esp32/package_esp32_index.json"

# Capture the lists first. `cmd | grep -q` under `set -o pipefail` reports
# failure when grep exits early and cmd gets SIGPIPE, which would re-run the
# (online) install step on every build and break offline builds.
cores="$(arduino-cli core list || true)"
if ! grep -q '^esp32:esp32' <<<"$cores"; then
  echo "Installing the ESP32 Arduino core (one-time, large download)..."
  arduino-cli core update-index --additional-urls "$ESP32_INDEX"
  arduino-cli core install esp32:esp32 --additional-urls "$ESP32_INDEX"
fi

libs="$(arduino-cli lib list || true)"
if ! grep -qi 'LiquidCrystal I2C' <<<"$libs"; then
  echo "Installing the LiquidCrystal I2C library..."
  arduino-cli lib install "LiquidCrystal I2C"
fi

# The sketch folder name must equal the .ino name (voltiq_wokwi).
# A warning that LiquidCrystal I2C "claims to run on avr" is expected and harmless.
arduino-cli compile --fqbn esp32:esp32:esp32 --output-dir build voltiq_wokwi

echo
echo "Built:"
ls -1 build/voltiq_wokwi.ino.bin build/voltiq_wokwi.ino.elf
echo "Open this folder in VS Code; the VoltIQ launcher starts Wokwi automatically"
