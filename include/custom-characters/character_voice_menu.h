#ifndef CTR_CHARACTER_VOICE_MENU_H
#define CTR_CHARACTER_VOICE_MENU_H

#include <platform/custom-characters/native_character_library.h>
#include <stdint.h>

struct GameTracker;

// The voice source, what a custom source plays for missing voices, then every voice,
// each played by confirming it.
enum CharacterVoiceMenuRow
{
	CHARACTER_VOICE_MENU_SOURCE,
	CHARACTER_VOICE_MENU_MISSING,
	CHARACTER_VOICE_MENU_FIRST_VOICE,
	CHARACTER_VOICE_MENU_ROWS = CHARACTER_VOICE_MENU_FIRST_VOICE + NATIVE_CHARACTER_SHORT_VOICES + NATIVE_CHARACTER_XA_VOICES,
};

struct CharacterVoiceMenu
{
	short row;
	int scroll;
	const char *message;
};

// Screen-specific persistence of the voice choices.
struct CharacterVoiceMenuSave
{
	int (*voices)(const struct NativeCharacterMetadata *entry, int source, bool muteMissing, void *context);
	void *context;
};

void MM_CharacterVoices_Open(struct CharacterVoiceMenu *menu);
void MM_CharacterVoices_Close(struct CharacterVoiceMenu *menu);
// Returns 0 once the page is left.
int MM_CharacterVoices_Update(struct CharacterVoiceMenu *menu, const struct NativeCharacterMetadata *entry,
    uint32_t buttons, const struct CharacterVoiceMenuSave *save);
void MM_CharacterVoices_Draw(const struct CharacterVoiceMenu *menu, const struct NativeCharacterMetadata *entry,
    struct GameTracker *gGT, uint32_t *ot);

#endif
