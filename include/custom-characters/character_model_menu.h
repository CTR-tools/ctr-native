#ifndef CTR_CHARACTER_MODEL_MENU_H
#define CTR_CHARACTER_MODEL_MENU_H

#include <platform/custom-characters/native_character_library.h>
#include <stdint.h>

struct GameTracker;
struct Model;

// One page lists every model role, the other every racing animation; both preview below.
enum CharacterModelMenuPage
{
	CHARACTER_MODEL_MENU_MODELS,
	CHARACTER_MODEL_MENU_ANIMATIONS,
};

struct CharacterModelMenu
{
	struct NativeCharacterModels *models;
	enum CharacterModelMenuPage page;
	short row;
	// First row of the scrolled list.
	int firstRow;
	const char *message;
	struct Model *preview;
	int previewBase;
	bool previewWheels;
	// The animation the preview plays, or -1 for the straight pose.
	int previewAnimation;
	// Whether the HI model has its own frames for each animation.
	bool customAnimations[NATIVE_CHARACTER_ANIMATIONS];
};

// Screen-specific persistence of a model role or an animation source.
struct CharacterModelMenuSave
{
	int (*model)(const struct NativeCharacterMetadata *entry, int detail, const char *relative, void *context);
	int (*animation)(const struct NativeCharacterMetadata *entry, int animation, int source, void *context);
	void *context;
};

int MM_CharacterModels_Open(struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry, enum CharacterModelMenuPage page);
void MM_CharacterModels_Close(struct CharacterModelMenu *menu);
int MM_CharacterModels_Update(struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry,
    uint32_t buttons, const struct CharacterModelMenuSave *save);
void MM_CharacterModels_Draw(const struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry,
    struct GameTracker *gGT, uint32_t *ot);

#endif
