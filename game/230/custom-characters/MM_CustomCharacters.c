#include <common.h>
#include <character_icon.h>
#include <custom-characters/character_resources.h>
#include <custom-content/content_limits.h>
#include <game/custom-characters/character_policy.h>
#include <platform/custom-characters/native_character_library.h>
#include <platform/text/native_text_edit.h>
#include <text/text_format.h>
#include <text/content_text.h>
#include <stdio.h>

#include "../menu-helpers/MM_ContentMenu.c"

// Custom Content > Manage > Characters. Pages follow the custom track screens:
// a list, a detail page whose rows save as soon as they change, and confirmations.
// Pages identify the character by its stable identity, never by library index.

enum CustomCharactersPage
{
	CUSTOM_CHARACTERS_CLOSED,
	CUSTOM_CHARACTERS_LIST,
	CUSTOM_CHARACTERS_DETAIL,
	CUSTOM_CHARACTERS_MODELS,
	CUSTOM_CHARACTERS_DELETE,
};

enum CustomCharactersDetailRow
{
	CUSTOM_CHARACTERS_ROW_ACTIVE,
	CUSTOM_CHARACTERS_ROW_NAME,
	CUSTOM_CHARACTERS_ROW_SHORT_NAME,
	CUSTOM_CHARACTERS_ROW_AUTHOR,
	CUSTOM_CHARACTERS_ROW_BASE,
	CUSTOM_CHARACTERS_ROW_MODELS,
	CUSTOM_CHARACTERS_ROW_DELETE,
	CUSTOM_CHARACTERS_ROW_BACK,
	CUSTOM_CHARACTERS_DETAIL_ROWS,
};

enum
{
	CUSTOM_CHARACTERS_LIST_ROWS_PER_ITEM = 2,
	CUSTOM_CHARACTERS_LIST_ITEM_HEIGHT = NATIVE_CHARACTER_ICON_HEIGHT + 5,
	CUSTOM_CHARACTERS_TEXT_BYTES = 256,
	CUSTOM_CHARACTERS_TOGGLE_WIDTH = 70,
	CUSTOM_CHARACTERS_MESSAGE_BYTES = 128,
	CUSTOM_CHARACTERS_ICON_MARGIN = 8,
	CUSTOM_CHARACTERS_ICON_OFFSET_Y = 4,
	CUSTOM_CHARACTERS_ICON_SCALE = 0x1000,
	// The model rows sit above the preview window, which uses the 1P selection size.
	CUSTOM_CHARACTERS_MODELS_CENTER_Y = 0x40,
	CUSTOM_CHARACTERS_PREVIEW_W = 0xF6,
	CUSTOM_CHARACTERS_PREVIEW_H = 0x50,
	CUSTOM_CHARACTERS_PREVIEW_BOTTOM_GAP = 24,
	// Candidate index meaning "use the retail base".
	CUSTOM_CHARACTERS_MODEL_FALLBACK = -1,
};

static const int s_customCharactersModelLabels[NATIVE_CHARACTER_MODEL_DETAILS] = {
	LNG_EXPANDED_CHARACTERS_MODEL_HI, LNG_EXPANDED_CHARACTERS_MODEL_MED, LNG_EXPANDED_CHARACTERS_MODEL_LOW,
};

static enum CustomCharactersPage s_customCharactersPage;
static b32 s_customCharactersEditable;
static char s_customCharactersIdentity[NATIVE_CHARACTER_TEXT_BYTES];
static const char *s_customCharactersMessage;
static char s_customCharactersMessageBuffer[CUSTOM_CHARACTERS_MESSAGE_BYTES];
static int s_customCharactersEditing;
static struct NativeCharacterModels *s_customCharactersModels;

static const struct NativeCharacterMetadata *CustomCharacters_Current(void)
{
	return NativeCharacterLibrary_Find(s_customCharactersIdentity);
}

static int CustomCharacters_IndexOf(const struct NativeCharacterMetadata *entry)
{
	return (int)NativeCharacterLibrary_IndexOf(entry);
}

static void CustomCharacters_CloseModels(void)
{
	MM_Characters_ClosePreview();
	LOAD_ReleaseCharacterModelCandidate();
	NativeCharacterModels_Free(s_customCharactersModels);
	s_customCharactersModels = NULL;
}

