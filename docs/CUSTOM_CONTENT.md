# Custom content: developer reference

For the menu and Xdelta import as players see them, read the
[player guide](features/CUSTOM_CONTENT.md). This reference covers what custom tracks
and custom characters share; each library is described in its own reference:

- [Custom track library](CUSTOM_TRACK_LIBRARY.md): track packages, identity,
  folder and Xdelta track detection, runtime loading and records.
- [Custom characters](CUSTOM_CHARACTERS_IMPLEMENTATION.md): character packages,
  Xdelta character detection, selection, resource loading and audio.

## Menu

`game/230/custom-content/MM_CustomContent.c` is the **Custom Content** root: it owns
the Import, Manage and Refresh pages, opens and resets track management and
`game/230/custom-characters/MM_CustomCharacters.c`, and draws the import reviews.
Refresh rescans only the track library; the character library is prepared by its
own lifecycle. From pause, only activation is editable.

Shared menu pieces:

- `game/230/menu-helpers/MM_ContentMenu.c` draws metadata rows and sets up the text
  editor for tracks and characters.
- `include/text/content_text.h` owns display-safe text conversion, fitting and
  scrolling; metadata limits live in `include/custom-content/content_limits.h`.
- `platform/native_ini.c` (`NativeIni_Update`, `NativeIni_ValidText`) updates
  manifests in place, keeping comments and unknown keys, and saves atomically.
- `NativeExternalFile_IsImmediateChild` and `NativeExternalFile_RemoveTree` delete a
  verified package directory, for both libraries and for import staging.

## Xdelta import

`platform/custom-content/native_content_import.c` (API in
`include/platform/custom-content/native_content_import.h`) coordinates the job: the
worker, the review state and the shared transaction. It includes its modules,
which take explicit inputs and never see the job:

- `platform/custom-content/xdelta/patch_extract.c` copies the retail image, applies
  the patch and extracts both BIGFILEs with CTR-tools. bigtool names entries only
  for the retail entry count; the game reads the BIGFILE by index, so entries of a
  patch that appends some are renamed after the retail entry at the same index.
- `platform/custom-tracks/import/xdelta/track_attempt_*.c` detects tracks in the extraction,
  owns the review's track choices (`struct TrackReviewSelection`) and publishes them.
- `platform/custom-characters/import/xdelta/character_collect_short_voices.c` collects the short
  voices a patch changed in its HOWL banks.

`platform/custom-content/native_content_import.c` keeps the job state and the review,
commit and poll API shared by both imports; `xdelta/content_xdelta_job.c` and
`folder/content_folder_job.c` start each kind of job.

`platform/custom-content/xdelta/xdelta_attempts.c` is the one place that orders the
attempts. Track attempts: named levels, loader tables, appended entries, then titles and music. Character
attempts: retail slots, short voices, appended entries, then names, portraits, portraits
and voice lines and textures. The Adventure that plays both comes last. Each is logged
as found (it produced something), not applicable (it recognized nothing) or failed (the run stops with its error). The searches count
the candidates they add; the steps that complete them count the candidates that gained
short voices, portraits or voice lines, or textures. Folder imports live
in the `folder/` directories beside the `xdelta/` ones and share only the review and
publication code.

The job keeps a log of its stages and attempts (`NativeContentImport_Log*`): each line is a
text key, limited to one small-font row, and the number it reports as `{count}`.
While the patch is processed the menu lists the lines in order with the newest
highlighted. When the job ends without being cancelled, the list stays open to scroll
and a prompt asks for X before the review, or the error, is shown.

The disc is extracted once, then the track detector and
`platform/custom-characters/native_character_import.c` run in that order. Zero
candidates is a successful detector result, so one empty detector never stops the
other. A failed track search discards its partial tracks and the character search
still runs; the character review reports it. Track and character candidates are
prepared in separate staging directories.

### Adventures

