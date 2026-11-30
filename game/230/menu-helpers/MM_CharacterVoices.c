#ifndef CTR_MM_CHARACTER_VOICES_C
#define CTR_MM_CHARACTER_VOICES_C
#include <common.h>
#include <custom-characters/character_voice_menu.h>
#include <game/custom-characters/character_policy.h>
#include <text/text_format.h>
#include "MM_ContentMenu.c"

enum { CHARACTER_VOICE_MENU_LABEL_BYTES = 64 };

// Voice rows in manifest order (NativeCharacterLibrary_VoiceKey): the two short
// voices, then the voice lines, numbered within their event.
static const struct
{
	short label;
	char number;
} CHARACTER_VOICE_ROWS[NATIVE_CHARACTER_SHORT_VOICES + NATIVE_CHARACTER_XA_VOICES] = {
    {LNG_EXPANDED_CHARACTERS_VOICE_BOOST, 0}, {LNG_EXPANDED_CHARACTERS_VOICE_HURT, 0},
    {LNG_EXPANDED_CHARACTERS_VOICE_BOOST, 1}, {LNG_EXPANDED_CHARACTERS_VOICE_BOOST, 2},
    {LNG_EXPANDED_CHARACTERS_VOICE_HURT, 1}, {LNG_EXPANDED_CHARACTERS_VOICE_HURT, 2},
    {LNG_EXPANDED_CHARACTERS_VOICE_SPIN, 1}, {LNG_EXPANDED_CHARACTERS_VOICE_SPIN, 2},
    {LNG_EXPANDED_CHARACTERS_VOICE_JUMP, 1}, {LNG_EXPANDED_CHARACTERS_VOICE_JUMP, 2},
    {LNG_EXPANDED_CHARACTERS_VOICE_TAUNT, 1}, {LNG_EXPANDED_CHARACTERS_VOICE_TAUNT, 2},
    {LNG_EXPANDED_CHARACTERS_VOICE_PROTECTED, 1}, {LNG_EXPANDED_CHARACTERS_VOICE_PROTECTED, 2},
    {LNG_EXPANDED_CHARACTERS_VOICE_OVERTAKE, 1}, {LNG_EXPANDED_CHARACTERS_VOICE_OVERTAKE, 2},
    {LNG_EXPANDED_CHARACTERS_VOICE_ATTACK, 1}, {LNG_EXPANDED_CHARACTERS_VOICE_ATTACK, 2},
    {LNG_EXPANDED_CHARACTERS_VOICE_OTHER, 1}, {LNG_EXPANDED_CHARACTERS_VOICE_OTHER, 2}, {LNG_EXPANDED_CHARACTERS_VOICE_OTHER, 3},
};

// Character-local index of a voice row; true for a voice line.
static bool CharacterVoices_Index(int row, int *index)
{
	*index = row - CHARACTER_VOICE_MENU_FIRST_VOICE;
	bool xa = *index >= NATIVE_CHARACTER_SHORT_VOICES;
	if (xa) { *index -= NATIVE_CHARACTER_SHORT_VOICES; }
	return xa;
}

static bool CharacterVoices_Present(const struct NativeCharacterMetadata *entry, int row)
{
	int index;
	bool xa = CharacterVoices_Index(row, &index);
	return NativeCharacterLibrary_VoicePath(entry, index, xa) != NULL;
}

static int CharacterVoices_PresentCount(const struct NativeCharacterMetadata *entry)
{
	int count = 0;
	for (int row = CHARACTER_VOICE_MENU_FIRST_VOICE; row < CHARACTER_VOICE_MENU_ROWS; row++)
	{
		count += CharacterVoices_Present(entry, row);
	}
	return count;
}

// The source shown and stepped: custom without any voice plays as its missing choice.
static int CharacterVoices_Source(const struct NativeCharacterMetadata *entry)
{
	if (entry->voices != NATIVE_CHARACTER_SOURCE_CUSTOM || CharacterVoices_PresentCount(entry) != 0) { return entry->voices; }
	return entry->muteMissingVoices ? NATIVE_CHARACTER_SOURCE_OFF : NATIVE_CHARACTER_SOURCE_FALLBACK;
}

