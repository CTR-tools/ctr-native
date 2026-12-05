#include <common.h>
#include "RB_ChaosControls.h"
#include "RB_ChaosRuntime.h"
#include "RB_ChaosGhost.h"

enum
{
	CHAOS_BUTTERFINGERS_DELAY_MS = 500,
	CHAOS_STICK_CENTER = 0x80,
	CHAOS_STICK_RANGE = 0x80,
	CHAOS_WOBBLE_RANGE_NUMERATOR = 3,
	CHAOS_WOBBLE_RANGE_DENOMINATOR = 4,
	CHAOS_ANALOG_ACTION_DEAD_ZONE = 0x30,
};

static const u32 s_chaosControlButtons[CHAOS_CONTROL_COUNT] = {
	BTN_SQUARE_one, BTN_CIRCLE, BTN_L1, BTN_R1,
};

static const u32 s_chaosControlMask = BTN_SQUARE_one | BTN_CIRCLE | BTN_L1 | BTN_R1;

static u32 Chaos_AnalogActions(const struct GamepadBuffer *pad)
{
	u32 actions = 0;
	if (pad->stickRY > CHAOS_STICK_CENTER + CHAOS_ANALOG_ACTION_DEAD_ZONE ||
	    pad->stickLY > CHAOS_STICK_CENTER + CHAOS_ANALOG_ACTION_DEAD_ZONE)
	{
		actions |= BTN_SQUARE_one;
	}
	return actions;
}

void Chaos_UpdateControlAxes(void)
{
	for (int i = 0; i < (int)len(sdata->chaosRuntime.controls); i++)
	{
		if (Chaos_IsActiveForDriver(CHAOS_EFFECT_WHO_BOUND_THIS, sdata->gGT->drivers[i]))
		{
			struct ChaosControlShuffle *controls = &sdata->chaosRuntime.controls[i];
			controls->analogPrev = controls->analogHeld;
			controls->analogHeld = Chaos_AnalogActions(&GAMEPADS->gamepad[i]);
		}
	}
}

void Chaos_ShuffleControls(struct ChaosControlShuffle *controls, const struct GamepadBuffer *pad)
{
	bool changed;
	do
	{
		for (int i = 0; i < CHAOS_CONTROL_COUNT; i++)
		{
			controls->destination[i] = i;
		}
		for (int i = CHAOS_CONTROL_COUNT - 1; i > 0; i--)
		{
			const int other = ChaosEffect_NextRandom(&sdata->chaosRng) % (i + 1);
			const u8 saved = controls->destination[i];
			controls->destination[i] = controls->destination[other];
			controls->destination[other] = saved;
		}
		changed = false;
		for (int i = 0; i < CHAOS_CONTROL_COUNT; i++)
		{
			changed |= controls->destination[i] != i;
		}
	} while (!changed);
	controls->analogHeld = Chaos_AnalogActions(pad);
	controls->analogPrev = controls->analogHeld;
}

static u32 Chaos_RemapButtons(const struct ChaosControlShuffle *controls, u32 buttons)
{
	u32 remapped = buttons & ~s_chaosControlMask;
	for (int i = 0; i < CHAOS_CONTROL_COUNT; i++)
	{
		if ((buttons & s_chaosControlButtons[i]) != 0)
		{
			remapped |= s_chaosControlButtons[controls->destination[i]];
		}
	}
	return remapped;
}

static void Chaos_RemapControls(const struct ChaosControlShuffle *controls, struct GamepadBuffer *pad)
{
	const u32 mask = s_chaosControlMask;
	const u32 held = pad->buttonsHeldCurrFrame | controls->analogHeld;
	const u32 previous = pad->buttonsHeldPrevFrame | controls->analogPrev;
	pad->buttonsHeldCurrFrame = Chaos_RemapButtons(controls, held);
	pad->buttonsHeldPrevFrame = Chaos_RemapButtons(controls, previous);
	pad->buttonsTapped = Chaos_RemapButtons(controls, (pad->buttonsTapped & ~mask) | (held & ~previous & mask));
	pad->buttonsReleased = Chaos_RemapButtons(controls, (pad->buttonsReleased & ~mask) | (previous & ~held & mask));
	// Only the reverse half of the right stick is shuffled; the throttle half stays live.
	if (pad->stickRY > CHAOS_STICK_CENTER)
	{
		pad->stickRY = CHAOS_STICK_CENTER;
	}
	if (pad->stickLY > CHAOS_STICK_CENTER)
	{
		pad->stickLY = CHAOS_STICK_CENTER;
	}
}

static int Chaos_InvertSteering(const struct GamepadBuffer *pad)
{
	const int center = pad->rwd != NULL ? pad->rwd->gamepadCenter : CHAOS_STICK_CENTER;
	// Keep 256 signed when mirroring the local input.
	return 2 * center - pad->stickLX;
}

