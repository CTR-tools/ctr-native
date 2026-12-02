#ifndef CTR_MM_CHARACTER_MODELS_C
#define CTR_MM_CHARACTER_MODELS_C
#include <common.h>
#include <custom-characters/character_model_menu.h>
#include <custom-characters/character_resources.h>
#include <game/custom-characters/character_policy.h>
#include <platform/custom-characters/native_character_model.h>
#include <text/text_format.h>
#include "MM_ContentMenu.c"

// The list sits centred above the preview window and scrolls, so both pages show
// as many rows as the animation page has and leave the same room to the preview.
enum { CHARACTER_MODEL_MENU_FALLBACK = -1, CHARACTER_MODEL_MENU_WIDTH = 0xf6, CHARACTER_MODEL_MENU_HEIGHT = 0x68,
       CHARACTER_MODEL_MENU_VISIBLE_ROWS = NATIVE_CHARACTER_ANIMATIONS,
       CHARACTER_MODEL_MENU_BOTTOM_GAP = 8,
       CHARACTER_MODEL_MENU_CENTER_Y = (SCREEN_HEIGHT - CHARACTER_MODEL_MENU_HEIGHT - CHARACTER_MODEL_MENU_BOTTOM_GAP) / 2,
       CHARACTER_MODEL_MENU_LABEL_BYTES = 64, CHARACTER_MODEL_MENU_REST = -1 };

// An empty podium pose shows the HI model, so the preview does too.
static const char *CharacterModels_PreviewPath(const struct NativeCharacterMetadata *entry, int detail)
{
	const char *path = NativeCharacterLibrary_ModelPath(entry, detail);
	return path == NULL && detail >= NATIVE_CHARACTER_RACER_DETAILS ? NativeCharacterLibrary_ModelPath(entry, NATIVE_CHARACTER_MODEL_HI) : path;
}

static int CharacterModels_Rows(const struct CharacterModelMenu *menu)
{
	return menu->page == CHARACTER_MODEL_MENU_ANIMATIONS ? NATIVE_CHARACTER_ANIMATIONS : NATIVE_CHARACTER_MODEL_DETAILS;
}

static struct FullScreenMenu_Scroll CharacterModels_Scroll(const struct CharacterModelMenu *menu)
{
	return (struct FullScreenMenu_Scroll){.offset = menu->firstRow, .visibleRows = CHARACTER_MODEL_MENU_VISIBLE_ROWS};
}

