# Custom Adventures: developer reference

For the player's view, see the [custom Adventures guide](features/CUSTOM_ADVENTURES.md).
Chaos rules are separate and belong to [Chaos](CHAOS_IMPLEMENTATION.md).

## Source map

| Responsibility                                          | Owner                                                                               |
|---------------------------------------------------------|-------------------------------------------------------------------------------------|
| Rules model: events, portals, doors, bosses, cup tracks | `game/adventure-rules/AdventureRules.c`                                             |
| What the player has collected, totals and percentage    | `game/adventure-rules/AdventureProgress.c`                                          |
| Conversion to and from the retail reward bits           | `game/adventure-rules/AdventureRetailBits.c`                                        |
| Reachability, diagnosis and lowering of requirements    | `game/adventure-rules/AdventureValidation.c`                                        |
| Randomization                                           | `game/adventure-rules/AdventureRandomizer.c`                                        |
| The active Adventure, as the game queries it            | `game/adventure-rules/AdventureSession.c`                                           |
| Boss names, challenge text and driver slot              | `game/adventure-rules/AdventureBosses.c`                                            |
| Per-slot record, its encoding and the slot lifecycle    | `game/adventure-rules/AdventureSave.c`, `AdventureSlots.c`                          |
| Starting from a library entry, adding a file to it      | `game/adventure-rules/AdventureRulesFiles.c`                                        |
| Rules from the Adventure of an imported patch            | `game/adventure-rules/AdventureImport.c`                                            |
| TOML schema and file storage                            | `platform/adventure-rules/`                                                         |
| The player's library of Adventures                      | `platform/adventure-rules/native_adventure_library.c`                               |
| Screens                                                 | `game/230/MM_AdventureOptions.c`, `MM_AdventureRandomize.c`, `adventure-customize/` |
| Library screen                                          | `game/230/MM_AdventureLibrary.c`                                                    |

## Rules model

`struct AdventureRules` describes a whole Adventure and holds no progress. The original
campaign is one instance of it, built from the game's own tables by
`AdventureRules_InitRetail`, so retail and custom Adventures share every query.

- A **portal** is a place, identified by hub and portal index. It holds the level it plays and
  two requirements. Garages are portals too (`ADV_RULES_OXIDE_PORTAL` in every hub).
- An **event** is something to win at a portal: its kind and one reward for each *position*. Only
  relic races have more than one position, ordered by time grade.
- A **requirement** is a list of at most four clauses, all of which must hold. Clauses compare a
  counter that never decreases, or a won event, with an amount, so progress can never
  close something that was open.
- A **door** has one requirement and a fixed place in the hub geometry.

`AdventureRules_Hosts` is the only authority on which events a level supports.
`AdventureRules_SetDestination` applies it when a portal changes level: it converts, drops or
adds events.

A portal has two activations. The first opens its trophy race, crystal challenge, cup or
boss. The second, `ADV_ACTIVATION_CHALLENGE`, opens the CTR challenge and relic race once the
trophy race is won, or Oxide's final challenge after his first race. Without a trophy race,
CTR and relic events use the first activation. Use `AdventureRules_Access` rather than
choosing one.

Event indices are part of a slot's saved progress. `AdventureRules_RemoveEvent` renumbers
events, so rules can only be edited before the Adventure starts.

## Session

`AdventureSession` is the only interface for hubs, races, HUD, podium and pause. Consumers must
not check whether the Adventure is custom to decide eligibility or rewards; they ask for the
answer. `AdventureSession_IsCustom` is for presentation that differs by design.

- Retail progress stays in `AdvProgress.rewards` and is read through a cache that follows those
  bits. Custom progress lives in the session and never touches them.
- `AdventureSession_BeginCustom` starts an Adventure with no progress,
  `AdventureSession_ResumeCustom` restores one, `AdventureSession_EndCustom` returns to retail.
- `AdventureSession_State` exposes the whole custom state to quick states
  (`NATIVE_CHECKPOINT_REGION_ADVS`). State added to the session belongs in the same structure.

### Pads and levels

In the original game a pad, its track and its rewards share one number. Here a *pad* is only
the game's number for a portal. When adding a consumer:

- use `AdventureSession_EnterPad` to go through a pad; it returns the level to load, remembers
  the pad and reveals its destination;
- use `AdventureSession_PadOfLevel` during and after a race to find the pad it was entered from;
- never index rewards by `levelID`: several pads can play the same level, and custom tracks have
  no retail index.