static void Chaos_DisableBraking(struct GamepadBuffer *pad)
{
	pad->buttonsHeldCurrFrame &= ~BTN_SQUARE_one;
	if (pad->stickRY > CHAOS_STICK_CENTER)
	{
		pad->stickRY = CHAOS_STICK_CENTER;
	}
	if (pad->stickLY > CHAOS_STICK_CENTER)
	{
		pad->stickLY = CHAOS_STICK_CENTER;
	}
}

static int Chaos_WobbleSteering(const struct ChaosActivation *entry, const struct GamepadBuffer *pad)
{
	const int center = pad->rwd != NULL ? pad->rwd->gamepadCenter : CHAOS_STICK_CENTER;
	const int range = pad->rwd != NULL ? pad->rwd->range : CHAOS_STICK_RANGE;
	if (range <= 0)
	{
		return pad->stickLX;
	}
	const int amplitude = range * CHAOS_WOBBLE_RANGE_NUMERATOR / CHAOS_WOBBLE_RANGE_DENOMINATOR;
	const u32 angle = (entry->elapsedMS % CHAOS_WOBBLE_PERIOD_MS) * ANG_TWO_PI / CHAOS_WOBBLE_PERIOD_MS;
	int steering = pad->stickLX + MATH_Sin(angle) * amplitude / FP(1.0);
	if (steering < center - range)
	{
		steering = center - range;
	}
	else if (steering > center + range)
	{
		steering = center + range;
	}
	return steering;
}

static void Chaos_ApplyPlayerInputRules(int player, const struct Driver *driver, struct GamepadBuffer *pad)
{
	const struct ChaosPlayerRuntime *pool = &sdata->chaosRuntime.players[player];
	for (int i = 0; i < pool->numActive; i++)
	{
		const ChaosEffectId effect = pool->active[i].effect;
		if (!Chaos_ActivationTargetsDriver(effect, player, driver))
		{
			continue;
		}
		if (effect == CHAOS_EFFECT_MIRROR_MIRROR)
		{
			pad->stickLX = Chaos_InvertSteering(pad);
		}
		else if (effect == CHAOS_EFFECT_TOTALLY_SOBER)
		{
			pad->stickLX = Chaos_WobbleSteering(&pool->active[i], pad);
		}
		else if (effect == CHAOS_EFFECT_SABOTAGE)
		{
			Chaos_DisableBraking(pad);
		}
	}
}

static bool Chaos_IsButterfingersArmed(const struct Driver *driver)
{
	return driver != NULL && driver->driverID < (int)len(sdata->chaosRuntime.heldItemMS) &&
	    driver->heldItemID != HELD_ITEM_NONE && driver->heldItemID != HELD_ITEM_ROULETTE &&
	    driver->itemRollTimer == 0 && driver->noItemTimer == 0 &&
	    Chaos_IsActiveForDriver(CHAOS_EFFECT_BUTTERFINGERS, driver);
}

void Chaos_UpdateButterfingers(struct GameTracker *gGT)
{
	for (int player = 0; player < (int)len(sdata->chaosRuntime.heldItemMS); player++)
	{
		const struct Driver *driver = gGT->drivers[player];
		s16 *heldMS = &sdata->chaosRuntime.heldItemMS[player];
		if (!Chaos_IsButterfingersArmed(driver))
		{
			*heldMS = 0;
		}
		else if (*heldMS < CHAOS_BUTTERFINGERS_DELAY_MS &&
		    (driver->instSelf == NULL || !Chaos_ShouldFreezeThread(driver->instSelf->thread)))
		{
			*heldMS += gGT->elapsedTimeMS;
		}
	}
}

// Butterfingers presses the fire button once an item has been ready for a moment.
static void Chaos_DropHeldItem(const struct Driver *driver, struct GamepadBuffer *pad)
{
	if (Chaos_IsButterfingersArmed(driver) &&
	    sdata->chaosRuntime.heldItemMS[driver->driverID] >= CHAOS_BUTTERFINGERS_DELAY_MS)
	{
		// Repeats until the kart is able to fire.
		pad->buttonsTapped |= BTN_CIRCLE;
	}
}

void Chaos_ApplyInputRules(const struct Driver *driver, struct GamepadBuffer *pad)
{
	if (!Chaos_IsRunning(sdata->gGT))
	{
		return;
	}
	// Remap physical controls before filtering the resulting gameplay actions.
	if (Chaos_IsActiveForDriver(CHAOS_EFFECT_WHO_BOUND_THIS, driver) &&
	    driver->driverID < (int)len(sdata->chaosRuntime.controls))
	{
		Chaos_RemapControls(&sdata->chaosRuntime.controls[driver->driverID], pad);
	}
	for (int player = 0; player < Chaos_PlayerPoolCount(); player++)
	{
		Chaos_ApplyPlayerInputRules(player, driver, pad);
	}
	Chaos_DropHeldItem(driver, pad);
	if (Chaos_IsGhost(driver))
	{
		// A ghost cannot attack; the press is dropped before it spends the item.
		pad->buttonsTapped &= ~BTN_CIRCLE;
	}
}

