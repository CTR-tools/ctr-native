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
#include "../menu-helpers/MM_CharacterModels.c"
#include "../menu-helpers/MM_CharacterVoices.c"
#include "../menu-helpers/MM_CharacterEdit.c"

// Custom Content > Manage > Characters. Pages follow the custom track screens:
// a list, a detail page whose rows save as soon as they change, and confirmations.
// Pages identify the character by its stable identity, never by library index.

enum CustomCharactersPage
{
	CUSTOM_CHARACTERS_CLOSED,
	CUSTOM_CHARACTERS_LIST,
	CUSTOM_CHARACTERS_DETAIL,
	CUSTOM_CHARACTERS_SKIN,
	CUSTOM_CHARACTERS_MODELS,
	CUSTOM_CHARACTERS_VOICES,
	CUSTOM_CHARACTERS_DELETE,
};

// Installed rows are the shared edit rows without the import selector.
enum CustomCharactersDetailRow
{
	CUSTOM_CHARACTERS_ROW_ACTIVE = CHARACTER_MENU_STATUS - CHARACTER_MENU_INSTALLED_OFFSET,
	CUSTOM_CHARACTERS_ROW_NAME = CHARACTER_MENU_NAME - CHARACTER_MENU_INSTALLED_OFFSET,
	CUSTOM_CHARACTERS_ROW_SHORT_NAME = CHARACTER_MENU_SHORT_NAME - CHARACTER_MENU_INSTALLED_OFFSET,
	CUSTOM_CHARACTERS_ROW_AUTHOR = CHARACTER_MENU_AUTHOR - CHARACTER_MENU_INSTALLED_OFFSET,
	CUSTOM_CHARACTERS_ROW_BASE = CHARACTER_MENU_BASE - CHARACTER_MENU_INSTALLED_OFFSET,
	CUSTOM_CHARACTERS_ROW_SKIN = CHARACTER_MENU_SKIN - CHARACTER_MENU_INSTALLED_OFFSET,
	CUSTOM_CHARACTERS_ROW_MASK = CHARACTER_MENU_MASK - CHARACTER_MENU_INSTALLED_OFFSET,
	CUSTOM_CHARACTERS_ROW_ENGINE = CHARACTER_MENU_ENGINE - CHARACTER_MENU_INSTALLED_OFFSET,
	CUSTOM_CHARACTERS_ROW_MODELS = CHARACTER_MENU_MODELS - CHARACTER_MENU_INSTALLED_OFFSET,
	CUSTOM_CHARACTERS_ROW_ANIMATIONS = CHARACTER_MENU_ANIMATIONS - CHARACTER_MENU_INSTALLED_OFFSET,
	CUSTOM_CHARACTERS_ROW_VOICES = CHARACTER_MENU_VOICES - CHARACTER_MENU_INSTALLED_OFFSET,
	CUSTOM_CHARACTERS_ROW_DELETE = CHARACTER_MENU_ACTION - CHARACTER_MENU_INSTALLED_OFFSET,
	CUSTOM_CHARACTERS_ROW_BACK = CHARACTER_MENU_BACK - CHARACTER_MENU_INSTALLED_OFFSET,
	CUSTOM_CHARACTERS_DETAIL_ROWS = CHARACTER_MENU_ROWS - CHARACTER_MENU_INSTALLED_OFFSET,
};

enum
{
	CUSTOM_CHARACTERS_LIST_ROWS_PER_ITEM = 2,
	CUSTOM_CHARACTERS_LIST_ITEM_HEIGHT = NATIVE_CHARACTER_ICON_HEIGHT + 5,
	CUSTOM_CHARACTERS_TEXT_BYTES = 256,
	CUSTOM_CHARACTERS_TOGGLE_WIDTH = 70,
	CUSTOM_CHARACTERS_MESSAGE_BYTES = 128,
};

