# Crash Team Racing Expanded

A native PC port of Crash Team Racing (PS1, 1999) with extra additions. It builds on [CTR-tools/ctr-native](https://github.com/CTR-tools/ctr-native) and adds optional quality-of-life and customization features.

## Philosophy

- **No byte budget.** Game source lives in `game/` as our own copies. Edit freely.
- **No PSX toolchain.** Targets Windows and Linux with SDL3. No MIPS compiler needed.
- **Clean platform layer.** `main.c` owns process startup; host details stay in `platform/native_*`.
- **No build system nonsense.** Just `build.bat` / `build.sh`.
- **Fully static build.** Single executable, zero dependencies. SDL3 is compiled from vendored source and linked statically.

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
  README.md           This file
  game/               Our copies of all decompiled game source (943 files)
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
build-msvc.bat       # Windows, MSVC x86 (recommended)
build.bat            # Windows, MinGW i686
chmod +x build.sh
./build.sh           # Linux
```

The shared CMake presets can also be used directly or selected as CLion CMake profiles:

```
cmake --preset windows-msvc-x86
cmake --build --preset windows-msvc-x86-debug
ctest --preset windows-msvc-x86-debug
```

First build compiles SDL3 from source. This is cached as a static library in the selected build directory.

Incremental builds compile audio, HUD, vehicles, menu, race, hub and cutscene code
as separate unity groups. Configuration and the OpenGL loader also compile
separately. Release optimization remains enabled.
`build.bat` limits parallel jobs to the logical processor count; set
`CMAKE_BUILD_PARALLEL_LEVEL` to override it (for example, `4` on a memory-limited
machine).

Output:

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

### Normal Setup

If you downloaded a release build, you only need two things for normal play:

1. The game executable:
   - `crash_team_racing_expanded.exe` on Windows
   - `crash_team_racing_expanded` on Linux
2. Your own NTSC-U retail CTR disc image, named (put in directory called `assets`):
   - `assets/ctr-u.bin`

Example:

```
crash_team_racing_expanded/
  crash_team_racing_expanded.exe
  assets/
    ctr-u.bin
```

Then run `crash_team_racing_expanded.exe` (`./crash_team_racing_expanded` on Linux).

The Linux package is a 32-bit executable built on Debian 12, so it needs glibc 2.34 or newer, 32-bit
OpenGL and X11 or Wayland libraries, and a 32-bit audio library. Both packages include xdelta3 for offline
[patch import](docs/CUSTOM_CONTENT.md). The Linux decoder runs as a separate x86-64 process.

The disc image must be the common single-track raw PSX BIN layout: MODE2/2352 sectors, with the data track starting at byte 0. A cooked 2048-byte `.iso` does not preserve the XA/STR sector data needed for audio and video playback.

For development builds run from `build/`, put the same `assets/ctr-u.bin` next to the source tree:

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

### Custom Content

Import custom tracks and characters from a local **Folder** or **Xdelta patch** in
**Options > Custom Content > Import**. The [custom content guide](docs/features/CUSTOM_CONTENT.md)
covers the menu and patch import, including the Adventure of a patch; the [custom tracks](docs/features/CUSTOM_TRACKS.md)
and [custom characters](docs/features/CUSTOM_CHARACTERS.md) guides cover folder import,
management and troubleshooting. Developer references describe the
[shared import](docs/CUSTOM_CONTENT.md), the [track library](docs/CUSTOM_TRACK_LIBRARY.md)
and the [character library](docs/CUSTOM_CHARACTERS_IMPLEMENTATION.md).

## Configuration

Open **Options** from the main menu or any race/battle/Adventure pause menu.
Both entry points use the same screen. During a pause, unavailable settings
remain visible and selectable, with their current values in gray; confirm and
Left/Right do not change them.

Some setting are read-only during pauses; edit them from the main menu.

`Triangle` or `Start` goes back one screen. Leaving Options returns to the
calling menu and its selected row. The game stays paused until you resume from
the pause menu.

Configuration changes apply at runtime and are saved when leaving Options.
They are persisted in `config.ini` in the asset base directory.
### Configuration profiles

On first launch, choose 
- **Vanilla**: original PS1-like experience
- **Expanded**: better graphics, qol improvements and extra modes 

You can change it later under **Options > Active Profile** in the main menu. With existing settings, you can
keep them and use the profile for missing values only, or apply its preset.
Applying a preset changes only the options it lists. The dash marks the active
profile, even if individual settings have since changed.

On startup, built-in defaults are overlaid by the preset and then explicit `config.ini` values, before applying
dependencies. The tables below list built-in defaults, which may differ from a
profile's values. Saving Options writes all settings to `config.ini`.

Cancelling the initial choice selects Expanded. 

### Controls and audio

Input bindings, deadzones, player assignment and per-player vibration are kept
separately in `controls.ini` in the asset base and edited from **Options > System > Controls**. See
[docs/features/CONTROLS.md](docs/features/CONTROLS.md).

The **Audio** section contains the original effects/music/voice volume sliders
and mono/stereo setting. Left/Right adjusts volumes; confirm switches mono/stereo.
Previews stop when leaving Audio. In the main menu, Music uses the menu's existing
music as feedback. Audio settings use the game's normal memory-card save system.

### Language

Choose text and voice languages independently under **Options > System > Language**.
See the [language player guide](docs/features/LANGUAGE.md) for setup and custom translations.

### General

| Key                                   | Values                                                       | Default   | Description                                                                                                                                                                                                           |
|---------------------------------------|--------------------------------------------------------------|-----------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `skip_intro`                          | `true` / `false`                                             | `false`   | Skip boot intros and go straight into main menu                                                                                                                                                                       |
| `remember_camera`                     | `true` / `false`                                             | `false`   | Remember each player's L2 camera choice between races and game sessions, in `camera.ini`. |
| `loading_screen`                      | `Vanilla` / `No text` / `Fade`                               | `Vanilla` | Choose the checkered flag with or without loading text, or a fade to black for loading transitions. |
| `menu_animation_speed`                | `Vanilla` / `Fast` / `Extra Fast` / `Instant`                | `Vanilla` | Speed of menu slide and fly-in transitions: `Fast` is 200% and `Extra Fast` is 400% of vanilla; `Instant` turns menu animations off. |
| `skip_podium_ceremonies`              | `true` / `false`                                             | `false`   | Skip post-event podium ceremonies                                                                                                                                                                                     |
| `mask_mode`                           | `Normal` / `Random` / `Inverted` / `All Uka` / `All Aku`     | `Normal`  | Mask assignment mode                                                                                                                                                                                                  |
| `show_reserves_meter`                 | `true` / `false`                                             | `false`   | Show the in-game reserves meter                                                                                                                                                                                       |
| `allow_oxide_station_multiplayer`     | `true` / `false`                                             | `false`   | Allow selecting Oxide Station in multiplayer                                                                                                                                                                          |
| `allow_race_tracks_in_battle`         | `true` / `false`                                             | `false`   | Add race tracks to the Battle mode track selector                                                                                                                                                                     |
| `extended_multiplayer`                | `true` / `false`                                             | `false`   | Allow 3P/4P Arcade races and use the configured field in multiplayer. Otherwise 2P is capped at 6 karts. |
| `race_kart_count`                      | `2`–`16`                                                     | `8`       | Request a total field size including humans in ordinary Arcade and Adventure races and cups. The eligible bot roster and the starting grid can reduce the field; human players are never removed.  |
| `bot_selection_mode`                  | `Vanilla` / `R. unlocked` / `R. all`                         | `Vanilla` | Choose the normal Arcade and Adventure bot roster; boss races and the Purple Gem Cup remain fixed                                                                                                                     |
| `auto_end_race_when_others_finish`    | `true` / `false`                                             | `false`   | End the race once every other racer has arrived                                                                                                                                                                       |
| `extra_difficulty_levels`             | `true` / `false`                                             | `false`   | Offer Super Hard and Ultra Hard in Arcade and Adventure setup                                                                                                                                                         |
| `engine_selection`                    | `true` / `false`                                             | `false`   | Choose an engine class independently of the character with L1/R1 during character selection. Available classes are Balanced, Acceleration, Speed, Turn and Maxed Out; Adventure profiles save each player's selection. |
| `expanded_modes`                      | `true` / `false`                                             | `false`   | Offer standalone Relic Race, CTR Challenge and Crystal Challenge events in Arcade, **Custom** cups in Cup selection (create, edit, play or delete them; saved in the `custom-cups/` folder next to `config.ini`), and the **Regular / Chaos** choice with its [rules setup](docs/features/CHAOS.md) when starting Arcade, VS and Battle. Adventure offers Chaos through `expanded_options`. |

**Known limitation:** when race tracks are enabled in Battle mode, the turbo/invisibility
weapon icons and battle points/lives icons will be missing on those tracks.

### Adventure

| Key                         | Values                               | Default       | Description                                                                                       |
|-----------------------------|--------------------------------------|---------------|---------------------------------------------------------------------------------------------------|
| `boss_cutscenes`            | `Unskippable` / `Skippable` / `Skip` | `Unskippable` | Control boss introduction and key-award cutscenes                                                 |
| `skip_hints`                | `true` / `false`                     | `false`       | Skip mask hints in adventure mode                                                                 |
| `expanded_options`          | `true` / `false`                     | `false`       | Offer [difficulty selection](docs/features/ADVENTURE_DIFFICULTY.md), extended character selection, [2P co-op](docs/features/2P_ADVENTURE.md), [Chaos](docs/features/CHAOS.md) and [custom Adventures](docs/features/CUSTOM_ADVENTURES.md) (randomize or customize destinations, rewards, requirements and bosses, and keep or share them as TOML files) when creating an Adventure. |
| `save_anywhere`             | `true` / `false`                     | `false`       | Allows to save/load anywhere in the adventure mode hubs by pressing select or the equivalent key  |
| `unlock_all_gates`          | `true` / `false`                     | `false`       | Opens all adventure wood gates bypassing the key requirements                                     |
| `unlock_all_portals`        | `true` / `false`                     | `false`       | Unlock all warp pads and boss garages                                                             |

### Unlocks

| Key                      | Values           | Default | Description                                     |
|--------------------------|------------------|---------|-------------------------------------------------|
| `unlock_all_characters`  | `true` / `false` | `false` | Unlock all standard characters                  |
| `unlock_nitros_oxide`    | `true` / `false` | `false` | Add Nitros Oxide to the character select menu   |
| `unlock_cup_difficulties` | `true` / `false` | `false` | Unlock all available cup difficulties without changing save progress |
| `unlock_turbo_track`      | `true` / `false` | `false` | Unlock Turbo Track without changing save progress |
| `unlock_all_battle_arenas` | `true` / `false` | `false` | Unlock all battle arenas without changing save progress |

### Vehicle

| Key                         | Values               | Default | Description                                                                                                              |
|-----------------------------|----------------------|---------|--------------------------------------------------------------------------------------------------------------------------|
| `speed_stat_multiplier`     | `10`–`200` (percent) | `100`  | Kart top-speed multiplier                                                                                                |
| `gravity_stat_multiplier`   | `10`–`300` (percent) | `100`  | Kart gravity multiplier. The lower the value, the more you'll spend in the air when jumping or dropping.                 |
| `turn_stat_multiplier`      | `10`–`400` (percent) | `100`  | Kart turn-rate multiplier. Higher values makes turning easier.                                                           |
| `jump_stat_multiplier`      | `10`–`300` (percent) | `100`  | Kart jump-height multiplier                                                                                              |
| `turbo_reserves_multiplier` | `0`–`400`  (percent) | `100`  | Reserve accumulation multiplier. The higher the value, the more reserve your kart will get when executing a turbo drift. |

### Weapons

| Key                                | Values                                                   | Default  | Description                           |
|------------------------------------|----------------------------------------------------------|----------|---------------------------------------|
| `missile_speed_multiplier`         | `20`–`500` (percent)                                     | `100`    | Missile speed multiplier              |
| `bomb_speed_multiplier`            | `20`–`300` (percent)                                     | `100`    | Bomb speed multiplier                 |
| `warpball_speed_multiplier`        | `20`–`300` (percent)                                     | `100`    | Warpball speed multiplier             |
| `bomb_explosion_radius_multiplier` | `50`–`600` (percent)                                     | `100`    | Bomb explosion radius multiplier      |
| `tnt_explosion_radius_multiplier`  | `50`–`600` (percent)                                     | `100`    | TNT/Nitro explosion radius multiplier |
| `mask_protects_from_damage`        | `true` / `false`                                         | `true`   | Mask makes driver immune to damage    |
| `mask_damages_others`              | `true` / `false`                                         | `true`   | Mask damages other drivers on contact |
| `mask_persists_after_oob`          | `true` / `false`                                         | `false`  | Mask stays active after falling OOB   |
| `mask_duration_multiplier`         | `20`–`250` (percent)                                     | `100`    | Mask weapon duration multiplier       |
| `mask_extra_speed_multiplier`      | `0`–`300` (percent)                                      | `100`    | Mask extra speed multiplier           |
| `clock_duration_multiplier`        | `20`–`250` (percent)                                     | `100`    | Clock slowdown duration multiplier    |
| `allow_weapons_during_clock`       | `true` / `false`                                         | `false`  | Allow weapon usage while clocked       |

### Graphics

| Key                        | Values                                 | Default  | Description                                                                                            |
|----------------------------|----------------------------------------|----------|--------------------------------------------------------------------------------------------------------|
| `increase_draw_distance`   | `true` / `false`                       | `false`  | Extends viewing, model LOD, and texture detail distances to 4x the original distances                  |
| `live_pause_background`    | `true` / `false`                       | `false`  | Renders the paused 3D scene instead of the original static pause image |
| `disable_split_screen_lod` | `true` / `false`                       | `false`  | Use full-detail tracks, models, and effects in split-screen                                            |
| `fullscreen`               | `true` / `false`                       | `true`   | Borderless fullscreen on startup                                                                       |
| `vsync`                    | `true` / `false`                       | `false`  | Synchronize presentation to the display refresh; applies immediately, gameplay timing stays unchanged   |
| `frame_rate`               | `30`, `60`, `Auto`, `Unlocked` | `30` | Select the presentation rate independently of the simulation |
| `aspect_ratio`             | `4:3`, `16:9`, `16:10`, `21:9`         | `4:3`    | Display aspect ratio                                                                                   |
| `dithering`                | `true` / `false`                       | `true`   | Enable color dithering                                                                                 |
| `render_scale`             | `Original`, `2X`, `3X`, `4X`, `Native` | `Native` | Internal render resolution; Native follows the presentation viewport                                   |
| `smooth_scaling`           | `true` / `false`                       | `true`   | Use linear filtering when presenting scaled output                                                     |
| `fxaa`                     | `true` / `false`                       | `false`  | Apply FXAA to the 3D scene before drawing the HUD, menus and text.                                     |
| `texture_filtering`        | `true` / `false`                       | `false`  | Enable bilinear filtering for PSX textures                                                             |
| `anisotropic_filtering`    | `true` / `false`                       | `false`  | Hardware anisotropy up to 16x for minification. Close-ups follow `texture_filtering`.                  |
| `renderer` | `Classic`, `PGXP Geometry`, `PGXP Perspective`, `Native` | `Classic` | Track renderer and subpixel precision |

**Frame rate.** **30 FPS** keeps the game's timing. **60 FPS** adds a midpoint between simulation ticks (about 59.82 FPS).
Auto uses the current display refresh rate and temporarily falls back to 60 Hz if the system cannot report it.
Unlocked uses spare time between simulation updates. VSync limits presentation to the display refresh rate in all modes.
Changes take effect in play without restarting. Extra frames cost CPU and GPU time, especially at native resolution.
The renderer can skip overdue images, but sustained work beyond the simulation budget can still slow the game down.
Use `PGXP Geometry` for subpixel motion or `PGXP Perspective` to also correct texture warping.
Experimental `Native` projects track geometry and supported 3D models on the GPU
in single-player and split-screen for up to four players. Each view uses its own camera.
Native keeps subpixel precision and perspective correction without PGXP tracking.
Native submits the confirmed scene and extra frames as command arrays. Each view
records its viewport and clear settings. The CPU still handles visibility, clipping,
detailed texture mosaics and screen-space models. Native projects tracks, models, shadows,
reflections and effects using per-view camera data. The game still uses integer
geometry for simulation and visibility. Native records command sizes separately
from ordering indices. Textures and framebuffer feedback use GPU color images.
Asset and save formats remain unchanged.
Older `pgxp` settings still load when `renderer` is absent.
Launch with `--native-renderer` to try Native without saving changes to `config.ini` for that session.
Menu text, highlights, HUD icons, gauges, race lights, final lap banners and fades can animate between ticks.
The pause menu continues animating over the frozen scene. New or ambiguous elements and changed glyphs
use the current artwork immediately. Prerecorded frames keep their original cadence. Extra frames pause during loading and debug replay
recording or playback. After a camera cut, interpolation resumes once two compatible views are available.

### Developer Hacks

The options in this section are normally hidden, and they can be enabled via an in-game cheat code. 
Hold `L1` and `R1` and then press `↓` `→` `X` `↓` to do so.
These are meant to speed up testing during development.

`developer_hacks_enabled` is an umbrella switch. While it is `false` the section is hidden *and* every
other option in it is restored to its default value, so a hidden option cannot silently alter gameplay.
Setting the other options to `true` in `config.ini` therefore has no effect until this key is also `true`.

| Key                       | Values             | Default | Description                                                                                                                                                                      |
|---------------------------|--------------------|---------|----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `developer_hacks_enabled` | `true` / `false`   | `false` | Controls the visibility of the section and gates every other option in it. Once enabled, set it back to false to hide the menu and reset the rest of the section to its defaults |
| `omni_controller`         | `true` / `false`   | `false` | Mirrors player 1's device input to every controller slot, for testing 4 controllers as a single player                                                                           |
| `one_lap_races`           | `true` / `false`   | `false` | Forces every race to a single lap. Extends the 1-lap cheat code, which only covers Arcade and Versus, to all races with no exception                                             |
| `tow_player_2`            | `true` / `false`   | `false` | Holds the Adventure co-op partner kart right behind the lead racer. `select` toggles the tow in-race                                                                             |
| `quick_race`              | `true` / `false`   | `false` | `R3` in the main menu skips the menus and starts a 1P arcade race in Crash Cove as Crash, on the easiest difficulty and the default lap count.                                   |
| `chaos_quick_race`        | `true` / `false`   | `false` | `Start` on a Chaos effect during save creation launches a 1P Adventure race as Crash in Crash Cove with only that effect, 5s duration and a 10s interval trigger. |
| `skip_start_countdown`    | `true` / `false`   | `false` | Skips the traffic light countdown and the start-line fly-in, so every race goes the instant the level appears. Applies to restarts too.                                          |
| `end_race_with_l3`        | `true` / `false`   | `false` | `L3` in-race ends any event, including battle and Crystal Challenge, as it currently stands, so the podium and results can be checked without playing it out. |
| `win_race_with_r3`        | `true` / `false`   | `false` | `R3` in-race wins: first place and all CTR letters in races, every crystal in Crystal Challenge. Racers who already finished keep their places. Battle is not covered. Times set this way can be saved as records. |

## Bug Replays

Internal builds can record a small bug report folder. See `docs/REPLAYS.md`.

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
- The default build uses 32-bit mode while remaining PSX address-shaped data and host-pointer contracts are audited. GPU primitive links are bridged through 24-bit native tokens; see `docs/MEMORY_MODEL.md`.

## AI Usage

Parts of the additions in this fork were developed with the assistance of AI coding tools, primarily
OpenCode with free models. This helps me speed up the development in such a big codebase and in a tricky programming
language like `C` is. When the model produces code for me, I check its output and change it / ask to change it
until I'm satisfied: the output is never accepted blindly. 

## Credits

- [CTR-ModSDK](https://github.com/CTR-tools/CTR-ModSDK) — the decompilation project this is built on
- [PsyCross](https://github.com/OpenDriver2/PsyCross) — original PS1 compatibility code from which parts of CTR Native's owned platform layer and PsyQ facade headers are derived
- [SDL3](https://github.com/libsdl-org/SDL) — cross-platform multimedia
- [ctr-native-ap](https://github.com/dowlle/ctr-native-ap) by dowlle — render-scale, scaling-filter, and texture-filtering options; inspiration for Ultra Hard difficulty; reference for custom-track support and source of the adapted SCA custom-music loader
- [CTR-tools](https://github.com/CTR-tools/CTR-tools/tree/r14) by DCxDemo and contributors — reference for NTSC-U resource names used by local patch import (r14, GPL v2)
- [xdelta3](https://github.com/jmacd/xdelta/tree/v3.2.2) by Joshua MacDonald and contributors — applying local track patches to temporary ROM copies (3.2.2, Apache 2.0)
- [Crash Team Racing: Turbocharged](https://github.com/CameronRedmore/Crash-Team-Racing-Turbocharged) by CameronRedmore — the PGXP sub-pixel vertex precision option, ported from their implementation and adapted to this fork's renderer and primitive-memory layout
- [OxideFix](https://github.com/CTR-tools/CTR-ModSDK/tree/main/mods/Modules/OxideFix) from CTR-ModSDK — Nitros Oxide character-select implementation and menu model
- PootisDaMan and Comicsanswich for the extensive QA and bug reporting
- Crash Team Racing is a trademark of Sony Computer Entertainment / Naughty Dog

Third-party license notices and details about the xdelta3 decoder are in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
