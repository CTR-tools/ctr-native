#include "UI_CupStandings.h"
#include "../MAIN/PresentationPhase.h"
#include <game/adventure-rules/AdventureSession.h>
#include <character_icon.h>
#include <level_info.h>
#include <text/content_text.h>
#include "UI_CupPoints.h"
#include "UI_ResultGrid.h"

enum
{
	UI_CUP_STANDINGS_MENU_READY_END_OPTIONS = 1,
	UI_CUP_STANDINGS_PAGE_TRACK_POINTS = 0x4,
	UI_CUP_STANDINGS_PAGE_OVERALL_POINTS = 0x8,
	UI_CUP_STANDINGS_CONFIRM_BUTTONS = BTN_CROSS_one | BTN_CIRCLE,
	UI_CUP_STANDINGS_QUICK_SKIP_FRAME = 60,
	UI_CUP_STANDINGS_PAGE_TRANSITION_FRAME = 0xf0,
	UI_CUP_STANDINGS_DONE_FRAME = 0x10f,
	UI_CUP_STANDINGS_OVERALL_HOLD_FRAME = 400,
	UI_CUP_STANDINGS_ICON_REVEAL_STEP_FRAMES = 10,
	UI_CUP_STANDINGS_LERP_FRAMES = 0x14,
	UI_CUP_STANDINGS_TITLE_START_X = -0x96,
	UI_CUP_STANDINGS_TITLE_CENTER_X = 0x100,
	UI_CUP_STANDINGS_TITLE_END_X = 0x296,
	UI_CUP_STANDINGS_TITLE_Y = 0x1e,
	UI_CUP_STANDINGS_TITLE_Y_OFFSET = -0x11,
	UI_CUP_STANDINGS_TRACK_TEXT_Y_OFFSET = 0x11,
	UI_CUP_STANDINGS_PRESS_X = 0x100,
	UI_CUP_STANDINGS_PRESS_Y = 0xbe,
	UI_CUP_STANDINGS_PRESS_PROMPT_FRAME = 0x3b,
	UI_CUP_STANDINGS_PANEL_X = -10,
	UI_CUP_STANDINGS_PANEL_Y = 9,
	UI_CUP_STANDINGS_PANEL_W = 0x214,
	UI_CUP_STANDINGS_PANEL_H = 0x32,
	UI_CUP_STANDINGS_PANEL_MOVE_Y = 0x32,
	// Retail raced the Purple Gem Cup with five racers, and that is the only size
	// that gets the cup's single centred row. Adventure multiplayer is capped at
	// two players, so the co-op cup is the only other size it can race, at six.
	UI_CUP_STANDINGS_PURPLE_GEM_RETAIL_DRIVERS = 5,
	// Lineup that gets the shared three-over-three rows, in any cup.
	UI_CUP_STANDINGS_SIX_DRIVER_COUNT = 6,
	UI_CUP_STANDINGS_ICON_SLOT_X = 0x60,
	UI_CUP_STANDINGS_ICON_SLOT_W = 0x5a,
	UI_CUP_STANDINGS_ICON_TOP_ROW_Y = 0x42,
	UI_CUP_STANDINGS_ICON_BOTTOM_ROW_Y = 0x79,
	UI_CUP_STANDINGS_ICON_PURPLE_GEM_ROW_Y = 0x60,
	UI_CUP_STANDINGS_ICON_VS_ROW_Y = 0x6c,
	UI_CUP_STANDINGS_ICON_LEFT_MARGIN = 0x20,
	UI_CUP_STANDINGS_ICON_RIGHT_MARGIN = 0x10,
	UI_CUP_STANDINGS_ICON_VS_CENTER_BIAS = 0xc,
	UI_CUP_STANDINGS_PLACE_TEXT_X_OFFSET = 0x20,
	UI_CUP_STANDINGS_PLACE_TEXT_Y_OFFSET = -1,
	UI_CUP_STANDINGS_POINTS_TEXT_X_OFFSET = 0x2d,
	UI_CUP_STANDINGS_POINTS_TEXT_Y_OFFSET = 6,
	UI_CUP_STANDINGS_EXPANDED_POINTS_GAP = 3,
	UI_CUP_STANDINGS_ICON_SCALE = 0x1000,
	UI_CUP_STANDINGS_ICON_NEUTRAL_CHANNEL = 0x80,
	UI_CUP_STANDINGS_TRACKS_PER_CUP = 4,
	UI_CUP_STANDINGS_ARCADE_DIFFICULTY_DIVISOR = 0x50,
	UI_CUP_STANDINGS_MAX_ARCADE_DIFFICULTY = 2,
	UI_CUP_STANDINGS_MAX_CUP_LOSSES = 10,
	UI_CUP_STANDINGS_CUSTOM_TITLE_BYTES = 128,
};