// The missing choice matters only for a custom source with some voices but not all.
static bool CharacterVoices_MissingApplies(const struct NativeCharacterMetadata *entry)
{
	int present = CharacterVoices_PresentCount(entry);
	return CharacterVoices_Source(entry) == NATIVE_CHARACTER_SOURCE_CUSTOM && present > 0 &&
	       present < CHARACTER_VOICE_MENU_ROWS - CHARACTER_VOICE_MENU_FIRST_VOICE;
}

static enum CustomCharacterVoice CharacterVoices_Voice(const struct NativeCharacterMetadata *entry, int row)
{
	return CustomCharacter_VoiceChoice(entry->voices, entry->muteMissingVoices, CharacterVoices_Present(entry, row));
}

void MM_CharacterVoices_Open(struct CharacterVoiceMenu *menu)
{
	*menu = (struct CharacterVoiceMenu){0};
}

void MM_CharacterVoices_Close(struct CharacterVoiceMenu *menu)
{
	CDSYS_XAPauseForce();
	*menu = (struct CharacterVoiceMenu){0};
}

// Plays a voice as a race would, with the entry speaking for its base.
static void CharacterVoices_Play(const struct NativeCharacterMetadata *entry, int row)
{
	int baseID = CustomCharacter_GetBaseID(entry->base);
	if (baseID < 0) { return; }
	int index;
	bool xa = CharacterVoices_Index(row, &index);
	sdata->customCharacterVoicePreview = entry;
	CDSYS_XAPauseForce();
	if (!xa)
	{
		OtherFX_Play((u32)CustomCharacter_ShortVoiceSound(baseID, index), 0);
	}
	else
	{
		int xaID = CustomCharacter_XAVoiceID(baseID, index);
		if (xaID >= 0 && !CustomCharacter_XAVoiceMuted(CDSYS_XA_TYPE_GAME, xaID)) { CDSYS_XAPlay(CDSYS_XA_TYPE_GAME, xaID); }
	}
	sdata->customCharacterVoicePreview = NULL;
}

// Next source in direction, skipping custom when the package has no voice.
static int CharacterVoices_StepSource(const struct NativeCharacterMetadata *entry, int direction)
{
	int source = CharacterVoices_Source(entry);
	bool custom = CharacterVoices_PresentCount(entry) != 0;
	do
	{
		source = (source + NATIVE_CHARACTER_SOURCES + direction) % NATIVE_CHARACTER_SOURCES;
	} while (source == NATIVE_CHARACTER_SOURCE_CUSTOM && !custom);
	return source;
}

static int CharacterVoices_Save(const struct CharacterVoiceMenu *menu, const struct NativeCharacterMetadata *entry, int direction,
    const struct CharacterVoiceMenuSave *save)
{
	if (menu->row == CHARACTER_VOICE_MENU_SOURCE)
	{
		return save->voices(entry, CharacterVoices_StepSource(entry, direction), entry->muteMissingVoices, save->context);
	}
	return save->voices(entry, entry->voices, !entry->muteMissingVoices, save->context);
}

int MM_CharacterVoices_Update(struct CharacterVoiceMenu *menu, const struct NativeCharacterMetadata *entry,
    uint32_t buttons, const struct CharacterVoiceMenuSave *save)
{
	if (entry == NULL || FullScreenMenu_Back(buttons)) { MM_CharacterVoices_Close(menu); return 0; }
	struct FullScreenMenu_Scroll scroll = {menu->scroll};
	FullScreenMenu_NavTapped(buttons, &scroll, &menu->row, CHARACTER_VOICE_MENU_ROWS);
	menu->scroll = scroll.offset;
	bool confirm = FullScreenMenu_Confirm(buttons);
	if (menu->row >= CHARACTER_VOICE_MENU_FIRST_VOICE)
	{
		if (confirm) { CharacterVoices_Play(entry, menu->row); }
		return 1;
	}
	int direction = (buttons & BTN_LEFT) != 0 ? -1 : (buttons & BTN_RIGHT) != 0 || confirm ? 1 : 0;
	if (direction == 0 || (menu->row == CHARACTER_VOICE_MENU_MISSING && !CharacterVoices_MissingApplies(entry))) { return 1; }
	int ok = CharacterVoices_Save(menu, entry, direction, save);
	menu->message = ok ? NULL : LANG_GetString(LNG_EXPANDED_CHARACTERS_SAVE_FAILED);
	OtherFX_Play(ok ? 0 : 2, 1);
	return 1;
}