void MM_CharacterModels_Close(struct CharacterModelMenu *menu)
{
	MM_Characters_ClosePreview();
	LOAD_ReleaseCharacterModelCandidate();
	NativeCharacterModels_Free(menu->models);
	*menu = (struct CharacterModelMenu){0};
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

// The source an animation plays: custom without the model's own frames is off.
static int CharacterModels_AnimationSource(const struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry, int animation)
{
	int source = entry->animations[animation];
	return source == NATIVE_CHARACTER_SOURCE_CUSTOM && !menu->customAnimations[animation] ? NATIVE_CHARACTER_SOURCE_OFF : source;
}

static void CharacterModels_Prepare(struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry)
{
	menu->previewBase = CustomCharacter_GetBaseID(entry->base);
	if (menu->page == CHARACTER_MODEL_MENU_ANIMATIONS)
	{
		menu->preview = LOAD_GetCharacterModelCandidate(menu->previewBase,
		    NativeCharacterLibrary_ModelPath(entry, NATIVE_CHARACTER_MODEL_HI), entry->animations);
		menu->previewWheels = CustomCharacter_HasWheels(entry);
		menu->previewAnimation = menu->row;
		return;
	}
	menu->preview = LOAD_GetCharacterModelCandidate(menu->previewBase, CharacterModels_PreviewPath(entry, menu->row), NULL);
	int choice = CharacterModels_Choice(menu, entry, menu->row);
	menu->previewWheels = CustomCharacter_HasWheels(entry) &&
	    (choice == CHARACTER_MODEL_MENU_FALLBACK || !NativeCharacterModels_IsPodium(menu->models, (size_t)choice));
	menu->previewAnimation = CHARACTER_MODEL_MENU_REST;
}

int MM_CharacterModels_Open(struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry, enum CharacterModelMenuPage page)
{
	MM_CharacterModels_Close(menu);
	menu->page = page;
	menu->models = NativeCharacterLibrary_ScanModels(entry);
	if (menu->models == NULL) { return 0; }
	const char *hi = NativeCharacterLibrary_ModelPath(entry, NATIVE_CHARACTER_MODEL_HI);
	int ownAnimations = hi != NULL ? NativeCharacterModel_AnimationCount(hi) : 0;
	for (int animation = 0; animation < NATIVE_CHARACTER_ANIMATIONS; animation++) { menu->customAnimations[animation] = animation < ownAnimations; }
	CharacterModels_Prepare(menu, entry);
	return 1;
}

// Next choice in direction, wrapping through the fallback and skipping files of the
// other role: racing details list racer models, podium rows podium poses.
static int CharacterModels_Step(const struct CharacterModelMenu *menu, int choice, int direction)
{
	int count = (int)NativeCharacterModels_Count(menu->models);
	bool podium = menu->row >= NATIVE_CHARACTER_RACER_DETAILS;
	do
	{
		choice = (choice + 1 + count + 1 + direction) % (count + 1) - 1;
	} while (choice != CHARACTER_MODEL_MENU_FALLBACK && NativeCharacterModels_IsPodium(menu->models, (size_t)choice) != podium);
	return choice;
}

// Next animation source in direction, skipping custom when the model has no frames for it.
static int CharacterModels_StepAnimation(const struct CharacterModelMenu *menu, int source, int direction)
{
	do
	{
		source = (source + NATIVE_CHARACTER_SOURCES + direction) % NATIVE_CHARACTER_SOURCES;
	} while (source == NATIVE_CHARACTER_SOURCE_CUSTOM && !menu->customAnimations[menu->row]);
	return source;
}

static int CharacterModels_Save(struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry, int direction,
    const struct CharacterModelMenuSave *save)
{
	if (menu->page == CHARACTER_MODEL_MENU_ANIMATIONS)
	{
		int source = CharacterModels_StepAnimation(menu, CharacterModels_AnimationSource(menu, entry, menu->row), direction);
		return save->animation(entry, menu->row, source, save->context);
	}
	int choice = CharacterModels_Step(menu, CharacterModels_Choice(menu, entry, menu->row), direction);
	const char *relative = choice == CHARACTER_MODEL_MENU_FALLBACK ? NULL : NativeCharacterModels_Get(menu->models, (size_t)choice);
	return save->model(entry, menu->row, relative, save->context);
}

int MM_CharacterModels_Update(struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry,
    uint32_t buttons, const struct CharacterModelMenuSave *save)
{
	if (entry == NULL || FullScreenMenu_Back(buttons)) { MM_CharacterModels_Close(menu); return 0; }
	struct FullScreenMenu_Scroll scroll = CharacterModels_Scroll(menu);
	FullScreenMenu_NavTapped(buttons, &scroll, &menu->row, CharacterModels_Rows(menu));
	menu->firstRow = scroll.offset;
	int direction = (buttons & BTN_LEFT) != 0 ? -1 : (buttons & (BTN_RIGHT | BTN_CROSS | BTN_CIRCLE)) != 0 ? 1 : 0;
	if (direction != 0)
	{
		int ok = CharacterModels_Save(menu, entry, direction, save);
		menu->message = ok ? NULL : LANG_GetString(LNG_EXPANDED_CHARACTERS_SAVE_FAILED);
		OtherFX_Play(ok ? 0 : 2, 1);
	}
	CharacterModels_Prepare(menu, entry);
	return 1;
}

struct CharacterModelsDraw { const struct CharacterModelMenu *menu; const struct NativeCharacterMetadata *entry; };
static void CharacterModels_DrawModelRow(const struct CharacterModelsDraw *view, int row, int y, uint32_t *ot)
{
	static const int labels[NATIVE_CHARACTER_MODEL_DETAILS] = {LNG_EXPANDED_CHARACTERS_MODEL_HI, LNG_EXPANDED_CHARACTERS_MODEL_MED,
	    LNG_EXPANDED_CHARACTERS_MODEL_LOW, LNG_EXPANDED_CHARACTERS_PODIUM_WIN, LNG_EXPANDED_CHARACTERS_PODIUM_WIN,
	    LNG_EXPANDED_CHARACTERS_PODIUM_LOSE, LNG_EXPANDED_CHARACTERS_PODIUM_LOSE};
	bool podium = row >= NATIVE_CHARACTER_RACER_DETAILS;
	char label[CHARACTER_MODEL_MENU_LABEL_BYTES];
	const struct TextFormatValue variant[] = {{"variant", (row - NATIVE_CHARACTER_RACER_DETAILS) % 2 == 0 ? "1" : "2"}};
	bool formatted = podium && TextFormat_Apply(label, sizeof(label), LANG_GetString(labels[row]), variant, len(variant));
	FullScreenMenu_DrawRowLabel(formatted ? label : LANG_GetString(labels[row]), y, ot);
	int choice = CharacterModels_Choice(view->menu, view->entry, row);
	const char *path = NativeCharacterLibrary_ModelPath(view->entry, row);
	const char *value = choice >= 0 ? NativeCharacterModels_Get(view->menu->models, (size_t)choice) :
	    path != NULL ? path + strlen(view->entry->directory) + 1 : LANG_GetString(LNG_EXPANDED_CHARACTERS_FALLBACK);
	ContentMenu_DrawValue(value, y, ot);
}

static void CharacterModels_DrawAnimationRow(const struct CharacterModelsDraw *view, int row, int y, uint32_t *ot)
{
	static const int labels[NATIVE_CHARACTER_ANIMATIONS] = {LNG_EXPANDED_CHARACTERS_ANIMATION_TURN,
	    LNG_EXPANDED_CHARACTERS_ANIMATION_REVERSE, LNG_EXPANDED_CHARACTERS_ANIMATION_BUMP, LNG_EXPANDED_CHARACTERS_ANIMATION_JUMP};
	static const int values[NATIVE_CHARACTER_SOURCES] = {LNG_EXPANDED_CHARACTERS_SOURCE_CUSTOM,
	    LNG_EXPANDED_CHARACTERS_FALLBACK, LNG_EXPANDED_OFF};
	FullScreenMenu_DrawRowLabel(LANG_GetString(labels[row]), y, ot);
	ContentMenu_DrawValue(LANG_GetString(values[CharacterModels_AnimationSource(view->menu, view->entry, row)]), y, ot);
}

static void CharacterModels_DrawRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	(void)selected;
	const struct CharacterModelsDraw *view = context;
	if (view->menu->page == CHARACTER_MODEL_MENU_ANIMATIONS) { CharacterModels_DrawAnimationRow(view, row, y, ot); }
	else { CharacterModels_DrawModelRow(view, row, y, ot); }
}