### Rewards and bosses

Granting returns whether the reward is new and prepares the award for the podium or HUD.
`AdventureSession_ArriveAtHub` runs on each hub load: it turns the pending award into a podium
or HUD animation, and can redirect the load to the hub of a boss that has just become
available. Pending introductions are not saved.

A boss ID stands for the **garage**, and determines rewards and difficulty. The racer in it is
a separate choice, read with `AdventureSession_Boss`; `AdventureSession_BossIdentity` picks
texts and sounds. `AdventureRules_OriginalBoss` returns `ADV_BOSS_NONE` for anyone but the
five original bosses, including custom characters based on them; these use the garage's
original door and have no scenes.

## Validation

`AdventureValidation_Run` plays the Adventure in the abstract: it wins every event that is
open and collects all its rewards, until nothing changes. It follows doors, hub routes and
the order of events at a portal. An Adventure is accepted only if the final challenge and
every reward are reached. Physical raceability is out of scope.

For everything left, it reports the door or event in the way, the unmet clause and how much is
obtainable. `AdventureValidation_LowerThresholds` lowers one such clause at a time and validates
again, because most blocks disappear with the one before them. Doors and bosses never end up
asking for nothing: they take another obtainable reward instead.

Import, Customize and the randomizer use this same check. Loading a slot only decodes its
rules: they were accepted when the Adventure was created.

## Randomizer

`AdventureRandomizer_Apply` always starts from the retail rules and takes one seed, without
retrying others. The order of its phases matters:

1. Destinations, cup tracks and bosses.
2. Requirements to randomize are emptied; the others stay, with boss trophies counted
   from any hub.
3. Rewards are dealt out. What the remaining requirements ask for is placed first, where it
   can be won in time; the rest is random. Finales do not move.
4. Thresholds still out of reach are lowered.
5. Emptied requirements are drawn during a simulated playthrough, from what is already owned.
   Each boss asks for more than the previous one unless the fixed requirements
   leave nothing else to ask for.
6. The result is validated, then becomes the active Adventure. On failure nothing changes.

Custom tracks are drawn from those that `NativeTrackLibrary_IsOffered` accepts for Arcade, except the
ones left out on the screen. `AdventureRandomizerExclusions` keeps these by identity, only while the
game runs, and nothing but the randomizer reads them.

`oneLapCups` is a rule, copied from the options as it is. `MainInit_FinalizeInit` takes the laps of
every Adventure race from `AdventureSession_RaceLaps`.

## Customize

The screen edits its own copy of the rules. `MM_AdventureCustomize.c` owns the state and input and
includes the other files: `MM_CustomizeText.c` (names), `MM_CustomizeRules.c` (edits and validation),
`MM_CustomizeRows.c` (rows and availability) and `MM_CustomizeDraw.c`. Every edit validates the copy
again. Boss selection reuses the character selector through `MM_Characters_Pick`.

On entry, boss requirements for trophies of their own hub become trophies from any hub. This is
not treated as a change, so an untouched campaign stays retail.

## Saved data

A custom slot has two parts:

- **Record**, in a trailer of the memory card file written by
  `platform/native_memcard_adapter.c`: rewards collected, doors opened, secrets left, arena pad losses, the summary
  and origin for the slot list and a digest of the rules.
- **Rules**, in `BASCUS-94426-ADVENTURE<n>.toml` beside the card file, with `<n>` from 1 to 4. The
  prefix makes card copies, such as those of [replays](REPLAYS.md), include it.

A slot without a record is a retail Adventure. Saving a retail Adventure to a slot, or deleting
the slot, removes both parts only after the card write succeeds. `AdventureSlots_Save` stages
new rules under `BASCUS-94426-ADVENTURE<n>.<digest>` before the card file is atomically replaced.
If the write fails, `AdventureSlots_FinishWrite` restores the previous profile. If the card write
succeeds but the final rename is interrupted, the loader also checks the file named by the
committed digest.

`AdventureSlots_Load` refuses a rules file that is missing, whose digest differs or that does not
decode, and leaves the current state untouched. A custom slot is never played under other
rules.

