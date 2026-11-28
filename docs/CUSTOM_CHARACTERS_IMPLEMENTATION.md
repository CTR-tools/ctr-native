# Custom characters: developer reference

## Library and identity

`platform/custom-characters/` scans `assets/characters/`. Each character has a
`character.ini` with these sections:

- `[character]`: stable `id`, `name`, `short_name`, `author` and retail `base`.
- `[assets]`: `hi`, `med`, `low`, `icon_pixels` and `icon_clut` file references.
- `[audio]`: character-local `short_00`–`short_01` and `line_00`–`line_18` references.

Asset paths are relative to the character directory; absolute paths and `..`
components are rejected. Voices live directly in `audio/`. Racing models are
standalone CTR files. Icons contain 44×26 indexed pixels, low nibble first, and
16 little-endian PS1 palette words. Short voices contain eight bytes of HOWL
OtherFX metadata followed by SPU ADPCM; voice lines are channel-isolated XA clips.

`NativeCharacterLibrary_RefreshAssets` scans at startup and on entering character
selection, so random opponents do not require visiting selection first.

The stable identity is independent of the directory, roster position and retail
compatibility ID. `base` resolves through `GAME_CHARACTER_METADATA[].name_Debug`
and supplies physics and retail fallbacks. `CustomCharacter_Select` owns each
driver's resource snapshot, including identity, base and asset paths.
Different customs may share a base or coexist with that retail character.
Saved retail-only IDs must not be interpreted as current custom identities.

## Selection and resource loading

`CustomCharacter_PrepareAvailableEntries` supplies the same active roster (up to
eight valid scanned entries) to selection, menu icons and opponent preparation.
`D230.characterSelectGrids` contains roster references, EMPTY (-1) or
UNUSABLE (-2) cells. Only EMPTY cells accept custom entries. Navigation stays
on the requested axis without wrapping; cursors are restored by identity.
Preview transitions track roster entries separately from retail bases.
Retail icon geometry and preview sizes are preserved; with customs present,
3P/4P rows use Y=3,39,75,111,147,183.

`game/LOAD/custom-characters/` owns model and icon resolution through
`include/custom-characters/character_resources.h`:

- `LOAD_GetDriverModel` / `LOAD_GetCharacterPreviewModel` return custom models
  or the context's retail fallback.
- `LOAD_GetCharacterIcon`, declared in the feature-neutral `include/character_icon.h`,
  is the only character portrait resolver. It takes a `CharacterReference`, not
  a screen, driver, slot or profile context, and returns an ordinary `Icon`.
  Character reference operations reconstruct the identity and compatibility ID
  from driver/profile ownership or a recorded ID; selection provides its own
  reference through `MM_Characters_GetReference`. Callers do not inspect custom
  identities or choose fallbacks. Equal character references resolve the same
  icon regardless of their origin.

Race driver models are prepared after track assets and before pool initialization,
preserving the aligned memory reserve for pools, clipping and visibility lists.
Hub models are prepared in the main pack before allocating the reusable hub
subpacks. Their reserve covers both subpacks and the largest sector-aligned hub
pointer table, so models survive connected-hub swaps without occupying hub memory.
Failed or over-budget loads use retail models. Previews reuse the racing model.
Separate identity-keyed race and preview caches share models for the level
lifetime; spawning only resolves prepared models. Cache reset precedes releasing
level allocations and preserves selection snapshots.

Icons are prepared on opening selection or from driver snapshots during level
loading. Drawing performs no file reads or uploads. Host texture bindings use
the generic `DecalGlobal` registry: providers own and unregister their bindings
before releasing textures, without affecting other providers. `DecalHUD` has no
character-loading policy. Checkpoint restoration repairs model pointers and
rebuilds icon textures instead of serializing OpenGL handles.

## Random opponents

`game/LOAD/LOAD_Roster.h` prepares eligible entries for both field-size prediction
and AI selection. Random All includes retail and active custom characters;
Random Unlocked filters retail unlocks but treats customs as always unlocked.
Human selections and retained cup opponents are excluded by identity, not base.
Vanilla uses retail candidates; boss races and the Purple Gem Cup retain their
managed rosters.

