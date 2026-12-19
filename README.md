# Open NoLimits 2

A reimplementation of NoLimits 2 for Windows, macOS and Linux (x64 and ARM64), built on SDL 3 with Direct3D 11, OpenGL and an experimental Vulkan renderer.

You still need the original NoLimits 2 game data.

## Requirements

All platforms:

- NoLimits 2 v2.6.9.0 game data
- CMake 3.25 or newer, Ninja and git
- internet access during the first configure, it downloads the dependencies
- about 9 GB of free disk space

macOS:

- macOS 13.3 or newer
- Xcode Command Line Tools (`xcode-select --install`)
- `brew install cmake ninja`

Linux (x64 or ARM64), on Ubuntu 24.04:

    sudo apt-get install cmake git ninja-build g++ \
      libx11-dev libxext-dev libxcursor-dev libxi-dev libxrandr-dev libxss-dev libxfixes-dev libxtst-dev libxrender-dev \
      libxkbcommon-dev libwayland-dev wayland-protocols libdecor-0-dev libdrm-dev libgbm-dev libegl-dev libgl-dev libglx-dev \
      libudev-dev libdbus-1-dev libasound2-dev libpulse-dev libpipewire-0.3-dev libsndio-dev libibus-1.0-dev

To run it needs an OpenGL 3.3 or Vulkan capable driver, for Vulkan also `libvulkan1` (Mesa: `mesa-vulkan-drivers`).

Windows (x64 or ARM64):

- Visual Studio 2022 or the Build Tools 2022 with the workload "Desktop development with C++"
- CMake and Ninja (both ship with Visual Studio, or `winget install Kitware.CMake Ninja-build.Ninja`) and git (`winget install Git.Git`)

## Get the source

    git clone --recurse-submodules https://github.com/opennolimits2/app.git open-nolimits2
    cd open-nolimits2

To update:

    git pull
    git submodule update --init --recursive

## Build and run

    cmake --preset dev
    cmake --build --preset dev
    cmake --build --preset dev --target setup     # import your NoLimits 2 game data
    cmake --build --preset dev --target run       # start the game

- Windows: run the commands in the "x64 Native Tools Command Prompt for VS 2022" (ARM64: "ARM64 Native Tools Command Prompt").
- Intel Mac: add `-DCMAKE_OSX_ARCHITECTURES=x86_64` to `cmake --preset dev`.

Everything is built into `build/dev`.

The setup target looks for NoLimits 2 in the default Steam folder. If your copy is somewhere else, set `NL2_GAME_DIR` to the folder that contains `data`, when configuring (`cmake --preset dev -DNL2_GAME_DIR="/path/to/NoLimits 2"`) or as an environment variable for the setup target. Setup accepts only NoLimits 2 v2.6.9.0.

Setup converts the game data once into `build/dev/game-data`. After a NoLimits 2 update delete `build/dev/game-data` and run setup again.

## Settings and log

Settings and the log file `nolimits2_log.txt` are stored in:

- macOS: `~/Library/Application Support/com.nolimitscoaster.nolimits2`
- Linux: `~/.local/share/com.nolimitscoaster.nolimits2`
- Windows: `%APPDATA%\com.nolimitscoaster.nolimits2`

When reporting a problem, please include the log file.

## Layout

| Folder | Content |
|---|---|
| `src/engine` | engine library |
| `src/nolimits` | game library |
| `src/app` | the application |
| `src/third_party` | bundled third-party code |
| `external/nolimits-nlp` | data package converter, git submodule |
| `assets/data` | game data changes, loaded loose during development |
| `assets/help` | help pages, merged over the NoLimits 2 help by setup |
| `assets/setup.sh`, `assets/setup.bat` | setup scripts shipped with release packages |
| `cmake` | build recipes for dependencies, setup and run |
