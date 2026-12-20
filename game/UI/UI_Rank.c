#include "../RenderBucket/ScreenElements.h"
#include <common.h>
#include <character_icon.h>

enum UIRankConstants
{
	UI_RANK_DRIVER_COUNT = 8,
	UI_RANK_VISIBLE_ARCADE_COUNT = 4,
	UI_RANK_VISIBLE_BOSS_COUNT = 2,
	UI_RANK_DRIVER_COUNT_PLUS_ONE = 9,
	UI_RANK_TEXT_X = 0x34,
	UI_RANK_TEXT_START_Y = 0x38,
	UI_RANK_TEXT_SLOT_HEIGHT = 0x1b,
	UI_RANK_ICON_X = 0x14,
	UI_RANK_ICON_BASE_Y = 0x39,
	UI_RANK_ICON_OFFSCREEN_X = -100,
	UI_RANK_ICON_SCALE = FP(1),
	UI_RANK_TRANSITION_FRAMES = 5,
	UI_RANK_DAMAGE_TIMER_FRAMES = 30,
	UI_RANK_DAMAGE_COLOR_STEP = 4,
	UI_RANK_DAMAGE_COLOR_NEUTRAL = 0x808080,
	UI_RANK_DAMAGE_COLOR_MAX_CHANNEL = 0xff,
	UI_RANK_TRACK_DISTANCE_SCALE = 8,
	UI_RANK_TRACK_SCREEN_DIVISOR = 0x1d1,
	UI_RANK_TRACK_SMOOTH_DIVISOR = 0xe,
	UI_RANK_TRACK_SNAP_THRESHOLD = 400,
	UI_RANK_TRACK_ICON_POS_X_OFFSET = 5,
	UI_RANK_TRACK_ICON_POS_Y = 0x66,
	UI_RANK_TRACK_ICON_SCALE = 0x9d8,
	UI_RANK_TRACK_WARPBALL_ICON = 0xe,
	UI_RANK_TRACK_WARPBALL_SCALE = 0x8aa,
	UI_RANK_TRACK_WARPBALL_PROGRESS_SHIFT = 0xc,
	UI_RANK_TRACK_CHECKPOINT_COUNT_LIMIT = 0xff,
};


// UI_Rank_GetDamageColor factors the duplicated inline color-timer logic.

// Draw player icons on left side of screen
// in Arcade mode and Boss mode, and draws
// icons in multiplayer on the midY axis (and warpball)

internal int UI_Rank_GetDamageColor(int driverIndex)
{
	struct GameTracker *gGT = sdata->gGT;
	struct Driver *d = gGT->drivers[driverIndex];

	int damageTimer = d->damageColorTimer;

	// make icon white
	Color color;
	ColorCode_SetPacked(&color, UI_RANK_DAMAGE_COLOR_NEUTRAL);

	// -30 to -1
	if (damageTimer < 0)
	{
		int strength = (damageTimer + UI_RANK_DAMAGE_TIMER_FRAMES) * UI_RANK_DAMAGE_COLOR_STEP;
		color.r = strength;
		color.g = UI_RANK_DAMAGE_COLOR_MAX_CHANNEL - strength;
		color.b = strength;

		// one frame closer to zero
		d->damageColorTimer += 1;
	}

	// 30 to 1
	if (damageTimer > 0)
	{
		int strength = (UI_RANK_DAMAGE_TIMER_FRAMES - damageTimer) * UI_RANK_DAMAGE_COLOR_STEP;
		color.r = UI_RANK_DAMAGE_COLOR_MAX_CHANNEL - strength;
		color.g = strength;
		color.b = strength;

		// one frame closer to zero
		d->damageColorTimer -= 1;
	}

	return color.r | ((u32)color.g << 8) | ((u32)color.b << 16);
}

