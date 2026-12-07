#include <common.h>

u32 g_colors[NUM_COLORS][4] CTR_PSX_MATCH_SECTION(".data.g_colors") = {
    {0xC8FF, 0xC8FF, 0xFF, 0xFF},             // ORANGE
    {0xFFC8C8, 0xFFC8C8, 0xE1A0A0, 0xE1A0A0}, // PERIWINKLE
    {0xC880, 0xC880, 0x80, 0x80},             // ORANGE_DARKENED
    {0xFF, 0xFF, 0x80, 0x80},                 // RED
    {0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF}, // WHITE

#define ALL4(x) {x, x, x, x}
    ALL4(0xF56600), // CRASH_BLUE
    ALL4(0xF6),     // CORTEX_RED
    ALL4(0xDC5B),   // TINY_GREEN
    ALL4(0xF500F5), // COCO_MAGENTA
    ALL4(0xFF00A9), // N_GIN_PURPLE
    ALL4(0xCCAA),   // DINGODILE_OLIVE
    ALL4(0xE6E600), // POLAR_CYAN
    ALL4(0xFF0055), // PURA_VIOLET
    ALL4(0x806040), // PINSTRIPE_PALE_DARK_BLUE
    ALL4(0xD3E6),   // PAPU_YELLOW
    ALL4(0x7FFF),   // ROO_ORANGE
    ALL4(0x4797CC), // JOE_COLOR
    ALL4(0xFFBF40), // TROPY_LIGHT_BLUE
    ALL4(0xFFFFFF), // PENTA_WHITE
    ALL4(0x808080), // FAKE_CRASH_GRAY
    ALL4(0x50E680), // OXIDE_LIGHT_GREEN

    {0, 0, 0, 0},                             // BLACK
    {0x404040, 0xFFFFFF, 0xFFFFFF, 0x404040}, // SILVER
    {0x808080, 0x808080, 0x808080, 0x808080}, // GRAY

    ALL4(0xFF4800), // PLAYER_BLUE
    ALL4(0x7F4),    // PLAYER_RED
    ALL4(0xAA00),   // PLAYER_GREEN
    ALL4(0xBCFF),   // PLAYER_YELLOW

    {0xC0, 0xC0, 0x80, 0x80},                 // DARK_RED
    {0x88FF88, 0x88FF88, 0x208120, 0x208120}, // LIGHT_GREEN
    {0x28CF28, 0x28CF28, 0x4100, 0x4100},     // FORREST_GREEN
    {0x28CF28, 0x28CF28, 0x4100, 0x4100},     // CREDITS_FADE (dynamic)

    {0xFFD207, 0xFFD207, 0xFF6200, 0xFF6200}, // BLUE
    {0xEE6D, 0xEE6D, 0x8E09, 0x8E09},         // LIME_GREEN
    {0x40FF, 0x40FF, 0xC0, 0xC0},             // ORANGE_RED
};
u32 *g_ptrColor[NUM_COLORS] CTR_PSX_MATCH_SECTION(".data.g_ptrColor") = {
    &g_colors[ORANGE][0],
    &g_colors[PERIWINKLE][0],
    &g_colors[ORANGE_DARKENED][0],
    &g_colors[RED][0],
    &g_colors[WHITE][0],
    &g_colors[CRASH_BLUE][0],
    &g_colors[CORTEX_RED][0],
    &g_colors[TINY_GREEN][0],
    &g_colors[COCO_MAGENTA][0],
    &g_colors[N_GIN_PURPLE][0],
    &g_colors[DINGODILE_OLIVE][0],
    &g_colors[POLAR_CYAN][0],
    &g_colors[PURA_VIOLET][0],
    &g_colors[PINSTRIPE_PALE_DARK_BLUE][0],
    &g_colors[PAPU_YELLOW][0],
    &g_colors[ROO_ORANGE][0],
    &g_colors[JOE_COLOR][0],
    &g_colors[TROPY_LIGHT_BLUE][0],
    &g_colors[PENTA_WHITE][0],
    &g_colors[FAKE_CRASH_GRAY][0],
    &g_colors[OXIDE_LIGHT_GREEN][0],
    &g_colors[BLACK][0],
    &g_colors[SILVER][0],
    &g_colors[GRAY][0],
    &g_colors[PLAYER_BLUE][0],
    &g_colors[PLAYER_RED][0],
    &g_colors[PLAYER_GREEN][0],
    &g_colors[PLAYER_YELLOW][0],
    &g_colors[DARK_RED][0],
    &g_colors[LIGHT_GREEN][0],
    &g_colors[FOREST_GREEN][0],
    &g_colors[CREDITS_FADE][0],

    &g_colors[BLUE][0],
    &g_colors[LIME_GREEN][0],
    &g_colors[ORANGE_RED][0],
};
s16 font_IconGroupID[FONT_NUM] CTR_PSX_MATCH_SECTION(".data.font_IconGroupID") = {
    0, // DEBUG (removed)
    4, // BIG
    5, // SMALL
    4, // CREDITS
};
s16 font_charPixWidth[FONT_NUM] CTR_PSX_MATCH_SECTION(".data.font_charPixWidth") = {
    0,  // DEBUG (removed)
    17, // BIG
    13, // SMALL
    14, // CREDITS
};
s16 font_charPixHeight[FONT_NUM] CTR_PSX_MATCH_SECTION(".data.font_charPixHeight") = {
    0,  // DEBUG (removed)
    17, // BIG
    8,  // SMALL
    17, // CREDITS
};
s16 font_puncPixWidth[FONT_NUM] CTR_PSX_MATCH_SECTION(".data.font_puncPixWidth") = {
    0,  // DEBUG (removed)
    11, // BIG
    7,  // SMALL
    11, // CREDITS
};
u8 font_characterIconID[0xE0] CTR_PSX_MATCH_SECTION(".data.font_characterIconID") = {
    0x25, // !
    0xFF, // "
    0xFF, // #
    0xFF, // $
    0x2B, // %
    0xFF, // &
    0x24, // '
    0xFF, // (
    0xFF, // )
    0x34, // * (cross)
    0x2D, // +
    0x27, // ,
    0x2A, // -
    0x2C, // .
    0x30, // /

	// '0' to '9'
    0,
    1,
    2,
    3,
    4,
    5,
    6,
    7,
    8,
    9,

    0x26, // :
    0xFF, // ;
    0x28, // <
    0x29, // =
    0x2A, // >
    0x2E, // ?
    0x33, // @ (circle)

	// lowercase 'A' to 'Z'
    0x0A,
    0x0B,
    0x0C,
    0x0D,
    0x0E,
    0x0F,
    0x10,
    0x11,
    0x12,
    0x13,
    0x14,
    0x15,
    0x16,
    0x17,
    0x18,
    0x19,
    0x1A,
    0x1B,
    0x1C,
    0x1D,
    0x1E,
    0x1F,
    0x20,
    0x21,
    0x22,
    0x23,

    0x35, // [ (square)
    0xFF, // slash
    0xFF, // ]
    0x36, // ^ (triangle)
    0x2F, // _
    0xFF, // `

	// lowercase 'a' to 'z'
    0x0A,
    0x0B,
    0x0C,
    0x0D,
    0x0E,
    0x0F,
    0x10,
    0x11,
    0x12,
    0x13,
    0x14,
    0x15,
    0x16,
    0x17,
    0x18,
    0x19,
    0x1A,
    0x1B,
    0x1C,
    0x1D,
    0x1E,
    0x1F,
    0x20,
    0x21,
    0x22,
    0x23,

    0xFF, // {
    0xFF, // |
    0xFF, // }
    0xFF, // ~
    0xFF, // DEL


	// reserved kana character slots
    0x80,
    0x81,
    0x82,
    0x83,
    0x84,
    0x85,
    0x86,
    0x87,
    0x88,
    0x89,
    0x8A,
    0x8B,
    0x8C,
    0x8D,
    0x8E,
    0x8F,
    0x90,
    0x91,
    0x92,
    0x93,
    0x94,
    0x95,
    0x96,
    0x97,
    0x98,
    0x99,
    0x9A,
    0x9B,
    0x9C,
    0x9D,
    0x9E,
    0x9F,
    0xA0,
    0xA1,
    0xA2,
    0xA3,
    0xA4,
    0xA5,
    0xA6,
    0xA7,
    0xA8,
    0xA9,
    0xAA,
    0xAB,
    0xAC,
    0xAD,
    0xAE,
    0xAF,
    0xB0,
    0xB1,
    0xB2,
    0xB3,
    0xB4,
    0xB5,
    0xB6,
    0xEE,
    0xEF,
    0xF0,
    0xF1,
    0xF2,
    0xF3,
    0xF4,
    0xF5,
    0xFF,
    0xB7,
    0xB8,
    0xB9,
    0xBA,
    0xBB,
    0xBC,
    0xBD,
    0xBE,
    0xBF,
    0xC0,
    0xC1,
    0xC2,
    0xC3,
    0xC4,
    0xC5,
    0xC6,
    0xC7,
    0xC8,
    0xC9,
    0xCA,
    0xCB,
    0xCC,
    0xCD,
    0xCE,
    0xCF,
    0xD0,
    0xD1,
    0xD2,
    0xD3,
    0xD4,
    0xD5,
    0xD6,
    0xD7,
    0xD8,
    0xD9,
    0xDA,
    0xDB,
    0xDC,
    0xDD,
    0xDE,
    0xDF,
    0xE0,
    0xE1,
    0xE2,
    0xE3,
    0xE4,
    0xE5,
    0xE6,
    0xE7,
    0xE8,
    0xE9,
    0xEA,
    0xEB,
    0xEC,
    0xED,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,

};
s16 font_buttonScale[FONT_NUM] CTR_PSX_MATCH_SECTION(".data.font_buttonScale") = {
    0,      // DEBUG (removed)
    0x1000, // BIG
    0x1000, // SMALL
    0,      // CREDITS
};
s16 font_buttonPixWidth[FONT_NUM] CTR_PSX_MATCH_SECTION(".data.font_buttonPixWidth") = {
    0,    // DEBUG (removed)
    0x10, // BIG
    0x2,  // SMALL
    0,    // CREDITS
};
s16 font_buttonPixHeight[FONT_NUM] CTR_PSX_MATCH_SECTION(".data.font_buttonPixHeight") = {
    0,  // DEBUG (removed)
    0,  // BIG
    -1, // SMALL
    0,  // CREDITS
};
char font_indentIconID[FONT_NUM * 2] CTR_PSX_MATCH_SECTION(".data.font_indentIconID") = {
    0,
    0, // DEBUG (removed)
    0xF4,
    0xF3, // BIG
    0xF4,
    0xF3, // SMALL
    0xF4,
    0xF3, // CREDITS
};
s16 font_indentPixDimensions[FONT_NUM * 2] CTR_PSX_MATCH_SECTION(".data.font_indentPixDimensions") = {
    0,
    0, // DEBUG (removed)
    3,
    -3, // BIG
    2,
    -2, // SMALL
    3,
    -3, // CREDITS
};

