#include <common.h>

struct RectMenu cs_menuGarage CTR_PSX_MATCH_SECTION(".CS_garage_menu") = {
    .stringIndexTitle = RECTMENU_STRING_NONE,
    .posX_curr = 0x100,
    .posY_curr = 0x6c,
    .unk1 = 0,
    .state = RECTMENU_STATE_CALLBACK_CENTERED,
    .rows = 0,
    .funcPtr = CS_Garage_MenuProc,
    .drawStyle = 0,
};
static int cs_garageMoveFrames CTR_PSX_MATCH_SECTION(".CS_garage_move_frames") = 0x1d;
#ifndef CTR_NATIVE
static int cs_garagePad1 CTR_PSX_MATCH_SECTION(".CS_garage_pad1") = 0x14;
#endif
static int cs_garageZoomFrames CTR_PSX_MATCH_SECTION(".CS_garage_zoom_frames") = 0x14;
static int cs_garageFovMin CTR_PSX_MATCH_SECTION(".CS_garage_fov_min") = 0x12c;
static int cs_garageFovMax CTR_PSX_MATCH_SECTION(".CS_garage_fov_max") = 0x190;
s16 cs_garageCharacters[8] CTR_PSX_MATCH_SECTION(".CS_garage_characters") = {0, 1, 2, 3, 4, 5, 6, 7};
s16 cs_garageStatLengths[3] CTR_PSX_MATCH_SECTION(".CS_garage_bars") = {0};
s16 cs_garageUnusedFrames CTR_PSX_MATCH_SECTION(".CS_garage_bars") = 0;
static s16 cs_garageClassStrings[4] CTR_PSX_MATCH_SECTION(".CS_garage_class_strings") = {LNG_BEGINNER, LNG_INTERMEDIATE, LNG_ADVANCED, 0};
static s16 cs_garageStatTargets[3 * 4] CTR_PSX_MATCH_SECTION(".CS_garage_stat_targets") = {
    0x37, 0x37, 0x37, 0x30, 0x50, 0x20, 0x50, 0x20, 0xA, 0x1c, 0x30, 0x50,
};
#ifndef CTR_NATIVE
static int cs_garageUnusedColors[3] CTR_PSX_MATCH_SECTION(".CS_garage_unused_colors") = {0xff, 0xff00, 0xff00ff};
#endif
static u32 cs_garageStatColors[7] CTR_PSX_MATCH_SECTION(".CS_garage_stat_colors") = {
    0xc80000, 0xA8700, 0xb428, 0xb4b4, 0x64dc, 0x28dc, 0xeb,
};
s16 cs_garageMoveFrame CTR_PSX_MATCH_SECTION(".CS_garage_state") = 0;
s16 cs_garageZoomIn CTR_PSX_MATCH_SECTION(".CS_garage_state") = 0;
s16 cs_garageZoomOut CTR_PSX_MATCH_SECTION(".CS_garage_state") = 0;
s16 cs_garageDelay CTR_PSX_MATCH_SECTION(".CS_garage_state") = 0;
s16 cs_garageSelected CTR_PSX_MATCH_SECTION(".CS_garage_state") = 0;

enum GarageInputMask
{
	GARAGE_INPUT_HORIZONTAL = BTN_LEFT | BTN_RIGHT,
	GARAGE_INPUT_MENU = BTN_TRIANGLE | BTN_CROSS_one | BTN_CIRCLE | BTN_SQUARE_one,
	GARAGE_INPUT_CONFIRM = BTN_CROSS_one | BTN_CIRCLE,
	GARAGE_INPUT_BACK = BTN_TRIANGLE | BTN_SQUARE_one,
};