The record has a fixed size that depends on `ADV_RULES_MAX_EVENTS`, `ADV_RULES_MAX_POSITIONS`,
`ADV_RULES_DOOR_COUNT` and `ADV_RULES_PORTAL_LOOKUP_COUNT`. Changing any of them requires a new
`ADV_SAVE_VERSION` and a reader for the old layout. Version 3 stores a loss count (0–10) in the
upper nibble of each arena portal's secrets byte. Version 4 adds the origin: whether the Adventure
was randomized, its name and its author. Older records are still read: version 1 has no secrets,
versions 1 and 2 have zero arena losses, and those before 4 have no origin.

`struct AdventureOrigin` belongs to the session. Randomizing sets `randomized` and drops the name.
Loading sets the details of the file, and saving to the library those chosen there. Customizing
keeps the name but clears `randomized`.

## Library

Each entry is one TOML file in `custom-adventures/`, named after the Adventure. Its ID is the file's
name without the extension, so any file copied there is an entry. `platform/native_id_files.c` owns
the folder and the file names, and is shared with custom cups, which use random IDs instead.
Characters that a file cannot have become `_`, and a number tells apart entries with the same name.
Saving with an ID replaces that entry, then moves its file if the name changed.

`NativeAdventureLibrary_List` also returns entries that do not decode, with their error, so they can
be shown and deleted. **Adventure TOML** in `MM_ContentImport.c` adds a player's file through
`AdventureRulesFiles_Import`, which refuses one that cannot be used. Writes go through the same safe
replacement as every rules file. Slots keep their own copy of the rules and never refer to the
library.

`MM_AdventureCustomize_Edit` edits any rules: the caller provides the function that keeps them and
the menu to return to. Bosses are always chosen on character select, through `MM_Characters_Pick`.

## Patch import

