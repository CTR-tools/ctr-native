#ifndef CTR_MM_CHARACTER_COLOR_C
#define CTR_MM_CHARACTER_COLOR_C
#include <common.h>
#include <custom-characters/character_color_menu.h>
#include <game/custom-characters/character_policy.h>
#include <platform/text/native_text_edit.h>
#include "MM_ContentMenu.c"

enum
{
	CHARACTER_COLOR_CHANNEL_MAX = 255,
	CHARACTER_COLOR_FINE_STEP = 1,
	CHARACTER_COLOR_COARSE_STEP = 10,
	CHARACTER_COLOR_HOLD_DELAY_FRAMES = 15,
	CHARACTER_COLOR_BITS_PER_CHANNEL = 8,
	CHARACTER_COLOR_BAR_WIDTH = 96,
	CHARACTER_COLOR_BAR_HEIGHT = 6,
	CHARACTER_COLOR_BAR_GAP = 8,
	CHARACTER_COLOR_BAR_VALUE_WIDTH = 28,
	CHARACTER_COLOR_BAR_EMPTY = 0x303030,
	CHARACTER_COLOR_PALETTE_OFFSET = 5,
	CHARACTER_COLOR_SWATCH_MARGIN = 8,
	CHARACTER_COLOR_SWATCH_OFFSET_Y = 4,
};

static u32 CharacterColor_Rgb(const struct CharacterColorMenu *menu)
{
	u32 rgb = 0;
	for (int i = 0; i < CHARACTER_COLOR_MENU_CHANNELS; i++)
	{
		rgb = rgb << CHARACTER_COLOR_BITS_PER_CHANNEL | (u32)menu->channel[i];
	}
	return rgb;
}

static void CharacterColor_SetRgb(struct CharacterColorMenu *menu, u32 rgb)
{
	for (int i = CHARACTER_COLOR_MENU_CHANNELS - 1; i >= 0; i--)
	{
		menu->channel[i] = (int)(rgb & CHARACTER_COLOR_CHANNEL_MAX);
		rgb >>= CHARACTER_COLOR_BITS_PER_CHANNEL;
	}
}

// The colour the dot has now: the entry's own, else its base character's.
static u32 CharacterColor_Current(const struct NativeCharacterMetadata *entry)
{
	u32 rgb;
	if (CustomCharacter_GetMapColor(entry, &rgb)) { return rgb; }
	const int base = CustomCharacter_GetBaseID(entry->base);
	if (base < 0) { return 0; }
	return Character_ColorToRgb(ColorCode_Load(&data.ptrColor[base + CHARACTER_COLOR_PALETTE_OFFSET][0]));
}

void MM_CharacterColor_Open(struct CharacterColorMenu *menu, const struct NativeCharacterMetadata *entry)
{
	*menu = (struct CharacterColorMenu){0};
	CharacterColor_SetRgb(menu, CharacterColor_Current(entry));
}

void MM_CharacterColor_Close(struct CharacterColorMenu *menu)
{
	if (menu->editing) { NativeTextEdit_Close(); }
	menu->editing = 0;
}

// A tap steps at once; a button held past the delay repeats at the options menu's pace.
static bool CharacterColor_StepDue(const struct CharacterColorMenu *menu, u32 tapped, u32 held, u32 button)
{
	if ((tapped & button) != 0) { return true; }
	return (held & button) != 0 && menu->holdFrames > CHARACTER_COLOR_HOLD_DELAY_FRAMES &&
	       sdata->frameCounter % FULLSCREEN_MENU_STEP_REPEAT_FRAMES == 0;
}

static void CharacterColor_UpdateSlider(struct CharacterColorMenu *menu, u32 tapped, u32 held)
{
	static const struct
	{
		u32 button;
		int direction;
		int step;
	} steps[] = {{BTN_LEFT, -1, CHARACTER_COLOR_FINE_STEP}, {BTN_RIGHT, 1, CHARACTER_COLOR_FINE_STEP},
	             {BTN_L1, -1, CHARACTER_COLOR_COARSE_STEP}, {BTN_R1, 1, CHARACTER_COLOR_COARSE_STEP}};
	bool anyHeld = false;
	for (size_t i = 0; i < len(steps); i++)
	{
		anyHeld = anyHeld || (held & steps[i].button) != 0;
	}
	menu->holdFrames = anyHeld ? menu->holdFrames + 1 : 0;
	for (size_t i = 0; i < len(steps); i++)
	{
		if (CharacterColor_StepDue(menu, tapped, held, steps[i].button) &&
		    FullScreenMenu_OptionStep(&menu->channel[menu->row], steps[i].direction, 0, CHARACTER_COLOR_CHANNEL_MAX, steps[i].step))
		{
			menu->changed = true;
		}
	}
}

