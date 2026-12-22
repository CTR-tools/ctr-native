# Developing Crash Team Racing Expanded

[Player installation](../README.md#installation) · [Prerequisites](#prerequisites) · [Building](#building) · [Testing](#testing) · [Running](#running) · [Architecture](#architecture)

## Project overview

The game targets 32-bit Windows and Linux with C17 and SDL3. The game source lives in
`game/`, with host integrations in `platform/`. SDL3 builds from vendored source and
links statically. You can build with a native compiler without a PS1 toolchain.

## Directory Layout

```
crash_team_racing_expanded/
  main.c              Entrypoint and native platform boundary
  platform/           Native-owned audio, input, memcard, CD, and PSX facade glue
  tests/              One executable per focused test suite, all run by CTest
  build-msvc.bat      Windows build (MSVC x86)
  build.bat           Windows build (MinGW i686)
  build.sh            Linux build
  CMakePresets.json   Shared CLion/command-line CMake configurations
  README.md           Project overview and installation
  game/               Game source
    game_unity.h      Resident core/rendering unity chain; subsystems build separately
  include/            Project headers (structs, globals, declarations, platform facade)
  externals/
    SDL/              SDL3 source (static build)
```

## Prerequisites

### Windows

The recommended native Windows toolchain is MSVC x86:

1. Install Visual Studio 2022 or Visual Studio Build Tools 2022.
2. Select the **Desktop development with C++** workload and a current Windows SDK.
3. Ensure CMake 3.20 or newer is on `PATH` (standalone or the Visual Studio C++ CMake tools component).
4. Run `build-msvc.bat`, or select the `windows-msvc-x86` CMake preset in CLion.

The existing MinGW i686 build remains supported:

1. Install [MSYS2](https://www.msys2.org/).
2. In an MSYS2 terminal:
   ```
   pacman -Syu
   pacman -S --needed git mingw-w64-i686-gcc mingw-w64-i686-cmake mingw-w64-ucrt-x86_64-ninja
   ```
   If the update asks you to close the terminal, reopen MSYS2 and run the install command.
3. Add `C:\msys64\mingw32\bin` and `C:\msys64\ucrt64\bin` to your system PATH,
   keeping `mingw32\bin` first. Ninja is a 64-bit host tool; GCC still builds the
   game for 32-bit Windows.
4. Open a new Command Prompt or PowerShell and run `build.bat`.

That's it. SDL3 is compiled from vendored source -- no separate install needed.

### Linux (Debian/Ubuntu)

The game is a 32-bit build, so SDL needs the i386 development packages even on a 64-bit system:

```
sudo dpkg --add-architecture i386
sudo apt update
sudo apt install cmake ninja-build gcc-multilib pkg-config
sudo apt install libx11-dev:i386 libxext-dev:i386 libxrandr-dev:i386 libxcursor-dev:i386 libxi-dev:i386 libxfixes-dev:i386 \
  libgl1-mesa-dev:i386 libasound2-dev:i386 libudev-dev:i386 libdbus-1-dev:i386 libpulse-dev:i386 libwayland-dev:i386 libxkbcommon-dev:i386
```

If CMake picks up the 64-bit `.pc` files, point it at the 32-bit ones with
`export PKG_CONFIG_LIBDIR=/usr/lib/i386-linux-gnu/pkgconfig:/usr/share/pkgconfig` before `./build.sh`.

## Building

```
build-msvc.bat       # Windows, MSVC x86 (Visual Studio)
build.bat            # Windows, MinGW i686 + Ninja
chmod +x build.sh
./build.sh           # Linux, GCC 32-bit + Ninja
```

The shared CMake presets can also be used directly or selected as CLion CMake profiles:

```
cmake --preset windows-msvc-x86
cmake --build --preset windows-msvc-x86-debug
ctest --preset windows-msvc-x86-debug
```

On Linux, both GCC presets use Ninja. For a debug build, run

```sh
cmake --preset linux-gcc-i686-debug
cmake --build --preset linux-gcc-i686-debug
ctest --preset linux-gcc-i686-debug
```

For a release build, use `linux-gcc-i686-release` in all three commands.
If you previously configured `build-linux-gcc-i686-debug/` or
`build-linux-gcc-i686-release/` with Unix Makefiles, rename the affected directory
before configuring again so CMake creates a fresh Ninja build tree.

First build compiles SDL3 from source. This is cached as a static library in the selected build directory.

Incremental builds compile audio, HUD, vehicles, menu, race, hub and cutscene code
as separate unity groups. Configuration and the OpenGL loader also compile
separately. Release optimization remains enabled.
`build.bat` limits parallel jobs to the logical processor count; set
`CMAKE_BUILD_PARALLEL_LEVEL` to override it (for example, `4` on a memory-limited
machine).

Release output from the build scripts:

- MSVC: `build-msvc-x86/Release/crash_team_racing_expanded.exe`
- MinGW: `build/crash_team_racing_expanded.exe`
- Linux: `build/crash_team_racing_expanded`

### Continuous integration and releases

Every pull request builds and tests on Windows (MinGW i686) and on Linux x86. The Linux job runs `build.sh`
and CTest in a Debian 12 (bookworm-slim) container and checks compatibility with glibc 2.34.
Both jobs check the archive contents and checksum, then run the extracted game with `--version`.
On a `v*` tag, CI verifies both release archives against the tested builds before creating the draft release.
For example, tag `v1.2.3` produces `crash-team-racing-expanded-v-1-2-3-linux-x86.tar.gz` and its `.sha256` file.

## Testing

Focused tests live in `tests/`, one executable per suite, and every suite is registered with CTest.

`build.bat`, `build-msvc.bat` and `build.sh` compile the game and the suites, and run no tests. Building leaves the suites current against the same sources, so running them afterward is just CTest:

```
build.bat                                              # game + suites, runs nothing
ctest --test-dir build --output-on-failure             # run everything
ctest --test-dir build --output-on-failure -R "test_"  # suites only
```

To rebuild only the suites, without the game: `cmake --build build --target tests`. Nothing pulls the game in, and nothing pulls the suites out of an ordinary build.
Test binaries land in `build/tests/`.
A suite is a plain executable that returns 0 when nothing failed, so CTest, IDes and the command line agree on what a pass is. Shared plumbing - the check counter, the failure report and the summary - is in `tests/shared/ctr_test.h`; `tests/shared/ctr_test_scratch.h` hands a suite a disposable directory when it needs to write files.
The game uses subsystem unity groups (see below). A suite that needs a module's file-static state includes that module's sources into its own translation unit, in the same order as its game unity group. The game and its tests therefore compile the same sources rather than drifting apart. Game-facing suites provide their own `sdata_static` fixture; the shared test support library supplies the `sdata` pointer when needed.

### Clean build

```
rmdir /s /q build    # Windows: delete cached libraries
build.bat            # Windows: rebuild everything

rmdir /s /q build-msvc-x86
build-msvc.bat       # Windows MSVC: rebuild everything

rm -rf build/        # Linux: delete cached libraries
./build.sh           # Linux: rebuild everything
```

## Running

Use the [retail disc image described in the installation guide](../README.md#installation).
For a build in `build/`, place the `assets/` directory in the repository root.

```
crash_team_racing_expanded/
  build/
    crash_team_racing_expanded.exe
  assets/
    ctr-u.bin
```

### Extracted Asset Override

You do not need extracted assets for normal play.

Extracted files are still supported for development, modding, and debugging. If present, they override files from `ctr-u.bin`.

Extracted-asset override structure:

```
crash_team_racing_expanded/
  crash_team_racing_expanded.exe
  assets/
    BIGFILE.BIG
    SOUNDS/KART.HWL
    TEST.STR
    XA/
      ENG.XNF
      ENG/EXTRA/S00.XA ... S05.XA
      ENG/GAME/S00.XA ... S20.XA
      MUSIC/S00.XA ... S01.XA
```

The full extracted asset list is:

- `BIGFILE.BIG`
- `SOUNDS/KART.HWL`
- `TEST.STR`
- `XA/ENG.XNF`
- `XA/ENG/EXTRA/S00.XA` through `S05.XA`
- `XA/ENG/GAME/S00.XA` through `S20.XA`
- `XA/MUSIC/S00.XA` through `S01.XA`

`BIGFILE.BIG` and `SOUNDS/KART.HWL` are required. Missing XA/XNF files or
`TEST.STR` produce a startup warning: the game can continue without the affected
streamed audio or Scrapbook video. Files available in `ctr-u.bin` still provide
the fallback for missing extracted files. A present but invalid XA manifest
remains a startup error.

## Bug Replays

Internal builds can record a small bug report folder. See [the replay guide](REPLAYS.md).

## Architecture

```
main.c (entrypoint)
  |
  +-- platform/native_* (platform shell, audio, input, memcard, CD, renderer, PSX facade glue)
  |
  +-- game/game_unity.h
        |
        +-- resident core and rendering

Separate translation units, linked into the same executable:
  game/HOWL/howl_unity.c       audio
  game/UI/ui_unity.c           HUD
  game/Vehicle/vehicle_unity.c vehicles and physics
  game/230.c                  main menu
  game/231/race_unity.c        race/battle overlay
  game/232/hub_unity.c         adventure hub overlay
  game/233/cutscene_unity.c    cutscene/podium overlay
  platform/config/native_*.c  configuration, profiles and controls
  platform/native_glad.c      OpenGL loader

include/ (shared structs, globals and declarations)
```

- First-party native code targets portable C17 with compiler extensions disabled
- The default build uses 32-bit mode while remaining PSX address-shaped data and host-pointer contracts are audited. GPU primitive links are bridged through 24-bit native tokens; see [the memory model](MEMORY_MODEL.md).

## Custom content

See the [shared import pipeline](CUSTOM_CONTENT.md), [track library](CUSTOM_TRACK_LIBRARY.md),
[character library](CUSTOM_CHARACTERS_IMPLEMENTATION.md) and [custom Adventure implementation](CUSTOM_ADVENTURES_IMPLEMENTATION.md).

## AI usage

I use AI coding tools, primarily OpenCode with free models, Codex and Claude to help me work on this C codebase.
I review generated code and revise it as needed before accepting it.