static enum CustomCharactersPage s_customCharactersPage;
static b32 s_customCharactersEditable;
static char s_customCharactersIdentity[NATIVE_CHARACTER_TEXT_BYTES];
static const char *s_customCharactersMessage;
static int s_customCharactersEditing;
static struct CharacterModelMenu s_customCharactersModelMenu;
static struct CharacterVoiceMenu s_customCharactersVoiceMenu;

static const struct NativeCharacterMetadata *CustomCharacters_Current(void)
{
	return NativeCharacterLibrary_Find(s_customCharactersIdentity);
}

static int CustomCharacters_IndexOf(const struct NativeCharacterMetadata *entry)
{
	return (int)NativeCharacterLibrary_IndexOf(entry);
}

// Picker indices map to standalone, retail names, then eligible installed customs.
static const char *CustomCharacters_SkinChoice(const struct NativeCharacterMetadata *entry, int index, bool label)
{
	if (index-- == 0) { return label ? LANG_GetString(LNG_EXPANDED_CHARACTERS_STANDALONE) : ""; }
	for (int id = 0; id < GAME_CHARACTER_COUNT; id++)
	{
		const char *name = CustomCharacter_RetailName(id);
		// Custom identities take precedence in the library resolver.
		if (NativeCharacterLibrary_Find(name) != NULL) { continue; }
		if (index-- == 0) { return label ? sdata->lngStrings[GAME_CHARACTER_METADATA[id].name_LNG_long] : name; }
	}
	for (size_t i = 0; i < NativeCharacterLibrary_Count(); i++)
	{
		const struct NativeCharacterMetadata *candidate = NativeCharacterLibrary_Get(i);
		if (candidate == entry || !candidate->active || candidate->skinOf[0] != '\0') { continue; }
		if (index-- == 0) { return label ? candidate->name : candidate->identity; }
	}
	return NULL;
}

static int CustomCharacters_SkinChoiceCount(const struct NativeCharacterMetadata *entry)
{
	int count = 0;
	while (CustomCharacters_SkinChoice(entry, count, false) != NULL) { count++; }
	return count;
}

static bool CustomCharacters_HasSkinChildren(const struct NativeCharacterMetadata *entry)
{
	for (size_t i = 0; i < NativeCharacterLibrary_Count(); i++)
	{
		const struct NativeCharacterMetadata *candidate = NativeCharacterLibrary_Get(i);
		if (candidate != entry && strcmp(candidate->skinOf, entry->identity) == 0) { return true; }
	}
	return false;
}