enum
{
	GARAGE_STAT_BAR_RATE = 3,
	GARAGE_STAT_BAR_SEGMENT_COUNT = 6,
	GARAGE_STAT_BAR_SEGMENT_WIDTH = 13,
	GARAGE_STAT_BAR_ROW_STEP = 15,
	GARAGE_STAT_BAR_POLY_G4_CODE = 0x38,
	GARAGE_STAT_BAR_POLY_G4_COLOR_CODE = GARAGE_STAT_BAR_POLY_G4_CODE << 24,
	GARAGE_STAT_NAME_SPEED_Y = 30,
	GARAGE_STAT_NAME_ACCEL_Y = 0x2d,
	GARAGE_STAT_NAME_TURN_Y = 60,
	GARAGE_CLASS_NAME_Y = 15,
	GARAGE_STAT_BAR_SHADOW_Y = 34,
	GARAGE_STAT_BAR_HEIGHT = 7,
	GARAGE_STAT_BAR_SHADOW_HEIGHT = 5,
	GARAGE_STAT_BOX_Y = 11,
	GARAGE_STAT_BOX_HEIGHT = 68,
	GARAGE_STAT_BOX_PADDING_X = 6,
	GARAGE_OSK_DELAY_FRAMES = 60,
	GARAGE_CAMERA_FRAME_STEP = 30,
	GARAGE_CAMERA_WRAP_RIGHT_FRAME = 240,
	GARAGE_CAMERA_WRAP_LEFT_FRAME = 210,
	GARAGE_CHARACTER_NAME_X = 0x100,
	GARAGE_CHARACTER_NAME_Y = 0xb4,
	GARAGE_CHARACTER_ARROW_Y = 187,
	GARAGE_CHARACTER_ARROW_LEFT_BASE_X = 236,
	GARAGE_CHARACTER_ARROW_RIGHT_BASE_X = 274,
	GARAGE_CHARACTER_ARROW_ICON_INDEX = 0x38,
	GARAGE_CHARACTER_ARROW_SCALE = 0x1000,
	GARAGE_CHARACTER_ARROW_ROT_LEFT = 0x800,
};

void CS_Garage_ZoomOut(s16 zoomState)
{
	if (zoomState != 0)
	{
		// number of frames to zoom in, or out,
		// when selecting or cancelling OSK
		cs_garageZoomIn = cs_garageZoomFrames;
		cs_garageZoomOut = cs_garageZoomFrames;
	}
	else
	{
		cs_garageZoomIn = 0;
		cs_garageZoomOut = 0;
	}

	cs_garageMoveFrame = 0;
	cs_garageSelected = 0;
	cs_garageDelay = 0;

	GAME_TRACKER->gameMode2 &= ~(GARAGE_OSK);

	// if just entered garage
	if (zoomState == 0)
	{
		Garage_Init();
		Garage_Enter((s16)advCharSelectIndex_curr);

		Audio_SetState_Safe(AUDIO_GARAGE);
	}
}

