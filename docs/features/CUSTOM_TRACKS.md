# Custom Tracks

Crash Team Racing Expanded can import custom tracks from a local folder or attempt
to load them from an xdelta patch. 
The **Custom Content** menu and the patch import shared with custom characters are
described in [Custom Content](CUSTOM_CONTENT.md).

## Import a track

From the **main menu**, open **Options > Custom Content > Import**.

### From a folder

Choose **Folder > Track** and select the folder containing the track files. It must
contain exactly one `.lev` and one `.vrm` file. It can also contain one `.sca`
music file, `.png`, `.jpg` or `.jpeg` preview images and a `track.ini`. The files may have
any name; if there is more than one file of the same type, the importer asks you to
resolve the ambiguity. Images are the exception: `preview.png`, then `preview.jpg`
or `preview.jpeg`, is used if present. Otherwise an image is used only when it is
the only one in the folder; several are ignored and a preview is generated. `track.ini` can set a stable `id`, `title` and `author`:

```ini
id = example:my-track
title = My Track
author = Track Creator
```

IDs must be unique, and unknown or duplicate keys make the file invalid. Without an `id`,
the game makes one from the `.lev` and `.vrm` files.

The game prepares the files for review before adding them to its library. It
does not overwrite an existing track or accept a duplicate track identity. A track you
already have, even from another patch, starts out excluded.

### From an xdelta patch