The Xdelta job reads which track each event of a patch plays and who its bosses are, as described in
[the custom content reference](CUSTOM_CONTENT.md#adventures). `AdventureImport_Build` turns that
into rules: it starts from the original campaign, places the four hubs' races and bosses and the
last boss, and makes each gem cup follow the portals it raced. Each garage takes the patch's racer
and character but keeps its own weapons; a boss that could not be read stays the original one. Track
identities are resolved in the installed library, so the final build runs after installation. It
refuses an Adventure with a missing track, and reports one equal to the original campaign.

`game/230/custom-content/MM_AdventureImportReview.c` is the last review of an import, after tracks
and characters. It can only include the Adventure when every track is installed or included in the
track review. `MM_ContentImport.c` installs the selected content, then adds the Adventure to the
library; when the Adventure is all there is to import, it discards the staged content first.

## TOML format

`platform/adventure-rules/native_adventure_rules_toml.c` owns the schema. Files are UTF-8, at most
256 KiB. Unknown fields are errors. Hubs and portals are numbered **from 1** in files and from
0 in code.

```toml
schemaVersion = 2

[[portal]]
hub = 2
id = 1
track = "retail:crash-cove"
main = [
    { counter = "trophies", amount = 0 }
]
challenge = [
    { counter = "keys", amount = 1 }
]

[[event]]
kind = "trophy-race"
hub = 2
portal = 1
rewards = ["trophy"]

[[door]]
door = "beach-to-gem-stone-valley"
requirement = [
    { counter = "keys", amount = 1 }
]
```

`schemaVersion` must be `2`. `name` and `author`, up to 120 bytes each, are optional and describe the
file: they are not part of the rules, and slot files never have them. `one-lap-cups`, also optional, is
`true` when the gem cups race a single lap. At least one event is required. This fragment shows the syntax;
a file must describe a whole Adventure to pass validation on import. **Save Configuration** on the
original campaign writes a complete one.

### Hubs and portals

| `hub` | Hub              | Portals 1-4                                               | Portal 5      | Portal 6            |
|-------|------------------|-----------------------------------------------------------|---------------|---------------------|
| 1     | Gem Stone Valley | Red, green, blue and yellow cups                          | Purple cup    | Oxide's garage      |
| 2     | N. Sanity Beach  | Crash Cove, Roo's Tubes, Mystery Caves, Sewer Speedway    | Skull Rock    | Ripper Roo's garage |
| 3     | The Lost Ruins   | Tiger Temple, Coco Park, Dingo Canyon, Papu's Pyramid     | Rampage Ruins | Papu Papu's garage  |
| 4     | Glacier Park     | Blizzard Bluff, Dragon Mines, Polar Pass, Tiny Arena      | Rocky Road    | Komodo Joe's garage |
| 5     | Citadel City     | Cortex Castle, Hot Air Skyway, N. Gin Labs, Oxide Station | Nitro Court   | Pinstripe's garage  |

Gem Stone Valley also has portals 7 (Slide Coliseum) and 8 (Turbo Track). The table lists the
original destinations; any portal but a garage can play any track, arena or cup.

### `[[portal]]`

| Field         | Applies to               | Value                                                                           |
|---------------|--------------------------|---------------------------------------------------------------------------------|
| `hub`, `id`   | All, required            | Place, from the table above. Each can appear once.                              |
| `track`       | Tracks, arenas, garages  | `retail:<name>` or `custom:<id>`                                                |
| `cup`         | Cups, instead of `track` | `red`, `green`, `blue`, `yellow`, `purple`                                      |
| `tracks`      | Cups, required           | Exactly four tracks, in racing order                                            |
| `boss`        | Garages                  | Retail character, such as `ripper-roo`. Defaults to the garage's original boss. |
| `custom-boss` | Garages                  | Identity of a custom character. If it is not installed, `boss` races.           |
| `weapons`     | Garages                  | One of the five original bosses, by name                                        |
| `main`        | All                      | Requirement of the first activation                                             |
| `challenge`   | All                      | Requirement of the second activation; the final challenge in Oxide's garage     |

Custom track identities are those of the
[track library](CUSTOM_TRACK_LIBRARY.md#library-and-identity). An unknown track refuses the file.

### `[[event]]`

| Field           | Value                                                                                          |
|-----------------|------------------------------------------------------------------------------------------------|
| `kind`          | `trophy-race`, `ctr-challenge`, `relic-race`, `boss`, `crystal-arena`, `gem-cup`, `final-boss` |
| `hub`, `portal` | Place of the event. Not allowed for `final-boss`, which is always in Oxide's garage.           |
| `rewards`       | One reward; up to three for `relic-race`, for sapphire, gold and platinum times                |

A portal can hold one event of each kind that its destination supports.

Rewards are `trophy`, `key`, `sapphire-relic`, `gold-relic`, `platinum-relic`,
`<color>-token`, `<color>-gem` and `finale`. `finale` is the reward of Oxide's two races. There is no
name for an empty reward.

### Requirements and `[[door]]`

`main`, `challenge` and a door's `requirement` are lists of up to four clauses. A missing list
asks for nothing.

| `counter`                                  | Other fields                    | Counts                                 |
|--------------------------------------------|---------------------------------|----------------------------------------|
| `trophies`, `keys`, `gems`                 | `amount`                        | All of that kind                       |
| `relics`, `gold-relics`, `platinum-relics` | `amount`                        | That grade only; `relics` are sapphire |
| `tokens`                                   | `amount`                        | CTR tokens of any color                |
| `token-color`                              | `color`, `amount`               | CTR tokens of one color                |
| `hub-trophies`                             | `hub`, `amount`                 | Trophies won in that hub               |
| `event-won`                                | `event = { kind, hub, portal }` | Whether that event was won             |

Doors are `beach-to-gem-stone-valley`, `gem-stone-valley-to-cups`, `beach-to-glacier-park`,
`lost-ruins-to-glacier-park` and `glacier-park-to-citadel-city`. An omitted door asks for nothing.

### Errors

Decoding stops at the first error and fills `struct NativeAdventureRulesError` with the
line, an English message and, when a custom track is missing, its identity. The library screen
localizes the text around them. Decoding checks structure and references; completability is
checked by `AdventureRulesFiles_Import`.

## Extending

- **New reward or counter:** add it to the enums in `AdventureRules.h`, the totals, the validator's
  `AdventureValidation_ClauseHave`, the TOML names, the Customize texts and the reward models and
  icons. Reward kinds are stored by name in files, never by number.
- **New event kind:** extend `AdventureRules_Hosts`, `AdventureRules_Predecessor` and the retail
  reward, then the pad, pause and end-of-race consumers.
- **Schema changes:** raise `NATIVE_ADVENTURE_RULES_TOML_VERSION` when an existing file would
  be read differently. Files of other versions are refused, including those of saved slots.

## Tests

The suites in `tests/adventure-rules/` mirror the modules above; `test_adventure_retail_parity.c` checks
the rules model against the original tables. `tests/chaos/test_chaos_setup.c` covers the options and
randomize screens. Run them with `ctest --test-dir build -R "test_adventure|test_chaos_setup"`.
Hub presentation, scenes and file dialogs need in-game checks.
