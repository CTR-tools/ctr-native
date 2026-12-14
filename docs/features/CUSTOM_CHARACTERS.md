# Custom Characters

Custom characters are added alongside the retail roster. Import a
character from a folder or an Xdelta patch.

## Import a character

From the main menu, open **Options > Custom Content > Import**.

### From a folder

Choose **Folder > Character** and select a folder holding one character, in the
[character folder layout](#character-folder-layout), with at least one valid model in `models/`.
`character.ini` is optional. Without it, the review starts from the folder name, the
first retail character as base, `models/hi.ctr`, `med.ctr`, `low.ctr` and the
podium poses where present (otherwise the first racer model for every detail) and
the voices in `audio/` named after their keys.

### From an Xdelta patch

Choose **Xdelta patch**; the [requirements](CUSTOM_CONTENT.md#requirements) are
shared with track import. The importer finds the retail characters whose models the
patch changed, with their changed portrait and voices:

- Changed HI/MED/LOW models and changed podium poses are imported.
- When the patch renames the character, **Name** and **Short name** start from its
  new English names; otherwise the name combines the patch filename and the
  original character.
- When the patch changes the character's voice lines, all 16 recognized lines are
  included.

### Review the import

Open **Characters** in the **Review Import** list. Use **Characters**
to switch candidates and **Import** to include or exclude each one. Edit **Name**,
**Short name** and **Author**, and choose the **Base character** that supplies
missing resources and the default **Mask** and **Engine**. **Models**, **Animations**
and **Voices** work as in [character management](#manage-characters), on the pending
import only.
**Back** keeps your choices and returns to the list, where you
[confirm or cancel the import](CUSTOM_CONTENT.md#review-and-confirm).

Damaged models are refused with an error. Imported characters start active.

When the patch changed the textures a character's racing models use, in the shared
VRAM or in the texture sets it loads with its own code, the importer copies those
texels into the character's package (`textures.ctx`) and the models use them in the
game. A model whose textures the importer cannot find is  imported with them untouched, so it can still look wrong.

A podium model a patch adds, named after a racer (`<racer>_podium`), is imported for all four podium rows;
change them in **Models**. Its textures are recovered like those of the racing
models, but a patch may leave them blank, in which case it looks wrong.

## Character folder layout

A character folder for import holds:

```text
My Character/
  character.ini         optional metadata
  models/hi.ctr         at least one model in models/
  models/med.ctr        optional
  models/low.ctr        optional
  models/podium_win.ctr optional, also podium_win_2, podium_lose, podium_lose_2
  icon/pixels.bin       optional portrait, with icon/palette.bin
  audio/boost_1.xa      optional voices
```

The podium poses are for the two podium texture variants: a missing variant uses
the other, a missing losing pose the winning one, and without any pose the character
stands on the podium as its HI model.

Short voices are `boost_short` and `hurt_short` (`.sfx`); voice lines are `boost_1`,
`hurt_1`, `spin_1`, `jump_1`, `taunt_1`, `protected_1`, `overtake_1` and `attack_1`,
each also with `_2` (`.xa`).

`character.ini` can set what the review would otherwise start from:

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

[animations]
bump = off

[audio]
voices = custom
missing_voices = fallback
boost_1 = audio/boost_1.xa
```

`id` must be unique and stable: saved Adventure profiles refer to it. `base` names
the retail character that supplies what the folder lacks; `fallback` uses its model
for a detail. `mask` (`aku` or `uka`) and `engine` (`balanced`, `acceleration`,
`speed`, `turn` or `max`) default to the base's. `[animations]` (`turn`, `reverse`,
`bump`, `jump`) and `[audio]` take the choices described in
[Animations](#animations) and [Voices](#voices): `custom`, `fallback` or `off`, and
`fallback` or `off` for `missing_voices`. Paths are relative to the folder.

## Manage characters

Open **Options > Custom Content > Manage > Characters**. The list shows every
installed character with its portrait, author and whether it is active, plus the number of
active characters.

Any number of characters can be active. A newly installed character starts active.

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

### Skins

In a character's details, **Skin of** assigns it to a retail character or an
active standalone custom character, or makes it **Standalone** again.
The parent only controls
where the character appears: the skin keeps its own base, models, icon, audio,
mask and engine. A character with skins cannot itself become a skin. If its
parent is deleted or deactivated, the skin appears as standalone until that
parent returns; its saved choice is retained.

The game calls a skin by its parent's name, for example in boss challenges. Menus
where the skin matters show both names, as in `Tiny Tiger - Titans`. The parent's
name is used as long as it is installed, even while inactive.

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
can be checked before racing. 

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
variants. A podium row on **Fallback** uses the model assigned to high detail, which stands
still on the podium. Graphics and grid options use the same detail rules for custom and retail characters: for example,
High Detail Split Screen uses high-detail models for the racers. Use Left and Right
to choose any model file in the character's directory, or the fallback to the
base character.

## Troubleshooting

- **Character missing from selection:** check that it is active and that `base`
  names a retail character. Characters with an invalid base stay inactive.
- **Retail model or portrait shown instead:** the file is missing, damaged or
  too large; the game falls back to the base character.
- **A record or ghost shows the base character:** the character that set it is not
  installed. Reinstalling it restores its portrait and ghost model.
- **Model with wrong colors or textures:** the model uses textures the package does
  not supply, or was made for another detail level.
