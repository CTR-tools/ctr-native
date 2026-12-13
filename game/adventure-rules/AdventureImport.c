#include "AdventureImport.h"

#include "AdventureSession.h"
#include "AdventureValidation.h"

#include <platform/custom-tracks/native_track_library.h>
#include <stdio.h>
#include <string.h>

CTR_STATIC_ASSERT((int)NATIVE_IMPORT_ADVENTURE_HUB_STOPS == (int)ADV_RULES_HUB_PORTAL_COUNT + 1);

// A gem cup keeps racing the portals it raced, whatever they play now.
static void AdventureImport_ReplaceCupTrack(struct AdventureRules *rules, int original, int level)
{
	const struct AdventureRules *retail = AdventureSession_RetailRules();
	for (int cup = 0; cup < ADV_REWARD_GEM_COUNT; cup++)
	{
		for (int race = 0; race < ADV_RULES_CUP_RACE_COUNT; race++)
		{
			if (retail->cupTracks[cup][race] == original)
			{
				rules->cupTracks[cup][race] = (int16_t)level;
			}
		}
	}
}

// The garage keeps the weapons of its original boss.
static void AdventureImport_PlaceBoss(struct AdventureBoss *boss, const struct NativeImportAdventureBoss *imported)
{
	if (imported->character >= 0)
	{
		boss->character = (uint8_t)imported->character;
		snprintf(boss->custom, sizeof(boss->custom), "%s", imported->identity);
	}
}

static void AdventureImport_Place(struct AdventureRules *rules, const struct NativeImportAdventure *adventure, int stop, int level)
{
	const int group = stop / NATIVE_IMPORT_ADVENTURE_HUB_STOPS;
	const int portal = stop % NATIVE_IMPORT_ADVENTURE_HUB_STOPS;
	const bool last = stop == NATIVE_IMPORT_ADVENTURE_STOPS - 1;
	const int hub = last ? ADV_HUB_GEM_STONE_VALLEY : ADV_HUB_N_SANITY_BEACH + group;
	if (last || portal == ADV_RULES_HUB_PORTAL_COUNT)
	{
		rules->portals[hub][ADV_RULES_OXIDE_PORTAL].level = (int16_t)level;
		AdventureImport_PlaceBoss(&rules->bosses[hub], &adventure->bosses[group]);
		return;
	}
	AdventureRules_SetDestination(rules, hub, portal, level, AdventureSession_TokenColor(level));
	AdventureImport_ReplaceCupTrack(rules, AdventureSession_RetailRules()->portals[hub][portal].level, level);
}

enum AdventureImportResult AdventureImport_Build(const struct NativeImportAdventure *adventure, struct AdventureRules *rules)
{
	*rules = *AdventureSession_RetailRules();
	for (int stop = 0; stop < NATIVE_IMPORT_ADVENTURE_STOPS; stop++)
	{
		const struct NativeImportAdventureTrack *track = &adventure->stops[stop];
		int level = track->retailLevel;
		if (level < 0 && !NativeTrackRegistry_Find(NativeTrackLibrary_Current(), track->identity, &level))
		{
			return ADV_IMPORT_TRACK_MISSING;
		}
		AdventureImport_Place(rules, adventure, stop, level);
	}
	if (memcmp(rules, AdventureSession_RetailRules(), sizeof(*rules)) == 0)
	{
		return ADV_IMPORT_UNCHANGED;
	}
	// A track without CTR letters or crates takes rewards away, so some thresholds may be too high.
	return AdventureValidation_LowerThresholds(rules) ? ADV_IMPORT_READY : ADV_IMPORT_BLOCKED;
}
