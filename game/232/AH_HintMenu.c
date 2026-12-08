#include <common.h>

struct RectMenu ah_menuHintMenu CTR_PSX_MATCH_SECTION(".data.ah_menuHintMenu") = {
    .stringIndexTitle = RECTMENU_STRING_NONE,
    .posX_curr = 0x100,
    .posY_curr = 0x6c,

    .unk1 = 0,

    .state = RECTMENU_STATE_SMALL_CALLBACK_CENTERED,
    .rows = 0,
    .funcPtr = AH_HintMenu_MenuProc,
    .drawStyle = 4,

    // rest of variables all default zero
};
static SVec2 ah_fiveArrowPos[3] CTR_PSX_MATCH_SECTION(".data.ah_fiveArrowPos") = {{0, -5}, {-0x18, 6}, {0x18, 6}};
static u32 ah_fiveArrowColors[6] CTR_PSX_MATCH_SECTION(".data.ah_fiveArrowColors") = {0xC8FF, 0xFF, 0xFF, 0x80c8ff, 0x80ff, 0x80ff};
static SVec3 ah_maskPos CTR_PSX_MATCH_SECTION(".data.ah_maskPos") = {-0xA0, -0xA, 0x100};
static SVec3 ah_maskRot CTR_PSX_MATCH_SECTION(".data.ah_maskRot") = {0, 0x180, 0};
static s16 ah_maskScale CTR_PSX_MATCH_SECTION(".data.ah_mask_scale") = 0x1000;
s16 ah_maskCooldown CTR_PSX_MATCH_SECTION(".data.ah_mask_scale") = 0;
s16 ah_hintMenuLngIndex[22] CTR_PSX_MATCH_SECTION(".data.ah_hintMenuLngIndex") = {0x17d, 0x17f, 0x181, 0x183, 0x185, 0x189, 0x19f, 0x187, 0x197, 0x199, 0x19b,
                                                                                  0x19d, 0x1a7, 0x1a9, 0x1ab, 0x1ad, 0x1af, 0x1b1, 0x1b3, 0x1b5, -1,    0};
b16 ah_hintMenu_boolViewHint CTR_PSX_MATCH_SECTION(".data.ah_hintMenu_boolViewHint") = 0;
s16 ah_hintMenu_scrollIndex CTR_PSX_MATCH_SECTION(".data.ah_hintMenu_scrollIndex") = 0;

#include "AH_UI.h"

void AH_HintMenu_FiveArrows(int posY, s16 rotation)
{
	{
		s16 i;
		for (i = 0; i < AH_HINTMENU_ARROW_COUNT; i++)
		{
			u32 *ptrColor = ah_fiveArrowColors;
			s32 x = (s16)(i * AH_HINTMENU_ARROW_SPACING + AH_HINTMENU_ARROW_START_X);
			s32 y = (s16)(posY + AH_HINTMENU_ARROW_Y_OFFSET);
			SVec2 *arrowPos = ah_fiveArrowPos;
			if ((frameCounter & 2) != 0)
			{
				ptrColor = (ah_fiveArrowColors + 3);
			}
			AH_Map_HubArrow(
			    // posX
			    x,

			    // posY
			    y,

			    arrowPos,

			    (char *)ptrColor, 0x800, (int)rotation);
		}
	}
}

void AH_HintMenu_MaskPosRot(void)
{
	struct Instance *mask;

	ConvertRotToMatrix(&instMaskHints3D->matrix, &ah_maskRot);
	mask = instMaskHints3D;

	// Set position
	mask->matrix.t[0] = ah_maskPos.x;
	mask->matrix.t[1] = ah_maskPos.y;
	mask->matrix.t[2] = ah_maskPos.z;

	// Apply the default mask model scale from D232.
	((struct MaskHint *)mask->thread->object)->scale = ah_maskScale;

	return;
}