static const char *CharacterVoices_VoiceName(enum CustomCharacterVoice voice)
{
	static const int names[] = {[CUSTOM_CHARACTER_VOICE_RETAIL] = LNG_EXPANDED_CHARACTERS_FALLBACK,
	    [CUSTOM_CHARACTER_VOICE_CUSTOM] = LNG_EXPANDED_CHARACTERS_SOURCE_CUSTOM, [CUSTOM_CHARACTER_VOICE_MUTE] = LNG_EXPANDED_CHARACTERS_VOICE_MUTE};
	return LANG_GetString(names[voice]);
}

static void CharacterVoices_DrawVoiceRow(const struct NativeCharacterMetadata *entry, int row, int y, uint32_t *ot)
{
	int voice = row - CHARACTER_VOICE_MENU_FIRST_VOICE;
	char number[8], label[CHARACTER_VOICE_MENU_LABEL_BYTES];
	snprintf(number, sizeof(number), "%d", CHARACTER_VOICE_ROWS[voice].number);
	const struct TextFormatValue values[] = {{"voice", LANG_GetString(CHARACTER_VOICE_ROWS[voice].label)}, {"number", number}};
	int format = CHARACTER_VOICE_ROWS[voice].number != 0 ? LNG_EXPANDED_CHARACTERS_VOICE_LINE : LNG_EXPANDED_CHARACTERS_VOICE_SHORT;
	bool formatted = TextFormat_Apply(label, sizeof(label), LANG_GetString(format), values, len(values));
	FullScreenMenu_DrawRowLabel(formatted ? label : values[0].value, y, ot);
	// Voices the package lacks are grey, whatever plays instead.
	int color = CharacterVoices_Present(entry, row) ? WHITE : GRAY;
	FullScreenMenu_DrawValueTextColored(CharacterVoices_VoiceName(CharacterVoices_Voice(entry, row)), y, color, ot);
}

static void CharacterVoices_DrawRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	(void)selected;
	const struct NativeCharacterMetadata *entry = context;
	if (row >= CHARACTER_VOICE_MENU_FIRST_VOICE)
	{
		CharacterVoices_DrawVoiceRow(entry, row, y, ot);
		return;
	}
	if (row == CHARACTER_VOICE_MENU_SOURCE)
	{
		static const int sources[NATIVE_CHARACTER_SOURCES] = {LNG_EXPANDED_CHARACTERS_SOURCE_CUSTOM, LNG_EXPANDED_CHARACTERS_FALLBACK,
		    LNG_EXPANDED_CHARACTERS_VOICE_MUTE};
		ContentMenu_DrawLabel(LANG_GetString(LNG_EXPANDED_CHARACTERS_VOICE_SOURCE), true, y, ot);
		ContentMenu_DrawValue(LANG_GetString(sources[CharacterVoices_Source(entry)]), y, ot);
		return;
	}
	bool applies = CharacterVoices_MissingApplies(entry);
	ContentMenu_DrawLabel(LANG_GetString(LNG_EXPANDED_CHARACTERS_VOICE_MISSING), applies, y, ot);
	int missing = entry->muteMissingVoices ? LNG_EXPANDED_CHARACTERS_VOICE_MUTE : LNG_EXPANDED_CHARACTERS_FALLBACK;
	FullScreenMenu_DrawValueTextColored(LANG_GetString(missing), y, applies ? WHITE : GRAY, ot);
}

void MM_CharacterVoices_Draw(const struct CharacterVoiceMenu *menu, const struct NativeCharacterMetadata *entry,
    struct GameTracker *gGT, uint32_t *ot)
{
	if (menu->message != NULL) { FullScreenMenu_DrawPrompt(menu->message, ot); }
	const struct FullScreenMenu_Scroll scroll = {menu->scroll};
	FullScreenMenu_DrawScreen(LANG_GetString(LNG_EXPANDED_CHARACTERS_VOICES), 0, &scroll, CHARACTER_VOICE_MENU_ROWS,
	    menu->row, CharacterVoices_DrawRow, entry, gGT, ot);
}
#endif