The last attempt, `platform/custom-content/xdelta/xdelta_adventure.c`, looks for the
Adventure of a patch whose `ADVC.BIN` has the known track menu. It recognizes the routine that
fills the menu's order table by its instructions, ignoring the addresses they load, and reads the
hub lengths from the table the routine uses. No patch code is run. Only the shape of the original
campaign is accepted: four hubs of four races and a boss, then one last boss.

Each selection gives a BIGFILE pair through the loader tables. The pair is compared with the files
of the prepared tracks, because titles and VRMs can be shared; an unchanged circuit is the retail
level. If any selection stays unresolved there is no Adventure, and the tracks import as usual.

The bosses come from the byte tables read just before the second driver's character is stored: one
of retail racers and, in patches that add skins, one that picks a skin of that racer. A skin is the
appended character at its place in the skin list; without one, a boss is the character that replaced
the racer, or else the retail racer. Bosses that cannot be read are left unknown.

The result holds identities, not files, and outlives the review until the next import.

## Folder import

`Import > Folder` asks whether the folder holds a track or a character. A track
folder goes through `NativeTrackImport_Directory`. A character folder
(`NativeCharacterImport_AddFolder`) needs at least one valid model in `models/`;
its `character.ini`, if present, must be valid. Without one, review starts from
defaults: the folder name, the first retail base, `models/<role>.ctr` for each
role (the first racer model as HI otherwise, reused by missing racer details),
voices at `audio/<key>.sfx|.xa`, and an identity from the
[content](CUSTOM_CHARACTERS_IMPLEMENTATION.md). The package is copied to staging within fixed
depth, file-count and size limits, so the source folder is never changed. Review
and publication are those of the Xdelta import.

## Review and publication

`game/230/custom-content/MM_ContentImport.c` is the review controller. The track
review (`game/230/custom-tracks/MM_TrackImportReview.c`), the character review
(`game/230/custom-characters/MM_CharacterImportReview.c`) and the Adventure review
(`game/230/custom-content/MM_AdventureImportReview.c`) each own their state,
opening and cleanup; the controller owns the summary (`CONTENT_IMPORT_REVIEW`), which counts
the included candidates, opens each review, confirms and cancels. The reviews only return to
it and keep their state until the import ends. The job generates the minimaps and scans the
tracks before the review opens, which takes that scan instead of reading them again. Inclusion is independent per candidate;
confirming requires at least one included candidate overall and publishes every library.
Cancelling discards the whole job.

Publication checks destination and identity conflicts, then publishes the selected
packages. A track publication failure also returns the characters to staging, and
cleanup failures are reported. Tracks and characters whose identity is already
installed start out excluded; files are not compared with the library. A folder whose name is
taken gets a numbered one, so that a new version of a patch installs beside the old. The libraries are refreshed after a successful
commit; activation is left to each library's normal preparation.

`platform/custom-content/xdelta/patch_disc.c` reads raw disc sectors for both detectors, and
`include/platform/native_xa_table.h` holds the XNF bounds shared with XA playback.

## Tools and diagnostics

Windows builds set up verified xdelta3 and CTR-tools under `assets/tools/`; release
archives include them. See `packaging/TRACK_TOOLS.txt` and
`scripts/setup-track-tools.ps1` for versions, licenses and manual setup. Other
hosts must provide compatible executables at the paths expected by
`platform/custom-content/xdelta/patch_extract.c`.

The automated suites use synthetic fixtures. Optional integration diagnostics in
`tests/custom-tracks/test_track_patch.c` work on a supplied retail image or patch
in disposable storage:

```text
build/tests/test_track_patch.exe --inspect-loader <base-bin> <patched-bin>
build/tests/test_track_patch.exe --import-patch-live <absolute-assets-path> <absolute-patch-path>
build/tests/test_track_patch.exe --retail-live <absolute-assets-path>
build/tests/test_track_patch.exe --character-patch-live <absolute-assets-path> <absolute-patch-path> <expected-resources-path>
```

The last one compares the imported portrait and voices with independently
extracted files.