Choose **Xdelta patch** and select a local `.xdelta` file; the
[requirements](CUSTOM_CONTENT.md#requirements) are shared with character import.
A patch can add more than one track, and
[characters](CUSTOM_CHARACTERS.md#from-an-xdelta-patch) too. The importer
extracts the changed race tracks, including those that mods such as CTR Unlimited
store in battle arena slots; compatible music is imported when possible,
otherwise the game uses its normal audio fallback. A patch that only retextures a
track is not imported as a new track, while a modified battle arena may be
offered: exclude it in review. Tracks that a patch appends to the disc's
BIGFILE and loads with its own code are also found, when each has a LEV with a VRM
beside it. They keep no title or music, and a LEV that shares the textures of
another entry is skipped. The patch's own code, such as custom physics or collision,
is not imported. A level built for a patch's own renderer is not imported either: 
the game would draw its textures wrongly.

### Review the import

Before importing, the **Review Import** screen lets you inspect each detected
track. Use **Track** to switch between candidates and **Import** to include or
exclude each one. You can edit its **Name** and **Author** with the keyboard
(Enter saves, Esc cancels), and choose a **Music source** and **Music track**.
Music is previewed as you browse. **Preview image** opens the track's
[preview image page](#preview-images), and **Minimap** its [minimap page](#minimaps).

Included tracks without a preview get one [generated automatically](#preview-images) while
you review. You can keep editing meanwhile; if you confirm before generation has
finished, the game completes it and then installs. Back returns to the review.

**Relic times** opens an editor for the sapphire, gold and platinum targets.
It is available when the track is detected as supporting Relic races; tracks
with unknown compatibility cannot be edited until support is detected.
Enter minutes, seconds and hundredths as `M:SS:HH` (for example `2:40:00`);
minutes may have one or two digits, and seconds must be below 60. The defaults
are sapphire `3:00:00`, gold `2:30:00` and platinum `2:00:00`. Targets are
independent; set them in descending order if higher relics should be harder.
**TrackROM LOD** controls a compatibility path for tracks whose distant
textures are incorrect. Auto detects likely cases from the LEV; choose Yes or
No to override detection. It currently affects single-player rendering only
and may increase geometry and rendering cost.

If characters were also found, **Next** opens their review without installing
anything yet. Otherwise, choose **Confirm import** to install the selected tracks;
the row shows how many are selected. **Cancel import** discards the whole pending
import. See [review and confirm](CUSTOM_CONTENT.md#review-and-confirm) for how the
two reviews combine.

## Manage and play tracks

Open **Options > Custom Content > Manage > Tracks** and select a track to open
its details. There you can change **Active**, edit its name and author, choose
between its custom music (if available) and retail music, edit relic times, preview the selection,
change its [preview image](#preview-images) and [minimap](#minimaps),
or delete the track after confirmation. Disabling a track does not delete its
files or records. Deleting a track removes its library directory; records and
ghosts are stored separately.

The list is also available from the pause menu, where you can change a track's
active status but cannot edit or delete it. Return to track selection to choose
an enabled track.

Enabled tracks appear alongside retail tracks in the single-race selectors of the
modes they support:

- **VS** and **Time Trial:** every track.
- **Arcade:** tracks with a detected bot path.
- **CTR Challenge:** tracks with detected CTR letters and bot paths.
- **Relic Race** and **Crystal Challenge:** tracks where that mode is detected.

A track whose detection is unknown is offered only in VS and Time Trial. The manager
shows the detected modes as TT, ARC, VS, CTR, REL and CRY; they are best-effort
hints, not a guarantee that the track works. Custom tracks are not added to standard
cups or to the original Adventure campaign.

A [custom Adventure](CUSTOM_ADVENTURES.md) can use any enabled track with a detected bot
path for its warp pads, gem cups and bosses. A track with detected CTR letters or Relic
Race support also offers those events there.

With **Expanded Modes** enabled, you can add custom tracks to your own cups in Arcade
or VS. Saved cups remain visible in both modes, even if a track is unavailable in
one of them. A cup cannot be started if a track is missing, disabled, locked, or
unsupported in the selected mode. In particular, Arcade requires a detected bot
path for each custom track; VS also allows tracks without one.

## Preview images

The preview is the picture shown for a custom track in track selection. A track
without one, or with an unreadable file, shows **NO PREVIEW**; it can still be raced.

Imports generate a missing preview from the view at the start line, without karts,
pickups or HUD. A preview supplied with the track is kept. If generation fails, the
track is left without one.

To change it, choose **Preview image** in the import review or in the track details
under **Manage > Tracks** (not available from the pause menu):

- **Import from file:** choose a PNG, JPEG or BMP image.
- **Generate:** take the start line view again.
- **Acquire:** choose the view yourself.

Changes are saved immediately, as `preview.png` in the track's folder. Images are
fitted into 640x480, with black bars if their proportions differ.

### Acquire

**Acquire** opens a second, silent window on the track with a free camera. It
follows your fullscreen setting and the controls bound in the game:

| Action                          | Buttons                                            |
|---------------------------------|----------------------------------------------------|
| Move forward, back and sideways | Left stick or D-pad                                |
| Turn and tilt the camera        | Right stick, or Square/Circle and Triangle/Cross   |
| Up / down                       | R2 / L2                                            |
| Move faster                     | Hold R1                                            |
| Open the menu                   | Start                                              |

In the menu, **Acquire** saves the view and closes the window; **Cancel** closes it
and keeps the previous preview, as does closing the window. Start or Triangle go
back to the camera. Parts of the scenery may disappear when you fly high above
the track or away from it.

## Minimaps

Track selection and the race HUD show a track's own minimap when it has one. The
game can also draw one from the track's geometry, in two styles:

- **Detailed:** the surfaces that do not slow the kart and are connected to the
  route, including branches.
- **Simple:** the route alone.

Opening an import review generates both styles for every track. A track with its
own minimap keeps showing it; a track without one starts with **Detailed**. Tracks
installed without generated minimaps are left as they are.

To change it, choose **Minimap** in the import review or in the track details
under **Manage > Tracks** (not available from the pause menu):

- **Style:** **Original**, **Detailed** or **Simple**. **None** replaces
  **Original** when the track has no minimap of its own. The generated styles are
  listed only once they exist.
- **Generate:** draw both styles again. If the track was showing **Original** or
  **None**, it switches to **Detailed**.

Changes are saved immediately and apply from the next time the track is loaded.
Results depend on how the track is built: the detailed style can look cluttered 
or show extra pieces. Generation fails for a track without a usable route.

## Records and troubleshooting

Custom Time Trial records are stored in `memcards/custom-records/` and ghosts in
`memcards/custom-records/ghosts/`, next to the game. Keep those folders to back up your
results. Records and ghosts are tied to the track identity and LEV/VRM file
contents: a changed revision starts a separate record. The one-lap debug option
does not save three-lap records or ghosts.

- **Track missing from the list:** enable the track in **Manage > Tracks** and
  check the supported modes above.
- **Patch import fails:** see [troubleshooting patch import](CUSTOM_CONTENT.md#troubleshooting-patch-import).
- **Track crashes, is incomplete or runs poorly:** not every custom track is
  compatible with the port. Try disabling **Options > System > Graphics >
  Increase Draw Distance**. Import checks cannot guarantee playability.
- **Music is missing:** an SCA file or patch music may be unsupported or
  incompatible with the available audio resources; the track can still use
  the game audio fallback.
