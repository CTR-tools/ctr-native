#include <common.h>
#include <chaos/chaos_event.h>
#include <game/custom-characters/character_skins.h>
#include <chaos/chaos_gate.h>
#include <platform/chaos/native_chaos_ipc.h>
#include <platform/native_log.h>
#include "RB_ChaosExternal.h"
#include "RB_ChaosItems.h"
#include "RB_ChaosRuntime.h"

// Tracks the host file, so it stays outside the resident checkpoints.
static bool s_catalogueDirty;
// Orbs come and go without a Chaos event, so their effects are watched.
static bool s_mailPublishable;
static bool s_returnPublishable;

static bool Chaos_BuildCatalogue(char (*catalogue)[NATIVE_CHAOS_CATALOGUE_SIZE])
{
	const struct ChaosSettings *settings = &sdata->chaosSettings;
	size_t used = 0;
	memset(*catalogue, 0, sizeof(*catalogue));
	const struct GameTracker *gGT = sdata->gGT;
	const bool eligibleRace = gGT != NULL && !gGT->boolDemoMode && !Chaos_UsesPersonalPools() &&
	    ChaosGate_IsRaceEligible(gGT->gameMode1 & ~(PAUSE_ALL | LOADING),
	                             gGT->overlayIndex_Threads, true) && Chaos_HasEnabledPlayer();
	for (int i = 0; settings->armed && eligibleRace && i < CHAOS_EFFECT_COUNT; i++)
	{
		if (settings->effects[i] && Chaos_IsEffectReady((ChaosEffectId)i, 0) && ChaosEvent_EffectFits((ChaosEffectId)i, gGT->gameMode1, gGT->numPlyrCurrGame,
		                                               gGT->numBotsNextGame, CustomCharacter_RosterCount()))
		{
			const char *slug = ChaosEffect_Def((ChaosEffectId)i)->slug;
			const size_t length = strlen(slug);
			if (length + 1 >= sizeof(*catalogue) - used)
			{
				Platform_LogError("[Chaos] Effects catalogue exceeds publication capacity.\n");
				return false;
			}
			memcpy(*catalogue + used, slug, length);
			used += length;
			(*catalogue)[used++] = '\n';
		}
	}
	return true;
}

void Chaos_PublishEffects(void)
{
	char catalogue[NATIVE_CHAOS_CATALOGUE_SIZE];
	if (Chaos_BuildCatalogue(&catalogue))
	{
		NativeChaosIPC_WriteEffectsCatalogue(catalogue);
	}
	s_catalogueDirty = false;
	s_mailPublishable = Chaos_CanLaunchEffect(CHAOS_EFFECT_YOUVE_GOT_MAIL);
	s_returnPublishable = Chaos_CanLaunchEffect(CHAOS_EFFECT_RETURN_TO_SENDER);
}

void Chaos_MarkExternalEffectsDirty(void)
{
	s_catalogueDirty = true;
}

void Chaos_RefreshExternalEffects(void)
{
	if (sdata->chaosSettings.trigger != CHAOS_TRIGGER_EXTERNAL || Chaos_UsesPersonalPools())
	{
		return;
	}
	if (s_catalogueDirty || s_mailPublishable != Chaos_CanLaunchEffect(CHAOS_EFFECT_YOUVE_GOT_MAIL) ||
	    s_returnPublishable != Chaos_CanLaunchEffect(CHAOS_EFFECT_RETURN_TO_SENDER))
	{
		Chaos_PublishEffects();
	}
}

static bool Chaos_ActivateExternalEffect(const char *slug)
{
	const struct ChaosSettings *settings = &sdata->chaosSettings;
	const ChaosEffectId effect = ChaosEffect_FromSlug(slug);
	if (effect == CHAOS_EFFECT_NONE)
	{
		Platform_LogError("[Chaos] Consumed invalid or unknown effect command.\n");
		return false;
	}
	if (!ChaosEffect_IsEnabled(settings->effects, effect))
	{
		Platform_LogError("[Chaos] Consumed disabled effect: %s\n", slug);
		return false;
	}
	if (!Chaos_Activate(effect, settings->durationSeconds * CHAOS_MILLISECONDS_PER_SECOND))
	{
		Platform_LogError("[Chaos] Consumed effect rejected by runtime: %s\n", slug);
		return false;
	}
	return true;
}

bool Chaos_PollExternal(void)
{
	char command[NATIVE_CHAOS_COMMAND_SIZE];
	return NativeChaosIPC_ReadCommand(command, sizeof(command)) == NATIVE_CHAOS_COMMAND &&
	    Chaos_ActivateExternalEffect(command);
}
