# Custom Characters

Custom characters are added alongside the retail roster; they do not replace
retail characters. Character files are not included with the game, and there is
no in-game importer yet: install prepared characters manually.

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

[assets]
hi = models/hi.ctr
med = fallback
low = fallback
icon_pixels = icon/icon-4bpp.bin
icon_clut = icon/icon-clut.bin
```

`id` must be unique and stable: saved Adventure profiles refer to it. `base`
names the retail character providing physics and everything the package does
not supply. File paths are relative to the character directory. `fallback`, or
omitting `med`/`low`, uses the base character's model for that detail. The game
rescans the library at startup and when character selection opens.

## Manage characters

Open **Options > Custom Content > Manage > Characters**. The list shows every
installed character with its portrait, author and whether it is active, plus the number of
active characters.

Up to eight characters can be active. Active characters appear in character
selection and among random opponents. A newly installed character starts active
if there is room, inactive otherwise; new characters are admitted in alphabetical
order without displacing existing active characters. The ON/OFF preference is
saved as `active = on` or `active = off` in its `character.ini`. An inactive
character stays inactive until you enable it, even if a slot becomes free. A
ninth character cannot be enabled until another is disabled. Disabling a
character does not delete it: Adventure profiles that use it keep using it.

Select a character to open its details, with its portrait:

- **Active** turns the character on or off.
- **Name**, **Short name** and **Author** open the keyboard editor
  (Enter saves, Esc cancels).
- **Base character** changes the retail character used for physics and
  fallbacks.
- **Models** opens the model selector.
- **Delete character** removes the character's directory after confirmation.

Changes are saved immediately, as in track management. From the pause menu, only
**Active** can be changed; it affects the next races, not the current one.

### Models

The model selector has a row for each detail level: high (single-player), medium
(two-player and opponents) and low (three and four players). Graphics and grid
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
- Model checks are limited to the file structure. They cannot guarantee that a
  model renders or animates correctly.
