#include <common.h>

b16 boolSaveCupProgress CTR_PSX_MATCH_SECTION(".sbss.boolSaveCupProgress") = 0;
s16 stringIndexSaveCupProgress CTR_PSX_MATCH_SECTION(".sbss.stringIndexSaveCupProgress") = 0;
s16 CupCompletion_curr[4] CTR_PSX_MATCH_SECTION(".data.CupCompletion_curr") = {0xc, 0x10, 0x14, 0};
s16 CupCompletion_prev[4] CTR_PSX_MATCH_SECTION(".data.CupCompletion_prev") = {0x18, 0x1c, 0x20, 0};
s16 UnlockBattleMap[4] CTR_PSX_MATCH_SECTION(".data.UnlockBattleMap") = {2, 3, 4, 0};
// NOTE(aalhendi): TakeCupProgress accesses ptrDesiredMenu via $gp in retail.
extern struct RectMenu *ptrDesiredMenu CTR_PSX_MATCH_SECTION(".sbss");

void TakeCupProgress_Activate(s16 stringIndex)
{
	// string index to print
	stringIndexSaveCupProgress = stringIndex;

	// Draw the menu
	// for "Save Game", "yes / no"
	RECTMENU_Show(&data.menuSaveGame);
}


void TakeCupProgress_MenuProc(struct RectMenu *menu)
{
	if (menu->funcState == RECTMENU_FUNC_STATE_UPDATE)
	{
		s16 stringIndex = stringIndexSaveCupProgress;
		if (stringIndex != 0)
		{
			DecalFont_DrawMultiLine(lngStrings[stringIndex], 0x100, 0x3c, 0x1cc, FONT_BIG, (s16)JUSTIFY_CENTER);
		}
		return;
	}

	switch (menu->rowSelected)
	{
	case -1:
	case 1:
	{
		RECTMENU_Hide(menu);
		break;
	}
	case 0:
	{
		boolSaveCupProgress = 1;
		SelectProfile_ToggleMode(SELECT_PROFILE_MODE_SLOT_SAVE);
		ptrDesiredMenu = &data.menuWarning2;
		break;
	}
	}
}
