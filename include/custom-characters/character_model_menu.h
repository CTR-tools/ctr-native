#ifndef CTR_CHARACTER_MODEL_MENU_H
#define CTR_CHARACTER_MODEL_MENU_H

#include <platform/custom-characters/native_character_library.h>
#include <stdint.h>

struct GameTracker;
struct Model;
struct CharacterModelMenu
{
	struct NativeCharacterModels *models;
	short row;
	const char *message;
	struct Model *preview;
	int previewBase;
	bool previewWheels;
};
typedef int (*CharacterModelMenuSave)(const struct NativeCharacterMetadata *, int, const char *, void *);
int MM_CharacterModels_Open(struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry);
void MM_CharacterModels_Close(struct CharacterModelMenu *menu);
int MM_CharacterModels_Update(struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry,
    uint32_t buttons, CharacterModelMenuSave save, void *context);
void MM_CharacterModels_Draw(const struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry,
    struct GameTracker *gGT, uint32_t *ot);

#endif