static void CustomCharacters_CloseEditor(void)
{
	if (s_customCharactersEditing) { NativeTextEdit_Close(); }
	s_customCharactersEditing = 0;
}

void MM_CustomCharacters_ResetNavigation(void)
{
	CustomCharacters_CloseEditor();
	CustomCharacters_CloseModels();
	s_customCharactersPage = CUSTOM_CHARACTERS_CLOSED;
	s_customCharactersMessage = NULL;
}

void MM_CustomCharacters_Open(struct RectMenu *menu, b32 allowEditing)
{
	MM_CustomCharacters_ResetNavigation();
	s_customCharactersEditable = allowEditing;
	s_customCharactersPage = CUSTOM_CHARACTERS_LIST;
	menu->rowSelected = 0;
	CustomCharacter_PrepareLibrary();
	// Portraits are uploaded here, never while drawing.
	LOAD_PrepareCharacterIcons();
}

static void CustomCharacters_ShowActiveLimit(void)
{
	char capacity[16];
	snprintf(capacity, sizeof(capacity), "%d", CHARACTER_SELECT_EXTRA_SLOT_CAPACITY);
	const struct TextFormatValue values[] = {{"capacity", capacity}};
	s_customCharactersMessage = TextFormat_Apply(s_customCharactersMessageBuffer, sizeof(s_customCharactersMessageBuffer),
	                                             LANG_GetString(LNG_EXPANDED_CHARACTERS_LIMIT), values, len(values))
	                                ? s_customCharactersMessageBuffer : NULL;
	OtherFX_Play(2, 1);
}

static void CustomCharacters_ToggleActive(const struct NativeCharacterMetadata *entry)
{
	bool active = CustomCharacter_IsActive(entry);
	if (!active && CustomCharacter_ActiveCount() >= CHARACTER_SELECT_EXTRA_SLOT_CAPACITY)
	{
		CustomCharacters_ShowActiveLimit();
		return;
	}
	if (!CustomCharacter_SetActive(entry, !active))
	{
		s_customCharactersMessage = LANG_GetString(LNG_EXPANDED_CHARACTERS_STATUS_FAILED);
		OtherFX_Play(2, 1);
		return;
	}
	s_customCharactersMessage = NULL;
}

static void CustomCharacters_Save(const struct NativeCharacterMetadata *edited)
{
	if (!NativeCharacterLibrary_Save(edited))
	{
		s_customCharactersMessage = LANG_GetString(LNG_EXPANDED_CHARACTERS_SAVE_FAILED);
		OtherFX_Play(2, 1);
		return;
	}
	s_customCharactersMessage = NULL;
	// A newly valid base gains its portrait.
	LOAD_PrepareCharacterIcons();
}

// ================= shared drawing =================

static const char *CustomCharacters_BaseName(const char *base)
{
	int baseID = CustomCharacter_GetBaseID(base);
	return baseID >= 0 ? sdata->lngStrings[GAME_CHARACTER_METADATA[baseID].name_LNG_long] : base;
}

static void CustomCharacters_DrawDetailLine(const char *label, const char *value, int y, uint32_t *ot)
{
	int indent = NATIVE_CHARACTER_ICON_WIDTH + CUSTOM_CHARACTERS_ICON_MARGIN;
	ContentMenu_DrawMetadata(label, value, FULLSCREEN_MENU_LABEL_X + indent, FULLSCREEN_MENU_CONTENT_W - indent, y, ot);
}

static void CustomCharacters_DrawPrompt(const char *fallback, uint32_t *ot)
{
	const char *text = s_customCharactersMessage != NULL ? s_customCharactersMessage : fallback;
	if (text != NULL) { FullScreenMenu_DrawPrompt(text, ot); }
}

// ================= list =================

static void CustomCharacters_DrawIconAt(const struct NativeCharacterMetadata *entry, int x, int y, struct GameTracker *gGT, u32 *ot)
{
	struct CharacterReference reference = {.baseID = CustomCharacter_GetBaseID(entry->base), .identity = entry->identity};
	struct Icon *icon = LOAD_GetCharacterIcon(reference);
	if (icon == NULL) { return; }
	Color color;
	ColorCode_SetPacked(&color, (u32)sdata->ghostIconColor);
	RECTMENU_DrawPolyGT4(icon, x, y, &gGT->backBuffer->primMem, ot, color, color, color, color, TRANS_50_DECAL, CUSTOM_CHARACTERS_ICON_SCALE);
}