#define FONT_ICON_GROUP        font_IconGroupID
#define FONT_CHAR_WIDTH        font_charPixWidth
#define FONT_CHAR_HEIGHT       font_charPixHeight
#define FONT_PUNCT_WIDTH       font_puncPixWidth
#define FONT_CHARACTER_ICONS   font_characterIconID
#define FONT_BUTTON_SCALE      font_buttonScale
#define FONT_BUTTON_WIDTH      font_buttonPixWidth
#define FONT_BUTTON_HEIGHT     font_buttonPixHeight
#define FONT_INDENT_ICONS      font_indentIconID
#define FONT_INDENT_DIMENSIONS font_indentPixDimensions
#define FONT_COLORS            g_ptrColor

#ifndef FONT_DRAW_POLY_GT4
#define FONT_DRAW_POLY_GT4(icon, x, y, primMem, ot, c0, c1, c2, c3, transparency, scale)                                                                \
	DecalHUD_DrawPolyGT4((icon), (x), (y), (primMem), (ot), ColorCode_Load(&(c0)), ColorCode_Load(&(c1)), ColorCode_Load(&(c2)), ColorCode_Load(&(c3)), \
	                     (transparency), (scale))
#endif

s32 DecalFont_GetLineWidthStrlen(char *str, s16 len, s16 fontType)
{
	s16 width = 0;
	while (*str != 0 && len != 0)
	{
		u8 c = *str;
		if (c == '@' || c == '[' || c == '^' || c == '*')
		{
			// NOTE(aalhendi): @, [, ^ and * encode circle, square, triangle and cross.
			width += FONT_CHAR_WIDTH[fontType] + FONT_BUTTON_WIDTH[fontType];
		}
		else if (c == ':' || c == '.')
		{
			width += FONT_PUNCT_WIDTH[fontType];
		}
		else if (c > 2)
		{
			width += FONT_CHAR_WIDTH[fontType];
		}
		str++;
		len--;
	}
	return width;
}