void UI_DrawRankedDrivers(void)
{
	int driverIndex;
	u32 damageColor;

	struct GameTracker *gGT = sdata->gGT;
	int numPlyr = gGT->numPlyrCurrGame;

	if (numPlyr == 1)
	{
		if (numPlyr + gGT->numBotsNextGame > UI_RANK_DRIVER_COUNT)
		{
			// Read the live standings, not the eight-slot retail animation table.
			for (int rank = 0; rank < UI_RANK_VISIBLE_ARCADE_COUNT; rank++)
			{
				struct Driver *driver = gGT->driversInRaceOrder[rank];
				if (driver == NULL)
				{
					continue;
				}
				const int rowOffset = rank * UI_RANK_TEXT_SLOT_HEIGHT;
				char text[] = {(char)('1' + rank), '\0'};
				DecalFont_DrawLine(text, UI_RANK_TEXT_X, UI_RANK_TEXT_START_Y + rowOffset, FONT_SMALL,
				                   (driver->actionsFlagSet & ACTION_RACE_FINISHED) != 0 ? RED : WHITE);
				const int id = driver->driverID;
				uint64_t parent = screenElements.scope;
				screenElements.scope = ScreenKey(parent, id);
				UI_DrawDriverIcon(LOAD_GetCharacterIcon(Character_FromDriver(id)), UI_RANK_ICON_X,
				                  UI_RANK_ICON_BASE_Y + rowOffset, &gGT->backBuffer->primMem, gGT->pushBuffer_UI.ptrOT, 1,
				                  UI_RANK_ICON_SCALE, UI_Rank_GetDamageColor(id));
				screenElements.scope = parent;
			}
			return;
		}
		int numRacers = 0;
		int numRacersFinished = 0;

		for (driverIndex = 0; driverIndex < UI_RANK_DRIVER_COUNT; driverIndex++)
		{
			struct Driver *driver = gGT->drivers[driverIndex];
			if (driver == NULL)
			{
				continue;
			}
			numRacers++;

			if (data.rankIconsTransitionTimer[driverIndex] == 0)
			{
				data.rankIconsDesired[driverIndex] = driver->driverRank;
			}

			if ((driver->actionsFlagSet & ACTION_RACE_FINISHED) != 0)
			{
				numRacersFinished++;
			}
		}

		// Default for Arcade: Show 4 racers
		int visibleRankCount = UI_RANK_VISIBLE_ARCADE_COUNT;

		if (IS_BOSS_RACE(gGT->gameMode1))
		{
			// Show 2 racers
			visibleRankCount = UI_RANK_VISIBLE_BOSS_COUNT;
		}
		if (numRacers < visibleRankCount)
		{
			visibleRankCount = numRacers;
		}

		// height to draw rank (this bitshifts later)
		int rankTextY = UI_RANK_TEXT_START_Y << 16;

		for (int rankLineIndex = 0; rankLineIndex < visibleRankCount; rankLineIndex++)
		{
			// make the text white by default
			s16 txtColor = WHITE;

			// if racer has finished the race
			if (rankLineIndex < numRacersFinished)
			{
				// make the text red
				txtColor = RED;
			}

			// draw rank number: '1', '2', '3', '4'
			sdata->s_spacebar[0] = (char)rankLineIndex + '1';
			DecalFont_DrawLine(&sdata->s_spacebar[0], UI_RANK_TEXT_X, rankTextY >> 0x10, FONT_SMALL, txtColor);

			// add to Y, which mekes it lower on screen
			rankTextY = rankTextY + (UI_RANK_TEXT_SLOT_HEIGHT << 16);
		}

		for (driverIndex = 0; driverIndex < UI_RANK_DRIVER_COUNT; driverIndex++)
		{
			s16 *curr = &data.rankIconsCurr[driverIndex];
			s16 *des = &data.rankIconsDesired[driverIndex];

			if (
			    // if player structure pointer is not nullptr
			    (gGT->drivers[driverIndex] != 0) &&

			    // if you haven't gotten to the last driver
			    ((*des + 1) < UI_RANK_DRIVER_COUNT_PLUS_ONE))
			{
				damageColor = UI_Rank_GetDamageColor(driverIndex);
				s16 *transitionTimer = &data.rankIconsTransitionTimer[driverIndex];

				// placeholder
				Point pos = {.x = UI_RANK_ICON_OFFSCREEN_X};

				// icon not transitioning
				if (*transitionTimer == 0)
				{
					// get absolute pos-rank of driver
					int desiredRank = *des;

					// if current == desired
					if (desiredRank == *curr)
					{
						// if top positions

						if (desiredRank < UI_RANK_VISIBLE_ARCADE_COUNT)
						{
							pos.x = UI_RANK_ICON_X;
							pos.y = desiredRank * UI_RANK_TEXT_SLOT_HEIGHT + UI_RANK_ICON_BASE_Y;
						}
						else
						{
							continue;
						}
					}
				}

				SVec2 iconPos = {.x = pos.x, .y = pos.y};
				s16 iconScale = UI_RANK_ICON_SCALE;

				int isTransitioning = (pos.x == UI_RANK_ICON_OFFSCREEN_X);

				// === Icon Transitioning ===
				if (isTransitioning)
				{
					UI_Lerp2D_Angular(&iconPos, *curr, *des, *transitionTimer);
					pos.x = iconPos.x;
					pos.y = iconPos.y;
				}

				uint64_t parent = screenElements.scope;
				screenElements.scope = ScreenKey(parent, driverIndex);
				UI_DrawDriverIcon(

				    LOAD_GetCharacterIcon(Character_FromDriver(driverIndex)),

				    pos.x, pos.y, &gGT->backBuffer->primMem,

				    gGT->pushBuffer_UI.ptrOT,

				    1, iconScale, damageColor);
				screenElements.scope = parent;

				if (isTransitioning)
				{
					transitionTimer[0]++;

					if (*transitionTimer >= UI_RANK_TRANSITION_FRAMES)
					{
						*transitionTimer = 0;
						*curr = *des;
					}
				}
			}
		}
	}

	// if this is multiplayer
	else
	{
		int totalNumDrivers = numPlyr + gGT->numBotsNextGame;

		for (driverIndex = 0; driverIndex < totalNumDrivers; driverIndex++)
		{
			damageColor = UI_Rank_GetDamageColor(driverIndex);

			// The resident table is followed by the missile warning timers.
			s16 *trackIconX = driverIndex < UI_RANK_DRIVER_COUNT ? &data.rankIconsTransitionTimer[driverIndex] : NULL;
			u16 targetTrackX;

			if (
			    // if racer is in first lap and
			    (gGT->drivers[driverIndex]->lapIndex == 0) &&

			    // racer crossed the startline backwards
			    // this is when race starts and you're behind the finish line
			    ((gGT->drivers[driverIndex]->actionsFlagSet & ACTION_BEHIND_START_LINE) != 0))
			{
			TrackIconAtStart:
				// icon posX is zero,
				// dont go to end of lap on the graph
				targetTrackX = 0;
			}
			else
			{
				// length of track
				int trackLength = gGT->level1->ptr_restart_points[0].distToFinish * UI_RANK_TRACK_DISTANCE_SCALE;
				int driverProgress = trackLength - gGT->drivers[driverIndex]->distanceToFinish_curr;
				int trackScreenUnit = trackLength / UI_RANK_TRACK_SCREEN_DIVISOR;

				// divide distanceToFinish by screen width
				targetTrackX = (u16)(driverProgress / trackScreenUnit);

				if ((s16)targetTrackX < 0)
				{
					goto TrackIconAtStart;
				}
			}

			// posX
			u16 currentTrackX = trackIconX != NULL ? *trackIconX : targetTrackX;
			int targetTrackXInt = targetTrackX;
			int delta = targetTrackXInt - (s16)currentTrackX;

			if (delta < 0)
			{
				delta = -delta;
			}
			u32 step = delta / UI_RANK_TRACK_SMOOTH_DIVISOR;
			if ((step & 0xffff) == 0)
			{
				step = 1;
			}
			int nextTrackXInt = currentTrackX + step;
			u16 nextTrackX = (u16)nextTrackXInt;
			b32 passedTarget;
			if ((s16)currentTrackX < targetTrackXInt)
			{
				passedTarget = targetTrackXInt < (s16)nextTrackXInt;
			}
			else
			{
				nextTrackXInt = currentTrackX - step;
				nextTrackX = (u16)nextTrackXInt;
				passedTarget = (s16)nextTrackXInt < targetTrackXInt;
			}
			if (passedTarget)
			{
				nextTrackX = targetTrackX;
			}
			int snapDelta = (int)targetTrackX - (int)nextTrackX;
			if (snapDelta < 0)
			{
				snapDelta = -snapDelta;
			}

			if (UI_RANK_TRACK_SNAP_THRESHOLD < snapDelta)
			{
				nextTrackX = targetTrackX;
			}

			int posX = nextTrackX + UI_RANK_TRACK_ICON_POS_X_OFFSET;
			int posY = UI_RANK_TRACK_ICON_POS_Y;
			Color color;
			ColorCode_SetPacked(&color, damageColor);

			uint64_t parent = screenElements.scope;
			screenElements.scope = ScreenKey(parent, driverIndex);
			DecalHUD_DrawPolyGT4(LOAD_GetCharacterIcon(Character_FromDriver(driverIndex)), posX, posY,

			                     // pointer to PrimMem struct
			                     &gGT->backBuffer->primMem,

			                     // pointer to OT memory
			                     gGT->pushBuffer_UI.ptrOT,

			                     // color data
			                     color, color, color, color,

			                     TRANS_50_DECAL, UI_RANK_TRACK_ICON_SCALE);
			screenElements.scope = parent;

			if (trackIconX != NULL)
			{
				*trackIconX = nextTrackX;
			}
		}

		for (struct Thread *warpballThread = gGT->threadBuckets[TRACKING].thread; warpballThread != 0; warpballThread = warpballThread->siblingThread)
		{
			// Get Instance from Thread
			struct Instance *warpballInst = warpballThread->inst;

			// if not warpball, skip
			if (warpballInst->model->id != DYNAMIC_WARPBALL)
			{
				continue;
			}

			// pointer to path data
			struct CheckpointNode *cn = gGT->level1->ptr_restart_points;

			struct TrackerWeapon *tw = warpballInst->thread->object;

			int checkpointIndex = ((s32)tw->ptrNodeCurr - (s32)cn) / (s32)sizeof(struct CheckpointNode);

			if (((u32)(gGT->level1->cnt_restart_points - 1) >= UI_RANK_TRACK_CHECKPOINT_COUNT_LIMIT) || (checkpointIndex < 0))
			{
				continue;
			}

			const s32 *warpballPos = &warpballInst->matrix.t[0];

			struct CheckpointNode *cn0 = &cn[checkpointIndex];
			struct CheckpointNode *cn1 = &cn[cn0->nextIndex_forward];
			struct CheckpointNode *cn2 = &cn[cn1->nextIndex_forward];

			SVec3 trackDir = {
			    .x = cn1->pos.x - cn2->pos.x,
			    .y = cn1->pos.y - cn2->pos.y,
			    .z = cn1->pos.z - cn2->pos.z,
			};
			MATH_VectorNormalize(&trackDir);

			SVec3 warpDelta = {
			    .x = warpballPos[0] - cn1->pos.x,
			    .y = warpballPos[1] - cn1->pos.y,
			    .z = warpballPos[2] - cn1->pos.z,
			};

			CTR_GteLoadRotRow0SVec3(&trackDir);
			CTR_GteLoadSVec3V0(&warpDelta);
			gte_mvmva(0, 0, 0, 3, 0);
			int projectedDistance = CTR_GteReadMAC1();

			int trackProgress = cn1->distToFinish * UI_RANK_TRACK_DISTANCE_SCALE + (projectedDistance >> UI_RANK_TRACK_WARPBALL_PROGRESS_SHIFT);
			int trackLength = gGT->level1->ptr_restart_points[0].distToFinish * UI_RANK_TRACK_DISTANCE_SCALE;
			int wrappedProgress = trackProgress % trackLength;
			if (wrappedProgress == 0)
			{
				continue;
			}
			int remainingProgress = trackLength - wrappedProgress;
			int trackScreenUnit = trackLength / UI_RANK_TRACK_SCREEN_DIVISOR;
			int posX = (remainingProgress / trackScreenUnit) + UI_RANK_TRACK_ICON_POS_X_OFFSET;
			int posY = UI_RANK_TRACK_ICON_POS_Y;

			DecalHUD_DrawWeapon(
			    // warpball icon
			    gGT->ptrIcons[UI_RANK_TRACK_WARPBALL_ICON], posX, posY,

			    // pointer to PrimMem struct
			    &gGT->backBuffer->primMem,

			    // pointer to OT memory
			    gGT->pushBuffer_UI.ptrOT,

			    TRANS_50_DECAL, UI_RANK_TRACK_WARPBALL_SCALE, 1);
		}
	}
}
