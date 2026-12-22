# Crash Team Racing Expanded

[![Latest release](https://img.shields.io/github/v/release/thecodingbob/ctr-native?label=release&color=orange)](https://github.com/thecodingbob/ctr-native/releases/latest)
[![Total downloads](https://img.shields.io/github/downloads/thecodingbob/ctr-native/total)](https://github.com/thecodingbob/ctr-native/releases)
[![GitHub stars](https://img.shields.io/github/stars/thecodingbob/ctr-native?style=flat)](https://github.com/thecodingbob/ctr-native/stargazers)
[![Windows and Linux builds](https://img.shields.io/github/actions/workflow/status/thecodingbob/ctr-native/ci.yml?label=Windows%20%2B%20Linux)](https://github.com/thecodingbob/ctr-native/actions/workflows/ci.yml)
[![Last commit](https://img.shields.io/github/last-commit/thecodingbob/ctr-native)](https://github.com/thecodingbob/ctr-native/commits)

**The CTR you remember, but Expanded.**

[Download for Windows or Linux](https://github.com/thecodingbob/ctr-native/releases/latest) ·
[Installation](#installation) · [Features](#features) · [Guides](#guides) ·
[Report a bug](https://github.com/thecodingbob/ctr-native/issues/new)

Crash Team Racing Expanded is a native PC port of the 1999 PlayStation game, built on
[CTR-tools/ctr-native](https://github.com/CTR-tools/ctr-native). Its goal is to keep the
original experience easy to revisit and give longtime players new reasons to race.

Start a familiar Adventure in **Vanilla**, or choose **Expanded** to take on bosses
with a friend, shuffle where warp pads lead, or race with giant karts and reversed steering.
Both profiles are starting points. You can change individual settings as you play.

|                          [Widescreen racing](docs/features/OPTIONS.md#graphics)                          |                          [Two-player Adventure](docs/features/2P_ADVENTURE.md)                           |
|:--------------------------------------------------------------------------------------------------------:|:--------------------------------------------------------------------------------------------------------:|
|        <img src="docs/features/images/widescreen-racing.jpg" width="480" alt="Widescreen racing">        |        <img src="docs/features/images/2p-adventure.jpg" width="480" alt="Split-screen Adventure">        |
|                      **[Adventure Randomizer](docs/features/CUSTOM_ADVENTURES.md)**                      |                              **[Chaos in action](docs/features/CHAOS.md)**                               |
| <img src="docs/features/images/adventure-randomize.jpg" width="480" alt="Adventure randomizer settings"> | <img src="docs/features/images/chaos-race-hud.jpg" width="480" alt="Active Chaos effects during a race"> |
|  **[Custom tracks](docs/features/CUSTOM_TRACKS.md) & [characters](docs/features/CUSTOM_CHARACTERS.md)**  |                       **[Create a custom cup](docs/features/OPTIONS.md#general)**                        |
|           <img src="docs/features/images/custom-content.jpg" width="480" alt="Custom content">           |           <img src="docs/features/images/custom-cups.jpg" width="480" alt="Custom cup editor">           |

## Features

- **[2P Adventure Mode](docs/features/2P_ADVENTURE.md)** — Play through Adventure with a friend in local co-op!
  You each drive your own kart, but your goals are shared.
- **[Built-in Adventure Randomizer](docs/features/CUSTOM_ADVENTURES.md)** — Shuffle warp pad destinations, rewards,
  requirements and bosses, or set them by hand. Save your rules and share them with friends.
- **[Adventure difficulty](docs/features/ADVENTURE_DIFFICULTY.md) and character selection** — Pick a difficulty
  and choose from a larger roster when you start a new Adventure.
- **[Chaos Mode](docs/features/CHAOS.md)** — Race with reversed steering, giant karts or explosive crates.
  Choose the effects and what triggers them in Adventure, Arcade, VS and Battle.
- **[Up to 16 karts](docs/features/OPTIONS.md#general)** — Set the grid size for Arcade and Adventure races and cups.
- **Custom cups and Arcade challenges** — Build your own cups or play individual Relic Races, CTR Challenges
  and Crystal Challenges directly from Arcade.
- **[Custom tracks and characters](docs/features/CUSTOM_CONTENT.md)** — Import a folder or an Xdelta patch
  from **Options → Custom Content → Import**.
- **Engine classes and [kart settings](docs/features/OPTIONS.md#vehicle)** — Pick any engine class for your
  character, adjust top speed, gravity and jump height, or change the [weapon rules](docs/features/OPTIONS.md#weapons).
- **[Native renderer](docs/features/OPTIONS.md#graphics)** — Get smoother motion and perspective-correct textures.
  Play at native resolution in 4:3, widescreen or ultrawide.
- **Higher frame rates** — Choose 30 or 60 FPS, match your display's refresh rate with Auto,
  or select Unlocked to go beyond it when VSync is off.
- **[Controls](docs/features/CONTROLS.md) and [languages](docs/features/LANGUAGE.md)** — Remap buttons for each
  player and choose text and voice languages independently.

## Installation

You need your own **NTSC-U retail copy of Crash Team Racing**. Game assets are not included.

1. [Download the latest release](https://github.com/thecodingbob/ctr-native/releases/latest)
   for Windows or Linux and extract the entire archive.
2. Create an `assets` folder next to the executable. Copy your disc image into it as `ctr-u.bin`.
3. On Windows, run `crash_team_racing_expanded.exe`. On Linux, run `./crash_team_racing_expanded`
   from the extracted directory.
4. Choose **Vanilla** for a PS1-style experience or **Expanded** for native resolution
   and extra modes. Switch later under **Options → Active Profile** in the main menu.

```text
crash_team_racing_expanded/
  crash_team_racing_expanded.exe    # Windows, omit .exe on Linux
  assets/
    ctr-u.bin
```

**Disc format.** Use a single-track raw PlayStation BIN with MODE2/2352 sectors and the
data track starting at byte 0. A 2048-byte ISO lacks the XA/STR data needed for audio
and video. Renaming it to `.bin` won't restore that data.

**Linux application menu.** Run `./install-launcher.sh` from the extracted folder to add the game
and its icon to your application menu. Run it again if you move the folder or switch to a new release.

**Linux requirements.** The 32-bit game requires glibc 2.34 or newer, 32-bit OpenGL,
32-bit X11 or Wayland libraries and a 32-bit audio library. Both packages include xdelta3
for offline patch import. On Linux the decoder runs as a separate x86-64 process.

## Guides

| I want to…                          | Read                                                                                                                                                   |
|-------------------------------------|--------------------------------------------------------------------------------------------------------------------------------------------------------|
| Change settings or compare defaults | [Options and profiles](docs/features/OPTIONS.md) · [Controls](docs/features/CONTROLS.md) · [Languages](docs/features/LANGUAGE.md)                      |
| Start a new Adventure               | [Co-op](docs/features/2P_ADVENTURE.md) · [Difficulty](docs/features/ADVENTURE_DIFFICULTY.md) · [Custom Adventures](docs/features/CUSTOM_ADVENTURES.md) |
| Set up Chaos                        | [Effects and triggers](docs/features/CHAOS.md) · [External providers](docs/features/CHAOS_EXTERNAL_PROVIDER.md)                                        |
| Add community content               | [Patch import](docs/features/CUSTOM_CONTENT.md) · [Tracks](docs/features/CUSTOM_TRACKS.md) · [Characters](docs/features/CUSTOM_CHARACTERS.md)          |

## Bug reports and contributions

[Open an issue](https://github.com/thecodingbob/ctr-native/issues/new) with your game version,
operating system, active profile and steps to reproduce the problem. Include any relevant
settings or custom content and describe what you expected and what happened.

To build from source or contribute a change, see the [development guide](docs/DEVELOPMENT.md)
for prerequisites, build commands, tests, architecture and AI usage.

## Credits

- [CTR-ModSDK](https://github.com/CTR-tools/CTR-ModSDK) — the decompilation project this is built on
- [PsyCross](https://github.com/OpenDriver2/PsyCross) — original PS1 compatibility code from which parts of CTR Native's
  owned platform layer and PsyQ facade headers are derived
- [SDL3](https://github.com/libsdl-org/SDL) — cross-platform multimedia
- [ctr-native-ap](https://github.com/dowlle/ctr-native-ap) by dowlle — render-scale, scaling-filter, and
  texture-filtering options; inspiration for Ultra Hard difficulty; reference for custom-track support and source of the
  adapted SCA custom-music loader
- [CTR-tools](https://github.com/CTR-tools/CTR-tools/tree/r14) by DCxDemo and contributors — reference for NTSC-U
  resource names used by local patch import (r14, GPL v2)
- [xdelta3](https://github.com/jmacd/xdelta/tree/v3.2.2) by Joshua MacDonald and contributors — applying local track
  patches to temporary ROM copies (3.2.2, Apache 2.0)
- [Crash Team Racing: Turbocharged](https://github.com/CameronRedmore/Crash-Team-Racing-Turbocharged) by
  CameronRedmore — the PGXP sub-pixel vertex precision option, ported from their implementation and adapted to this
  fork's renderer and primitive-memory layout
- [OxideFix](https://github.com/CTR-tools/CTR-ModSDK/tree/main/mods/Modules/OxideFix) from CTR-ModSDK — Nitros Oxide
  character-select implementation and menu model
- PootisDaMan and Comicsanswich for the extensive QA and bug reporting
- Crash Team Racing is a trademark of Sony Computer Entertainment / Naughty Dog

Third-party license notices and details about the xdelta3 decoder are in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
