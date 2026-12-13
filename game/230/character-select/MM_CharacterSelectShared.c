// Character select parts shared by the retail grid and the expanded list: input,
// confirmation, menu transitions and the per-player window decorations.
// Included by MM_Characters.c after the helpers and layout state it relies on.

// A custom character's author in the small font, scrolling when too long for the
// window. The row ends at bottomY, above the name rows.
static void MM_Characters_DrawAuthor(const struct NativeCharacterMetadata *entry, int x, int bottomY, int scale)
{
	if (entry == NULL || entry->author[0] == '\0') { return; }
	char credit[sizeof(entry->author) + MM_CHARACTER_SELECT_AUTHOR_CREDIT_BYTES];
	const struct TextFormatValue values[] = {{"author", entry->author}};
	if (!TextFormat_Apply(credit, sizeof(credit), LANG_GetString(LNG_EXPANDED_CHARACTERS_AUTHOR_CREDIT), values, len(values))) { return; }
	char author[sizeof(credit)];
	ContentText_Copy(author, sizeof(author), credit);
	ContentText_Scroll(author, (MM_CHARACTER_SELECT_WINDOW_WIDTH - 2 * MM_CHARACTER_SELECT_AUTHOR_MARGIN_X) * FP(1.0) / scale,
	                   FONT_SMALL, GAME_TRACKER->timer);
	const int authorY = bottomY - data.font_charPixHeight[FONT_SMALL] * scale / FP(1.0);
	DecalFont_DrawLineScaledOT(author, x, authorY, FONT_SMALL, JUSTIFY_CENTER | ORANGE, scale, GAME_TRACKER->pushBuffer_UI.ptrOT);
}

static bool MM_Characters_IsConfirmed(int playerIndex)
{
	return ((MM_CHARACTER_SELECT_FLAGS >> playerIndex) & 1) != 0;
}

// The retail 4P layout puts the lower players' windows at the bottom of the screen,
// with their name above the window and engine stats at its bottom edge.
static bool MM_Characters_WindowAtScreenBottom(int playerIndex)
{
	return !MM_CharactersExpanded_IsActive() && GAME_TRACKER->numPlyrNextGame == 4 && playerIndex >= 2;
}

static bool MM_Characters_ChoosesEngine(void)
{
	return g_config.engineSelection && !MM_Characters_IsPicking() && MM_CHARACTER_SELECT_MENU_STATE == IN_MENU;
}

// L1/R1 cycle an unconfirmed player's engine class when engine selection is enabled.
static void MM_Characters_HandleEngineInput(int playerIndex)
{
	if (!MM_Characters_ChoosesEngine() || (MM_CHARACTER_SELECT_FLAGS & (1 << playerIndex)) != 0)
	{
		return;
	}
	const u32 engineButtons = MM_GAME_BUTTON_TAPS[playerIndex] & (BTN_L1 | BTN_R1);
	if (engineButtons != 0)
	{
		const int defaultClass = Character_DriverEngine(playerIndex);
		int engineClass = VehBirth_EngineClassForPlayer(playerIndex, defaultClass);
		engineClass = (engineClass + ((engineButtons & BTN_L1) != 0 ? NUM_CLASSES - 1 : 1)) % NUM_CLASSES;
		sdata->selectedEngineClass[playerIndex] = engineClass + 1;
		MM_GAME_BUTTON_TAPS[playerIndex] &= ~(BTN_L1 | BTN_R1);
		OtherFX_Play(0, 1);
	}
}

// The pressed D-pad direction; also sets which side the preview model slides out to.
static int MM_Characters_ReadDirection(int playerIndex, u32 button)
{
	if ((button & BTN_UP) != 0)
	{
		MM_CHARACTER_SELECT_MOVE_DIR[playerIndex] = MM_CHARACTER_SELECT_MODEL_MOVE_PREV;
		return CHARACTER_SELECT_DIR_UP;
	}
	if ((button & BTN_DOWN) != 0)
	{
		MM_CHARACTER_SELECT_MOVE_DIR[playerIndex] = MM_CHARACTER_SELECT_MODEL_MOVE_NEXT;
		return CHARACTER_SELECT_DIR_DOWN;
	}
	if ((button & BTN_LEFT) != 0)
	{
		MM_CHARACTER_SELECT_MOVE_DIR[playerIndex] = MM_CHARACTER_SELECT_MODEL_MOVE_PREV;
		return CHARACTER_SELECT_DIR_LEFT;
	}
	MM_CHARACTER_SELECT_MOVE_DIR[playerIndex] = MM_CHARACTER_SELECT_MODEL_MOVE_NEXT;
	return CHARACTER_SELECT_DIR_RIGHT;
}