void MM_CharacterModels_Draw(const struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry,
    struct GameTracker *gGT, uint32_t *ot)
{
	RECT window = {(SCREEN_WIDTH - CHARACTER_MODEL_MENU_WIDTH) / 2,
	    SCREEN_HEIGHT - CHARACTER_MODEL_MENU_HEIGHT - CHARACTER_MODEL_MENU_BOTTOM_GAP,
	    CHARACTER_MODEL_MENU_WIDTH, CHARACTER_MODEL_MENU_HEIGHT};
	MM_Characters_DrawPreview(&window, menu->preview, menu->previewWheels, menu->previewAnimation);
	if (menu->message != NULL) { FullScreenMenu_DrawPrompt(menu->message, ot); }
	const struct FullScreenMenu_Scroll scroll = CharacterModels_Scroll(menu);
	const struct CharacterModelsDraw view = {menu, entry};
	int title = menu->page == CHARACTER_MODEL_MENU_ANIMATIONS ? LNG_EXPANDED_CHARACTERS_ANIMATIONS : LNG_EXPANDED_CHARACTERS_MODELS;
	FullScreenMenu_SetCenterY(CHARACTER_MODEL_MENU_CENTER_Y);
	FullScreenMenu_DrawScreen(LANG_GetString(title), 0, &scroll, CharacterModels_Rows(menu),
	    menu->row, CharacterModels_DrawRow, &view, gGT, ot);
	FullScreenMenu_SetCenterY(FULLSCREEN_MENU_CENTER_Y);
}
#endif
