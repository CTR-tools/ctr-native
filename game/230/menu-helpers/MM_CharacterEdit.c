#ifndef CTR_MM_CHARACTER_EDIT_C
#define CTR_MM_CHARACTER_EDIT_C

#include <game/custom-characters/character_policy.h>
#include <custom-characters/character_edit_rows.h>
#include <platform/custom-characters/native_character_library.h>
#include <character_icon.h>
#include "MM_ContentMenu.c"
#include "MM_CharacterColor.c"

enum { CHARACTER_EDIT_ICON_MARGIN = 8, CHARACTER_EDIT_ICON_SCALE = 0x1000, CHARACTER_EDIT_ICON_SHIFT = 12 };

// Choices are standalone, retail characters, then active standalone customs.
static inline const char *CharacterEdit_SkinChoice(const struct NativeCharacterMetadata *entry, int index, bool label)
{
	if (index-- == 0) { return label ? LANG_GetString(LNG_EXPANDED_CHARACTERS_STANDALONE) : ""; }
	for (int id = 0; id < GAME_CHARACTER_COUNT; id++)
	{
		const char *name = CustomCharacter_RetailName(id);
		if (strcmp(name, entry->identity) == 0 || NativeCharacterLibrary_Find(name) != NULL) { continue; }
		if (index-- == 0) { return label ? sdata->lngStrings[GAME_CHARACTER_METADATA[id].name_LNG_long] : name; }
	}
	for (size_t i = 0; i < NativeCharacterLibrary_Count(); i++)
	{
		const struct NativeCharacterMetadata *candidate = NativeCharacterLibrary_Get(i);
		if (strcmp(candidate->identity, entry->identity) == 0 || !candidate->active || candidate->skinOf[0] != '\0') { continue; }
		if (index-- == 0) { return label ? candidate->name : candidate->identity; }
	}
	return NULL;
}

static inline int CharacterEdit_SkinChoiceCount(const struct NativeCharacterMetadata *entry)
{
	int count = 0;
	while (CharacterEdit_SkinChoice(entry, count, false) != NULL) { count++; }
	return count;
}

static inline int CharacterEdit_SkinChoiceIndex(const struct NativeCharacterMetadata *entry)
{
	const char *choice;
	for (int i = 0; (choice = CharacterEdit_SkinChoice(entry, i, false)) != NULL; i++)
	{
		if (strcmp(choice, entry->skinOf) == 0) { return i; }
	}
	return 0;
}

static inline bool CharacterEdit_HasSkinChildren(const struct NativeCharacterMetadata *entry)
{
	for (size_t i = 0; i < NativeCharacterLibrary_Count(); i++)
	{
		const struct NativeCharacterMetadata *candidate = NativeCharacterLibrary_Get(i);
		if (strcmp(candidate->identity, entry->identity) != 0 && strcmp(candidate->skinOf, entry->identity) == 0) { return true; }
	}
	return false;
}

static inline void CharacterEdit_DrawSkinRow(const void *context, int row, int y, bool selected, u32 *ot)
{
	(void)selected;
	FullScreenMenu_DrawRowLabelEnabled(CharacterEdit_SkinChoice(context, row, true), true, y, ot);
}

static inline void CharacterEdit_DrawSkinChoices(const struct NativeCharacterMetadata *entry, int row, struct GameTracker *gGT, u32 *ot)
{
	int count = CharacterEdit_SkinChoiceCount(entry);
	struct FullScreenMenu_Scroll scroll = {0};
	scroll.offset = FullScreenMenu_ScrollOffsetFor(&scroll, row, count);
	FullScreenMenu_DrawScreen(LANG_GetString(LNG_EXPANDED_CHARACTERS_SKIN), 0, &scroll, count, row,
	                          CharacterEdit_DrawSkinRow, entry, gGT, ot);
}

static inline void CharacterEdit_DrawIcon(const struct NativeCharacterMetadata *entry, int x, int y, int scale, struct GameTracker *gGT, u32 *ot)
{
	struct CharacterReference reference = {.baseID = CustomCharacter_GetBaseID(entry->base), .identity = entry->identity};
	struct Icon *icon = LOAD_GetCharacterIcon(reference);
	if (icon == NULL) { return; }
	Color color;
	ColorCode_SetPacked(&color, (u32)sdata->ghostIconColor);
	RECTMENU_DrawPolyGT4(icon, x, y, &gGT->backBuffer->primMem, ot, color, color, color, color, TRANS_50_DECAL, scale);
}