void UI_CupStandings_FinalizeCupRanks(void)
{
	struct GameTracker *gGT;
	int numDrivers;
	int tiedTopCount;
	int topScore;
	int bestRank;
	int selectedRankSlot;

	bestRank = 99;
	gGT = sdata->gGT;
	selectedRankSlot = -1;

	numDrivers = gGT->numPlyrCurrGame + gGT->numBotsNextGame;
	if (numDrivers >= 5)
	{
		numDrivers = 4;
	}

	tiedTopCount = 0;
	if (1 < numDrivers)
	{
		topScore = gGT->cup.points[data.cupPositionPerPlayer[0]];

		for (int i = 1; i < numDrivers; i++)
		{
			if (gGT->cup.points[data.cupPositionPerPlayer[i]] != topScore)
			{
				break;
			}

			tiedTopCount++;
		}
	}

	for (int rankSlot = 0; rankSlot < tiedTopCount + 1; rankSlot++)
	{
		for (int i = rankSlot; i < tiedTopCount + 1; i++)
		{
			struct Driver *driver;
			driver = gGT->drivers[data.cupPositionPerPlayer[i]];

			if (driver->driverRank < (s16)bestRank)
			{
				bestRank = (u16)driver->driverRank;
				selectedRankSlot = i;
			}
		}

		int previousRankValue = (u16)data.cupPositionPerPlayer[rankSlot];
		data.cupPositionPerPlayer[rankSlot] = (s16)selectedRankSlot;
		data.cupPositionPerPlayer[selectedRankSlot] = (s16)previousRankValue;

		bestRank = 99;
	}
}

void UI_CupStandings_UpdateCupRanks(void)
{
	struct GameTracker *gGT;
	int bestScore;
	int bestIndex;
	int assignedMask;
	int numDrivers;

	bestScore = 0;
	bestIndex = -1;
	gGT = sdata->gGT;
	assignedMask = 0;

	numDrivers = gGT->numPlyrCurrGame + gGT->numBotsNextGame;
	if (numDrivers == 0)
	{
		return;
	}

	for (int rankSlot = 0; rankSlot < numDrivers; rankSlot++)
	{
		for (int driverIndex = numDrivers - 1; driverIndex >= 0; driverIndex--)
		{
			if ((gGT->cup.points[driverIndex] >= (s16)bestScore) && (((assignedMask >> driverIndex) & 1) == 0))
			{
				bestScore = (u16)gGT->cup.points[driverIndex];

				if ((s16)bestIndex != -1)
				{
					assignedMask &= ~(1 << bestIndex);
				}

				bestIndex = driverIndex;
				assignedMask |= 1 << driverIndex;
			}
		}

		data.cupPositionPerPlayer[rankSlot] = (s16)bestIndex;
		bestScore = 0;
		bestIndex = -1;
	}
}

