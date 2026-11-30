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

`platform/custom-content/native_content_patch.c` (API in
`include/platform/custom-content/native_content_patch.h`) owns the worker, the
temporary disc images, extraction and the shared transaction. It copies, patches
and extracts the disc once, then runs the track detector and
`platform/custom-characters/native_character_import.c` in that order. Zero
candidates is a successful detector result, so one empty detector never stops the
other. Track and character candidates are prepared in separate staging
directories.

`game/230/custom-content/MM_ContentImport.c` is the review controller. The track
review (`game/230/custom-tracks/MM_TrackImportReview.c`) and the character review
(`game/230/custom-characters/MM_CharacterImportReview.c`) each own their state,
opening and cleanup; the controller owns the transitions between them, the final
confirmation and cancellation. Tracks are reviewed first, then characters, and an
empty set is skipped. Confirming tracks with characters pending only advances.
Inclusion is independent per candidate; the final confirmation requires at least
one included candidate overall and publishes both libraries. Cancelling discards
the whole job.

Publication checks destination and identity conflicts, then publishes the selected
packages. A track publication failure also returns the characters to staging, and
cleanup failures are reported. The libraries are refreshed after a successful
commit; activation is left to each library's normal preparation.

`platform/custom-content/native_patch_disc.c` reads raw disc sectors for both detectors, and
`include/platform/native_xa_table.h` holds the XNF bounds shared with XA playback.

## Tools and diagnostics

Windows builds set up verified xdelta3 and CTR-tools under `assets/tools/`; release
archives include them. See `packaging/TRACK_TOOLS.txt` and
`scripts/setup-track-tools.ps1` for versions, licenses and manual setup. Other
hosts must provide compatible executables at the paths expected by
`platform/custom-content/native_content_patch.c`.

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
