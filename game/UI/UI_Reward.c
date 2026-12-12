#include <common.h>

enum
{
	UI_LAP_TIME_LAPS_PER_PLAYER = 7,
	UI_LAP_TIME_TICKS_PER_SECOND = 0x3c0,
	UI_LAP_TIME_TICKS_PER_TEN_SECONDS = 0x2580,
	UI_LAP_TIME_TICKS_PER_MINUTE = 0xe100,
	UI_LAP_TIME_MAX_MINUTES = 9,
	UI_LAP_TIME_SECONDS_TENS_MOD = 6,
	UI_LAP_TIME_DECIMAL_BASE = 10,
	UI_LAP_TIME_CENTISECOND_SCALE = 100,

	UI_REWARD_WUMPA_SHINE_CENTER = 0x80,
	UI_REWARD_WUMPA_SHINE_SHIFT = 4,
	UI_REWARD_PICKUP_ROT_SLOW = 0x40,
	UI_REWARD_PICKUP_ROT_FAST = 0x80,
	UI_REWARD_HUD_VISIBLE_WORD_MASK = 0xff0100,
	UI_REWARD_HUD_VISIBLE_WORD_VALUE = 0x100,
	UI_REWARD_FADE_VISIBLE_MIN = 0xfff,
	UI_REWARD_CTR_LETTER_BASE_SCALE = 0x800,
	UI_REWARD_CTR_LETTER_NEGATIVE_SCALE_BIAS = 0x401,
	UI_REWARD_CTR_LETTER_ROT_SHIFT = 10,
	UI_REWARD_CTR_LETTER_ROT_STEP = 0x200,
};

static const u32 UI_REWARD_PICKUP_COLOR = 0xffff0000u;

static struct Driver *UI_Reward_FindFruitDriver(struct GameTracker *gGT, struct Instance *inst)
{
	for (int playerIndex = 0; playerIndex < gGT->numPlyrCurrGame; playerIndex++)
	{
		struct Driver *driver = gGT->drivers[playerIndex];

		if ((driver != NULL) && (driver->instFruitDisp == inst))
		{
			return driver;
		}
	}

	return NULL;
}

void UI_SaveLapTime(int numLaps, int lapTime, s16 driverID)
{
	int playerLapIndex = ((int)driverID * UI_LAP_TIME_LAPS_PER_PLAYER) + numLaps;
	int numMinutes = lapTime / UI_LAP_TIME_TICKS_PER_MINUTE;

	sdata->LapTimes.minuteUnits[playerLapIndex] = numMinutes;

	if (UI_LAP_TIME_MAX_MINUTES < numMinutes)
	{
		sdata->LapTimes.minuteUnits[playerLapIndex] = UI_LAP_TIME_MAX_MINUTES;
		sdata->LapTimes.secondTens[playerLapIndex] = UI_LAP_TIME_SECONDS_TENS_MOD - 1;
		sdata->LapTimes.secondUnits[playerLapIndex] = UI_LAP_TIME_DECIMAL_BASE - 1;
		sdata->LapTimes.centisecondTens[playerLapIndex] = UI_LAP_TIME_DECIMAL_BASE - 1;
		sdata->LapTimes.centisecondUnits[playerLapIndex] = UI_LAP_TIME_DECIMAL_BASE - 1;
		return;
	}

	sdata->LapTimes.secondTens[playerLapIndex] = (lapTime / UI_LAP_TIME_TICKS_PER_TEN_SECONDS) % UI_LAP_TIME_SECONDS_TENS_MOD;
	sdata->LapTimes.secondUnits[playerLapIndex] = (lapTime / UI_LAP_TIME_TICKS_PER_SECOND) % UI_LAP_TIME_DECIMAL_BASE;
	sdata->LapTimes.centisecondTens[playerLapIndex] = (CTR_MipsMulLo(lapTime, UI_LAP_TIME_DECIMAL_BASE) / UI_LAP_TIME_TICKS_PER_SECOND) % UI_LAP_TIME_DECIMAL_BASE;
	sdata->LapTimes.centisecondUnits[playerLapIndex] = (CTR_MipsMulLo(lapTime, UI_LAP_TIME_CENTISECOND_SCALE) / UI_LAP_TIME_TICKS_PER_SECOND) % UI_LAP_TIME_DECIMAL_BASE;
}

void UI_ThTick_CountPickup(struct Thread *bucket)
{
	struct GameTracker *gGT = sdata->gGT;
	struct UiElement3D *obj = bucket->object;
	struct Instance *inst = bucket->inst;
	b32 isTimeCrate = inst->model->id == STATIC_TIME_CRATE_01;
	struct Driver *fruitDriver = NULL;
	b32 hideFinishedFruit = false;

	inst->colorRGBA = UI_REWARD_PICKUP_COLOR;

	if (!isTimeCrate)
	{
		if (sdata->fullDetailSplitScreenLevel)
		{
			fruitDriver = UI_Reward_FindFruitDriver(gGT, inst);
			hideFinishedFruit = (fruitDriver == NULL) || ((fruitDriver->actionsFlagSet & ACTION_RACE_FINISHED) != 0) ||
			                    ((gGT->gameMode1 & END_OF_RACE) != 0);
		}
		else if (gGT->numPlyrCurrGame == 1)
		{
			fruitDriver = gGT->drivers[0];
			// Relic and crystal results have no place for the Chaos Wumpa model.
			hideFinishedFruit = fruitDriver != NULL && (gGT->gameMode1 & (RELIC_RACE | CRYSTAL_CHALLENGE)) != 0 &&
			                    (fruitDriver->actionsFlagSet & ACTION_RACE_FINISHED) != 0;
		}

		if (fruitDriver != NULL)
		{
			inst->alphaScale = (fruitDriver->numWumpas < DRIVER_WUMPA_JUICED_COUNT)
			                       ? 0
			                       : ((s16)sdata->wumpaShineResult - UI_REWARD_WUMPA_SHINE_CENTER) << UI_REWARD_WUMPA_SHINE_SHIFT;
		}
	}

	obj->rot.y += isTimeCrate ? UI_REWARD_PICKUP_ROT_SLOW : UI_REWARD_PICKUP_ROT_FAST;

	MATRIX *mat = &inst->matrix;

	ConvertRotToMatrix(mat, &obj->rot);

	MatrixRotate(mat, &obj->m, mat);

	u32 drawOtagState = CTR_ReadU32LE(&gGT->bool_DrawOTag_InProgress);
	if (((drawOtagState & UI_REWARD_HUD_VISIBLE_WORD_MASK) == UI_REWARD_HUD_VISIBLE_WORD_VALUE) && !hideFinishedFruit)
	{
		inst->flags &= ~HIDE_MODEL;
	}
	else
	{
		inst->flags |= HIDE_MODEL;
	}
}