static void MM_Characters_Confirm(int playerIndex)
{
	MM_CHARACTER_SELECT_FLAGS = MM_CHARACTER_SELECT_FLAGS | (u16)(1 << playerIndex);
	u8 numPlyrNextGame = GAME_TRACKER_RELOAD()->numPlyrNextGame;
	u32 selectedPlayerMask = ((0xffU << numPlyrNextGame) ^ 0xffU) & 0xffU;
	OtherFX_Play(1, 1);

	// once every player has confirmed, exit toward cup or track selection
	if ((u32)(int)(s16)MM_CHARACTER_SELECT_FLAGS == selectedPlayerMask)
	{
		MM_CHARACTER_SELECT_EXITS_FORWARD = 1;
		MM_CHARACTER_SELECT_MENU_STATE = EXITING_MENU;
	}
}

// Cross/Circle confirms; Square/Triangle leaves the screen for player 1, or undoes
// a confirmation made before this input.
static void MM_Characters_HandleButtons(int playerIndex, u32 button, bool selectedBefore)
{
	if (selectedBefore)
	{
		if ((button & MM_CHARACTER_SELECT_INPUT_BACK) != 0)
		{
			OtherFX_Play(2, 1);
			MM_CHARACTER_SELECT_FLAGS = MM_CHARACTER_SELECT_FLAGS & ~(u16)(1 << playerIndex);
		}
		return;
	}
	if ((button & MM_CHARACTER_SELECT_INPUT_CONFIRM) != 0) { MM_Characters_Confirm(playerIndex); }
	if (playerIndex == 0 && (button & MM_CHARACTER_SELECT_INPUT_BACK) != 0)
	{
		MM_CHARACTER_SELECT_EXITS_FORWARD = 0;
		MM_CHARACTER_SELECT_MENU_STATE = EXITING_MENU;
		OtherFX_Play(2, 1);
	}
}

// The player's character name, skin name and author once its preview has settled.
static void MM_Characters_DrawName(s32 menuPlayerIndex, s16 playerIcon)
{
	if ((MM_CHARACTER_SELECT_MOVE_TIMERS[menuPlayerIndex] == 0) &&
	    (MM_CHARACTER_SELECT_CURRENT_IDS[menuPlayerIndex] == GAME_CHARACTER_IDS[menuPlayerIndex]) &&
	    D230.nativeCharacterPreviewCurrent[menuPlayerIndex] == playerIcon)
	{
		struct TransitionMeta *driverWindowTransition;
		struct TransitionMeta *transitionBase;
		char **characterNameSlot;
		char **localizedStrings;
		s32 characterNameOffset;
		s32 nameBaseY;
		s32 bottomNameYOffset;
		s32 namePosX;
		s32 namePosY;
		register s32 namePosYWord CTR_PSX_REGISTER("$2");
		s32 signedNameYOffset;
		s32 transitionWordOffset;
		s16 nameYOffset;
		u8 numPlyrNextGame;
		u8 fontType;
		s16 characterSelectWindowWidth;

		// get number of players
		numPlyrNextGame = GAME_TRACKER->numPlyrNextGame;
		nameYOffset = (s16)((((u32)(numPlyrNextGame < 3) ^ 1) << 0x12) >> 0x10);

		// if number of players is 1 or 2
		fontType = FONT_CREDITS;

		// if number of players is 3 or 4
		if (numPlyrNextGame >= 3)
		{
			fontType = FONT_SMALL;
		}

		localizedStrings = GAME_LANGUAGE_STRINGS;
		transitionWordOffset = menuPlayerIndex * (sizeof(*driverWindowTransition) / sizeof(s16));
		characterNameOffset = GAME_CHARACTER_METADATA[MM_Characters_GetReference(playerIcon).baseID].name_LNG_long * sizeof(*localizedStrings);
		characterNameSlot = (char **)(characterNameOffset + (u32)localizedStrings);
		transitionBase = MM_CHARACTER_SELECT_TRANSITION_META;
		characterSelectWindowWidth = MM_CHARACTER_SELECT_WINDOW_WIDTH;
		driverWindowTransition =
		    (struct TransitionMeta *)((s16 *)transitionBase - -transitionWordOffset +
		                              MM_CHARACTER_SELECT_DRIVER_WINDOW_TRANSITION_FIRST * (sizeof(*driverWindowTransition) / sizeof(s16)));
		namePosX = (s16)((u16)driverWindowTransition->currX + (u16)MM_ACTIVE_CHARACTER_SELECT_WINDOW_POS[menuPlayerIndex].x +
		                 (int)characterSelectWindowWidth / 2);
		nameBaseY = driverWindowTransition->currY + MM_ACTIVE_CHARACTER_SELECT_WINDOW_POS[menuPlayerIndex].y;
		signedNameYOffset = (s16)nameYOffset;

		if (!MM_Characters_WindowAtScreenBottom(menuPlayerIndex))
		{
			s32 nameTextY;

			nameTextY = MM_CHARACTER_SELECT_NAME_TEXT_Y;
			nameYOffset = nameBaseY + nameTextY + signedNameYOffset;
		}
		else
		{
			bottomNameYOffset = signedNameYOffset + MM_CHARACTER_SELECT_4P_NAME_BOTTOM_OFFSET;
			nameYOffset = nameBaseY + bottomNameYOffset;
		}

		namePosYWord = nameYOffset << 16;
		namePosY = namePosYWord >> 16;
		CTR_PSX_OBSERVE_VALUE(namePosY);

		// A skin keeps its own preview and author, but is labelled under its parent.
		const struct NativeCharacterMetadata *customName = MM_Characters_CustomEntry(playerIcon);
		const struct NativeCharacterMetadata *parent = NULL;
		int retailParent = -1;
		bool isSkin = customName != NULL && NativeCharacterLibrary_SkinParent(customName, &retailParent, &parent);
		const int rowScale = numPlyrNextGame >= 3 ? FP(0.75) : FP(1.0);
		const int authorNameScale = numPlyrNextGame >= 3 ? FP(0.5) : FP(0.75);
		int aboveNameY = namePosY;
		const char *name = customName != NULL ? customName->name : *characterNameSlot;
		if (isSkin)
		{
			name = parent != NULL ? parent->name : localizedStrings[GAME_CHARACTER_METADATA[retailParent].name_LNG_long];
			char skinName[sizeof(customName->name)];
			ContentText_Fit(skinName, sizeof(skinName), customName->name,
			                (MM_CHARACTER_SELECT_WINDOW_WIDTH - 2 * MM_CHARACTER_SELECT_AUTHOR_MARGIN_X) * FP(1.0) / rowScale,
			                FONT_SMALL);
			int skinY = namePosY - (data.font_charPixHeight[FONT_SMALL] * rowScale / FP(1.0));
			DecalFont_DrawLineScaledOT(skinName, namePosX, skinY, FONT_SMALL, JUSTIFY_CENTER | ORANGE,
			                           rowScale, GAME_TRACKER->pushBuffer_UI.ptrOT);
			aboveNameY = skinY;
		}
		DecalFont_DrawLine((char *)name, namePosX, namePosY, fontType, (JUSTIFY_CENTER | ORANGE));
		MM_Characters_DrawAuthor(customName, namePosX, aboveNameY, authorNameScale);
	}
}