static void CustomCharacters_DrawListRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	(void)selected;
	const struct NativeCharacterMetadata *entry = NativeCharacterLibrary_Get((size_t)(row / CUSTOM_CHARACTERS_LIST_ROWS_PER_ITEM));
	if (entry == NULL) { return; }
	if (row % CUSTOM_CHARACTERS_LIST_ROWS_PER_ITEM == 0)
	{
		char title[CUSTOM_CHARACTERS_TEXT_BYTES];
		int indent = NATIVE_CHARACTER_ICON_WIDTH + CUSTOM_CHARACTERS_ICON_MARGIN;
		ContentText_Fit(title, sizeof(title), entry->name, FULLSCREEN_MENU_CONTENT_W - CUSTOM_CHARACTERS_TOGGLE_WIDTH - indent, FONT_SMALL);
		DecalFont_DrawLineOT(title, FULLSCREEN_MENU_LABEL_X + indent, y, FONT_SMALL, ORANGE, ot);
		CustomCharacters_DrawIconAt(entry, FULLSCREEN_MENU_LABEL_X, y, (struct GameTracker *)context, ot);
		FullScreenMenu_DrawOnOff(CustomCharacter_IsActive(entry), y, ot);
		return;
	}
	if (row % CUSTOM_CHARACTERS_LIST_ROWS_PER_ITEM == 1)
	{
		CustomCharacters_DrawDetailLine(LANG_GetString(LNG_EXPANDED_TRACKS_AUTHOR), entry->author, y, ot);
	}
}

static void CustomCharacters_UpdateList(struct RectMenu *menu, struct GamepadBuffer *pad, struct GameTracker *gGT, uint32_t *ot)
{
	int count = (int)NativeCharacterLibrary_Count();
	if (count == 0)
	{
		FullScreenMenu_DrawMessage(LANG_GetString(LNG_EXPANDED_CHARACTERS_AVAILABLE), LANG_GetString(LNG_EXPANDED_CHARACTERS_NONE_INSTALLED), gGT, ot);
		return;
	}
	struct FullScreenMenu_Scroll scroll = {0};
	FullScreenMenu_NavScroll(pad, &scroll, &menu->rowSelected, count);
	const struct NativeCharacterMetadata *entry = NativeCharacterLibrary_Get((size_t)menu->rowSelected);
	if (entry != NULL && FullScreenMenu_Confirm((u32)pad->buttonsTapped))
	{
		memcpy(s_customCharactersIdentity, entry->identity, sizeof(s_customCharactersIdentity));
		s_customCharactersPage = CUSTOM_CHARACTERS_DETAIL;
		s_customCharactersMessage = NULL;
		menu->rowSelected = CUSTOM_CHARACTERS_ROW_ACTIVE;
		return;
	}
	char active[16], capacity[16], prompt[CUSTOM_CHARACTERS_MESSAGE_BYTES];
	snprintf(active, sizeof(active), "%d", CustomCharacter_ActiveCount());
	snprintf(capacity, sizeof(capacity), "%d", CHARACTER_SELECT_EXTRA_SLOT_CAPACITY);
	const struct TextFormatValue values[] = {{"active", active}, {"capacity", capacity}};
	bool formatted = TextFormat_Apply(prompt, sizeof(prompt), LANG_GetString(LNG_EXPANDED_CHARACTERS_ACTIVE_COUNT), values, len(values));
	CustomCharacters_DrawPrompt(formatted ? prompt : NULL, ot);
	FullScreenMenu_DrawGroupedScreenSized(LANG_GetString(LNG_EXPANDED_CHARACTERS_AVAILABLE), CUSTOM_CHARACTERS_LIST_ROWS_PER_ITEM, CUSTOM_CHARACTERS_LIST_ITEM_HEIGHT, count,
	                                 menu->rowSelected, CustomCharacters_DrawListRow, gGT, gGT, ot);
}

// ================= detail =================

static bool CustomCharacters_RowEnabled(int row)
{
	switch (row)
	{
	case CUSTOM_CHARACTERS_ROW_ACTIVE:
	case CUSTOM_CHARACTERS_ROW_BACK:
		return true;
	default:
		return s_customCharactersEditable;
	}
}

