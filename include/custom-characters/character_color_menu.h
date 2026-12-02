#ifndef CTR_CHARACTER_COLOR_MENU_H
#define CTR_CHARACTER_COLOR_MENU_H

#include <platform/custom-characters/native_character_library.h>
#include <stdint.h>

struct GameTracker;

// The minimap dot colour: a slider per channel, the same value as text, and a row that
// goes back to following the base character.
enum CharacterColorMenuRow
{
	CHARACTER_COLOR_MENU_RED,
	CHARACTER_COLOR_MENU_GREEN,
	CHARACTER_COLOR_MENU_BLUE,
	CHARACTER_COLOR_MENU_HEX,
	CHARACTER_COLOR_MENU_RESET,
	CHARACTER_COLOR_MENU_ROWS,
	CHARACTER_COLOR_MENU_CHANNELS = CHARACTER_COLOR_MENU_HEX,
};

struct CharacterColorMenu
{
	short row;
	int channel[CHARACTER_COLOR_MENU_CHANNELS];
	int editing;
	// Frames a slider button has been held, for the repeat delay.
	int holdFrames;
	bool changed;
};

// Screen-specific persistence: the colour as RRGGBB, or empty to follow the base.
struct CharacterColorMenuSave
{
	int (*color)(const struct NativeCharacterMetadata *entry, const char *hex);
};

void MM_CharacterColor_Open(struct CharacterColorMenu *menu, const struct NativeCharacterMetadata *entry);
void MM_CharacterColor_Close(struct CharacterColorMenu *menu);
// Returns 0 once the page is left; a changed colour is saved then.
int MM_CharacterColor_Update(struct CharacterColorMenu *menu, const struct NativeCharacterMetadata *entry,
    uint32_t buttons, const struct CharacterColorMenuSave *save);
void MM_CharacterColor_Draw(const struct CharacterColorMenu *menu, struct GameTracker *gGT, uint32_t *ot);

#endif