// Each player's preview window frame, engine stats and confirmation borders.
static void MM_Characters_DrawWindowFrames(void)
{
	const SVec2 *windowPos;
	s16 playerIndex;

	windowPos = MM_ACTIVE_CHARACTER_SELECT_WINDOW_POS;

	for (playerIndex = 0; playerIndex < GAME_TRACKER->numPlyrNextGame; playerIndex++)
	{
		Color animatedColor;
		RECT windowRect;
		s32 menuPlayerIndex;

		menuPlayerIndex = playerIndex;

		// store window width and height in one 4-byte variable
		windowRect.x = MM_CHARACTER_SELECT_TRANSITION_META[menuPlayerIndex + MM_CHARACTER_SELECT_DRIVER_WINDOW_TRANSITION_FIRST].currX + windowPos->x;
		windowRect.y = MM_CHARACTER_SELECT_TRANSITION_META[menuPlayerIndex + MM_CHARACTER_SELECT_DRIVER_WINDOW_TRANSITION_FIRST].currY + windowPos->y;
		windowRect.w = MM_CHARACTER_SELECT_WINDOW_WIDTH;
		windowRect.h = MM_CHARACTER_SELECT_WINDOW_HEIGHT;
		if (MM_Characters_ChoosesEngine())
		{
			const int defaultClass = Character_DriverEngine(playerIndex);
			const int engine = VehBirth_EngineClassForPlayer(playerIndex, defaultClass);
			if (windowRect.w >= 120 && windowRect.h >= 48)
			{
				const int overlayY = MM_Characters_WindowAtScreenBottom(playerIndex)
				                         ? windowRect.y + windowRect.h - 36
				                         : windowRect.y + 2;
				UI_EngineStats_Draw(windowRect.x + 4, overlayY, engine, ENGINE_STATS_SMALL, false);
			}
		}

		MM_Characters_AnimateColors((u8 *)&animatedColor, menuPlayerIndex,

		                            // flags of which characters are selected
		                            (((int)(s16)MM_CHARACTER_SELECT_FLAGS >> menuPlayerIndex) ^ 1U) & 1U);

		MenuModelPreview_DrawFrame(&windowRect, &animatedColor);

		// if player selected a character
		if ((((int)(s16)MM_CHARACTER_SELECT_FLAGS >> menuPlayerIndex) & 1U) != 0)
		{
			RECT r58 = windowRect;
			s16 borderIndex;

			for (borderIndex = 0; borderIndex < MM_CHARACTER_SELECT_SELECTED_BORDER_COUNT; borderIndex++)
			{
				r58.x += MM_CHARACTER_SELECT_SELECTED_BORDER_INSET_X;
				r58.y += MM_CHARACTER_SELECT_SELECTED_BORDER_INSET_Y;
				r58.w -= MM_CHARACTER_SELECT_SELECTED_BORDER_SHRINK_W;
				r58.h -= MM_CHARACTER_SELECT_SELECTED_BORDER_SHRINK_H;

				animatedColor.r = (u8)((int)((u32)animatedColor.r << 2) / 5);
				animatedColor.g = (u8)((int)((u32)animatedColor.g << 2) / 5);
				animatedColor.b = (u8)((int)((u32)animatedColor.b << 2) / 5);

				RECTMENU_DrawOuterRect_HighLevel(&r58, &animatedColor, 0, GAME_TRACKER->backBuffer->otMem.uiOT);
			}
		}
		windowPos++;

		MenuModelPreview_DrawBackground(playerIndex, &windowRect);
	}
}