bool UI_CupStandings_Prepare(struct CupStandingsFrame *frame)
{
	struct GameTracker *gGT = sdata->gGT;
	const int numDrivers = gGT->numPlyrCurrGame + gGT->numBotsNextGame;

	// Multiplayer Cup Game. An Adventure co-op cup is left out: retail keeps the
	// checkered flag off screen for the whole Adventure race and only brings it back
	// for the Arcade and VS cups, so the wait below would never finish.
	if ((gGT->numPlyrCurrGame != 1) && !MainGameEnd_IsCoopRace(gGT))
	{
		if (((gGT->gameMode2 & CUP_ANY_KIND) != 0) && (RaceFlag_IsFullyOffScreen()))
		{
			RaceFlag_BeginTransition(1);
		}

		if (!RaceFlag_IsFullyOnScreen())
		{
			return false;
		}

		// Assume FullyOnScreen
		RaceFlag_SetCanDraw(1);

		// disable loading screen,
		// set amount of confetti to zero
		gGT->confetti.numParticles_max = 0;
		gGT->confetti.vanishRate = 0;
		gGT->renderFlags &= RENDER_FLAG_CHECKERED_FLAG;
	}

	// Conditions to increment frame counter
	if ((sdata->framesSinceRaceEnded < UI_CUP_STANDINGS_PAGE_TRANSITION_FRAME) ||
	    ((sdata->framesSinceRaceEnded < UI_CUP_STANDINGS_OVERALL_HOLD_FRAME) && ((sdata->menuReadyToPass & UI_CUP_STANDINGS_PAGE_OVERALL_POINTS) != 0)))
	{
		sdata->framesSinceRaceEnded++;
	}

	if ((sdata->framesSinceRaceEnded < UI_CUP_STANDINGS_QUICK_SKIP_FRAME) &&

	    // If you press Cross or Circle
	    ((sdata->AnyPlayerTap & UI_CUP_STANDINGS_CONFIRM_BUTTONS) != 0))
	{
		sdata->framesSinceRaceEnded = UI_CUP_STANDINGS_QUICK_SKIP_FRAME;
		sdata->numIconsEOR = numDrivers;
		RECTMENU_ClearInput();
	}

	const int timer = sdata->framesSinceRaceEnded;
	if (timer % UI_CUP_STANDINGS_ICON_REVEAL_STEP_FRAMES == 0 && sdata->numIconsEOR < numDrivers)
	{
		sdata->numIconsEOR++;
	}
	const bool customCup = CustomCupRace_IsCustomCup(&sdata->customCupRace, gGT);
	*frame = (struct CupStandingsFrame){
		.timer = timer,
		.numDrivers = numDrivers,
		.visibleIcons = sdata->numIconsEOR,
		.trackCount = customCup ? sdata->customCupRace.trackCount : UI_CUP_STANDINGS_TRACKS_PER_CUP,
		.cupID = gGT->cup.cupID,
		.customCup = customCup,
		.totals = (sdata->menuReadyToPass & UI_CUP_STANDINGS_PAGE_TRACK_POINTS) != 0,
		.prompt = timer > UI_CUP_STANDINGS_PRESS_PROMPT_FRAME && timer < UI_CUP_STANDINGS_DONE_FRAME &&
		          !(sdata->menuReadyToPass & UI_CUP_STANDINGS_PAGE_OVERALL_POINTS),
	};
	return true;
}

static SVec2 UI_CupStandings_Position(s16 x, s16 y, s16 endX, s16 endY, int tick, int phase)
{
	if (tick >= UI_CUP_STANDINGS_LERP_FRAMES)
	{
		return (SVec2){endX, endY};
	}
	// Quick skip can expose icons before their staggered start. Preserve negative time.
	const int elapsed = tick * FP_ONE + phase;
	const int duration = UI_CUP_STANDINGS_LERP_FRAMES * FP_ONE;
	return (SVec2){
		x + (int64_t)(endX - x) * elapsed / duration,
		y + (int64_t)(endY - y) * elapsed / duration,
	};
}

