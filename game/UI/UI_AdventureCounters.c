#include <common.h>
#include <game/adventure-rules/AdventureSession.h>
#include <game/Podium.h>
#include <string.h>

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

static int UI_AdventureCounters_OfModel(int model)
{
	for (int counter = 0; counter < UI_ADVENTURE_COUNTER_COUNT; counter++)
	{
		if (s_adventureCounters[counter].model == model)
		{
			return counter;
		}
	}
	return UI_ADVENTURE_COUNTER_COUNT;
}

struct UIAdventureIncoming
{
	int variant;
	int count;
};

// Icons and numbers follow the first incoming variant. Key the cache by the podium
// itself so landing, replacing an award and restoring a checkpoint all refresh it.
static const struct UIAdventureIncoming *UI_AdventureCounters_Incoming(void)
{
	static struct AdventurePodium previous;
	static struct UIAdventureIncoming incoming[UI_ADVENTURE_COUNTER_COUNT];
	const struct AdventurePodium *podium = AdventureSession_Podium();
	if (memcmp(&previous, podium, sizeof(previous)) == 0)
	{
		return incoming;
	}
	previous = *podium;
	memset(incoming, 0, sizeof(incoming));
	for (int i = 0; i < podium->award.count; i++)
	{
		if (!podium->flying[i])
		{
			continue;
		}
		const int reward = podium->award.rewards[i];
		const int counter = UI_AdventureCounters_OfModel(AdventureSession_PrizeModel(reward));
		if (counter == UI_ADVENTURE_COUNTER_COUNT)
		{
			continue;
		}
		const int variant = counter == UI_ADVENTURE_COUNTER_RELIC ? reward - ADV_REWARD_KIND_RELIC_SAPPHIRE :
		                    counter == UI_ADVENTURE_COUNTER_TOKEN ? AdventureRules_TokenColor(reward) : 0;
		if (!incoming[counter].count || incoming[counter].variant == variant)
		{
			incoming[counter].variant = variant;
			incoming[counter].count++;
		}
	}
	return incoming;
}

static int UI_AdventureCounters_Variant(int counter, const struct UIAdventureIncoming *incoming)
{
	const int variants = counter == UI_ADVENTURE_COUNTER_RELIC ? ADV_RULES_RELIC_GRADE_COUNT :
	                     counter == UI_ADVENTURE_COUNTER_TOKEN ? ADV_RULES_TOKEN_COLOR_COUNT : 1;
	return incoming[counter].count ? incoming[counter].variant : (AH_FRAME_COUNTER / UI_ADVENTURE_COUNTER_CYCLE_FRAMES) % variants;
}

static int UI_AdventureCounters_X(int counter)
{
	return UI_ADVENTURE_COUNTER_FIRST_X + counter * UI_ADVENTURE_COUNTER_STEP_X;
}

bool UI_AdventureCounters_AimPrize(int model, SVec2 *screenPos)
{
	const int counter = UI_AdventureCounters_OfModel(model);
	if (!AdventureSession_IsCustom() || counter == UI_ADVENTURE_COUNTER_COUNT)
	{
		return false;
	}
	screenPos->x = UI_AdventureCounters_X(counter);
	screenPos->y = UI_ADVENTURE_COUNTER_Y;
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
		int grade = UI_AdventureCounters_Variant(UI_ADVENTURE_COUNTER_RELIC, UI_AdventureCounters_Incoming());
		inst->colorRGBA = UI_AdventurePrizeColor(ADV_REWARD_KIND_RELIC_SAPPHIRE + grade);
	}
	else if (inst->model->id == STATIC_TOKEN)
	{
		int color = UI_AdventureCounters_Variant(UI_ADVENTURE_COUNTER_TOKEN, UI_AdventureCounters_Incoming());
		inst->colorRGBA = UI_AdventurePrizeColor(AdventureRules_TokenKind(color));
	}
	UI_Reward_SpinAndShow(inst, bucket->object);
}

static void UI_AdventureCounters_BirthModel(int counter)
{
	const struct UIAdventureCounterModel *icon = &s_adventureCounters[counter];
	struct Instance *inst = UI_INSTANCE_BirthModel(icon->model, UI_ThTick_AdventureCounter, "hudcounter");
	if (inst == NULL)
	{
		return;
	}

	struct UiElement3D *ui3D = inst->thread->object;
	UI_INSTANCE_SetScreenPosition(inst, UI_AdventureCounters_X(counter), UI_ADVENTURE_COUNTER_Y, UI_ADVENTURE_COUNTER_DEPTH);
	UI_INSTANCE_LightModel(inst, ui3D, icon->model);
	UI_INSTANCE_Orient(inst, ui3D, icon->scale, icon->rotateToHud);
}

// The race overlay animates one anchor. Each actual prize follows it at its own offset,
// and stays hidden once the anchor has flown off screen.
static void UI_ThTick_AdventureResult(struct Thread *thread)
{
	const struct Instance *anchor = sdata->ptrRelic;
	struct Instance *inst = thread->inst;
	struct UiElement3D *ui = thread->object;
	if (RR_EndEvent_RelicFlownOut())
	{
		inst->flags |= HIDE_MODEL;
		return;
	}
	inst->matrix.t[0] = anchor->matrix.t[0] + ui->awardOffsetX;
	inst->matrix.t[1] = anchor->matrix.t[1];
	inst->matrix.t[2] = anchor->matrix.t[2];
	inst->scale = anchor->scale;
	UI_Reward_SpinAndShow(inst, ui);
}

void UI_AdventureResults_Birth(void)
{
	const struct AdventureAward *award = AdventureSession_Award();
	sdata->ptrRelic->flags |= HIDE_MODEL;
	sdata->ptrRelic->thread->funcThTick = NULL;
	for (int i = 0; i < award->count; i++)
	{
		struct Instance *inst = UI_INSTANCE_BirthPrize(award->rewards[i], UI_ThTick_AdventureResult);
		if (inst != NULL)
		{
			struct UiElement3D *ui = inst->thread->object;
			ui->awardOffsetX = AdventureAward_Offset(i, award->count);
		}
	}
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

static int UI_AdventureCounters_Count(int counter, int variant, const struct AdventureRewardTotals *totals)
{
	int relics[ADV_RULES_RELIC_GRADE_COUNT];

	switch (counter)
	{
	case UI_ADVENTURE_COUNTER_RELIC:
		AdventureSession_RelicCounts(relics);
		return relics[variant];
	case UI_ADVENTURE_COUNTER_KEY: return totals->keys;
	case UI_ADVENTURE_COUNTER_TROPHY: return totals->trophies;
	case UI_ADVENTURE_COUNTER_TOKEN:
		return AdventureRewardTotals_TokensOfColor(totals, variant);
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
	const struct UIAdventureIncoming *incoming = UI_AdventureCounters_Incoming();
	const int shiftX = Widescreen_ScaleWidth(UI_ADVENTURE_COUNTER_TEXT_X);
	for (int counter = 0; counter < UI_ADVENTURE_COUNTER_COUNT; counter++)
	{
		const int x = UI_AdventureCounters_X(counter) + shiftX;
		const int variant = UI_AdventureCounters_Variant(counter, incoming);
		const int landed = UI_AdventureCounters_Count(counter, variant, totals) - incoming[counter].count;
		UI_DrawHudCount(x, UI_ADVENTURE_COUNTER_Y + UI_ADVENTURE_COUNTER_TEXT_Y, landed);
	}
}