static void CustomCharacters_DrawDetailRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	const struct NativeCharacterMetadata *entry = context;
	static const int labels[CUSTOM_CHARACTERS_DETAIL_ROWS] = {
		LNG_EXPANDED_TRACKS_ACTIVE, LNG_EXPANDED_TRACKS_NAME, LNG_EXPANDED_CHARACTERS_SHORT_NAME,
		LNG_EXPANDED_TRACKS_AUTHOR, LNG_EXPANDED_CHARACTERS_BASE, LNG_EXPANDED_CHARACTERS_MODELS, LNG_EXPANDED_CHARACTERS_DELETE,
		LNG_EXPANDED_TRACKS_BACK,
	};
	ContentMenu_DrawLabel(LANG_GetString(labels[row]), CustomCharacters_RowEnabled(row), y, ot);
	const char *fields[CUSTOM_CHARACTERS_DETAIL_ROWS] = {
		[CUSTOM_CHARACTERS_ROW_NAME] = entry->name,
		[CUSTOM_CHARACTERS_ROW_SHORT_NAME] = entry->shortName,
		[CUSTOM_CHARACTERS_ROW_AUTHOR] = entry->author,
		[CUSTOM_CHARACTERS_ROW_BASE] = CustomCharacters_BaseName(entry->base),
	};
	if (row == CUSTOM_CHARACTERS_ROW_ACTIVE)
	{
		FullScreenMenu_DrawOnOff(CustomCharacter_IsActive(entry), y, ot);
	}
	else if (selected && s_customCharactersEditing)
	{
		char value[CUSTOM_CHARACTERS_TEXT_BYTES];
		ContentText_Copy(value, sizeof(value), NativeTextEdit_Value());
		FullScreenMenu_DrawEditableValue(value, FULLSCREEN_MENU_CONTENT_W / 2, y, ot);
	}
	else if (fields[row] != NULL)
	{
		ContentMenu_DrawValue(fields[row], y, ot);
	}
}

static char *CustomCharacters_TextField(struct NativeCharacterMetadata *entry, int row)
{
	switch (row)
	{
	case CUSTOM_CHARACTERS_ROW_NAME:
		return entry->name;
	case CUSTOM_CHARACTERS_ROW_SHORT_NAME:
		return entry->shortName;
	case CUSTOM_CHARACTERS_ROW_AUTHOR:
		return entry->author;
	default:
		return NULL;
	}
}

static void CustomCharacters_FinishEditing(const struct NativeCharacterMetadata *entry, int row)
{
	enum NativeTextEditResult result = NativeTextEdit_Result();
	if (result == NATIVE_TEXT_EDIT_ACTIVE) { return; }
	if (result == NATIVE_TEXT_EDIT_ACCEPTED)
	{
		struct NativeCharacterMetadata edited = *entry;
		char *field = CustomCharacters_TextField(&edited, row);
		snprintf(field, NATIVE_CHARACTER_TEXT_BYTES, "%s", NativeTextEdit_Value());
		CustomCharacters_Save(&edited);
	}
	CustomCharacters_CloseEditor();
}

static void CustomCharacters_StepBase(const struct NativeCharacterMetadata *entry, int direction)
{
	int baseID = CustomCharacter_GetBaseID(entry->base);
	baseID = baseID < 0 ? 0 : (baseID + GAME_CHARACTER_COUNT + direction) % GAME_CHARACTER_COUNT;
	struct NativeCharacterMetadata edited = *entry;
	snprintf(edited.base, sizeof(edited.base), "%s", GAME_CHARACTER_METADATA[baseID].name_Debug);
	CustomCharacters_Save(&edited);
	if (s_customCharactersMessage == NULL) { OtherFX_Play(0, 1); }
}

static void CustomCharacters_OpenModels(struct RectMenu *menu, const struct NativeCharacterMetadata *entry)
{
	s_customCharactersModels = NativeCharacterLibrary_ScanModels(entry);
	if (s_customCharactersModels == NULL)
	{
		s_customCharactersMessage = LANG_GetString(LNG_EXPANDED_CHARACTERS_MODELS_FAILED);
		OtherFX_Play(2, 1);
		return;
	}
	s_customCharactersMessage = NULL;
	s_customCharactersPage = CUSTOM_CHARACTERS_MODELS;
	menu->rowSelected = NATIVE_CHARACTER_MODEL_HI;
}