static void CharacterColor_FinishEditing(struct CharacterColorMenu *menu)
{
	enum NativeTextEditResult result = NativeTextEdit_Result();
	if (result == NATIVE_TEXT_EDIT_ACTIVE) { return; }
	u32 rgb;
	if (result == NATIVE_TEXT_EDIT_ACCEPTED && CustomCharacter_ParseMapColor(NativeTextEdit_Value(), &rgb))
	{
		CharacterColor_SetRgb(menu, rgb);
		menu->changed = true;
	}
	else if (result == NATIVE_TEXT_EDIT_ACCEPTED) { OtherFX_Play(2, 1); }
	MM_CharacterColor_Close(menu);
}

static void CharacterColor_BeginEditing(struct CharacterColorMenu *menu)
{
	static char hex[CUSTOM_CHARACTER_MAP_COLOR_BYTES];
	CustomCharacter_FormatMapColor(hex, CharacterColor_Rgb(menu));
	menu->editing = NativeTextEdit_BeginForGame(hex, sizeof(hex));
	if (menu->editing) { NativeTextEdit_LimitCharacters(CUSTOM_CHARACTER_MAP_COLOR_DIGITS); }
}

// Leaves the page, keeping a colour that was changed or going back to the base's.
static int CharacterColor_Leave(struct CharacterColorMenu *menu, const struct NativeCharacterMetadata *entry,
    const struct CharacterColorMenuSave *save, bool reset)
{
	char hex[CUSTOM_CHARACTER_MAP_COLOR_BYTES] = "";
	if (menu->changed && !reset) { CustomCharacter_FormatMapColor(hex, CharacterColor_Rgb(menu)); }
	if ((menu->changed || reset) && !save->color(entry, hex)) { OtherFX_Play(2, 1); }
	MM_CharacterColor_Close(menu);
	return 0;
}

int MM_CharacterColor_Update(struct CharacterColorMenu *menu, const struct NativeCharacterMetadata *entry,
    uint32_t buttons, const struct CharacterColorMenuSave *save)
{
	if (entry == NULL)
	{
		MM_CharacterColor_Close(menu);
		return 0;
	}
	if (menu->editing)
	{
		CharacterColor_FinishEditing(menu);
		return 1;
	}
	struct FullScreenMenu_Scroll scroll = {0};
	FullScreenMenu_NavTapped(buttons, &scroll, &menu->row, CHARACTER_COLOR_MENU_ROWS);
	if (FullScreenMenu_Back(buttons)) { return CharacterColor_Leave(menu, entry, save, false); }
	const bool confirm = FullScreenMenu_Confirm(buttons);
	if (menu->row < CHARACTER_COLOR_MENU_CHANNELS)
	{
		CharacterColor_UpdateSlider(menu, buttons, (u32)sdata->gGamepads->gamepad[0].buttonsHeldCurrFrame);
	}
	else if (menu->row == CHARACTER_COLOR_MENU_HEX && confirm) { CharacterColor_BeginEditing(menu); }
	else if (menu->row == CHARACTER_COLOR_MENU_RESET && confirm) { return CharacterColor_Leave(menu, entry, save, true); }
	return 1;
}

