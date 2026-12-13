# VoltIQ — finalized working copy

This folder contains the VoltIQ Flutter app, Wokwi ESP32 simulation, local C++ backend, and launchers. The original MDP folders are separate and are not needed to run this copy.

## Start the connected demo on a Mac

The supplied one-click launcher is for **macOS**. On a Mac with the tools below installed:

1. Clone/download this repository and open the `Finalized` folder (or the repository folder if these files are at its top level) in Finder.
2. Double-click **Start VoltIQ Simulation.command**.
3. It opens VS Code with the Wokwi project, starts the local backend and bridge, and opens the app in Chrome. Keep Terminal, VS Code, and Chrome open while using it.
4. In the Wokwi board, turn the current knob (GPIO34) or voltage knob (GPIO35). The app displays the simulator readings.

The connected launcher starts the app in a waiting state and connects it to Wokwi; it does not generate pretend readings. The five-appliance preview is available by launching the Flutter app without the connected-demo setting.

Do not start a second launcher while the first is running. Close the launcher Terminal window when you are finished; that stops the backend and bridge.

## Tools to install for the Mac demo

Install these once on each Mac:

- **macOS** — the `.command` launcher is currently Mac-only.
- **Google Chrome** — Flutter opens the dashboard here.
- **Git** or **GitHub Desktop** — to clone the private repository.
- **Flutter SDK 3.44 or newer** — includes Dart. Add Flutter to PATH, or install it at `~/Downloads/flutter`.
- **Visual Studio Code** and the **Wokwi Simulator** extension. Each collaborator must complete Wokwi's own license/trial setup in VS Code; GitHub repository access does not include a Wokwi license. Check Wokwi's current terms for private projects.
- **Homebrew**, then **CMake**, **Boost headers**, and **Arduino CLI**. These are needed to build the backend and simulator firmware from a fresh clone. The launcher builds the backend and firmware when their generated files are absent. The firmware script installs the ESP32 Arduino core and LiquidCrystal I2C library through Arduino CLI on first build.
- **Xcode Command Line Tools** for Apple's C++ compiler. If CMake reports that no compiler is available, install them with `xcode-select --install`.

With Homebrew installed, the C++ and firmware build tools can be installed together from Terminal:

```sh
brew install cmake boost arduino-cli
```

Install Chrome, VS Code, Flutter, and the Wokwi extension from their official download pages. The first run needs internet to download Flutter packages and any missing firmware dependencies.

## Clone and run

In Terminal, replace the placeholder with the private repository link copied from GitHub:

```sh
git clone <PRIVATE-REPOSITORY-URL>
cd <CLONED-FOLDER>
```

If the repository contains `Start VoltIQ Simulation.command` at its top level, run:

```sh
./Start\ VoltIQ\ Simulation.command
```

If the repository contains a nested `Finalized` folder, first run `cd Finalized`. Alternatively, open that folder in Finder and double-click the command file.

## Run on an Android phone later

The phone launcher expects the Mac demo to be running first. In addition to the tools above, install **Android Studio** (for Android SDK/platform tools and a compatible Java runtime), then:

1. Connect and unlock the Android phone by USB.
2. Enable **Developer options → USB debugging** and accept the prompt on the phone.
3. Double-click **Connect VoltIQ Phone.command**.

The launcher forwards the phone's local connection to the Mac and runs the same Flutter app on the phone. Phone setup is optional for the computer-only demo.

## What is in this folder

- `app/` — Flutter app for the Chrome dashboard and Android phone.
- `backend/` — C++ WebSocket backend and bridge. The backend listens on port 8765; the bridge receives simulator data on port 8766.
- `firmware/wokwi/` — ESP32 sketch, circuit diagram, Wokwi settings, and firmware build helper. Wokwi forwards simulated serial data on port 4000.
- `tools/wokwi-autostart/` — local VS Code helper that starts the installed Wokwi extension for this project.
- `tools/host_sim/` — Arduino API stubs used for local firmware development.

Data flow: **Wokwi ESP32 → serial bridge → backend → Flutter app**. The simulated measurement is for one whole plug; appliance-level splits shown in the UI are estimates until each appliance has its own sensor.

## GitHub sharing

Make the repository private if you want to share it only with invited people. GitHub collaborators with **read** access can clone and run the project but cannot push changes to the repository. **Write** access lets them push changes. Git does not upload each edit automatically: someone must commit and push changes. Keep `app/pubspec.lock` and source/configuration files in Git; `.gitignore` excludes generated build files, machine-specific settings, and common secret files.

## Official downloads and setup guides

- [Visual Studio Code](https://code.visualstudio.com/download)
- [Flutter installation](https://docs.flutter.dev/install)
- [Wokwi for VS Code setup and licensing](https://docs.wokwi.com/vscode/getting-started)
- [Arduino CLI installation](https://docs.arduino.cc/arduino-cli/installation)
- [Homebrew](https://brew.sh/)
- [Android Studio](https://developer.android.com/studio) (phone only)