static void CustomCharacters_CloseModels(void)
{
	MM_CharacterModels_Close(&s_customCharactersModelMenu);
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
	if (s_customCharactersPage == CUSTOM_CHARACTERS_VOICES) { MM_CharacterVoices_Close(&s_customCharactersVoiceMenu); }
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

static void CustomCharacters_ToggleActive(const struct NativeCharacterMetadata *entry)
{
	bool active = CustomCharacter_IsActive(entry);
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

static void CustomCharacters_DrawDetailLine(const char *label, const char *value, int y, uint32_t *ot)
{
	int indent = NATIVE_CHARACTER_ICON_WIDTH + CHARACTER_EDIT_ICON_MARGIN;
	ContentMenu_DrawMetadata(label, value, FULLSCREEN_MENU_LABEL_X + indent, FULLSCREEN_MENU_CONTENT_W - indent, y, ot);
}

static void CustomCharacters_DrawPrompt(const char *fallback, uint32_t *ot)
{
	const char *text = s_customCharactersMessage != NULL ? s_customCharactersMessage : fallback;
	if (text != NULL) { FullScreenMenu_DrawPrompt(text, ot); }
}

// ================= list =================

static void CustomCharacters_DrawListRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	(void)selected;
	const struct NativeCharacterMetadata *entry = NativeCharacterLibrary_Get((size_t)(row / CUSTOM_CHARACTERS_LIST_ROWS_PER_ITEM));
	if (entry == NULL) { return; }
	if (row % CUSTOM_CHARACTERS_LIST_ROWS_PER_ITEM == 0)
	{
		char title[CUSTOM_CHARACTERS_TEXT_BYTES];
		int indent = NATIVE_CHARACTER_ICON_WIDTH + CHARACTER_EDIT_ICON_MARGIN;
		ContentText_Fit(title, sizeof(title), entry->name, FULLSCREEN_MENU_CONTENT_W - CUSTOM_CHARACTERS_TOGGLE_WIDTH - indent, FONT_SMALL);
		DecalFont_DrawLineOT(title, FULLSCREEN_MENU_LABEL_X + indent, y, FONT_SMALL, ORANGE, ot);
		CharacterEdit_DrawIcon(entry, FULLSCREEN_MENU_LABEL_X, y, (struct GameTracker *)context, ot);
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
	char active[16], prompt[CUSTOM_CHARACTERS_MESSAGE_BYTES];
	snprintf(active, sizeof(active), "%d", CustomCharacter_ActiveCount());
	const struct TextFormatValue values[] = {{"active", active}};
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
	if (row >= CUSTOM_CHARACTERS_ROW_NAME && row <= CUSTOM_CHARACTERS_ROW_VOICES)
	{
		CharacterEdit_DrawField(entry, row + CHARACTER_MENU_INSTALLED_OFFSET, CustomCharacters_RowEnabled(row),
		    selected && s_customCharactersEditing ? NativeTextEdit_Value() : NULL, y, ot);
		return;
	}
	int label = row == CUSTOM_CHARACTERS_ROW_ACTIVE ? LNG_EXPANDED_TRACKS_ACTIVE :
	    row == CUSTOM_CHARACTERS_ROW_DELETE ? LNG_EXPANDED_CHARACTERS_DELETE : LNG_EXPANDED_TRACKS_BACK;
	ContentMenu_DrawLabel(LANG_GetString(label), CustomCharacters_RowEnabled(row), y, ot);
	if (row == CUSTOM_CHARACTERS_ROW_ACTIVE)
	{
		FullScreenMenu_DrawOnOff(CustomCharacter_IsActive(entry), y, ot);
	}
}

static void CustomCharacters_FinishEditing(const struct NativeCharacterMetadata *entry, int row)
{
	enum NativeTextEditResult result = NativeTextEdit_Result();
	if (result == NATIVE_TEXT_EDIT_ACTIVE) { return; }
	if (result == NATIVE_TEXT_EDIT_ACCEPTED)
	{
		struct NativeCharacterMetadata edited = *entry;
		CharacterEdit_SetText(&edited, row + CHARACTER_MENU_INSTALLED_OFFSET, NativeTextEdit_Value());
		CustomCharacters_Save(&edited);
	}
	CustomCharacters_CloseEditor();
}

static void CustomCharacters_Step(const struct NativeCharacterMetadata *entry, int row, int direction)
{
	struct NativeCharacterMetadata edited = *entry;
	CharacterEdit_Step(&edited, row + CHARACTER_MENU_INSTALLED_OFFSET, direction);
	CustomCharacters_Save(&edited);
	if (s_customCharactersMessage == NULL) { OtherFX_Play(0, 1); }
}

static void CustomCharacters_OpenModels(struct RectMenu *menu, const struct NativeCharacterMetadata *entry, enum CharacterModelMenuPage page)
{
	if (!MM_CharacterModels_Open(&s_customCharactersModelMenu, entry, page))
	{
		s_customCharactersMessage = LANG_GetString(LNG_EXPANDED_CHARACTERS_MODELS_FAILED);
		OtherFX_Play(2, 1);
		return;
	}
	s_customCharactersMessage = NULL;
	s_customCharactersPage = CUSTOM_CHARACTERS_MODELS;
	menu->rowSelected = 0;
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
	case CUSTOM_CHARACTERS_ROW_MASK:
	case CUSTOM_CHARACTERS_ROW_ENGINE:
		CustomCharacters_Step(entry, row, direction != 0 ? direction : 1);
		break;
	case CUSTOM_CHARACTERS_ROW_SKIN:
		if (CustomCharacters_HasSkinChildren(entry))
		{
			s_customCharactersMessage = LANG_GetString(LNG_EXPANDED_CHARACTERS_SKIN_HAS_CHILDREN);
			OtherFX_Play(2, 1);
			break;
		}
		menu->rowSelected = 0;
		for (int i = 0; i < CustomCharacters_SkinChoiceCount(entry); i++)
		{
			if (strcmp(CustomCharacters_SkinChoice(entry, i, false), entry->skinOf) == 0) { menu->rowSelected = i; break; }
		}
		s_customCharactersMessage = NULL;
		s_customCharactersPage = CUSTOM_CHARACTERS_SKIN;
		break;
	case CUSTOM_CHARACTERS_ROW_NAME:
	case CUSTOM_CHARACTERS_ROW_SHORT_NAME:
	case CUSTOM_CHARACTERS_ROW_AUTHOR:
		if (!confirm) { break; }
		s_customCharactersEditing = CharacterEdit_BeginText(entry, row + CHARACTER_MENU_INSTALLED_OFFSET);
		if (!s_customCharactersEditing) { s_customCharactersMessage = LANG_GetString(LNG_EXPANDED_TRACKS_EDITOR_FAILED); }
		break;
	case CUSTOM_CHARACTERS_ROW_MODELS:
		if (confirm) { CustomCharacters_OpenModels(menu, entry, CHARACTER_MODEL_MENU_MODELS); }
		break;
	case CUSTOM_CHARACTERS_ROW_ANIMATIONS:
		if (confirm) { CustomCharacters_OpenModels(menu, entry, CHARACTER_MODEL_MENU_ANIMATIONS); }
		break;
	case CUSTOM_CHARACTERS_ROW_VOICES:
		if (!confirm) { break; }
		MM_CharacterVoices_Open(&s_customCharactersVoiceMenu);
		s_customCharactersMessage = NULL;
		s_customCharactersPage = CUSTOM_CHARACTERS_VOICES;
		break;
	case CUSTOM_CHARACTERS_ROW_DELETE:
		if (confirm) { s_customCharactersPage = CUSTOM_CHARACTERS_DELETE; }
		break;
	default:
		break;
	}
}

static void CustomCharacters_DrawSkinRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	(void)selected;
	ContentMenu_DrawLabel(CustomCharacters_SkinChoice(context, row, true), true, y, ot);
}