// A slider as a bar split at its value, so the two halves never overlap.
static void CharacterColor_DrawBar(int value, u32 fillColor, int y, uint32_t *ot)
{
	struct PrimMem *primMem = &sdata->gGT->backBuffer->primMem;
	const int left = FULLSCREEN_MENU_VALUE_X - CHARACTER_COLOR_BAR_VALUE_WIDTH - CHARACTER_COLOR_BAR_GAP - CHARACTER_COLOR_BAR_WIDTH;
	const int filled = value * CHARACTER_COLOR_BAR_WIDTH / CHARACTER_COLOR_CHANNEL_MAX;
	const int top = y + (data.font_charPixHeight[FONT_SMALL] - CHARACTER_COLOR_BAR_HEIGHT) / 2;
	RECT fill = {.x = (s16)left, .y = (s16)top, .w = (s16)filled, .h = CHARACTER_COLOR_BAR_HEIGHT};
	RECT rest = {.x = (s16)(left + filled), .y = (s16)top, .w = (s16)(CHARACTER_COLOR_BAR_WIDTH - filled), .h = CHARACTER_COLOR_BAR_HEIGHT};
	const Color fillRgb = Character_RgbToColor(fillColor);
	const Color restRgb = Character_RgbToColor(CHARACTER_COLOR_BAR_EMPTY);
	if (fill.w > 0) { CTR_Box_DrawSolidBox(&fill, &fillRgb, ot, primMem); }
	if (rest.w > 0) { CTR_Box_DrawSolidBox(&rest, &restRgb, ot, primMem); }
}

static void CharacterColor_DrawRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	const struct CharacterColorMenu *menu = context;
	static const int labels[CHARACTER_COLOR_MENU_ROWS] = {LNG_EXPANDED_CHARACTERS_COLOR_RED, LNG_EXPANDED_CHARACTERS_COLOR_GREEN,
	    LNG_EXPANDED_CHARACTERS_COLOR_BLUE, LNG_EXPANDED_CHARACTERS_COLOR_HEX, LNG_EXPANDED_RESTORE_DEFAULTS};
	ContentMenu_DrawLabel(LANG_GetString(labels[row]), true, y, ot);
	if (row < CHARACTER_COLOR_MENU_CHANNELS)
	{
		char value[8];
		snprintf(value, sizeof(value), "%d", menu->channel[row]);
		FullScreenMenu_DrawValueText(value, y, ot);
		const int shift = CHARACTER_COLOR_BITS_PER_CHANNEL * (CHARACTER_COLOR_MENU_CHANNELS - 1 - row);
		CharacterColor_DrawBar(menu->channel[row], (u32)CHARACTER_COLOR_CHANNEL_MAX << shift, y, ot);
	}
	else if (row == CHARACTER_COLOR_MENU_HEX)
	{
		char hex[CUSTOM_CHARACTER_MAP_COLOR_BYTES];
		CustomCharacter_FormatMapColor(hex, CharacterColor_Rgb(menu));
		if (selected && menu->editing) { FullScreenMenu_DrawEditableValue(NativeTextEdit_Value(), FULLSCREEN_MENU_CONTENT_W / 2, y, ot); }
		else { FullScreenMenu_DrawValueText(hex, y, ot); }
	}
}

void MM_CharacterColor_Draw(const struct CharacterColorMenu *menu, struct GameTracker *gGT, uint32_t *ot)
{
	if (menu->editing) { FullScreenMenu_DrawPrompt(LANG_GetString(LNG_EXPANDED_TRACKS_EDIT_PROMPT), ot); }
	FullScreenMenu_DrawFrameEdges(CHARACTER_COLOR_MENU_ROWS, ot);
	// The colour takes the portrait's place beside the title.
	const Color color = Character_RgbToColor(CharacterColor_Rgb(menu));
	RECT swatch = {.x = (s16)(FULLSCREEN_MENU_CONTENT_X + FULLSCREEN_MENU_CONTENT_W - NATIVE_CHARACTER_ICON_WIDTH - CHARACTER_COLOR_SWATCH_MARGIN),
	               .y = (s16)(FullScreenMenu_TitleY(CHARACTER_COLOR_MENU_ROWS) - CHARACTER_COLOR_SWATCH_OFFSET_Y),
	               .w = NATIVE_CHARACTER_ICON_WIDTH, .h = NATIVE_CHARACTER_ICON_HEIGHT};
	CTR_Box_DrawSolidBox(&swatch, &color, ot, &gGT->backBuffer->primMem);
	const struct FullScreenMenu_Scroll top = {0};
	FullScreenMenu_DrawScreen(LANG_GetString(LNG_EXPANDED_CHARACTERS_MAP_COLOR), 0, &top, CHARACTER_COLOR_MENU_ROWS, menu->row,
	                          CharacterColor_DrawRow, menu, gGT, ot);
}
#endif
