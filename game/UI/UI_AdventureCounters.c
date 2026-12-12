#include <common.h>
#include <game/adventure-rules/AdventureSession.h>

// The collectible counters of the adventure hub. The retail adventure keeps its relic, key
// and trophy counters; a custom one shows five in a row, the relic and token counters taking
// turns through their grades and colors.

enum UIAdventureCounter
{
	UI_ADVENTURE_COUNTER_RELIC,
	UI_ADVENTURE_COUNTER_KEY,
	UI_ADVENTURE_COUNTER_TROPHY,
	UI_ADVENTURE_COUNTER_TOKEN,
	UI_ADVENTURE_COUNTER_GEM,
	UI_ADVENTURE_COUNTER_COUNT,
};

enum
{
	// Five counters evenly across the 512 pixels, each with room for its number on the right.
	UI_ADVENTURE_COUNTER_FIRST_X = 36,
	UI_ADVENTURE_COUNTER_STEP_X = 100,
	UI_ADVENTURE_COUNTER_Y = 24,
	UI_ADVENTURE_COUNTER_DEPTH = 512,
	UI_ADVENTURE_COUNTER_TEXT_X = 0x10,
	UI_ADVENTURE_COUNTER_TEXT_Y = -10,
	// Two seconds for each relic grade or token color.
	UI_ADVENTURE_COUNTER_CYCLE_FRAMES = 60,
};

struct UIAdventureCounterModel
{
	s16 model;
	s16 scale;
	b16 rotateToHud;
};

static const struct UIAdventureCounterModel s_adventureCounters[UI_ADVENTURE_COUNTER_COUNT] = {
	[UI_ADVENTURE_COUNTER_RELIC] = {STATIC_RELIC, 3072, true},
	[UI_ADVENTURE_COUNTER_KEY] = {STATIC_KEY, 3072, true},
	[UI_ADVENTURE_COUNTER_TROPHY] = {STATIC_TROPHY, 6144, false},
	[UI_ADVENTURE_COUNTER_TOKEN] = {STATIC_TOKEN, 5120, true},
	[UI_ADVENTURE_COUNTER_GEM] = {STATIC_GEM, 3840, true},
};

static int UI_AdventureCounters_Turn(int turns)
{
	return (AH_FRAME_COUNTER / UI_ADVENTURE_COUNTER_CYCLE_FRAMES) % turns;
}

static u32 UI_AdventureCounters_TokenColor(void)
{
	const s16 *color = data.AdvCups[UI_AdventureCounters_Turn(ADV_RULES_TOKEN_COLOR_COUNT)].color;
	return INST_PackColorRGB(color[0], color[1], color[2]);
}

static void UI_ThTick_AdventureCounter(struct Thread *bucket)
{
	static const u32 relicColors[ADV_RULES_RELIC_GRADE_COUNT] = {INST_COLOR_SAPPHIRE_RELIC, INST_COLOR_GOLD_RELIC, INST_COLOR_PLATINUM_RELIC};
	struct Instance *inst = bucket->inst;

	if (inst->model->id == STATIC_RELIC)
	{
		inst->colorRGBA = relicColors[UI_AdventureCounters_Turn(ADV_RULES_RELIC_GRADE_COUNT)];
	}
	else if (inst->model->id == STATIC_TOKEN)
	{
		inst->colorRGBA = UI_AdventureCounters_TokenColor();
	}
	UI_Reward_SpinAndShow(inst, bucket->object);
}

static void UI_AdventureCounters_BirthModel(int counter)
{
	struct GameTracker *gGT = sdata->gGT;
	const struct UIAdventureCounterModel *icon = &s_adventureCounters[counter];
	struct Model *model = gGT->modelPtr[icon->model];
	if (model == NULL)
	{
		return;
	}

	struct Thread *thread = PROC_BirthWithObject(UI_INSTANCE_THREAD_FLAGS, UI_ThTick_AdventureCounter, "hudcounter", NULL);
	if (thread == NULL)
	{
		return;
	}
	struct Instance *inst = INSTANCE_Birth2D(model, 0, thread);
	thread->inst = inst;
	if (inst == NULL)
	{
		thread->flags |= THREAD_FLAG_DEAD;
		return;
	}

	struct UiElement3D *ui3D = thread->object;
	const int x = UI_ADVENTURE_COUNTER_FIRST_X + counter * UI_ADVENTURE_COUNTER_STEP_X;
	UI_INSTANCE_SetScreenPosition(inst, x, UI_ADVENTURE_COUNTER_Y, UI_ADVENTURE_COUNTER_DEPTH);
	UI_INSTANCE_LightModel(inst, ui3D, icon->model);
	UI_INSTANCE_Orient(inst, ui3D, icon->scale, icon->rotateToHud);
}

void UI_AdventureCounters_Birth(void)
{
	for (int counter = 0; counter < UI_ADVENTURE_COUNTER_COUNT; counter++)
	{
		UI_AdventureCounters_BirthModel(counter);
	}
}

static int UI_AdventureCounters_Count(int counter, const struct AdventureRewardTotals *totals)
{
	const int relics[ADV_RULES_RELIC_GRADE_COUNT] = {totals->sapphireRelics, totals->goldRelics, totals->platinumRelics};

	switch (counter)
	{
	case UI_ADVENTURE_COUNTER_RELIC: return relics[UI_AdventureCounters_Turn(ADV_RULES_RELIC_GRADE_COUNT)];
	case UI_ADVENTURE_COUNTER_KEY: return totals->keys;
	case UI_ADVENTURE_COUNTER_TROPHY: return totals->trophies;
	case UI_ADVENTURE_COUNTER_TOKEN: return AdventureRewardTotals_TokensOfColor(totals, UI_AdventureCounters_Turn(ADV_RULES_TOKEN_COLOR_COUNT));
	default: return totals->gems;
	}
}

void UI_DrawAdventureCounters(void)
{
	struct GameTracker *gGT = sdata->gGT;

	if (!AdventureSession_IsCustom())
	{
		const struct UiElement2D *hud = data.hudStructPtr[gGT->numPlyrCurrGame - 1];
		const s16 shiftX = Widescreen_ScaleWidth(UI_ADVENTURE_COUNTER_TEXT_X);

		UI_DrawNumRelic(hud[UI_HUD_SLOT_RELIC].x + shiftX, hud[UI_HUD_SLOT_RELIC].y + UI_ADVENTURE_COUNTER_TEXT_Y, gGT->drivers[0]);
		UI_DrawNumKey(hud[UI_HUD_SLOT_KEY].x + shiftX, hud[UI_HUD_SLOT_KEY].y + UI_ADVENTURE_COUNTER_TEXT_Y, gGT->drivers[0]);
		UI_DrawNumTrophy(hud[UI_HUD_SLOT_TROPHY].x + shiftX, hud[UI_HUD_SLOT_TROPHY].y + UI_ADVENTURE_COUNTER_TEXT_Y, gGT->drivers[0]);
		return;
	}

	const struct AdventureRewardTotals *totals = &AdventureSession_Progress()->totals;
	for (int counter = 0; counter < UI_ADVENTURE_COUNTER_COUNT; counter++)
	{
		const int x = UI_ADVENTURE_COUNTER_FIRST_X + counter * UI_ADVENTURE_COUNTER_STEP_X + Widescreen_ScaleWidth(UI_ADVENTURE_COUNTER_TEXT_X);
		UI_DrawHudCount(x, UI_ADVENTURE_COUNTER_Y + UI_ADVENTURE_COUNTER_TEXT_Y, UI_AdventureCounters_Count(counter, totals));
	}
}