// Portrait inside the title row of a detail screen with the given row count, scaled from the
// icon's real size to the slot's height and centred in it.
static inline void CharacterEdit_DrawTitleIcon(const struct NativeCharacterMetadata *entry, int rows, struct GameTracker *gGT, u32 *ot)
{
	struct CharacterReference reference = {.baseID = CustomCharacter_GetBaseID(entry->base), .identity = entry->identity};
	const struct Icon *icon = LOAD_GetCharacterIcon(reference);
	if (icon == NULL) { return; }
	const int iconWidth = icon->texLayout.u1 - icon->texLayout.u0;
	const int iconHeight = icon->texLayout.v2 - icon->texLayout.v0;
	const RECT slot = FullScreenMenu_TitleSlot(rows, NATIVE_CHARACTER_ICON_WIDTH, NATIVE_CHARACTER_ICON_HEIGHT);
	const int scale = CHARACTER_EDIT_ICON_SCALE * slot.h / iconHeight;
	const int x = slot.x + (slot.w - (iconWidth * scale >> CHARACTER_EDIT_ICON_SHIFT)) / 2;
	const int y = slot.y + (slot.h - (iconHeight * scale >> CHARACTER_EDIT_ICON_SHIFT)) / 2;
	CharacterEdit_DrawIcon(entry, x, y, scale, gGT, ot);
}

// Display name of the character an installed skin belongs to, or NULL when it has none.
static inline const char *CharacterEdit_SkinParentName(const struct NativeCharacterMetadata *entry)
{
	int retailID;
	const struct NativeCharacterMetadata *parent;
	if (entry->skinOf[0] == '\0' || !NativeCharacterLibrary_SkinParent(entry, &retailID, &parent)) { return NULL; }
	return parent != NULL ? parent->name : sdata->lngStrings[GAME_CHARACTER_METADATA[retailID].name_LNG_long];
}

// "parent - skin" for a skin, otherwise the character's own name.
static inline void CharacterEdit_FullName(const struct NativeCharacterMetadata *entry, char *out, size_t size)
{
	const char *parentName = CharacterEdit_SkinParentName(entry);
	if (parentName != NULL) { snprintf(out, size, "%s - %s", parentName, entry->name); }
	else { snprintf(out, size, "%s", entry->name); }
}

static inline const char *CharacterEdit_Value(const struct NativeCharacterMetadata *entry, int field)
{
	switch (field)
	{
	case CHARACTER_MENU_NAME: return entry->name;
	case CHARACTER_MENU_SHORT_NAME: return entry->shortName;
	case CHARACTER_MENU_AUTHOR: return entry->author;
	case CHARACTER_MENU_BASE:
	{
		int base = CustomCharacter_GetBaseID(entry->base);
		return base >= 0 ? sdata->lngStrings[GAME_CHARACTER_METADATA[base].name_LNG_long] : entry->base;
	}
	case CHARACTER_MENU_SKIN:
	{
		if (entry->skinOf[0] == '\0') { return LANG_GetString(LNG_EXPANDED_CHARACTERS_STANDALONE); }
		const char *parentName = CharacterEdit_SkinParentName(entry);
		if (parentName != NULL) { return parentName; }
		// Import review edits a staged copy, not an installed library entry.
		if (NativeCharacterLibrary_Find(entry->identity) != entry)
		{
			int choice = CharacterEdit_SkinChoiceIndex(entry);
			if (choice != 0) { return CharacterEdit_SkinChoice(entry, choice, true); }
		}
		return entry->active ? LANG_GetString(LNG_EXPANDED_CHARACTERS_SKIN_UNAVAILABLE) : entry->skinOf;
	}
	case CHARACTER_MENU_MASK:
		return LANG_GetString(CustomCharacter_UsesAku(entry) ? LNG_EXPANDED_CHARACTERS_MASK_AKU : LNG_EXPANDED_CHARACTERS_MASK_UKA);
	case CHARACTER_MENU_ENGINE: return UI_EngineStats_ClassName(CustomCharacter_GetEngine(entry));
	case CHARACTER_MENU_WHEELS: return LANG_GetString(CustomCharacter_HasWheels(entry) ? LNG_EXPANDED_ON : LNG_EXPANDED_OFF);
	case CHARACTER_MENU_MAP_COLOR:
	{
		static char hex[CUSTOM_CHARACTER_MAP_COLOR_BYTES];
		u32 rgb;
		if (!CustomCharacter_GetMapColor(entry, &rgb)) { return LANG_GetString(LNG_EXPANDED_CHARACTERS_COLOR_DEFAULT); }
		CustomCharacter_FormatMapColor(hex, rgb);
		return hex;
	}
	default: return NULL;
	}
}