void CS_Garage_MenuProc(struct RectMenu *menu)
{
	s32 garageFrames;
	s32 i;
	s16 *statBarLength;
	u16 classNamePosX;
	u32 statNamePosX;
	u32 statBarPosX;

	struct PushBuffer *pushBuffer;

	RECT r;
	RECT barRect;
	union
	{
		RECT rect;
		Color color;
	} scratch;
	s32 engineID;
	s16 classStringIndex;

	s32 rowIndex;
	s32 statBarShadows_Y;
	s16 classMaxLen;

	s32 arrowColor;

	s32 nameLen;

	SVec3 camPos;
	SVec3 camRot;
	s16 pathFlags;
	s32 zoom;
	(void)menu;

	GAME_TRACKER->cameraDC[0].cameraMode = CAMERA_MODE_FREECAM;

	// Draw and accept input only while the selection camera is stationary.
	if (cs_garageMoveFrame == 0)
	{
		// Retain the unused garage-frame counter.
		cs_garageUnusedFrames++;

		// Animate each bar toward the selected engine class.
		{
			s16 *selectedID;
			const void *selectedBase = cs_garageCharacters;
			selectedID = (s16 *)((const u8 *)selectedBase + advCharSelectIndex_curr * 2);
			for (i = 0; i < 3; i++)
			{
				const void *targetBase = cs_garageStatTargets;

				statBarLength = &cs_garageStatLengths[i];

				if (*statBarLength < *(s16 *)((MetaDataCharacters[*selectedID].engineID * 6 + i * 2) + (u8 *)targetBase))
				{
					*statBarLength = *statBarLength + GARAGE_STAT_BAR_RATE;
				}
				if (*statBarLength > *(s16 *)((MetaDataCharacters[*selectedID].engineID * 6 + i * 2) + (u8 *)targetBase))
				{
					*statBarLength = *(s16 *)((MetaDataCharacters[*selectedID].engineID * 6 + i * 2) + (u8 *)targetBase);
				}
			}
		}

		if ((MetaDataCharacters[cs_garageCharacters[advCharSelectIndex_curr]].name_LNG_long != LNG_TINY_TIGER) &&

		    (statNamePosX = 383,

		     MetaDataCharacters[cs_garageCharacters[advCharSelectIndex_curr]].name_LNG_long != LNG_PURA_FULL))
		{
			classNamePosX = 384;
			statBarPosX = 393;
		}
		else
		{
			statNamePosX = 129;
			classNamePosX = 128;
			statBarPosX = 139;
		}

		DecalFont_DrawLine(lngStrings[LNG_SPEED], statNamePosX, GARAGE_STAT_NAME_SPEED_Y, FONT_BIG, JUSTIFY_RIGHT | ORANGE_RED);
		DecalFont_DrawLine(lngStrings[LNG_ACCEL], statNamePosX, GARAGE_STAT_NAME_ACCEL_Y, FONT_BIG, JUSTIFY_RIGHT | LIME_GREEN);
		DecalFont_DrawLine(lngStrings[LNG_TURN], statNamePosX, GARAGE_STAT_NAME_TURN_Y, FONT_BIG, JUSTIFY_RIGHT | BLUE);

		engineID = MetaDataCharacters[cs_garageCharacters[advCharSelectIndex_curr]].engineID;
		if (engineID == 3)
		{
			classStringIndex = 0;
		}
		else if ((u32)engineID < 2)
		{
			classStringIndex = 1;
		}
		else
		{
			classStringIndex = 2;
		}

		// Draw class name
		DecalFont_DrawLine(lngStrings[cs_garageClassStrings[classStringIndex]], classNamePosX, GARAGE_CLASS_NAME_Y, FONT_BIG, (JUSTIFY_CENTER | ORANGE));

		// NOTE(aalhendi): Keep the drawing row separate from the loop count so
		// GCC advances the row coordinates before the length pointer, as in retail.
		i = 0;
		rowIndex = 0;
		for (statBarLength = cs_garageStatLengths; i < 3; rowIndex++, statBarLength++, i++)
		{
			s32 segmentStart;
			s32 segmentEnd;

			statBarShadows_Y = GARAGE_STAT_BAR_SHADOW_Y + GARAGE_STAT_BAR_ROW_STEP * rowIndex;
			scratch.rect.x = statBarPosX;
			scratch.rect.y = statBarShadows_Y - 1;
			scratch.rect.w = *statBarLength;
			scratch.rect.h = GARAGE_STAT_BAR_HEIGHT;

			// Copy the white template before reusing the scratch color for shadows.
			barRect = scratch.rect;
			scratch.color = csGarageWhite;
			CTR_Box_DrawWireBox(&barRect, &scratch.color, GAME_TRACKER->pushBuffer_UI.ptrOT, &GAME_TRACKER->backBuffer->primMem);

			// bar shadows
			barRect.x = statBarPosX + 1;
			barRect.y = statBarShadows_Y;
			barRect.w = *statBarLength - 2;
			barRect.h = GARAGE_STAT_BAR_SHADOW_HEIGHT;

			// The shadow has the same code byte and black RGB.
			scratch.color.r = 0;
			scratch.color.g = 0;
			scratch.color.b = 0;
			CTR_Box_DrawWireBox(&barRect, &scratch.color, GAME_TRACKER->pushBuffer_UI.ptrOT, &GAME_TRACKER->backBuffer->primMem);

			{
				s16 *length;
				s32 top, bottom;
				s32 segmentIndex = 0;
				length = statBarLength;

				for (; segmentIndex < GARAGE_STAT_BAR_SEGMENT_COUNT; segmentIndex++)
				{
					// Each segment blends adjacent colors in the seven-color ramp.
					u32 *barColor = &cs_garageStatColors[segmentIndex];
					s32 segmentWidth = GARAGE_STAT_BAR_SEGMENT_WIDTH;
					s16 currSegmentLen;
					s32 primitiveColorCode = GARAGE_STAT_BAR_POLY_G4_COLOR_CODE;
					top = statBarShadows_Y - 1;
					bottom = statBarShadows_Y + 6;
					segmentEnd = segmentWidth + segmentWidth * segmentIndex;
					segmentStart = segmentEnd - GARAGE_STAT_BAR_SEGMENT_WIDTH;
					if (*length <= segmentEnd)
					{
						currSegmentLen = *length - segmentStart;
					}
					else
					{
						currSegmentLen = GARAGE_STAT_BAR_SEGMENT_WIDTH;
					}
					if ((s32)((u32)currSegmentLen << 16) < 0)
					{
						currSegmentLen = 0;
					}
					if (segmentStart + currSegmentLen <= *length)
					{
						// The guard reserves space for one complete primitive.
						struct DB *buffer = GAME_TRACKER->backBuffer;
						POLY_G4 *p = NULL;
						if (buffer->primMem.cursor <= buffer->primMem.guardEnd)
						{
							p = buffer->primMem.cursor;
							buffer->primMem.cursor = p + 1;
						}
						if (!p)
						{
							return;
						}
						// color data
						CtrGpu_WriteColorCode(&p->r0, barColor[0] | primitiveColorCode);
						CtrGpu_WriteColorCode(&p->r1, cs_garageStatColors[segmentIndex + 1] | primitiveColorCode);
						CtrGpu_WriteColorCode(&p->r2, barColor[0] | primitiveColorCode);
						CtrGpu_WriteColorCode(&p->r3, cs_garageStatColors[segmentIndex + 1] | primitiveColorCode);

						// NOTE(aalhendi): Narrow the signed offset before packing X; this keeps
						// GCC from creating a second, absolute-X induction counter.
						p->x0 = statBarPosX - (s16)-segmentStart;
						p->x2 = p->x0;
						p->x1 = p->x0 + currSegmentLen;
						p->y0 = top;
						p->y1 = top;
						p->y2 = bottom;
						p->y3 = bottom;
						p->x3 = p->x2 + currSegmentLen;
						{
							u32 *ot = GAME_TRACKER->pushBuffer_UI.ptrOT;
							u32 link = CtrGpu_PrimToOTLink24(p);
							p->tag = *ot | 0x08000000;
							*ot = link;
						}
					}
				}
			}
		}

		classMaxLen = DecalFont_GetLineWidth(lngStrings[LNG_INTERMEDIATE], FONT_BIG);

		// Stats box
		r.x = (classNamePosX - (classMaxLen >> 1)) - GARAGE_STAT_BOX_PADDING_X;
		r.y = GARAGE_STAT_BOX_Y;
		r.w = DecalFont_GetLineWidth(lngStrings[LNG_INTERMEDIATE], FONT_BIG) + GARAGE_STAT_BOX_PADDING_X * 2;
		r.h = GARAGE_STAT_BOX_HEIGHT;

		// Draw 2D Menu rectangle background
		RECTMENU_DrawInnerRect(&r, 4, GAME_TRACKER->backBuffer->otMem.uiOT);

		DecalFont_DrawLine(lngStrings[MetaDataCharacters[cs_garageCharacters[advCharSelectIndex_curr]].name_LNG_long], GARAGE_CHARACTER_NAME_X,
		                   GARAGE_CHARACTER_NAME_Y, FONT_BIG, JUSTIFY_CENTER | ORANGE);
		arrowColor = ORANGE;
		if ((frameCounter & 4) == 0)
		{
			arrowColor = RED;
		}
		nameLen = (s16)DecalFont_GetLineWidth(lngStrings[MetaDataCharacters[cs_garageCharacters[advCharSelectIndex_curr]].name_LNG_long], FONT_BIG) / 2;
		CS_DECALHUD_ARROW_2D((ICONGROUP_GETICONS(GAME_TRACKER->iconGroup[4]))[GARAGE_CHARACTER_ARROW_ICON_INDEX], GARAGE_CHARACTER_ARROW_LEFT_BASE_X - nameLen,
		                     GARAGE_CHARACTER_ARROW_Y, &GAME_TRACKER->backBuffer->primMem, GAME_TRACKER->pushBuffer_UI.ptrOT,
		                     ((Color *)g_ptrColor[arrowColor])[0], ((Color *)g_ptrColor[arrowColor])[1], ((Color *)g_ptrColor[arrowColor])[2],
		                     ((Color *)g_ptrColor[arrowColor])[3], 0, GARAGE_CHARACTER_ARROW_SCALE, GARAGE_CHARACTER_ARROW_ROT_LEFT);
		CS_DECALHUD_ARROW_2D((ICONGROUP_GETICONS(GAME_TRACKER->iconGroup[4]))[GARAGE_CHARACTER_ARROW_ICON_INDEX], GARAGE_CHARACTER_ARROW_RIGHT_BASE_X + nameLen,
		                     GARAGE_CHARACTER_ARROW_Y, &GAME_TRACKER->backBuffer->primMem, GAME_TRACKER->pushBuffer_UI.ptrOT,
		                     ((Color *)g_ptrColor[arrowColor])[0], ((Color *)g_ptrColor[arrowColor])[1], ((Color *)g_ptrColor[arrowColor])[2],
		                     ((Color *)g_ptrColor[arrowColor])[3], 0, GARAGE_CHARACTER_ARROW_SCALE, 0);

		if (((GAME_TRACKER->renderFlags & RENDER_FLAG_CHECKERED_FLAG) != 0) ||
		    (((AnyPlayerTap & GARAGE_INPUT_MENU) == 0) && ((AnyPlayerHold & GARAGE_INPUT_HORIZONTAL) == 0)))
		{
			goto update_garage_camera;
		}

		if ((AnyPlayerHold & GARAGE_INPUT_HORIZONTAL) != 0)
		{
			// erase animated bars

			for (i = 2; i > -1; i--)
			{
				statBarLength = &cs_garageStatLengths[i];
				*statBarLength = 0;
			}

			// Play Sound
			OtherFX_Play(0, 1);

			if (AnyPlayerHold & BTN_LEFT)
			{
				advCharSelectIndex_prev = advCharSelectIndex_curr;
				advCharSelectIndex_curr = (advCharSelectIndex_curr - 1) & 7;
				Garage_MoveLR(advCharSelectIndex_curr);
			}
			else if (AnyPlayerHold & BTN_RIGHT)
			{
				advCharSelectIndex_prev = advCharSelectIndex_curr;
				advCharSelectIndex_curr = (advCharSelectIndex_curr + 1) & 7;
				Garage_MoveLR(advCharSelectIndex_curr);
			}

			// reset frame counter to max number of frames
			cs_garageMoveFrame = cs_garageMoveFrames;

			if (cs_garageZoomIn < cs_garageZoomFrames)
			{
				cs_garageZoomOut = cs_garageZoomFrames - cs_garageZoomIn;
			}

			cs_garageSelected = 0;
			GAME_TRACKER->gameMode2 &= ~GARAGE_OSK;
		}
		else
		{
			if ((AnyPlayerTap & GARAGE_INPUT_CONFIRM) != 0)
			{
				// First confirm selects the character; a second confirm skips the wait.
				switch (cs_garageSelected)
				{
				case 0:
				{
					cs_garageSelected = 1;
					break;
				}
				case 1:
				{
					// Confirm again to open the name-entry menu.
					ptrDesiredMenu = &menuSubmitName;

					{
						s16 character = cs_garageCharacters[advCharSelectIndex_curr];
						advProgress.characterID = character;
						g_characterIDs[0] = character;
					}

					SubmitName_RestoreName(0);
					OtherFX_Play(1, 1);
					break;
				}
				}
			}
			else
			{
				// If you press Triangle or Square
				if ((AnyPlayerTap & GARAGE_INPUT_BACK) != 0)
				{
					// Play Sound
					OtherFX_Play(2, 1);

					if (cs_garageSelected == 1)
					{
						cs_garageSelected = 0;
						GAME_TRACKER->gameMode2 &= ~GARAGE_OSK;

						if (cs_garageZoomIn < cs_garageZoomFrames)
						{
							cs_garageZoomOut = cs_garageZoomFrames - cs_garageZoomIn;
						}
					}
					else
					{
						// return to main menu
						mainMenuState = MAIN_MENU_TITLE;

						Garage_Leave();

						// load main menu LEV
						MainRaceTrack_RequestLoad(MAIN_MENU_LEVEL);
					}
				}
			}
		}
		// clear gamepad input (for menus)
		RECTMENU_ClearInput();
	}
	else
	{
		cs_garageMoveFrame--;
	}
update_garage_camera:

	// Advance the selection zoom and delayed name-entry transition.
	if (0 < cs_garageZoomIn)
	{
		// decrease zoom frame timer
		cs_garageZoomIn--;
	}

	// if pressed X once, and waited for countdown clock
	if ((cs_garageSelected == 1) && (cs_garageZoomIn == 0))
	{
		if (
		    // frames remaining for animation
		    (GARAGE_OSK_DELAY_FRAMES <= cs_garageDelay) || ((GAME_TRACKER->gameMode2 & GARAGE_OSK) != 0))
		{
			// set desiredMenu to OSK (on-screen keyboard)
			ptrDesiredMenu = &menuSubmitName;

			{
				s16 character = cs_garageCharacters[advCharSelectIndex_curr];
				advProgress.characterID = character;
				g_characterIDs[0] = character;
			}

			SubmitName_RestoreName(0);
			OtherFX_Play(1, 1);
		}
		else
		{
			cs_garageDelay++;
		}
	}

#ifdef CTR_NATIVE
	if (ptrDesiredMenu == &menuSubmitName)
	{
		// NOTE(aalhendi): Flush a pending native Enter press so it cannot
		// submit the name immediately when the keyboard opens.
		NikoGetEnterKey();
	}
#endif

	if (cs_garageSelected == 0)
	{
		cs_garageZoomIn = cs_garageZoomFrames;
	}

	if (cs_garageZoomOut != 0)
	{
		cs_garageZoomOut--;
	}

	pushBuffer = &GAME_TRACKER->pushBuffer[0];

	// Pura->Crash
	if ((advCharSelectIndex_curr == 0) && (advCharSelectIndex_prev == 7))
	{
		garageFrames = GARAGE_CAMERA_WRAP_RIGHT_FRAME - cs_garageMoveFrame;
	}
	// Crash->Pura
	else if ((advCharSelectIndex_curr == 7) && (advCharSelectIndex_prev == 0))
	{
		garageFrames = cs_garageMoveFrame + GARAGE_CAMERA_WRAP_LEFT_FRAME;
	}
	// Move Right
	else if (advCharSelectIndex_curr > advCharSelectIndex_prev)
	{
		garageFrames = advCharSelectIndex_curr * GARAGE_CAMERA_FRAME_STEP - cs_garageMoveFrame;
	}
	// Move Left
	else
	{
		garageFrames = advCharSelectIndex_curr * GARAGE_CAMERA_FRAME_STEP + cs_garageMoveFrame;
	}

	// animation frame index,
	// pointer to position,
	// pointer to rotation

	CAM_Path_Move((s16)garageFrames, CTR_VECTOR_DATA(&(camPos)), CTR_VECTOR_DATA(&(camRot)), &pathFlags);

	// set position and rotation to pushBuffer
	pushBuffer->pos.x = camPos.x;
	pushBuffer->pos.y = camPos.y;
	pushBuffer->pos.z = camPos.z;

	pushBuffer->rot.x = camRot.x;
	pushBuffer->rot.y = camRot.y;
	pushBuffer->rot.z = camRot.z;

	if (cs_garageZoomOut != 0)
	{
		zoom = cs_garageFovMin + cs_garageZoomOut * (cs_garageFovMax - cs_garageFovMin) / cs_garageZoomFrames;
	}
	else
	{
		zoom = cs_garageFovMin + (cs_garageZoomFrames - cs_garageZoomIn) * (cs_garageFovMax - cs_garageFovMin) / cs_garageZoomFrames;
	}
	pushBuffer->distanceToScreen_CURR = zoom;
	pushBuffer->distanceToScreen_PREV = zoom;
}

struct RectMenu *CS_Garage_GetMenuPtr(void)
{
	return &cs_menuGarage;
}

void CS_Garage_Init(void)
{
	struct RectMenu *menu = &cs_menuGarage;

	// go to 3D character selection
	ptrActiveMenu = menu;

	menu->state &= ~ONLY_DRAW_TITLE;

	// 0 = just entered garage
	CS_Garage_ZoomOut(0);
}

const Color csGarageWhite CTR_PSX_MATCH_SECTION(".CS_garage_white") = {.r = 255, .g = 255, .b = 255};