static void CustomCharacters_UpdateSkin(struct RectMenu *menu, struct GamepadBuffer *pad, struct GameTracker *gGT, uint32_t *ot)
{
	const struct NativeCharacterMetadata *entry = CustomCharacters_Current();
	if (entry == NULL)
	{
		s_customCharactersPage = CUSTOM_CHARACTERS_LIST;
		menu->rowSelected = 0;
		return;
	}
	int count = CustomCharacters_SkinChoiceCount(entry);
	struct FullScreenMenu_Scroll scroll = {0};
	u32 buttons = (u32)pad->buttonsTapped;
	FullScreenMenu_NavTapped(buttons, &scroll, &menu->rowSelected, count);
	bool back = FullScreenMenu_Back(buttons);
	if (back || FullScreenMenu_Confirm(buttons))
	{
		if (!back)
		{
			struct NativeCharacterMetadata edited = *entry;
			snprintf(edited.skinOf, sizeof(edited.skinOf), "%s", CustomCharacters_SkinChoice(entry, menu->rowSelected, false));
			CustomCharacters_Save(&edited);
		}
		s_customCharactersPage = CUSTOM_CHARACTERS_DETAIL;
		menu->rowSelected = CUSTOM_CHARACTERS_ROW_SKIN;
		return;
	}
	scroll.offset = FullScreenMenu_ScrollOffsetFor(&scroll, menu->rowSelected, count);
	FullScreenMenu_DrawScreen(LANG_GetString(LNG_EXPANDED_CHARACTERS_SKIN), 0, &scroll, count, menu->rowSelected,
	                          CustomCharacters_DrawSkinRow, entry, gGT, ot);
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
	CharacterEdit_DrawTitleIcon(entry, CUSTOM_CHARACTERS_DETAIL_ROWS, gGT, ot);
	const struct FullScreenMenu_Scroll scroll = CharacterEdit_Scroll(menu->rowSelected, CUSTOM_CHARACTERS_DETAIL_ROWS);
	FullScreenMenu_DrawScreen(LANG_GetString(LNG_EXPANDED_CHARACTERS_DETAILS), 0, &scroll, CUSTOM_CHARACTERS_DETAIL_ROWS, menu->rowSelected,
	                          CustomCharacters_DrawDetailRow, entry, gGT, ot);
}