void UI_CupStandings_Draw(const struct CupStandingsFrame *frame, int phase)
{
	struct GameTracker *gGT = sdata->gGT;
	const int numDrivers = frame->numDrivers;
	phase = PresentationPhase_Bounded(gGT, phase);
	s16 iconColumnOffset;
	int i;
	int animationFrame;
	int pageExitY;
	int pageEnterY;
	s16 iconTargetX;
	int iconStartX;
	int iconEndX;
	s16 vsCupIconOffsetX;
	SVec2 drawPos;

	if (!frame->totals)
	{
		pageEnterY = -UI_CUP_STANDINGS_PANEL_MOVE_Y;
		pageExitY = UI_CUP_STANDINGS_TITLE_Y;
	}

	else
	{
		pageEnterY = UI_CUP_STANDINGS_TITLE_Y;
		pageExitY = -UI_CUP_STANDINGS_PANEL_MOVE_Y;
	}

	int titleStartX;
	int titleStartY;
	int titleEndX;
	int titleEndY;

	if (frame->timer <= UI_CUP_STANDINGS_PAGE_TRANSITION_FRAME)
	{
		titleStartX = UI_CUP_STANDINGS_TITLE_START_X;
		titleStartY = pageEnterY;
		titleEndX = UI_CUP_STANDINGS_TITLE_CENTER_X;
		titleEndY = UI_CUP_STANDINGS_TITLE_Y;
		animationFrame = frame->timer;
	}

	else
	{
		titleStartX = UI_CUP_STANDINGS_TITLE_CENTER_X;
		titleStartY = UI_CUP_STANDINGS_TITLE_Y;
		titleEndX = UI_CUP_STANDINGS_TITLE_END_X;
		titleEndY = pageExitY;
		animationFrame = frame->timer - UI_CUP_STANDINGS_PAGE_TRANSITION_FRAME;
	}

	drawPos = UI_CupStandings_Position(titleStartX, titleStartY, titleEndX, titleEndY, animationFrame, phase);

	// "FINAL"
	int titleString = LNG_FINAL;
	const int cupID = frame->cupID;
	char customTitle[UI_CUP_STANDINGS_CUSTOM_TITLE_BYTES];
	char cupTitle[CUSTOM_CUP_NAME_BYTES];
	const bool customCup = frame->customCup;
	const int trackCount = frame->trackCount;

	if (frame->totals && gGT->cup.trackIndex != trackCount - 1 && !customCup)
	{
		// If not in Arcade or VS cup
		if ((gGT->gameMode2 & CUP_ANY_KIND) == 0)
		{
			titleString = data.AdvCups[cupID].lngIndex_CupName;
		}

		// If Arcade or VS cup
		else
		{
			titleString = data.ArcadeCups[cupID].lngIndex_CupName;
		}
	}

	// title text
	const char *title = !frame->totals
	                        ? LevelInfo_DisplayTitle(gGT->levelID, sdata->lngStrings, customTitle, sizeof(customTitle))
	                        : sdata->lngStrings[titleString];
	if (customCup && frame->totals && gGT->cup.trackIndex != trackCount - 1)
	{
		ContentText_Copy(cupTitle, sizeof(cupTitle), sdata->customCupRace.name);
		ContentText_Scroll(cupTitle, gGT->pushBuffer_UI.rect.w - 32, FONT_BIG, gGT->timer);
		title = cupTitle;
	}
	DecalFont_DrawLine((char *)title, drawPos.x, drawPos.y + UI_CUP_STANDINGS_TITLE_Y_OFFSET, FONT_BIG, JUSTIFY_CENTER | ORANGE);

	DecalFont_DrawLine(sdata->lngStrings[LNG_STANDINGS], drawPos.x, drawPos.y, FONT_BIG, JUSTIFY_CENTER | ORANGE);

	// 24 characters, in case of other
	// languages with longer text
	char text[24];

	// TRACK 1/4, 2/4, 3/4, 4/4
	snprintf(text, sizeof(text), "%s %ld/%d",

	        sdata->lngStrings[LNG_TRACK],

	        // Track Index (0, 1, 2, 3) + 1
	        CTR_PRINTF_PSX_LONG(gGT->cup.trackIndex + 1), trackCount);

	DecalFont_DrawLine(text, drawPos.x, drawPos.y + UI_CUP_STANDINGS_TRACK_TEXT_Y_OFFSET, FONT_SMALL, JUSTIFY_CENTER | ORANGE);

	int rectX = gGT->pushBuffer_UI.rect.x;
	int rectW = gGT->pushBuffer_UI.rect.w;

	int *points = &data.cupPointsPerPosition[0];

	vsCupIconOffsetX = 0;
	const bool expandedGrid = numDrivers > RACE_FIELD_FULL_GRID_RACERS;
	for (i = 0; i < frame->visibleIcons && i < numDrivers; i++)
	{
		s16 iconTargetY;
		iconColumnOffset = (s16)i;
		if (expandedGrid)
		{
			int row;
			iconTargetX = UI_ResultGrid_X(rectX, rectW, numDrivers, i, &row);
			iconTargetY = row ? UI_CUP_STANDINGS_ICON_BOTTOM_ROW_Y : UI_CUP_STANDINGS_ICON_TOP_ROW_Y;
		}
		// If you are in Purple Gem Cup with retail's five-racer lineup
		else if (!customCup && (cupID == CUP_ID_PURPLE_GEM) && (numDrivers == UI_CUP_STANDINGS_PURPLE_GEM_RETAIL_DRIVERS))
		{
			iconTargetY = UI_CUP_STANDINGS_ICON_PURPLE_GEM_ROW_Y;
			iconTargetX = rectX;
			iconColumnOffset = (s16)((rectW - UI_CUP_STANDINGS_ICON_LEFT_MARGIN) / UI_CUP_STANDINGS_PURPLE_GEM_RETAIL_DRIVERS) * iconColumnOffset +
			                   UI_CUP_STANDINGS_ICON_RIGHT_MARGIN;
			goto AddIconColumnOffset;
		}

		// Everything else, so a co-op Purple Gem Cup stands like any other six-racer cup
		else
		{
			// If you're in a six-racer lineup
			if (numDrivers == UI_CUP_STANDINGS_SIX_DRIVER_COUNT)
			{
				iconTargetY = UI_CUP_STANDINGS_ICON_TOP_ROW_Y;

				if (i < 3)
				{
					iconTargetX = rectX;
					iconColumnOffset = UI_CUP_STANDINGS_ICON_SLOT_X * iconColumnOffset + UI_CUP_STANDINGS_ICON_LEFT_MARGIN;
				}

				else
				{
					iconColumnOffset = iconColumnOffset + -2;

				IconBottomRow:
					iconTargetY = UI_CUP_STANDINGS_ICON_BOTTOM_ROW_Y;

					iconTargetX = rectX;
					iconColumnOffset = UI_CUP_STANDINGS_ICON_SLOT_X * iconColumnOffset + UI_CUP_STANDINGS_ICON_SLOT_X;
				}
			}

			// Every other lineup splits into two rows
			else
			{
				// If VS cup of any kind
				if (gGT->numBotsNextGame == 0)
				{
					iconTargetY = UI_CUP_STANDINGS_ICON_VS_ROW_Y;
					iconTargetX =
					    rectX + (s16)((rectW - (numDrivers * UI_CUP_STANDINGS_ICON_SLOT_W) + UI_CUP_STANDINGS_ICON_VS_CENTER_BIAS) / 2) + vsCupIconOffsetX;
					goto HaveIconTargetPos;
				}

				iconTargetY = UI_CUP_STANDINGS_ICON_TOP_ROW_Y;
				if (3 < i)
				{
					iconColumnOffset = iconColumnOffset + -4;
					goto IconBottomRow;
				}

				iconTargetX = rectX;
				iconColumnOffset = UI_CUP_STANDINGS_ICON_SLOT_X * iconColumnOffset + UI_CUP_STANDINGS_ICON_LEFT_MARGIN;
			}

		AddIconColumnOffset:
			iconTargetX = iconTargetX + iconColumnOffset;
		}

	HaveIconTargetPos:

		if (frame->timer <= UI_CUP_STANDINGS_PAGE_TRANSITION_FRAME)
		{
			iconStartX = UI_CUP_STANDINGS_TITLE_END_X;
			iconEndX = (int)iconTargetX;
			animationFrame = frame->timer - (i * UI_CUP_STANDINGS_ICON_REVEAL_STEP_FRAMES);
		}

		else
		{
			iconStartX = (int)iconTargetX;
			iconEndX = UI_CUP_STANDINGS_TITLE_START_X;
			animationFrame = frame->timer - UI_CUP_STANDINGS_PAGE_TRANSITION_FRAME;
		}

		// Interpolate fly-in variables over 0x14 frames
		drawPos = UI_CupStandings_Position(iconStartX, iconTargetY, iconEndX, iconTargetY, animationFrame, phase);

		// %d
		sprintf(text, (char *)&sdata->s_int, i + 1);

		DecalFont_DrawLine(text, drawPos.x + UI_CUP_STANDINGS_PLACE_TEXT_X_OFFSET, drawPos.y + UI_CUP_STANDINGS_PLACE_TEXT_Y_OFFSET, FONT_SMALL, RED);

		struct Driver *d;

		// If this is the first screen of cup standings,
		// where you see just amount of points added
		if (!frame->totals)
		{
			// get driver in order of race rank (for one track)
			d = gGT->driversInRaceOrder[i];
		}

		// if this is not the first page,
		// so now you see total points of drivers
		else
		{
			// get driver in order of cup rank (for collection of tracks)
			d = gGT->drivers[data.cupPositionPerPlayer[i]];
		}

		// Draw character icon
		struct Icon *icon = LOAD_GetCharacterIcon(Character_FromDriver(d->driverID));
		UI_DrawDriverIcon(icon,

		                  drawPos.x, drawPos.y, &gGT->backBuffer->primMem,

		                  gGT->pushBuffer_UI.ptrOT, TRANS_50_DECAL, UI_CUP_STANDINGS_ICON_SCALE,
		                  MakeColorPacked(UI_CUP_STANDINGS_ICON_NEUTRAL_CHANNEL, UI_CUP_STANDINGS_ICON_NEUTRAL_CHANNEL, UI_CUP_STANDINGS_ICON_NEUTRAL_CHANNEL));

		// If this is the first screen of cup standings,
		// where you see just amount of points added
		if (!frame->totals)
		{
			int awardedPoints = UI_CupPoints_ForPosition(points, gGT->numPlyrCurrGame, gGT->numBotsNextGame, i);

			*(int *)&text[0] = '+' + (('0' + awardedPoints) << 8);
		}

		// if this is not the first page,
		// so now you see total points of drivers
		else
		{
			// The amount of points that each player has, in a cup
			sprintf(text, &sdata->s_longInt[0], gGT->cup.points[data.cupPositionPerPlayer[i]]);
		}

		vsCupIconOffsetX = vsCupIconOffsetX + UI_CUP_STANDINGS_ICON_SLOT_W;

		if (expandedGrid)
		{
			// The 60-pixel cells leave little room beside the portrait. Center the
			// points below it; widescreen compression preserves the icon's center.
			int width = icon ? FP_Mult(icon->texLayout.u1 - icon->texLayout.u0, UI_CUP_STANDINGS_ICON_SCALE) : 0;
			int height = icon ? FP_Mult(icon->texLayout.v2 - icon->texLayout.v0, UI_CUP_STANDINGS_ICON_SCALE) : 0;
			DecalFont_DrawLine(text, drawPos.x + width / 2, drawPos.y + height + UI_CUP_STANDINGS_EXPANDED_POINTS_GAP,
			                   FONT_SMALL, JUSTIFY_CENTER | PERIWINKLE);
		}
		else
		{
			DecalFont_DrawLine(text, drawPos.x + UI_CUP_STANDINGS_POINTS_TEXT_X_OFFSET, drawPos.y + UI_CUP_STANDINGS_POINTS_TEXT_Y_OFFSET,
			                   FONT_BIG, PERIWINKLE);
		}
	}

	if (!frame->totals)
	{
		drawPos = UI_CupStandings_Position(UI_CUP_STANDINGS_PANEL_X, pageEnterY, UI_CUP_STANDINGS_PANEL_X,
		                                  UI_CUP_STANDINGS_PANEL_Y, frame->timer, phase);
	}
	else if (frame->timer <= UI_CUP_STANDINGS_PAGE_TRANSITION_FRAME)
	{
		drawPos.x = UI_CUP_STANDINGS_PANEL_X;
		drawPos.y = UI_CUP_STANDINGS_PANEL_Y;
	}
	else
	{
		drawPos = UI_CupStandings_Position(UI_CUP_STANDINGS_PANEL_X, UI_CUP_STANDINGS_PANEL_Y, UI_CUP_STANDINGS_PANEL_X,
		                                  pageExitY, frame->timer - UI_CUP_STANDINGS_PAGE_TRANSITION_FRAME, phase);
	}

	RECT r;
	r.x = drawPos.x;
	r.y = drawPos.y;
	r.w = UI_CUP_STANDINGS_PANEL_W;
	r.h = UI_CUP_STANDINGS_PANEL_H;

	// Draw 2D Menu rectangle background
	RECTMENU_DrawInnerRect(&r, 4, gGT->backBuffer->otMem.uiOT);

	if (frame->prompt)
	{
		DecalFont_DrawLine(sdata->lngStrings[LNG_PRESS_TO_CONTINUE], UI_CUP_STANDINGS_PRESS_X, UI_CUP_STANDINGS_PRESS_Y,
		                   FONT_BIG, JUSTIFY_CENTER | ORANGE);
	}
}