s32 DecalFont_GetLineWidth(char *str, s16 fontType)
{
	return (s16)DecalFont_GetLineWidthStrlen(str, -1, fontType);
}


void DecalFont_DrawLineStrlen(char *str, s16 len, s16 posX, s16 posY, s16 fontType, s16 flags)
{
	s16 x = posX;
	u8 *character;

	if (flags & JUSTIFY_CENTER)
	{
		x = posX - ((s16)DecalFont_GetLineWidthStrlen(str, len, fontType) >> 1);
	}
	else if (flags & JUSTIFY_RIGHT)
	{
		x = posX - DecalFont_GetLineWidthStrlen(str, len, fontType);
	}

	flags &= 0xfff;
	for (character = (u8 *)str; *character != 0 && len != 0; character++, len--)
	{
		s16 extraX = 0;
		u16 iconID = 0xff;
		s16 extraY = 0;
		s16 iconGroupID = FONT_ICON_GROUP[fontType];
		Color *colors = (Color *)FONT_COLORS[flags];
		s16 charWidth = FONT_CHAR_WIDTH[fontType];
		s16 iconScale = FP(1.0);
		s32 rawCode = *character;
		// NOTE(aalhendi): Keep the raw byte separate from the classifier's retail scratch register.
		register s32 c CTR_PSX_REGISTER("$3") = rawCode;

		if (c == ':' || c == '.')
		{
			charWidth = FONT_PUNCT_WIDTH[fontType];
		}
		else if (c == '@' || c == '[' || c == '^' || c == '*')
		{
			// NOTE(aalhendi): Button glyphs have their own scale, baseline and neutral palette.
			iconScale = FONT_BUTTON_SCALE[fontType];
			extraY = FONT_BUTTON_HEIGHT[fontType];
			charWidth = FONT_CHAR_WIDTH[fontType] + FONT_BUTTON_WIDTH[fontType];
			colors = (Color *)FONT_COLORS[GRAY];
		}

		c = rawCode;
		if (c < 3)
		{
			// NOTE(aalhendi): Bytes 1 and 2 select zero-advance accent placeholders.
			s32 indentBase = fontType * 2 - 1;
			s16 *dimensions = FONT_INDENT_DIMENSIONS + fontType * 2;
			iconID = (u8)FONT_INDENT_ICONS[c + indentBase];
			extraX = dimensions[0];
			extraY = dimensions[1];
			charWidth = 0;
		}
		else if ((u32)(c - 0x21) < 0xdf && iconID == 0xff)
		{
			iconID = FONT_CHARACTER_ICONS[c - 0x21];
		}

		if (iconID != 0xff)
		{
			struct GameTracker *gGT;
			struct IconGroup *group;
			if (iconID > 0x7f)
			{
				// NOTE(aalhendi): High IDs select the reserved kana groups, not the normal font atlas.
				s16 kanaGroup;
				iconID -= 0x80;
				kanaGroup = 15;
				if (iconGroupID == 4)
				{
					kanaGroup = 14;
				}
				iconGroupID = kanaGroup;
			}
			gGT = GAME_TRACKER;
			group = gGT->iconGroup[iconGroupID];
#ifdef CTR_NATIVE
			// NOTE(aalhendi): Native can boot before every retail icon group is loaded.
			if (group != NULL)
#endif
			{
				if (iconID < group->numIcons)
				{
					struct Icon **icons = ICONGROUP_GETICONS(group);
					FONT_DRAW_POLY_GT4(icons[iconID], x + extraX, posY + extraY, &gGT->backBuffer->primMem, gGT->pushBuffer_UI.ptrOT, colors[0], colors[1],
					                   colors[2], colors[3], 0, iconScale);
				}
			}
		}
		x += charWidth;
	}
}