static void CustomCharacters_HandleDetailInput(struct RectMenu *menu, const struct NativeCharacterMetadata *entry, u32 buttons)
{
	struct FullScreenMenu_Scroll scroll = {0};
	FullScreenMenu_NavTapped(buttons, &scroll, &menu->rowSelected, CUSTOM_CHARACTERS_DETAIL_ROWS);
	int row = menu->rowSelected;
	bool back = FullScreenMenu_Back(buttons);
	bool confirm = !back && FullScreenMenu_Confirm(buttons);
	int direction = (buttons & BTN_LEFT) != 0 ? -1 : (buttons & BTN_RIGHT) != 0 ? 1 : 0;
	if (back || (confirm && row == CUSTOM_CHARACTERS_ROW_BACK))
	{
		s_customCharactersPage = CUSTOM_CHARACTERS_LIST;
		s_customCharactersMessage = NULL;
		menu->rowSelected = CustomCharacters_IndexOf(entry);
		return;
	}
	if (!CustomCharacters_RowEnabled(row) || (!confirm && direction == 0)) { return; }
	switch (row)
	{
	case CUSTOM_CHARACTERS_ROW_ACTIVE:
		CustomCharacters_ToggleActive(entry);
		if (!confirm && s_customCharactersMessage == NULL) { OtherFX_Play(0, 1); }
		break;
	case CUSTOM_CHARACTERS_ROW_BASE:
		CustomCharacters_StepBase(entry, direction != 0 ? direction : 1);
		break;
	case CUSTOM_CHARACTERS_ROW_NAME:
	case CUSTOM_CHARACTERS_ROW_SHORT_NAME:
	case CUSTOM_CHARACTERS_ROW_AUTHOR:
		if (!confirm) { break; }
		s_customCharactersEditing = ContentMenu_BeginTextEdit(CustomCharacters_TextField((struct NativeCharacterMetadata *)entry, row),
		                                                        NATIVE_CHARACTER_TEXT_BYTES);
		if (!s_customCharactersEditing) { s_customCharactersMessage = LANG_GetString(LNG_EXPANDED_TRACKS_EDITOR_FAILED); }
		break;
	case CUSTOM_CHARACTERS_ROW_MODELS:
		if (confirm) { CustomCharacters_OpenModels(menu, entry); }
		break;
	case CUSTOM_CHARACTERS_ROW_DELETE:
		if (confirm) { s_customCharactersPage = CUSTOM_CHARACTERS_DELETE; }
		break;
	default:
		break;
	}
}

static void CustomCharacters_DrawIcon(const struct NativeCharacterMetadata *entry, struct GameTracker *gGT, uint32_t *ot)
{
	int x = FULLSCREEN_MENU_CONTENT_X + FULLSCREEN_MENU_CONTENT_W - NATIVE_CHARACTER_ICON_WIDTH - CUSTOM_CHARACTERS_ICON_MARGIN;
	int y = FullScreenMenu_TitleY(CUSTOM_CHARACTERS_DETAIL_ROWS) - CUSTOM_CHARACTERS_ICON_OFFSET_Y;
	CustomCharacters_DrawIconAt(entry, x, y, gGT, ot);
}

static void CustomCharacters_UpdateDetail(struct RectMenu *menu, struct GamepadBuffer *pad, struct GameTracker *gGT, uint32_t *ot)
{
	const struct NativeCharacterMetadata *entry = CustomCharacters_Current();
	if (entry != NULL && s_customCharactersEditing) { CustomCharacters_FinishEditing(entry, menu->rowSelected); }
	else if (entry != NULL) { CustomCharacters_HandleDetailInput(menu, entry, (u32)pad->buttonsTapped); }
	if (s_customCharactersPage != CUSTOM_CHARACTERS_DETAIL) { return; }
	entry = CustomCharacters_Current();
	if (entry == NULL)
	{
		CustomCharacters_CloseEditor();
		s_customCharactersPage = CUSTOM_CHARACTERS_LIST;
		menu->rowSelected = 0;
		return;
	}
	CustomCharacters_DrawPrompt(s_customCharactersEditing ? LANG_GetString(LNG_EXPANDED_TRACKS_EDIT_PROMPT) : NULL, ot);
	FullScreenMenu_DrawFrameEdges(CUSTOM_CHARACTERS_DETAIL_ROWS, ot);
	CustomCharacters_DrawIcon(entry, gGT, ot);
	const struct FullScreenMenu_Scroll scroll = {0};
	FullScreenMenu_DrawScreen(LANG_GetString(LNG_EXPANDED_CHARACTERS_DETAILS), 0, &scroll, CUSTOM_CHARACTERS_DETAIL_ROWS, menu->rowSelected,
	                          CustomCharacters_DrawDetailRow, entry, gGT, ot);
}

