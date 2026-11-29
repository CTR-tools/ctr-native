#ifndef CTR_MM_CHARACTER_MODELS_C
#define CTR_MM_CHARACTER_MODELS_C
#include <common.h>
#include <custom-characters/character_model_menu.h>
#include <custom-characters/character_resources.h>
#include <game/custom-characters/character_policy.h>
#include "MM_ContentMenu.c"

enum { CHARACTER_MODEL_MENU_FALLBACK = -1, CHARACTER_MODEL_MENU_CENTER_Y = 0x40,
       CHARACTER_MODEL_MENU_WIDTH = 0xf6, CHARACTER_MODEL_MENU_HEIGHT = 0x50, CHARACTER_MODEL_MENU_BOTTOM_GAP = 24 };

void MM_CharacterModels_Close(struct CharacterModelMenu *menu)
{
	MM_Characters_ClosePreview();
	LOAD_ReleaseCharacterModelCandidate();
	NativeCharacterModels_Free(menu->models);
	*menu = (struct CharacterModelMenu){0};
}

static void CharacterModels_Prepare(struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry)
{
	menu->previewBase = CustomCharacter_GetBaseID(entry->base);
	menu->preview = LOAD_GetCharacterModelCandidate(menu->previewBase, NativeCharacterLibrary_ModelPath(entry, menu->row));
}

int MM_CharacterModels_Open(struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry)
{
	MM_CharacterModels_Close(menu);
	menu->models = NativeCharacterLibrary_ScanModels(entry);
	if (menu->models != NULL) { CharacterModels_Prepare(menu, entry); }
	return menu->models != NULL;
}

static int CharacterModels_Choice(const struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry, int detail)
{
	const char *path = NativeCharacterLibrary_ModelPath(entry, detail);
	char candidate[NATIVE_CHARACTER_PATH_BYTES];
	for (size_t index = 0; path != NULL && index < NativeCharacterModels_Count(menu->models); index++)
	{
		int length = snprintf(candidate, sizeof(candidate), "%s/%s", entry->directory, NativeCharacterModels_Get(menu->models, index));
		if (length >= 0 && (size_t)length < sizeof(candidate) && strcmp(candidate, path) == 0) { return (int)index; }
	}
	return CHARACTER_MODEL_MENU_FALLBACK;
}

int MM_CharacterModels_Update(struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry,
    uint32_t buttons, CharacterModelMenuSave save, void *context)
{
	if (entry == NULL || FullScreenMenu_Back(buttons)) { MM_CharacterModels_Close(menu); return 0; }
	struct FullScreenMenu_Scroll scroll = {0};
	FullScreenMenu_NavTapped(buttons, &scroll, &menu->row, NATIVE_CHARACTER_MODEL_DETAILS);
	int direction = (buttons & BTN_LEFT) != 0 ? -1 : (buttons & (BTN_RIGHT | BTN_CROSS | BTN_CIRCLE)) != 0 ? 1 : 0;
	if (direction != 0)
	{
		int count = (int)NativeCharacterModels_Count(menu->models);
		int choice = CharacterModels_Choice(menu, entry, menu->row) + 1;
		choice = (choice + count + 1 + direction) % (count + 1) - 1;
		const char *relative = choice == CHARACTER_MODEL_MENU_FALLBACK ? NULL : NativeCharacterModels_Get(menu->models, (size_t)choice);
		int ok = save(entry, menu->row, relative, context);
		menu->message = ok ? NULL : LANG_GetString(LNG_EXPANDED_CHARACTERS_SAVE_FAILED);
		OtherFX_Play(ok ? 0 : 2, 1);
	}
	CharacterModels_Prepare(menu, entry);
	return 1;
}

struct CharacterModelsDraw { const struct CharacterModelMenu *menu; const struct NativeCharacterMetadata *entry; };
static void CharacterModels_DrawRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	(void)selected;
	const struct CharacterModelsDraw *view = context;
	static const int labels[] = {LNG_EXPANDED_CHARACTERS_MODEL_HI, LNG_EXPANDED_CHARACTERS_MODEL_MED, LNG_EXPANDED_CHARACTERS_MODEL_LOW};
	FullScreenMenu_DrawRowLabel(LANG_GetString(labels[row]), y, ot);
	int choice = CharacterModels_Choice(view->menu, view->entry, row);
	const char *path = NativeCharacterLibrary_ModelPath(view->entry, row);
	const char *value = choice >= 0 ? NativeCharacterModels_Get(view->menu->models, (size_t)choice) :
	    path != NULL ? path + strlen(view->entry->directory) + 1 : LANG_GetString(LNG_EXPANDED_CHARACTERS_FALLBACK);
	ContentMenu_DrawValue(value, y, ot);
}

void MM_CharacterModels_Draw(const struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry,
    struct GameTracker *gGT, uint32_t *ot)
{
	RECT window = {(SCREEN_WIDTH - CHARACTER_MODEL_MENU_WIDTH) / 2,
	    SCREEN_HEIGHT - CHARACTER_MODEL_MENU_HEIGHT - CHARACTER_MODEL_MENU_BOTTOM_GAP,
	    CHARACTER_MODEL_MENU_WIDTH, CHARACTER_MODEL_MENU_HEIGHT};
	MM_Characters_DrawPreview(&window, menu->preview, menu->previewBase);
	if (menu->message != NULL) { FullScreenMenu_DrawPrompt(menu->message, ot); }
	const struct FullScreenMenu_Scroll scroll = {0};
	const struct CharacterModelsDraw view = {menu, entry};
	FullScreenMenu_SetCenterY(CHARACTER_MODEL_MENU_CENTER_Y);
	FullScreenMenu_DrawScreen(LANG_GetString(LNG_EXPANDED_CHARACTERS_MODELS), 0, &scroll, NATIVE_CHARACTER_MODEL_DETAILS,
	    menu->row, CharacterModels_DrawRow, &view, gGT, ot);
	FullScreenMenu_SetCenterY(FULLSCREEN_MENU_CENTER_Y);
}
#endif