void DecalFont_DrawLine(char *str, s16 posX, s16 posY, s16 fontType, s16 flags)
{
	DecalFont_DrawLineStrlen(str, -1, (s16)posX, (s16)posY, fontType, (s16)flags);
}


void DecalFont_DrawLineOT(char *str, s16 posX, s16 posY, s16 fontType, s16 flags, u32 *ot)
{
	struct GameTracker *gGT;
	u32 *backupOT;

	gGT = GAME_TRACKER;

	backupOT = gGT->pushBuffer_UI.ptrOT;
	gGT->pushBuffer_UI.ptrOT = ot;

	DecalFont_DrawLine(str, (s16)posX, (s16)posY, fontType, (s16)flags);

	// NOTE(aalhendi): Reload the tracker after drawing before restoring its UI table.
	GAME_TRACKER->pushBuffer_UI.ptrOT = backupOT;
}


s32 DecalFont_DrawMultiLineStrlen(char *str, s16 len, s16 posX, s16 posY, s16 maxPixLen, s16 fontType, s16 flags)
{
	s16 totalHeight = 0;
	char *cursor;
	char *lineStart;
	s16 remainingAtBreak;
	s16 lineWidth;

	do
	{
		cursor = str;
		remainingAtBreak = len;
		lineStart = str;
		// NOTE(aalhendi): CTR uses carriage returns for explicit line breaks.
		if (*str != '\r')
		{
			while (1)
			{
				if (*cursor == ' ' && len != 0)
				{
					cursor++;
					len--;
				}
				if (*cursor == 0 || len == 0)
				{
					break;
				}
				if (*cursor != ' ' && *cursor != '\r')
				{
					// NOTE(aalhendi): The word scanner keeps its own terminators and
					// short budget snapshot to retain the retail loop layout.
					s32 wordSpace = ' ';
					s32 wordReturn = '\r';
					while (1)
					{
						s16 remaining = len;
						if (remaining == 0)
						{
							break;
						}
						cursor++;
						len--;
						if (*cursor == 0 || *cursor == wordSpace || *cursor == wordReturn)
						{
							break;
						}
					}
				}
				lineWidth = DecalFont_GetLineWidthStrlen(lineStart, (s16)(cursor - lineStart), fontType);
				if (maxPixLen <= lineWidth)
				{
					break;
				}
				// NOTE(aalhendi): Accept only complete words that fit; retain their remaining byte budget.
				str = cursor;
				remainingAtBreak = len;
				if (*cursor == '\r')
				{
					break;
				}
			}
		}

		DecalFont_DrawLineStrlen(lineStart, (s16)(str - lineStart), posX, posY + totalHeight, fontType, flags);
		len = remainingAtBreak;
		totalHeight += FONT_CHAR_HEIGHT[fontType];
		if (*str == 0)
		{
			break;
		}
		if (len != 0)
		{
			str++;
			len--;
		}
		if (*str == 0 || len == 0)
		{
			break;
		}
	} while (1);
	return totalHeight;
}


s32 DecalFont_DrawMultiLine(char *str, s16 posX, s16 posY, s16 maxPixLen, s16 fontType, s16 flags)
{
	return (s16)DecalFont_DrawMultiLineStrlen(str, -1, (s16)posX, (s16)posY, (s16)maxPixLen, fontType, (s16)flags);
}