Assignment snapshots custom resources per driver, including expanded-grid AI
slots, using the same model, icon and voice resolvers as humans. Retail fallback
models are queued once per base. Later cup rounds retain eligible opponents.
`LOAD_RosterFinalize` publishes the admitted field and prunes unused snapshots
once, after driver requests are queued; managed rosters retain only human custom
resources. The existing menu backup/restore entry
points save and restore custom snapshots together with retail IDs, so race AI
assignments cannot become human selections. Backups contain resource paths, not
borrowed library pointers or host texture handles, and are captured in native state.

## Adventure profiles

`game/custom-characters/character_adventure.h` owns the live Adventure identities
and their per-profile copies. Leaving character selection captures each human's
identity; saving a profile copies those identities rather than reconstructing them
from current driver slots. Loading resolves installed entries by stable identity
and rebuilds the usual driver resource snapshots, including the co-op partner.
Resolution is independent of the eight-entry active menu roster.

Missing installations use the retail ID retained in the Adventure profile. Their
identities remain in the live profile and survive subsequent saves, allowing a
later load to resolve a reinstalled character. Empty identities mean retail;
neither legacy profiles nor a retail character sharing a base inherit a current
custom selection. Deleting a profile clears its identity slots.

`platform/native_memcard_adapter.c` appends a native identity trailer to the same
SLOTS file. The original payload and checksum remain unchanged. The trailer has
an eight-byte `CTRCHAR` tag ending in version byte 1, all four profiles' two
256-byte identity strings, and its own two-byte card CRC. Missing, unknown,
truncated or invalid trailers load as retail without rejecting the retail
progress. Ghost file formats are unchanged. Card cloning includes the trailer;
there is no separate sidecar file. Older builds can read the retail payload but
discard the trailer if they rewrite the file.

Adventure summaries and save/load/delete slot portraits use the same resolver as
selection, race HUD, results, hub partner indicators and historical records.
The implementation resolves the live or saved identity, including each co-op
player. The icon owner prepares the needed resources through
`LOAD_PrepareCharacterIcons` when opening the profile UI, after card reads and
through ordinary icon refresh/finalization on checkpoint restore;
drawing only resolves prepared descriptors. Identity-keyed cache entries have
stable addresses and are not limited to the active selection roster, so profiles
can show installed but inactive characters alongside the current selection.
Missing installations or unreadable icons fall back independently to retail.
Profiles and records containing only retail IDs remain retail: matching a current
custom's base is not evidence of a saved custom identity.

## Audio ownership

Explicitly speaker-owned requests resolve custom audio, then the selected voice
language, then retail audio. Unowned requests and retail speakers use normal
language/retail fallback, even when sharing a custom character's base.

`game/custom-characters/character_policy.h` maps the base's two OtherFX IDs to
local short-voice indices and XA voice-set order to local line indices. Shared
XA tracks use the first matching local index, not retail-ID subtraction.
Speaker context follows immediate and queued playback; short-voice caches are
per driver. Options voice previews use the followed driver and restore context.

`NativeAudio` uses the registered source resolver for playback and length,
without reading game state. Audio snapshots retain their source so restoration
does not apply a newly selected character's overrides. HOWL retains SPU cache
ownership and upload handling.

## Compatibility boundaries

Custom resources cover human selection, random AI, Adventure profiles/hub driving, HI racing/preview models, voices and
icons in race standings, progress portraits and current-race/cup/versus/battle
results. Race HUD names, podium models and retail-only historical records retain
the retail base. MED/LOW loading, custom podium models,
persistent custom records, activation management and automatic character patch
import are outside the supported path.

Model admission checks the outer envelope and relocation table, not every nested
mesh or animation structure. It does not establish arbitrary model compatibility;
untrusted models are unsafe. Custom meshes must not inherit retail animations
without compatibility validation.
