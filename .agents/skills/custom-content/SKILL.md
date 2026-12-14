---
name: custom-content
description: Implement or review custom track, character, cup, and adventure libraries, folder and Xdelta imports, candidate selection, and metadata edits.
---

# Custom content

## Find the owner

- Follow the import UI from `game/230/custom-content/MM_ContentImport.c` into
  `platform/custom-content/native_content_import.c`. Check the relevant entry
  point in `platform/custom-content/folder/content_folder_job.c` or
  `platform/custom-content/xdelta/content_xdelta_job.c`. Xdelta discovery
  attempts live in `platform/custom-content/xdelta/xdelta_attempts.c`.
- For tracks, inspect `platform/custom-tracks/native_track_library.c` and
  `platform/custom-tracks/native_track_registry.c`. For characters, check
  `platform/custom-characters/native_character_import.c` and
  `platform/custom-characters/native_character_library.c`.
- For cups, follow track identities through `game/custom-cups/CustomCup.c`
  and `platform/custom-cups/native_custom_cup_storage.c`. For adventures, trace
  `game/adventure-rules/AdventureImport.c` and `game/230/MM_AdventureLibrary.c`
  into `platform/adventure-rules/native_adventure_library.c`.
- Consult `docs/CUSTOM_CONTENT.md` for the import workflow and `assets-and-io`
  for underlying disc access, asset overrides, and memory cards.

## Trace candidates through publication

1. Distinguish discovery, eligibility, selection, installation, and saving.
   Check each supported category alone and in mixed batches. Trace zero counts
   through the worker, initial menu row, confirmation, and cleanup. A missing
   track registry can be valid when no tracks need installation.
2. Keep absent, unchanged, incompatible, and invalid content distinct. Preserve
   the relevant diagnostic when a later check rejects the last candidate.
   For example, a review may save an adventure using only retail tracks.
   Direct installation still needs tracks or characters.
3. Resolve dependencies against installed and selected content. Recheck after
   publication using the actual installed results. Trace cancellation, retry,
   and partial failure so temporary files, previews, and registries have a
   single owner until released. Check what remains installed if saving fails.

## Keep library views consistent

- Persist stable content identities where supported. Resolve transient level
  IDs and row indices against the current registry. A renamed adventure can
  receive a new file ID. Use the ID returned by the save operation.
- Reacquire metadata after a successful `NativeTrackLibrary_Reload`. It frees
  the previous track. Keep a copy of values needed beyond a registry refresh.
- After a local edit, update the affected entry and preserve selection across
  reordering. Reserve full scans for changes that require rediscovery.
  Use `hud-and-ui` for menu updates and `testing` for isolated fixtures.
- Pick checks by layer. `test_track_patch` covers discovery and admission,
  `test_track_import_flow` covers menu transitions, and
  `test_adventure_rules_storage` and `test_adventure_library_menu` cover
  persistence and selection. Check neighboring suites in `tests/CMakeLists.txt`.