void AH_HintMenu_MenuProc(struct RectMenu *inputMenu)
{
	struct RectMenu *menu = inputMenu;
	b16 shouldClose = false;
	s16 numHintsFound = 0;
	s16 visibleRows = AH_HINTMENU_VISIBLE_ROWS;
	s16 i;
	s16 rowCount;
	s32 scrollEnd;
	u8 hintsFound[AH_HINTMENU_HISTORY_CAPACITY];
	RECT box;
	register RECT *edgeRect CTR_PSX_REGISTER("$4");
	register s16 left CTR_PSX_REGISTER("$18");

	MainFreeze_SafeAdvDestroy();
	i = 0;
	UNLOCK_ADV_BIT(advProgress.rewards, ADV_REWARD_HINT_WELCOME_TO_ARENA);
	// The Exit row has no hint-table entry; resolve hint IDs only when needed.
	for (; ah_hintMenuLngIndex[i] >= 0; i++)
	{
		u32 *rewards = advProgress.rewards;
		s32 hintID = (ah_hintMenuLngIndex[i] - AH_HINTMENU_HINT_LNG_FIRST) / 2;
		s32 bitIndex = hintID + ADV_REWARD_FIRST_HINT;
		if (CHECK_ADV_BIT(rewards, bitIndex))
			hintsFound[numHintsFound++] = i;
	}
	rowCount = numHintsFound + 1;
	if (menu->rowSelected > numHintsFound)
		menu->rowSelected = numHintsFound;
	if (ah_hintMenu_scrollIndex > rowCount - AH_HINTMENU_VISIBLE_ROWS)
	{
		ah_hintMenu_scrollIndex = numHintsFound - AH_HINTMENU_SCROLL_MARGIN;
		if (ah_hintMenu_scrollIndex < 0)
			ah_hintMenu_scrollIndex = 0;
	}

	if (!ah_hintMenu_boolViewHint)
	{
		u32 tapP1 = buttonTapPerPlayer[0];
		char **title;
		s16 menuHeight;
		s16 totalHeight;
		if (tapP1 & AH_HINTMENU_INPUT_NAV)
		{
			if (tapP1 & BTN_UP)
			{
				if (menu->rowSelected > 0)
				{
					OtherFX_Play(0, 1);
					menu->rowSelected--;
				}
			}
			else if (tapP1 & BTN_DOWN)
			{
				if (menu->rowSelected < numHintsFound)
				{
					OtherFX_Play(0, 1);
					menu->rowSelected++;
				}
			}
			else if (tapP1 & AH_HINTMENU_INPUT_CONFIRM)
			{
				OtherFX_Play(1, 1);
				if (menu->rowSelected == numHintsFound)
					shouldClose = true;
				else if (!AH_LOAD_IN_PROGRESS && !XA_State)
				{
					register struct GameTracker *gGT CTR_PSX_REGISTER("$5");
					s16 j;
					s16 firstPlayer;
					b16 morePlayers;
					struct Instance *drawInst;
					struct Instance *inst;
					instMaskHints3D = VehTalkMask_Init();
					ah_maskCooldown = AH_HINTMENU_VIEW_COOLDOWN_FRAMES;
					VehTalkMask_PlayXA(instMaskHints3D, (s16)((ah_hintMenuLngIndex[hintsFound[menu->rowSelected]] - AH_HINTMENU_HINT_LNG_FIRST) / 2));
					AH_HintMenu_MaskPosRot();
					inst = instMaskHints3D;
					gGT = GAME_TRACKER;
					// The talking mask belongs only to the UI viewport.
					INST_GETIDPP(inst)[0].pushBuffer = &gGT->pushBuffer_UI;
					inst->flags |= SCREENSPACE_INSTANCE;

					firstPlayer = 1;
					morePlayers = firstPlayer < gGT->numPlyrCurrGame;
					if (morePlayers)
					{
						j = 1;
						drawInst = inst;
						do
						{
							u32 drawAddress = (u32)drawInst;
							drawAddress += j * sizeof(struct InstDrawPerPlayer);
							INST_GETIDPP((struct Instance *)drawAddress)->pushBuffer = NULL;
							j++;
						} while (j < gGT->numPlyrCurrGame);
					}
					ah_hintMenu_boolViewHint = true;
				}
			}
			else if (tapP1 & AH_HINTMENU_INPUT_BACK)
			{
				OtherFX_Play(2, 1);
				shouldClose = true;
			}
			RECTMENU_ClearInput();
		}
		if ((s16)VehPickupItem_MaskBoolGoodGuy(GAME_TRACKER->drivers[0]))
			title = &lngStrings[LNG_AKU_AKU_HINTS_MENU];
		else
			title = &lngStrings[LNG_AKU_AKU_HINTS_MENU + 1];
		DecalFont_DrawLine(*title, 0x100, 0x2c, FONT_BIG, JUSTIFY_CENTER | ORANGE);
		if (ah_hintMenu_scrollIndex + visibleRows <= menu->rowSelected)
			ah_hintMenu_scrollIndex = menu->rowSelected - visibleRows + 1;
		if (menu->rowSelected < ah_hintMenu_scrollIndex)
			ah_hintMenu_scrollIndex = menu->rowSelected;
		scrollEnd = ah_hintMenu_scrollIndex + visibleRows;
		if (rowCount < scrollEnd)
			visibleRows = rowCount;
		if (ah_hintMenu_scrollIndex > 0)
			AH_HintMenu_FiveArrows(0x3f, 0);
		menuHeight = 0x10;
		i = 0;
		if (visibleRows > 0)
		{
			do
			{
				s16 rowLngIndex;
				s32 hintListIndex = ah_hintMenu_scrollIndex + i;
				s16 rowPosY;
				if (hintListIndex < numHintsFound)
					rowLngIndex = ah_hintMenuLngIndex[hintsFound[hintListIndex]];
				else
					rowLngIndex = LNG_HINT_EXIT;
				rowPosY = menuHeight + 0x40;
				DecalFont_DrawLine(lngStrings[rowLngIndex], 0x100, rowPosY, FONT_BIG, JUSTIFY_CENTER | ORANGE);
				menuHeight += 0x10;
				i++;
			} while (i < visibleRows);
		}
		if (ah_hintMenu_scrollIndex + visibleRows < rowCount)
			AH_HintMenu_FiveArrows((s16)(menuHeight + 0x40), 0x800);
		box.x = -0xe;
		box.w = 0x21c;
		box.y = (menu->rowSelected - ah_hintMenu_scrollIndex) * 0x10 + 0x4f;
		box.h = 0x11;
		CTR_Box_DrawClearBox(&box, &menuRowHighlight_Normal, TRANS_50_DECAL, GAME_TRACKER->backBuffer->otMem.uiOT, &GAME_TRACKER->backBuffer->primMem);
		// NOTE(aalhendi): Keep the frame arguments live through rectangle setup.
		edgeRect = &box;
		left = -0x14;
		CTR_PSX_ORDER_VALUES(edgeRect, left);
		box.y = 0x3c;
		box.x = left;
		box.w = 0x228;
		box.h = 2;
		AH_DrawMenuEdge(edgeRect, GAME_TRACKER->backBuffer->otMem.uiOT);
		box.y = 0x28;
		// NOTE(aalhendi): Preserve the separate halfword sizing step after the Y store.
		CTR_PSX_OBSERVE_MEMORY(box.y);
		totalHeight = menuHeight + 0x10;
		CTR_PSX_KEEP_VALUE_RELAXED(totalHeight);
		box.x = left;
		box.w = 0x228;
		box.h = totalHeight + 0x1b;
		RECTMENU_DrawInnerRect(&box, 4, GAME_TRACKER->backBuffer->otMem.uiOT);
		if (shouldClose || (buttonTapPerPlayer[0] & AH_HINTMENU_INPUT_CLOSE))
		{
			RECTMENU_ClearInput();
			ptrDesiredMenu = MainFreeze_GetMenuPtr();
		}
	}
	else
	{
		s16 lngIndex = ah_hintMenuLngIndex[hintsFound[menu->rowSelected]];
		s32 textHeight;
		s16 exitBoxWidth;
		AH_HintMenu_MaskPosRot();
		if (ah_maskCooldown > 0)
			ah_maskCooldown--;
		if ((buttonTapPerPlayer[0] & AH_HINTMENU_INPUT_VIEW_EXIT) && ((s16)VehTalkMask_boolNoXA() || ah_maskCooldown == 0))
		{
			ah_hintMenu_boolViewHint = false;
			RECTMENU_ClearInput();
			VehTalkMask_End();
		}
		DecalFont_DrawLine(lngStrings[lngIndex], 0x100, 0x2c, FONT_BIG, JUSTIFY_CENTER | ORANGE);
		textHeight = DecalFont_DrawMultiLine(lngStrings[lngIndex + 1], 0x96, 0x3f, 0x14e, 2, 0);
		DecalFont_DrawLine(lngStrings[LNG_HINT_EXIT], 0x100, textHeight + 0x4f, FONT_BIG, JUSTIFY_CENTER | ORANGE);
		exitBoxWidth = DecalFont_GetLineWidth(lngStrings[LNG_HINT_EXIT], 1) + 6;
		box.x = 0xff - exitBoxWidth / 2;
		box.w = exitBoxWidth;
		box.y = textHeight + 0x4e;
		box.h = 0x11;
		CTR_Box_DrawClearBox(&box, &menuRowHighlight_Normal, TRANS_50_DECAL, GAME_TRACKER->backBuffer->otMem.uiOT, &GAME_TRACKER->backBuffer->primMem);
		edgeRect = &box;
		left = -0xe;
		CTR_PSX_ORDER_VALUES(edgeRect, left);
		box.y = 0x3c;
		box.x = left;
		box.w = 0x21c;
		box.h = 2;
		AH_DrawMenuEdge(edgeRect, GAME_TRACKER->backBuffer->otMem.uiOT);
		box.y = 0x28;
		box.x = left;
		box.w = 0x21c;
		box.h = textHeight + 0x3b;
		RECTMENU_DrawInnerRect(&box, 4, &GAME_TRACKER->backBuffer->otMem.uiOT[3]);
	}
}
