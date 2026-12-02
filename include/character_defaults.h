#ifndef CTR_CHARACTER_DEFAULTS_H
#define CTR_CHARACTER_DEFAULTS_H

#include <common.h>

// Retail default mask: Aku Aku for the heroes, Uka Uka for everyone else.
static inline bool Character_RetailUsesAku(int character)
{
	return character == CRASH_BANDICOOT || character == COCO_BANDICOOT || character == POLAR || character == PURA ||
	       character == PENTA_PENGUIN;
}

// A custom selection applies only while the driver still races as its base.
static inline bool CustomCharacter_IsSelected(int driverID)
{
	if (driverID < 0 || driverID >= (int)len(sdata->customCharacters)) { return false; }
	const struct CustomCharacterSelection *selection = &sdata->customCharacters[driverID];
	return selection->identity[0] != '\0' && selection->baseID >= 0 &&
	       selection->baseID < GAME_CHARACTER_COUNT && data.characterIDs[driverID] == selection->baseID;
}

// Defaults before engine selection and mask modes: a selected custom character's
// own, otherwise its retail character's.
static inline int Character_DriverEngine(int driver)
{
	if (CustomCharacter_IsSelected(driver)) { return sdata->customCharacters[driver].engine; }
	int character = driver >= 0 && driver < (int)len(data.characterIDs) ? data.characterIDs[driver] : -1;
	return character >= 0 && character < GAME_CHARACTER_COUNT ? GAME_CHARACTER_METADATA[character].engineID : BALANCED;
}

static inline bool Character_DriverUsesAku(int driver)
{
	if (CustomCharacter_IsSelected(driver)) { return sdata->customCharacters[driver].maskAku; }
	return driver >= 0 && driver < (int)len(data.characterIDs) && Character_RetailUsesAku(data.characterIDs[driver]);
}

// Colours of custom characters are 0xRRGGBB.
static inline Color Character_RgbToColor(u32 rgb)
{
	return (Color){.r = (u8)(rgb >> 16), .g = (u8)(rgb >> 8), .b = (u8)rgb};
}

static inline u32 Character_ColorToRgb(Color color)
{
	return (u32)color.r << 16 | (u32)color.g << 8 | color.b;
}

// A selected custom character's own minimap dot colour as 0xRRGGBB; false follows the retail character's.
static inline bool Character_DriverMapColor(int driver, u32 *rgb)
{
	if (!CustomCharacter_IsSelected(driver) || !sdata->customCharacters[driver].hasMapColor) { return false; }
	*rgb = sdata->customCharacters[driver].mapColor;
	return true;
}

// Whether the driver's kart draws wheels: a selected custom character's own choice,
// otherwise its retail character's (Nitros Oxide's kart floats).
static inline bool Character_DriverHasWheels(int driver)
{
	if (CustomCharacter_IsSelected(driver)) { return sdata->customCharacters[driver].wheels; }
	return !(driver >= 0 && driver < (int)len(data.characterIDs) && data.characterIDs[driver] == NITROS_OXIDE);
}

#endif