// Runs the entering, in-menu and exiting transitions and draws the preview windows.
// Returns false once the screen has handed over to another menu.
static bool MM_Characters_UpdateMenuState(void)
{
	switch (MM_CHARACTER_SELECT_MENU_STATE)
	{
	case ENTERING_MENU:
		MM_TransitionInOut(MM_CHARACTER_SELECT_TRANSITION_META, (int)MM_CHARACTER_SELECT_TRANSITION_FRAME, MM_CHARACTER_SELECT_TRANSITION_STEP);
		MM_Characters_SetMenuLayout();
		MM_Characters_DrawWindows(1);

		if (MM_CHARACTER_SELECT_TRANSITION_FRAME != 0)
		{
			MM_CHARACTER_SELECT_TRANSITION_FRAME--;
		}
		else
		{
			MM_CHARACTER_SELECT_MENU_STATE = IN_MENU;
		}
		break;

	case IN_MENU:
		MM_Characters_SetMenuLayout();
		MM_Characters_DrawWindows(1);
		break;

	case EXITING_MENU:
		MM_TransitionInOut(MM_CHARACTER_SELECT_TRANSITION_META, (int)MM_CHARACTER_SELECT_TRANSITION_FRAME, MM_CHARACTER_SELECT_TRANSITION_STEP);
		MM_Characters_SetMenuLayout();
		MM_Characters_DrawWindows(1);

		// increase frame
		MM_CHARACTER_SELECT_TRANSITION_FRAME++;

		// if more than 12 frames
		if (MM_CHARACTER_SELECT_TRANSITION_FRAME > MM_CHARACTER_SELECT_TRANSITION_FRAMES)
		{
			if (MM_Characters_FinishPick())
			{
				return false;
			}

			// Make a backup of the characters
			// you selected in character selection screen
			MM_Characters_BackupIDs();
			MM_NewLoad_OnCharacterSelectExit(MM_CHARACTER_SELECT_EXITS_FORWARD != 0);

			// if advancing to cup or track selection
			if (MM_CHARACTER_SELECT_EXITS_FORWARD != 0)
			{
				MM_Characters_HideDrivers();

				if (g_config.expandedAdventureOptions &&
				    ((GAME_TRACKER->gameMode1 & ADVENTURE_MODE) != 0))
				{
					GAME_ADV_PROGRESS.characterID = GAME_CHARACTER_IDS[0];

					// The second racer is chosen on the same screen, so the new
					// profile saves the partner together with both racer count and
					// first character.
					if (sdata->advMultiplayer.numPlayers > 1)
					{
						sdata->advMultiplayer.characterID2 = GAME_CHARACTER_IDS[1];
					}
					CustomCharacter_CaptureAdventure();

					MM_DESIRED_MENU = MM_AdventureOptions_Enter();
					return false;
				}

				// if you are in a cup
				if ((GAME_TRACKER->gameMode2 & CUP_ANY_KIND) != 0)
				{
					MM_DESIRED_MENU = &MM_MENU_CUP_SELECT;
					MM_CupSelect_Init();
					return false;
				}

				// if going to track selection
				MM_DESIRED_MENU = &MM_MENU_TRACK_SELECT;
				MM_TrackSelect_Init();
				return false;
			}

			MM_Characters_HideDrivers();
			return false;
		}
		break;

	default:
		break;
	}
	return true;
}