// ================= models =================

static int CustomCharacters_ModelChoice(const struct NativeCharacterMetadata *entry, int detail)
{
	const char *path = NativeCharacterLibrary_ModelPath(entry, detail);
	char candidate[NATIVE_CHARACTER_PATH_BYTES];
	for (size_t index = 0; path != NULL && index < NativeCharacterModels_Count(s_customCharactersModels); index++)
	{
		int length = snprintf(candidate, sizeof(candidate), "%s/%s", entry->directory, NativeCharacterModels_Get(s_customCharactersModels, index));
		if (length >= 0 && (size_t)length < sizeof(candidate) && strcmp(candidate, path) == 0) { return (int)index; }
	}
	return CUSTOM_CHARACTERS_MODEL_FALLBACK;
}

static void CustomCharacters_DrawModelRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	(void)selected;
	const struct NativeCharacterMetadata *entry = context;
	FullScreenMenu_DrawRowLabel(LANG_GetString(s_customCharactersModelLabels[row]), y, ot);
	int choice = CustomCharacters_ModelChoice(entry, row);
	const char *path = NativeCharacterLibrary_ModelPath(entry, row);
	if (choice != CUSTOM_CHARACTERS_MODEL_FALLBACK)
	{
		ContentMenu_DrawValue(NativeCharacterModels_Get(s_customCharactersModels, (size_t)choice), y, ot);
		return;
	}
	if (path != NULL)
	{
		// A configured file that is no longer in the package; loading falls back.
		ContentMenu_DrawValue(path + strlen(entry->directory) + 1, y, ot);
		return;
	}
	ContentMenu_DrawValue(LANG_GetString(LNG_EXPANDED_CHARACTERS_FALLBACK), y, ot);
}

static void CustomCharacters_StepModel(const struct NativeCharacterMetadata *entry, int detail, int direction)
{
	int count = (int)NativeCharacterModels_Count(s_customCharactersModels);
	// Choices are the fallback followed by every candidate, wrapping at either end.
	int choice = CustomCharacters_ModelChoice(entry, detail) + 1;
	choice = (choice + count + 1 + direction) % (count + 1) - 1;
	const char *relative = choice == CUSTOM_CHARACTERS_MODEL_FALLBACK ? NULL : NativeCharacterModels_Get(s_customCharactersModels, (size_t)choice);
	if (!NativeCharacterLibrary_SetModel(entry, detail, relative))
	{
		s_customCharactersMessage = LANG_GetString(LNG_EXPANDED_CHARACTERS_SAVE_FAILED);
		OtherFX_Play(2, 1);
		return;
	}
	s_customCharactersMessage = NULL;
	OtherFX_Play(0, 1);
}

