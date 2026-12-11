#ifndef CTR_NATIVE_CHAOS_SAVE_H
#define CTR_NATIVE_CHAOS_SAVE_H

#include <namespace_Memcard.h>

static inline bool ChaosSave_IsSupported(const struct ChaosSettingsSaved *saved)
{
	return saved->format == CHAOS_SAVE_FORMAT_V1 || saved->format == CHAOS_SAVE_FORMAT_V2 ||
	       saved->format == CHAOS_SAVE_FORMAT_V3;
}

static inline bool ChaosSave_IsArmed(const struct ChaosSettingsSaved *saved)
{
	return ChaosSave_IsSupported(saved) && saved->armed != 0;
}

static inline void ChaosSave_Decode(const struct ChaosSettingsSaved *saved, struct ChaosSettings *settings)
{
	memset(settings, 0, sizeof(*settings));
	if (!ChaosSave_IsSupported(saved))
	{
		return;
	}

	settings->durationSeconds = saved->durationSeconds;
	settings->triggerIntervalSeconds = saved->triggerIntervalSeconds;
	settings->trigger = saved->trigger < CHAOS_TRIGGER_COUNT ? saved->trigger : CHAOS_TRIGGER_RANDOM;
	settings->armed = ChaosSave_IsArmed(saved);
	settings->cooldownSeconds = CHAOS_COOLDOWN_DEFAULT_SECONDS;
	int effectCapacity = CHAOS_SAVE_EFFECT_CAPACITY;
	if (saved->format == CHAOS_SAVE_FORMAT_V3)
	{
		settings->cooldownSeconds = saved->v3.cooldownSeconds;
		// The bytes past the V3 bitset hold options, not effects.
		effectCapacity = CHAOS_SAVE_V3_EFFECT_CAPACITY;
	}
	for (int id = 0; id < CHAOS_EFFECT_COUNT && id < effectCapacity; id++)
	{
		settings->effects[id] = ChaosEffect_Def((ChaosEffectId)id) != NULL &&
		    (saved->effectBits[id / 8] & (1u << (id % 8))) != 0;
	}
	settings->enabledCount = (u8)ChaosEffect_CountEnabled(settings->effects);
	if (saved->format != CHAOS_SAVE_FORMAT_V1)
	{
		settings->distribution = saved->v2.distribution < CHAOS_DISTRIBUTION_COUNT
		                             ? saved->v2.distribution : CHAOS_DISTRIBUTION_SHARED;
		for (int player = 0; player < CHAOS_MAX_HUMAN_PLAYERS; player++)
		{
			settings->disabledPlayers[player] = saved->v2.disabledPlayers[player] != 0;
		}
	}
}

static inline void ChaosSave_Encode(const struct ChaosSettings *settings, struct ChaosSettingsSaved *saved)
{
	// Clear first so every unassigned bit stays disabled, even over an old slot.
	memset(saved, 0, sizeof(*saved));
	saved->durationSeconds = settings->durationSeconds;
	saved->triggerIntervalSeconds = settings->triggerIntervalSeconds;
	saved->trigger = settings->trigger;
	saved->armed = settings->armed;
	saved->format = CHAOS_SAVE_FORMAT_V3;
	for (int id = 0; id < CHAOS_EFFECT_COUNT; id++)
	{
		if (ChaosEffect_IsEnabled(settings->effects, (ChaosEffectId)id))
		{
			saved->v3.effectBits[id / 8] |= (u8)(1u << (id % 8));
		}
	}
	saved->v3.cooldownSeconds = settings->cooldownSeconds;
	saved->v3.distribution = settings->distribution;
	for (int player = 0; player < CHAOS_MAX_HUMAN_PLAYERS; player++)
	{
		saved->v3.disabledPlayers[player] = settings->disabledPlayers[player];
	}
}

#endif
