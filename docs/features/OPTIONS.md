# Options and configuration

Open **Options** from the main menu or any race/battle/Adventure pause menu.
Both entry points use the same screen. During a pause, unavailable settings
remain visible and selectable, with their current values in gray; confirm and
Left/Right do not change them.

Edit unavailable settings from the main menu.

`Triangle` or `Start` goes back one screen. Leaving Options returns to the
calling menu and its selected row. The game stays paused until you resume from
the pause menu.

Configuration changes apply at runtime and are saved when leaving Options.
They are persisted in `config.ini` in the asset base directory.

## Configuration profiles

On first launch, choose a profile.

- **Vanilla**: original PS1-like experience
- **Expanded**: native resolution, quality-of-life improvements and extra modes

You can change it later under **Options > Active Profile** in the main menu. With existing settings, you can
keep them and use the profile for missing values only, or apply its preset.
Applying a preset changes only the options it lists. The dash marks the active
profile, even if individual settings have since changed.

On startup, built-in defaults are overlaid by the preset and then explicit `config.ini` values, before applying
dependencies. The tables below list built-in defaults, which may differ from a
profile's values. Saving Options writes all settings to `config.ini`.

Cancelling the initial choice selects Expanded.

## Controls and audio

Input bindings, deadzones, player assignment and per-player vibration are kept
separately in `controls.ini` in the asset base and edited from **Options > System > Controls**. See
[the controls guide](CONTROLS.md).

The **Audio** section contains the original effects/music/voice volume sliders
and mono/stereo setting. Left/Right adjusts volumes; confirm switches mono/stereo.
Previews stop when leaving Audio. In the main menu, Music uses the menu's existing
music as feedback. Audio settings use the game's normal memory-card save system.

## Language

Choose text and voice languages independently under **Options > System > Language**.
See the [language player guide](LANGUAGE.md) for setup and custom translations.

## General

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
| `expanded_modes`                      | `true` / `false`                                             | `false`   | Offer standalone Relic Race, CTR Challenge and Crystal Challenge events in Arcade, **Custom** cups in Cup selection (create, edit, play or delete them; saved in the `custom-cups/` folder next to `config.ini`), and the **Regular / Chaos** choice with its [rules setup](CHAOS.md) when starting Arcade, VS and Battle. Adventure offers Chaos through `expanded_options`. |

**Known limitation:** when race tracks are enabled in Battle mode, the turbo/invisibility
weapon icons and battle points/lives icons will be missing on those tracks.

## Adventure

| Key                         | Values                               | Default       | Description                                                                                       |
|-----------------------------|--------------------------------------|---------------|---------------------------------------------------------------------------------------------------|
| `boss_cutscenes`            | `Unskippable` / `Skippable` / `Skip` | `Unskippable` | Control boss introduction and key-award cutscenes                                                 |
| `skip_hints`                | `true` / `false`                     | `false`       | Skip mask hints in adventure mode                                                                 |
| `expanded_options`          | `true` / `false`                     | `false`       | Offer [difficulty selection](ADVENTURE_DIFFICULTY.md), extended character selection, [2P co-op](2P_ADVENTURE.md), [Chaos](CHAOS.md) and [custom Adventures](CUSTOM_ADVENTURES.md) (randomize or customize destinations, rewards, requirements and bosses, and keep or share them as TOML files) when creating an Adventure. |
| `save_anywhere`             | `true` / `false`                     | `false`       | Allows to save/load anywhere in the adventure mode hubs by pressing select or the equivalent key  |
| `unlock_all_gates`          | `true` / `false`                     | `false`       | Opens all adventure wood gates bypassing the key requirements                                     |
| `unlock_all_portals`        | `true` / `false`                     | `false`       | Unlock all warp pads and boss garages                                                             |

## Unlocks

| Key                      | Values           | Default | Description                                     |
|--------------------------|------------------|---------|-------------------------------------------------|
| `unlock_all_characters`  | `true` / `false` | `false` | Unlock all standard characters                  |
| `unlock_nitros_oxide`    | `true` / `false` | `false` | Add Nitros Oxide to the character select menu   |
| `unlock_cup_difficulties` | `true` / `false` | `false` | Unlock all available cup difficulties without changing save progress |
| `unlock_turbo_track`      | `true` / `false` | `false` | Unlock Turbo Track without changing save progress |
| `unlock_all_battle_arenas` | `true` / `false` | `false` | Unlock all battle arenas without changing save progress |

## Vehicle

| Key                         | Values               | Default | Description                                                                                                              |
|-----------------------------|----------------------|---------|--------------------------------------------------------------------------------------------------------------------------|
| `speed_stat_multiplier`     | `10`–`200` (percent) | `100`  | Kart top-speed multiplier                                                                                                |
| `gravity_stat_multiplier`   | `10`–`300` (percent) | `100`  | Kart gravity multiplier. The lower the value, the more you'll spend in the air when jumping or dropping.                 |
| `turn_stat_multiplier`      | `10`–`400` (percent) | `100`  | Kart turn-rate multiplier. Higher values makes turning easier.                                                           |
| `jump_stat_multiplier`      | `10`–`300` (percent) | `100`  | Kart jump-height multiplier                                                                                              |
| `turbo_reserves_multiplier` | `0`–`400`  (percent) | `100`  | Reserve accumulation multiplier. The higher the value, the more reserve your kart will get when executing a turbo drift. |

## Weapons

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

## Graphics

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
| `renderer` | `Classic`, `PGXP`, `Native` | `Classic` | Track renderer and subpixel precision |

**Frame rate.** **30 FPS** keeps the game's timing. **60 FPS** adds a midpoint between simulation ticks (about 59.82 FPS).
Auto uses the current display refresh rate and temporarily falls back to 60 Hz if the system cannot report it.
Unlocked uses spare time between simulation updates. VSync limits presentation to the display refresh rate in all modes.
Changes take effect in play without restarting. Extra frames cost CPU and GPU time, especially at native resolution.
The renderer can skip overdue images, but sustained work beyond the simulation budget can still slow the game down.
PGXP combines subpixel motion with perspective-correct textures.
The `Native` renderer offers smooth subpixel motion and perspective-correct textures
in single-player and split-screen for up to four players.
Menu text, highlights, HUD icons, gauges, race lights, final lap banners and fades can animate between ticks.
The pause menu continues animating over the frozen scene. New or ambiguous elements and changed glyphs
use the current artwork immediately. Prerecorded frames keep their original cadence. Extra frames pause during loading and debug replay
recording or playback. After a camera cut, interpolation resumes once two compatible views are available.

## Developer Hacks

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


[Back to the README](../../README.md)