static void CustomCharacters_UpdateModels(struct RectMenu *menu, struct GamepadBuffer *pad, struct GameTracker *gGT, uint32_t *ot)
{
	const struct NativeCharacterMetadata *entry = CustomCharacters_Current();
	u32 buttons = (u32)pad->buttonsTapped;
	if (entry == NULL || FullScreenMenu_Back(buttons))
	{
		CustomCharacters_CloseModels();
		s_customCharactersPage = entry != NULL ? CUSTOM_CHARACTERS_DETAIL : CUSTOM_CHARACTERS_LIST;
		s_customCharactersMessage = NULL;
		menu->rowSelected = entry != NULL ? CUSTOM_CHARACTERS_ROW_MODELS : 0;
		return;
	}
	struct FullScreenMenu_Scroll scroll = {0};
	FullScreenMenu_NavTapped(buttons, &scroll, &menu->rowSelected, NATIVE_CHARACTER_MODEL_DETAILS);
	int direction = (buttons & BTN_LEFT) != 0 ? -1 : (buttons & (BTN_RIGHT | BTN_CROSS | BTN_CIRCLE)) != 0 ? 1 : 0;
	if (direction != 0) { CustomCharacters_StepModel(entry, menu->rowSelected, direction); }

	int baseID = CustomCharacter_GetBaseID(entry->base);
	RECT window = {
		(SCREEN_WIDTH - CUSTOM_CHARACTERS_PREVIEW_W) / 2,
		SCREEN_HEIGHT - CUSTOM_CHARACTERS_PREVIEW_H - CUSTOM_CHARACTERS_PREVIEW_BOTTOM_GAP,
		CUSTOM_CHARACTERS_PREVIEW_W,
		CUSTOM_CHARACTERS_PREVIEW_H,
	};
	MM_Characters_DrawPreview(&window, LOAD_GetCharacterModelCandidate(baseID, NativeCharacterLibrary_ModelPath(entry, menu->rowSelected)), baseID);
	CustomCharacters_DrawPrompt(NULL, ot);
	FullScreenMenu_SetCenterY(CUSTOM_CHARACTERS_MODELS_CENTER_Y);
	FullScreenMenu_DrawScreen(LANG_GetString(LNG_EXPANDED_CHARACTERS_MODELS), 0, &scroll, NATIVE_CHARACTER_MODEL_DETAILS, menu->rowSelected,
	                          CustomCharacters_DrawModelRow, entry, gGT, ot);
	FullScreenMenu_SetCenterY(FULLSCREEN_MENU_CENTER_Y);
}

// ================= delete =================

static void CustomCharacters_UpdateDelete(struct RectMenu *menu, struct GamepadBuffer *pad, struct GameTracker *gGT, uint32_t *ot)
{
	u32 buttons = (u32)pad->buttonsTapped;
	const struct NativeCharacterMetadata *entry = CustomCharacters_Current();
	if (entry == NULL || FullScreenMenu_Back(buttons))
	{
		s_customCharactersPage = entry != NULL ? CUSTOM_CHARACTERS_DETAIL : CUSTOM_CHARACTERS_LIST;
		menu->rowSelected = entry != NULL ? CUSTOM_CHARACTERS_ROW_DELETE : 0;
		return;
	}
	if (!FullScreenMenu_Confirm(buttons))
	{
		FullScreenMenu_DrawMessage(LANG_GetString(LNG_EXPANDED_CHARACTERS_DELETE), LANG_GetString(LNG_EXPANDED_TRACKS_DELETE_PROMPT), gGT, ot);
		return;
	}
	int index = CustomCharacters_IndexOf(entry);
	bool deleted = NativeCharacterLibrary_Delete(entry);
	CustomCharacter_PrepareLibrary();
	int count = (int)NativeCharacterLibrary_Count();
	s_customCharactersPage = CUSTOM_CHARACTERS_LIST;
	menu->rowSelected = (s16)(count > 0 && index >= count ? count - 1 : index);
	s_customCharactersMessage = deleted ? NULL : LANG_GetString(LNG_EXPANDED_CHARACTERS_DELETE_FAILED);
	if (!deleted) { OtherFX_Play(2, 1); }
}

b32 MM_CustomCharacters_Update(struct RectMenu *menu, struct GamepadBuffer *pad, struct GameTracker *gGT, uint32_t *ot)
{
	enum CustomCharactersPage previous = s_customCharactersPage;
	switch (s_customCharactersPage)
	{
	case CUSTOM_CHARACTERS_CLOSED:
		return false;
	case CUSTOM_CHARACTERS_LIST:
		if (FullScreenMenu_Back((u32)pad->buttonsTapped))
		{
			MM_CustomCharacters_ResetNavigation();
			return false;
		}
		CustomCharacters_UpdateList(menu, pad, gGT, ot);
		break;
	case CUSTOM_CHARACTERS_DETAIL:
		CustomCharacters_UpdateDetail(menu, pad, gGT, ot);
		break;
	case CUSTOM_CHARACTERS_MODELS:
		CustomCharacters_UpdateModels(menu, pad, gGT, ot);
		break;
	case CUSTOM_CHARACTERS_DELETE:
		CustomCharacters_UpdateDelete(menu, pad, gGT, ot);
		break;
	}
	if (s_customCharactersPage != previous && s_customCharactersPage != CUSTOM_CHARACTERS_CLOSED)
	{
		struct GamepadBuffer noInput = {0};
		return MM_CustomCharacters_Update(menu, &noInput, gGT, ot);
	}
	return true;
}