// The minimap dot's colour as a square left of the value text, so it can be judged while choosing.
static inline void CharacterEdit_DrawColorSwatch(const struct NativeCharacterMetadata *entry, const char *value, int y, u32 *ot)
{
	enum { COLOR_SWATCH_GAP = 4 };
	if (value == NULL) { return; }
	char valueText[NATIVE_CHARACTER_TEXT_BYTES];
	ContentText_Copy(valueText, sizeof(valueText), value);
	const int size = data.font_charPixHeight[FONT_SMALL];
	const Color color = Character_RgbToColor(CharacterColor_Current(entry));
	RECT rect = {.x = (s16)(FULLSCREEN_MENU_VALUE_X - DecalFont_GetLineWidth(valueText, FONT_SMALL) - COLOR_SWATCH_GAP - size),
	             .y = (s16)y, .w = (s16)size, .h = (s16)size};
	CTR_Box_DrawSolidBox(&rect, &color, ot, &sdata->gGT->backBuffer->primMem);
}

static inline void CharacterEdit_DrawField(const struct NativeCharacterMetadata *entry, int field, bool enabled,
    const char *editing, int y, u32 *ot)
{
	static const int labels[] = {LNG_EXPANDED_TRACKS_NAME, LNG_EXPANDED_CHARACTERS_SHORT_NAME,
	    LNG_EXPANDED_TRACKS_AUTHOR, LNG_EXPANDED_CHARACTERS_BASE, LNG_EXPANDED_CHARACTERS_SKIN, LNG_EXPANDED_CHARACTERS_MASK,
	    LNG_EXPANDED_CHARACTERS_ENGINE, LNG_EXPANDED_CHARACTERS_WHEELS, LNG_EXPANDED_CHARACTERS_MAP_COLOR,
	    LNG_EXPANDED_CHARACTERS_MODELS, LNG_EXPANDED_CHARACTERS_ANIMATIONS, LNG_EXPANDED_CHARACTERS_VOICES};
	if (field < CHARACTER_MENU_NAME || field > CHARACTER_MENU_VOICES) { return; }
	FullScreenMenu_DrawRowLabelEnabled(LANG_GetString(labels[field - CHARACTER_MENU_NAME]), enabled, y, ot);
	if (editing != NULL)
	{
		char safe[NATIVE_CHARACTER_TEXT_BYTES];
		ContentText_Copy(safe, sizeof(safe), editing);
		FullScreenMenu_DrawEditableValue(safe, FULLSCREEN_MENU_CONTENT_W / 2, y, ot);
	}
	else
	{
		const char *value = CharacterEdit_Value(entry, field);
		if (value != NULL) { ContentMenu_DrawValue(value, y, ot); }
		if (field == CHARACTER_MENU_MAP_COLOR) { CharacterEdit_DrawColorSwatch(entry, value, y, ot); }
	}
}

static inline int CharacterEdit_BeginText(const struct NativeCharacterMetadata *entry, int field)
{
	return field >= CHARACTER_MENU_NAME && field <= CHARACTER_MENU_AUTHOR &&
	       ContentMenu_BeginTextEdit(CharacterEdit_Value(entry, field), NATIVE_CHARACTER_TEXT_BYTES);
}

static inline void CharacterEdit_SetText(struct NativeCharacterMetadata *entry, int field, const char *value)
{
	char *target = field == CHARACTER_MENU_NAME ? entry->name : field == CHARACTER_MENU_SHORT_NAME ? entry->shortName :
	               field == CHARACTER_MENU_AUTHOR ? entry->author : NULL;
	if (target != NULL) { snprintf(target, NATIVE_CHARACTER_TEXT_BYTES, "%s", value); }
}

// Steps a choice row of an edited copy; false for the other rows.
static inline bool CharacterEdit_Step(struct NativeCharacterMetadata *edited, int field, int direction)
{
	switch (field)
	{
	case CHARACTER_MENU_BASE:
	{
		int base = CustomCharacter_GetBaseID(edited->base);
		base = base < 0 ? 0 : (base + GAME_CHARACTER_COUNT + direction) % GAME_CHARACTER_COUNT;
		snprintf(edited->base, sizeof(edited->base), "%s", CustomCharacter_RetailName(base));
		return true;
	}
	case CHARACTER_MENU_MASK:
		snprintf(edited->mask, sizeof(edited->mask), "%s", CustomCharacter_MaskName(!CustomCharacter_UsesAku(edited)));
		return true;
	case CHARACTER_MENU_ENGINE:
	{
		int engine = (CustomCharacter_GetEngine(edited) + NUM_CLASSES + direction) % NUM_CLASSES;
		snprintf(edited->engine, sizeof(edited->engine), "%s", CustomCharacter_EngineName(engine));
		return true;
	}
	case CHARACTER_MENU_WHEELS:
		snprintf(edited->wheels, sizeof(edited->wheels), "%s", CustomCharacter_WheelsName(!CustomCharacter_HasWheels(edited)));
		return true;
	default: return false;
	}
}

#endif