// Spins a HUD model and shows it while the HUD is on screen.
static void UI_Reward_SpinAndShow(struct Instance *inst, struct UiElement3D *obj)
{
	struct GameTracker *gGT = sdata->gGT;

	obj->rot.y += UI_REWARD_PICKUP_ROT_SLOW;

	Vector_SpecLightSpin2D(inst, &obj->rot, &obj->lightDir);

	MATRIX *mat = &inst->matrix;

	ConvertRotToMatrix(mat, &obj->rot);

	MatrixRotate(mat, &obj->m, mat);

	u32 drawOtagState = CTR_ReadU32LE(&gGT->bool_DrawOTag_InProgress);
	if (((drawOtagState & UI_REWARD_HUD_VISIBLE_WORD_MASK) == UI_REWARD_HUD_VISIBLE_WORD_VALUE) &&
	    (UI_REWARD_FADE_VISIBLE_MIN < gGT->pushBuffer_UI.fadeFromBlack_currentValue))
	{
		inst->flags &= ~HIDE_MODEL;
	}
	else
	{
		inst->flags |= HIDE_MODEL;
	}
}

void UI_ThTick_Reward(struct Thread *bucket)
{
	struct Instance *inst = bucket->inst;
	struct UiElement3D *obj = bucket->object;

	// UI_INSTANCE_InitAll stores only the last per-player token instance in
	// ptrToken. Keep the other copies hidden; otherwise the reward tick makes
	// them visible again over the split-screen Wumpa HUD.
	if (inst->model->id == STATIC_TOKEN && inst != sdata->ptrToken)
	{
		inst->flags |= HIDE_MODEL;
		return;
	}

	UI_Reward_SpinAndShow(inst, obj);
}

void UI_ThTick_CtrLetters(struct Thread *bucket)
{
	struct Instance *inst = bucket->inst;
	struct UiElement3D *obj = bucket->object;

	obj->rot.y += UI_REWARD_PICKUP_ROT_SLOW;

	Vector_SpecLightSpin2D(inst, &obj->rot, &obj->lightDir);

	if (((sdata->gGT->gameMode1 & END_OF_RACE) != 0) && RaceFlag_IsTransitioning())
	{
		inst->scale.x = 0;
		inst->scale.y = 0;
		inst->scale.z = 0;
	}

	SVec3 rot;
	if (inst->scale.x == UI_REWARD_CTR_LETTER_BASE_SCALE)
	{
		rot.y = 0;
	}
	else
	{
		int endOfRaceTransition = (int)inst->scale.x - UI_REWARD_CTR_LETTER_BASE_SCALE;
		if (endOfRaceTransition < 0)
		{
			endOfRaceTransition = (int)inst->scale.x - UI_REWARD_CTR_LETTER_NEGATIVE_SCALE_BIAS;
		}
		rot.y = ((s16)(endOfRaceTransition >> UI_REWARD_CTR_LETTER_ROT_SHIFT) + 1) * UI_REWARD_CTR_LETTER_ROT_STEP;
	}
	rot.x = 0;
	rot.z = 0;

	ConvertRotToMatrix(&inst->matrix, &rot);

	MatrixRotate(&inst->matrix, &obj->m, &inst->matrix);
}

void UI_ThTick_big1(struct Thread *bucket)
{
	struct UiElement3D *obj = bucket->object;
	struct Instance *inst = bucket->inst;
	inst->model = sdata->gGT->modelPtr[STATIC_BIG1];
	// The draw path reveals the second digit only for a two-digit rank.
	if (bucket->childThread != NULL)
	{
		bucket->childThread->inst->flags |= HIDE_MODEL;
	}

	s16 scale = obj->scale;
	CTR_WriteU32LE(&inst->matrix.m[0][0], scale);
	CTR_WriteU32LE(&inst->matrix.m[0][2], 0);
	CTR_WriteU32LE(&inst->matrix.m[1][1], scale);
	CTR_WriteU32LE(&inst->matrix.m[2][0], 0);
	inst->matrix.m[2][2] = scale;

	MatrixRotate(&inst->matrix, &obj->m, &inst->matrix);

	u32 drawOtagState = CTR_ReadU32LE(&sdata->gGT->bool_DrawOTag_InProgress);
	if ((drawOtagState & UI_REWARD_HUD_VISIBLE_WORD_MASK) == UI_REWARD_HUD_VISIBLE_WORD_VALUE)
	{
		inst->flags &= ~HIDE_MODEL;
	}
	else
	{
		inst->flags |= HIDE_MODEL;
	}
}