// ================= models =================

static int CustomCharacters_SaveModel(const struct NativeCharacterMetadata *entry, int detail, const char *relative, void *context)
{
	(void)context;
	return NativeCharacterLibrary_SetModel(entry, detail, relative);
}

static int CustomCharacters_SaveAnimation(const struct NativeCharacterMetadata *entry, int animation, int source, void *context)
{
	(void)context;
	return NativeCharacterLibrary_SetAnimation(entry, animation, source);
}

static void CustomCharacters_UpdateModels(struct RectMenu *menu, struct GamepadBuffer *pad, struct GameTracker *gGT, uint32_t *ot)
{
	static const struct CharacterModelMenuSave save = {CustomCharacters_SaveModel, CustomCharacters_SaveAnimation, NULL};
	const struct NativeCharacterMetadata *entry = CustomCharacters_Current();
	bool animations = s_customCharactersModelMenu.page == CHARACTER_MODEL_MENU_ANIMATIONS;
	s_customCharactersModelMenu.row = menu->rowSelected;
	if (!MM_CharacterModels_Update(&s_customCharactersModelMenu, entry, (u32)pad->buttonsTapped, &save))
	{
		s_customCharactersPage = entry != NULL ? CUSTOM_CHARACTERS_DETAIL : CUSTOM_CHARACTERS_LIST;
		s_customCharactersMessage = NULL;
		menu->rowSelected = entry == NULL ? 0 : animations ? CUSTOM_CHARACTERS_ROW_ANIMATIONS : CUSTOM_CHARACTERS_ROW_MODELS;
		return;
	}
	menu->rowSelected = s_customCharactersModelMenu.row;
	MM_CharacterModels_Draw(&s_customCharactersModelMenu, entry, gGT, ot);
}

// ================= voices =================

static int CustomCharacters_SaveVoices(const struct NativeCharacterMetadata *entry, int source, bool muteMissing, void *context)
{
	(void)context;
	return NativeCharacterLibrary_SetVoices(entry, source, muteMissing);
}

static void CustomCharacters_UpdateVoices(struct RectMenu *menu, struct GamepadBuffer *pad, struct GameTracker *gGT, uint32_t *ot)
{
	static const struct CharacterVoiceMenuSave save = {CustomCharacters_SaveVoices, NULL};
	const struct NativeCharacterMetadata *entry = CustomCharacters_Current();
	if (!MM_CharacterVoices_Update(&s_customCharactersVoiceMenu, entry, (u32)pad->buttonsTapped, &save))
	{
		s_customCharactersPage = entry != NULL ? CUSTOM_CHARACTERS_DETAIL : CUSTOM_CHARACTERS_LIST;
		s_customCharactersMessage = NULL;
		menu->rowSelected = entry != NULL ? CUSTOM_CHARACTERS_ROW_VOICES : 0;
		return;
	}
	MM_CharacterVoices_Draw(&s_customCharactersVoiceMenu, entry, gGT, ot);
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
	case CUSTOM_CHARACTERS_SKIN:
		CustomCharacters_UpdateSkin(menu, pad, gGT, ot);
		break;
	case CUSTOM_CHARACTERS_MODELS:
		CustomCharacters_UpdateModels(menu, pad, gGT, ot);
		break;
	case CUSTOM_CHARACTERS_VOICES:
		CustomCharacters_UpdateVoices(menu, pad, gGT, ot);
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