void UI_CupStandings_Finish(const struct CupStandingsFrame *frame)
{
	if (frame->timer < UI_CUP_STANDINGS_DONE_FRAME)
	{
		if (frame->prompt && (sdata->AnyPlayerTap & UI_CUP_STANDINGS_CONFIRM_BUTTONS))
		{
			sdata->framesSinceRaceEnded = UI_CUP_STANDINGS_PAGE_TRANSITION_FRAME;
			sdata->menuReadyToPass |= UI_CUP_STANDINGS_PAGE_OVERALL_POINTS;
			RECTMENU_ClearInput();
		}
		return;
	}

	struct GameTracker *gGT = sdata->gGT;
	const int numDrivers = frame->numDrivers;
	const int trackCount = frame->trackCount;
	const int cupID = frame->cupID;
	const bool customCup = frame->customCup;
	const int *points = data.cupPointsPerPosition;
	int i;
	sdata->numIconsEOR = 1;
	sdata->framesSinceRaceEnded = 0;
	sdata->menuReadyToPass &= ~(UI_CUP_STANDINGS_MENU_READY_END_OPTIONS | UI_CUP_STANDINGS_PAGE_TRACK_POINTS |
	                            UI_CUP_STANDINGS_PAGE_OVERALL_POINTS);
	if (!frame->totals)
	{
		sdata->menuReadyToPass |= UI_CUP_STANDINGS_PAGE_TRACK_POINTS;
		for (i = 0; i < numDrivers; i++)
		{
			const int driver = gGT->driversInRaceOrder[i]->driverID;
			gGT->cup.points[driver] += UI_CupPoints_ForPosition(points, gGT->numPlyrCurrGame, gGT->numBotsNextGame, i);
		}
		UI_CupStandings_UpdateCupRanks();
	}
	else
	{
		gGT->hudFlags |= HUD_FLAG_RACE_HUD;
		gGT->hudFlags &= HUD_FLAG_CLEAR_CUP_STANDINGS_MASK;

		// Increment Track Number by 1 (0-3 in the cup)
		gGT->cup.trackIndex++;

		int cupTrack = gGT->cup.trackIndex;

		// If this is not the last race in the cup
		if (cupTrack < trackCount)
		{
			int nextLevelID;

			// If not in Arcade or VS cup
			if (customCup)
			{
				int laps;
				if (CustomCupRace_Advance(&sdata->customCupRace) != CUSTOM_CUP_ADVANCE_NEXT ||
				    !CustomCupRace_Current(&sdata->customCupRace, &nextLevelID, &laps))
				{
					return;
				}
				gGT->numLaps = laps;
			}
			else if ((gGT->gameMode2 & CUP_ANY_KIND) == 0)
			{
				nextLevelID = AdventureSession_CupTrack(cupID, cupTrack);
			}

			// If Arcade or VS cup
			else
			{
				nextLevelID = data.ArcadeCups[cupID].CupTrack[cupTrack].trackID;
			}

			MainRaceTrack_RequestLoad(nextLevelID);
		}

		// If this was the last race in the cup
		// If the cup is over
		else
		{
			if ((gGT->gameMode2 & CUP_ANY_KIND) != 0)
			{
				UI_CupStandings_FinalizeCupRanks();
			}

			gGT->cup.trackIndex = 0;

			// Array with the final ranking of each player
			int *ranks = &data.cupPositionPerPlayer[0];
			for (i = 0; i < numDrivers; i++)
			{
				struct Driver *d;
				d = gGT->drivers[ranks[i]];

				// If driver is not nullptr
				if (d != 0)
				{
					// Set final ranking of each player
					d->driverRank = (s16)i;
				}
			}
			memset(gGT->cup.points, 0, sizeof(gGT->cup.points));

			Podium_InitModels(gGT);

			i = gGT->cup.cupID;

			// If this is an Adventure Cup
			if ((gGT->gameMode2 & CUP_ANY_KIND) == 0)
			{
				// Array with the ranking of each player
				gGT->levelID = i + ADVENTURE_CUP_SYNTHETIC_LEVEL_ID_BASE;

				// when loading is done,
				// remove flag for adventure cup
				sdata->Loading.OnBegin.RemBitsConfig0 |= ADVENTURE_CUP;

				// If the human side won the cup. The loop above has already turned
				// the cup standings into driverRank values, so the Adventure round
				// rule reads them directly: a lone racer has to be cup champion, and
				// a co-op pair shares one result and has to hold the top two places,
				// in either order. Retail only looked at cupPositionPerPlayer[0],
				// which makes the cup belong to player 1 alone and ignores the
				// partner entirely.
				if (MainGameEnd_AdventureRaceWon(gGT))
				{
					if (AdventureSession_GrantPad(ADV_EVENT_GEM_CUP, AdventureSession_PadOfLevel(gGT->levelID), 0))
					{
						// unlock Roo, Papu, Joe, Pinstripe, FCrash
						int bitIndex = GAME_UNLOCK_BIT_BOSS_CHARACTER_FIRST + i;
						UNLOCK_ADV_BIT(sdata->gameSave.progress.unlocks, bitIndex);

						// Set podium reward model to what the cup gave
						gGT->podiumRewardID = AdventureSession_ShowPrize();
					}

					// reset counter for number of times you lost cup, to zero
					sdata->advProgress.timesLostCupRace[gGT->cup.trackIndex] = 0;
				}

				// If the human side did not win the cup
				else
				{
					if (sdata->advProgress.timesLostCupRace[gGT->cup.trackIndex] < UI_CUP_STANDINGS_MAX_CUP_LOSSES)
					{
						sdata->advProgress.timesLostCupRace[gGT->cup.trackIndex]++;
					}
				}
			}

			// If this is not an Adventure Cup
			else
			{
				// === Naughty Dog Bug ===
				// If driver[1] is an AI in a 1P cup,
				// then you still get completion credit

				// If Player 1 or Player 2 won the cup
				if (!customCup && ((gGT->drivers[0]->driverRank == 0) || ((gGT->drivers[1]->driverRank == 0) &&

				                                           // If you're in Arcade Mode
				                                           ((gGT->gameMode1 & ARCADE_MODE) != 0))))
				{
					int difficulty = (gGT->arcadeDifficulty / UI_CUP_STANDINGS_ARCADE_DIFFICULTY_DIVISOR) - 1;
					if (difficulty > UI_CUP_STANDINGS_MAX_ARCADE_DIFFICULTY)
					{
						difficulty = UI_CUP_STANDINGS_MAX_ARCADE_DIFFICULTY;
					}

					u32 *rewardsSet = &sdata->gameSave.progress.unlocks[0];

					int baseIndex = sdata->UnlockBitIndex.CupCompletion_prev[difficulty];

					// if track was not unlocked "previously",
					// this writes when TakeCupProgress is saved
					int bitIndex = baseIndex + gGT->cup.cupID;
					if (!CHECK_ADV_BIT(rewardsSet, bitIndex))
					{
						// lets 233 know to prompt the Save Game box
						gGT->gameMode2 |= CUP_NEW_WIN;

						baseIndex = sdata->UnlockBitIndex.CupCompletion_curr[difficulty];

						bitIndex = baseIndex + gGT->cup.cupID;
						UNLOCK_ADV_BIT(rewardsSet, bitIndex);

						b32 boolUnlockMap = true;
						for (i = 0; i < UI_CUP_STANDINGS_TRACKS_PER_CUP; i++)
						{
							// if any of four cups on this difficulty was not won
							bitIndex = baseIndex + i;
							if (!CHECK_ADV_BIT(rewardsSet, bitIndex))
							{
								// you dont deserve to unlock a battle map
								boolUnlockMap = false;
								break;
							}
						}

						// If new Battle unlocked
						if (boolUnlockMap)
						{
							bitIndex = sdata->UnlockBitIndex.UnlockBattleMap[difficulty];
							UNLOCK_ADV_BIT(rewardsSet, bitIndex);

							// battle map is now unlocked (233 overlay)
							gGT->gameMode2 |= CUP_NEW_BATTLE;
						}
					}
				}

				// Set podium's reward model to "Empty"
				gGT->podiumRewardID = STATIC_BIG1;
			}

			if (customCup && g_config.skipPodiumCeremonies)
			{
				// Custom cups have no completion rewards or save prompt to process at the podium.
				sdata->mainMenuState = MAIN_MENU_TITLE;
				gGT->gameMode1 = (gGT->gameMode1 | MAIN_MENU) & ~ADVENTURE_ARENA;
				gGT->gameMode2 &= ~VEH_FREEZE_PODIUM;
				gGT->podiumRewardID = NOFUNC;
				RaceFlag_SetDrawOrder(0);
				MainRaceTrack_RequestLoad(MAIN_MENU_LEVEL);
			}
			else
			{
				// Standard cups still need the podium's progress-save prompt.
				MainRaceTrack_RequestLoad((gGT->gameMode2 & CUP_ANY_KIND) == 0 ? AdventureSession_CupHub() : GEM_STONE_VALLEY);
			}
		}
	}
}
