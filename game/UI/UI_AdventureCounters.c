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

// Where a reward is counted: its counter, and which of its grades or colors.
struct UIAdventureReward
{
	int counter;
	int variant;
};

static struct UIAdventureReward UI_AdventureCounters_OfReward(int rewardKind)
{
	struct UIAdventureReward reward = {UI_ADVENTURE_COUNTER_COUNT, 0};

	if (rewardKind == ADV_REWARD_KIND_TROPHY)
	{
		reward.counter = UI_ADVENTURE_COUNTER_TROPHY;
	}
	else if (rewardKind == ADV_REWARD_KIND_KEY)
	{
		reward.counter = UI_ADVENTURE_COUNTER_KEY;
	}
	else if (rewardKind >= ADV_REWARD_KIND_RELIC_SAPPHIRE && rewardKind <= ADV_REWARD_KIND_RELIC_PLATINUM)
	{
		reward.counter = UI_ADVENTURE_COUNTER_RELIC;
		reward.variant = rewardKind - ADV_REWARD_KIND_RELIC_SAPPHIRE;
	}
	else if (AdventureRules_TokenColor(rewardKind) >= 0)
	{
		reward.counter = UI_ADVENTURE_COUNTER_TOKEN;
		reward.variant = AdventureRules_TokenColor(rewardKind);
	}
	else if (AdventureRules_GemColor(rewardKind) >= 0)
	{
		reward.counter = UI_ADVENTURE_COUNTER_GEM;
	}
	return reward;
}

// The reward flying into a counter, which is not counted until it lands.
static struct UIAdventureReward UI_AdventureCounters_Incoming(void)
{
	const bool flying = (sdata->gGT->gameMode2 & INC_CUSTOM_PRIZE) != 0;
	return UI_AdventureCounters_OfReward(flying ? AdventureSession_PodiumReward() : ADV_REWARD_KIND_NONE);
}

// The grade or color a counter shows: the incoming one, or each in turn.
static int UI_AdventureCounters_Variant(int counter, int variants)
{
	const struct UIAdventureReward incoming = UI_AdventureCounters_Incoming();
	return incoming.counter == counter ? incoming.variant : (AH_FRAME_COUNTER / UI_ADVENTURE_COUNTER_CYCLE_FRAMES) % variants;
}

static int UI_AdventureCounters_X(int counter)
{
	return UI_ADVENTURE_COUNTER_FIRST_X + counter * UI_ADVENTURE_COUNTER_STEP_X;
}

bool UI_AdventureCounters_AimPrize(int rewardKind, SVec2 *screenPos)
{
	const int counter = UI_AdventureCounters_OfReward(rewardKind).counter;
	if (!AdventureSession_IsCustom() || counter == UI_ADVENTURE_COUNTER_COUNT)
	{
		return false;
	}
	screenPos->x = UI_AdventureCounters_X(counter);
	screenPos->y = UI_ADVENTURE_COUNTER_Y;
	sdata->gGT->gameMode2 |= INC_CUSTOM_PRIZE;
	return true;
}

u32 UI_AdventurePrizeColor(int reward)
{
	static const u32 relicColors[] = {INST_COLOR_SAPPHIRE_RELIC, INST_COLOR_GOLD_RELIC, INST_COLOR_PLATINUM_RELIC};
	if (reward >= ADV_REWARD_KIND_RELIC_SAPPHIRE && reward <= ADV_REWARD_KIND_RELIC_PLATINUM)
	{
		return relicColors[reward - ADV_REWARD_KIND_RELIC_SAPPHIRE];
	}
	int color = AdventureRules_TokenColor(reward);
	if (color < 0)
	{
		color = AdventureRules_GemColor(reward);
	}
	if (color < 0)
	{
		return INST_COLOR_KEY;
	}
	const s16 *rgb = data.AdvCups[color].color;
	return INST_PackColorRGB(rgb[0], rgb[1], rgb[2]);
}

static void UI_ThTick_AdventureCounter(struct Thread *bucket)
{
	struct Instance *inst = bucket->inst;
	if (inst->model->id == STATIC_RELIC)
	{
		int grade = UI_AdventureCounters_Variant(UI_ADVENTURE_COUNTER_RELIC, ADV_RULES_RELIC_GRADE_COUNT);
		inst->colorRGBA = UI_AdventurePrizeColor(ADV_REWARD_KIND_RELIC_SAPPHIRE + grade);
	}
	else if (inst->model->id == STATIC_TOKEN)
	{
		int color = UI_AdventureCounters_Variant(UI_ADVENTURE_COUNTER_TOKEN, ADV_RULES_TOKEN_COLOR_COUNT);
		inst->colorRGBA = UI_AdventurePrizeColor(AdventureRules_TokenKind(color));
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
	UI_INSTANCE_SetScreenPosition(inst, UI_AdventureCounters_X(counter), UI_ADVENTURE_COUNTER_Y, UI_ADVENTURE_COUNTER_DEPTH);
	UI_INSTANCE_LightModel(inst, ui3D, icon->model);
	UI_INSTANCE_Orient(inst, ui3D, icon->scale, icon->rotateToHud);
}

void UI_AdventureCounters_Birth(void)
{
	for (int counter = 0; counter < UI_ADVENTURE_COUNTER_COUNT; counter++)
	{
		UI_AdventureCounters_BirthModel(counter);
	}
	const int model = AdventureSession_TakeHudPrize();
	if (model != NOFUNC)
	{
		CS_Podium_Prize_Init(model, CS_PODIUM_PRIZE_NAME, NULL);
	}
}

static int UI_AdventureCounters_Count(int counter, const struct AdventureRewardTotals *totals)
{
	const int relics[ADV_RULES_RELIC_GRADE_COUNT] = {totals->sapphireRelics, totals->goldRelics, totals->platinumRelics};

	switch (counter)
	{
	case UI_ADVENTURE_COUNTER_RELIC: return relics[UI_AdventureCounters_Variant(counter, ADV_RULES_RELIC_GRADE_COUNT)];
	case UI_ADVENTURE_COUNTER_KEY: return totals->keys;
	case UI_ADVENTURE_COUNTER_TROPHY: return totals->trophies;
	case UI_ADVENTURE_COUNTER_TOKEN:
		return AdventureRewardTotals_TokensOfColor(totals, UI_AdventureCounters_Variant(counter, ADV_RULES_TOKEN_COLOR_COUNT));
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
	const struct UIAdventureReward incoming = UI_AdventureCounters_Incoming();
	for (int counter = 0; counter < UI_ADVENTURE_COUNTER_COUNT; counter++)
	{
		const int x = UI_AdventureCounters_X(counter) + Widescreen_ScaleWidth(UI_ADVENTURE_COUNTER_TEXT_X);
		const int landed = UI_AdventureCounters_Count(counter, totals) - (incoming.counter == counter);
		UI_DrawHudCount(x, UI_ADVENTURE_COUNTER_Y + UI_ADVENTURE_COUNTER_TEXT_Y, landed);
	}
}
