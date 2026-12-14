# Custom Content

Crash Team Racing Expanded can add custom tracks and custom characters alongside
the retail ones. This page covers what the two share: the **Custom Content** menu and Xdelta patch
import. For everything specific to each kind of content, see:

- [Custom Tracks](CUSTOM_TRACKS.md): folder import, track review, supported modes,
  manual installation, records and troubleshooting.
- [Custom Characters](CUSTOM_CHARACTERS.md): character review, `character.ini`
  packages, the eight active characters, models, animations and voices.

## The Custom Content menu

Open **Options > Custom Content**:

- **Import** adds content from a local **Folder**, holding one track or one
  character, or from an **Xdelta patch**, which can hold both.
- **Manage > Tracks** and **Manage > Characters** list the installed content,
  where you can turn it on or off, edit it or delete it.
- **Refresh** rescans the track library. Characters are rescanned at startup and
  whenever character selection opens.

## Import from an Xdelta patch

Choose **Import > Xdelta patch** and select a local `.xdelta` file.

### Requirements

- The patch tools. Windows release packages include them and Windows source builds
  set them up automatically. CTR-tools also requires **.NET Framework 4.6.2 or
  later**, which the game does not install.
- Enough free disk space for temporary copies of the disc and the extracted files.

The import runs locally and can be cancelled with Triangle or Start.

### What is imported

The importer looks for changed race tracks first, then for changed characters. If
the track search fails, the characters are still searched and the character review
reports the error. Recognition is best effort and is not guaranteed to work with every patch. 
What each search finds is described in
[importing tracks](CUSTOM_TRACKS.md#from-an-xdelta-patch) and
[importing characters](CUSTOM_CHARACTERS.md#from-an-xdelta-patch).

A patch that replaces the Adventure's tracks can also give a
[custom Adventure](CUSTOM_ADVENTURES.md#from-an-xdelta-patch).

### Review and confirm

Nothing is installed until you confirm. The track review comes first when tracks
were found, then **Review Characters** when characters were found, then
**Review Adventure** when the patch has an Adventure of its own.
In each review you include or exclude every candidate
and edit it before installing; the confirm row shows how many candidates are
selected out of those found. Tracks and characters you
already have installed start out excluded.

- **Next**, when another review follows, keeps your choices and opens it without
  installing anything.
- **Confirm import**, on the final review, installs everything selected in all
  reviews. At least one track, character or Adventure must be included.
- **Cancel import**, or going back, discards the whole pending import.

Existing content and identities are never overwritten. If installing fails, the
content added by this import is removed where possible.

## Troubleshooting patch import

- **Patch import fails:** check the disc revision and format, the patch tools, the
  .NET installation on Windows and the free disk space.
- **Nothing is found, or only part of the patch:** the patch may change assets the
  importer does not recognize, such as code, arenas or composite model packs, or
  load its content through its own code instead of the retail slots. Tracks and characters added
  as extra disc entries are found as well.
  The game says so when a patch adds entries but nothing could be imported.
- **An item cannot be installed:** content with the same identity is already
  installed, or the same character is selected twice. Delete it from **Manage** first.
