# Custom Characters

Custom characters are added alongside the retail roster; they do not replace
retail characters. Character files are not included with the game. You can import
changed character models from an Xdelta patch or install prepared packages manually.

## Import from an Xdelta patch

From the main menu, open **Options > Custom Content > Import > Xdelta patch**.
The [requirements](CUSTOM_CONTENT.md#requirements) are shared with track import.
After the tracks, the importer searches for changed standalone character models and
shows them in **Review Characters**, after the track review if there is one.

Use **Characters** to switch candidates and **Import** to include or exclude each
one. Edit **Name**, **Short name** and **Author**, choose the **Base character**
that supplies missing resources, and the default **Mask** and **Engine**, which
start from the replaced character's. When the patch renames the replaced
character, **Name** and **Short name** start from its new English names; otherwise
the name combines the patch filename and the original character. Only modified
HI/MED/LOW models are copied; a detail the patch leaves unchanged initially uses the
best imported model. Identical models are copied only once. Changed Adventure podium poses (winning and losing, for both
of the game's podium texture variants) are imported too, unless the patch also
changes the podium textures. **Models** opens the same selector and spinning
preview used in character management. Each row can select any imported model,
independently, or its fallback. **Animations** chooses each racing animation's
source and **Voices** where the voices come from, as in character management.
Choosing a model, an animation or the voices changes only the pending import, not
an already installed character.

The importer also extracts a changed portrait and changed short voices. When the
patch changes the source character's English XA voice set, all 16 recognized roles
are included, including lines that remain unchanged within that set. The unused
race placement lines are not imported. A wholly
unchanged voice set, absent resources and unsupported clips use the chosen base.
Changing the base does not reassign imported voices or the portrait to another
source slot. The review shows the prepared portrait without replacing retail icons.

**Confirm import** shows how many characters are selected and installs them; see
[review and confirm](CUSTOM_CONTENT.md#review-and-confirm).

Recognition is best effort. Damaged models are refused with an error instead of
being installed, but a valid model can still look wrong, for example when the patch
also changed its textures. PS1 code and composite model packs are not
imported. Imported characters follow the normal eight-active-character limit.

## Install a character

Place each character in its own directory under `assets/characters/`, with a
`character.ini` file:

```ini
[character]
id = example:my-character
name = My Character
short_name = Mine
author = Character Creator
base = polar
mask = aku
engine = turn

[assets]
hi = models/hi.ctr
med = fallback
low = fallback
podium_win = models/podium_win.ctr
icon_pixels = icon/icon-4bpp.bin
icon_clut = icon/icon-clut.bin

[animations]
turn = fallback
reverse = fallback
bump = off
jump = custom

[audio]
voices = custom
missing_voices = fallback
```

`id` must be unique and stable: saved Adventure profiles refer to it. `base`
names the retail character providing everything the package does not supply.
`mask` (`aku` or `uka`) and `engine` (`balanced`, `acceleration`, `speed`, `turn`
or `max`) set the default mask and engine class; when omitted, the base
character's are used. Mask modes and engine selection still apply on top. File paths are relative to the character directory. `fallback`, or
omitting `med`/`low`, uses the base character's model for that detail.
`podium_win`, `podium_win_2`, `podium_lose` and `podium_lose_2` are optional
Adventure podium poses for the two podium texture variants. A missing variant uses
the other one and a missing losing pose uses the winning one; without any pose the
character stands still on the podium as its HI model, kart and wheels included. Racing details
accept only racer models and podium roles only podium poses.
`[animations]` sets where each racing animation (`turn`, `reverse`, `bump` and
`jump`) comes from: `custom` plays the model's own frames, `fallback` the base
character's adapted to the model, and `off` holds the straight driving pose.
A missing key is `custom`, and `custom` on a model without its own frames is `off`.
In `[audio]`, `voices` chooses `custom` (the package's own voices), `fallback` (the
base character's) or `off` (silent); `missing_voices` chooses `fallback` or `off`
for the voices a `custom` package lacks. They default to `custom` and `fallback`.
The other `[audio]` keys name the imported voice files.
The game
rescans the library at startup and when character selection opens.

## Manage characters

Open **Options > Custom Content > Manage > Characters**. The list shows every
installed character with its portrait, author and whether it is active, plus the number of
active characters.

Up to eight characters can be active. Active characters appear in character
selection and among random opponents; in selection, the author, when set, is shown
as "by: author" in small text on the preview window's border opposite the name. A newly installed character starts active
if there is room, inactive otherwise; new characters are admitted in alphabetical
order without displacing existing active characters. The ON/OFF preference is
saved as `active = on` or `active = off` in its `character.ini`. An inactive
character stays inactive until you enable it, even if a slot becomes free. A
ninth character cannot be enabled until another is disabled. Disabling a
character does not delete it: Adventure profiles that use it keep using it.
Time Trial and Relic Race records keep the portrait of the character that set them,
and a Time Trial ghost races as the character that recorded it.

Select a character to open its details, with its portrait:

- **Active** turns the character on or off.
- **Name**, **Short name** and **Author** open the keyboard editor
  (Enter saves, Esc cancels).
- **Base character** changes the retail character used for fallbacks.
- **Mask** switches the default mask between Aku Aku and Uka Uka.
- **Engine** chooses the default engine class.
- **Models** opens the model selector.
- **Animations** opens the animation selector.
- **Voices** opens the voice selector.
- **Delete character** removes the character's directory after confirmation.

Changes are saved immediately, as in track management. From the pause menu, only
**Active** can be changed.

### Animations

Most character packs replace a model with one that has no animations, so the
character stays still while turning, reversing, bumping or jumping. The animation
selector has a row for each of these animations, and applies to every racing detail:

- **Custom** plays the model's own animation. It is offered only when the
  high-detail model has one.
- **Fallback** adapts the base character's animation: each part of the model follows
  the nearest parts of the base character. The result depends on how closely the
  model's shape matches the base: hair, tails or very different proportions may
  move oddly.
- **Off** keeps the straight driving pose.

The window below plays the highlighted animation on the high-detail model, so it
can be checked before racing. Adapted animations take more memory than the model
itself; a character that does not fit races with its own animations.

### Voices

The voice selector chooses where the character's voices come from:

- **Source**: **Custom** plays the package's own voices and is offered only when it
  has some; **Fallback** plays the base character's; **Mute** silences the
  character.
- **Missing**: with custom voices, **Fallback** or **Mute** for the voices the
  package lacks. It is greyed out when every voice, or none, is present.

Below, every voice is listed with what it plays: voices the package lacks are grey.
Confirming a voice plays it as a race would, so choices can be checked before racing.

### Models

The model selector has a row for each detail level: high (single-player), medium
(two-player and opponents) and low (three and four players), followed by the
winning and losing Adventure podium poses for each of the two podium texture
variants. Racing rows list only racer models and podium rows only podium poses.
A podium row on **Fallback** uses the model assigned to high detail, which stands
still on the podium. The preview shows wheels only for racer models. Graphics and grid
options use the same detail rules for custom and retail characters: for example,
High Detail Split Screen uses high-detail models for the human racers. Use Left and Right
to choose any model file in the character's directory, or the fallback to the
base character. The window below shows the highlighted row's model spinning, as
in character selection. The menu preview uses the menu's textures, so models made
for lower details may look different from in a race.

## Troubleshooting

- **Character missing from selection:** check that it is active and that `base`
  names a retail character. Characters with an invalid base stay inactive.
- **Retail model or portrait shown instead:** the file is missing, unreadable or
  too large; the game falls back to the base character.
- **A record or ghost shows the base character:** the character that set it is not
  installed. Reinstalling it restores its portrait and ghost model.
- Model checks are limited to the file structure. They cannot guarantee that a
  model renders or animates correctly.
