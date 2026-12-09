#include <common.h>
#include <game/adventure-rules/AdventureRetailBits.h>
#include <game/adventure-rules/AdventureValidation.h>

// Owner of the retail rules the hub reads: built once from the game's own tables.
static struct AdventureRules s_retailRules;
static bool s_retailRulesReady;

static const struct AdventureRules *AH_RetailRules(void)
{
	if (!s_retailRulesReady)
	{
		s16 tokenColors[ADV_RULES_RETAIL_LEVEL_COUNT];
		s16 trophiesToOpen[ADV_RULES_RETAIL_LEVEL_COUNT];
		for (int level = 0; level < ADV_RULES_RETAIL_LEVEL_COUNT; level++)
		{
			tokenColors[level] = AH_LEVEL_METADATA[level].ctrTokenGroupID;
			trophiesToOpen[level] = AH_LEVEL_METADATA[level].numTrophiesToOpen;
		}
		const struct AdventureRetailSource source = {
		    .hubTrackIDs = AH_HUB_TRACK_IDS,
		    .tokenColorByLevel = tokenColors,
		    .trophiesToOpenByLevel = trophiesToOpen,
		    .keysNeededByHubID = AH_HUB_REQUIRED_KEYS,
		    .arenaLevels = {[ADV_HUB_N_SANITY_BEACH] = SKULL_ROCK,
		                    [ADV_HUB_THE_LOST_RUINS] = RAMPAGE_RUINS,
		                    [ADV_HUB_GLACIER_PARK] = ROCKY_ROAD,
		                    [ADV_HUB_CITADEL_CITY] = NITRO_COURT},
		    .relicOnlyLevels = {SLIDE_COLISEUM, TURBO_TRACK},
		};
		AdventureRules_InitRetail(&s_retailRules, &source);
		s_retailRulesReady = true;
	}
	return &s_retailRules;
}

// The boss garage of a hub level opens on that hub's trophies; Oxide's on all four keys.
static bool AH_BossGarageOpen(int hubLevel)
{
	const struct AdventureRules *rules = AH_RetailRules();
	struct AdventureProgress progress;
	int hub = hubLevel - GEM_STONE_VALLEY;
	AdventureRetailBits_ReadProgress(GAME_ADV_PROGRESS.rewards, rules, &progress);
	return AdventureValidation_RequirementMet(rules, &progress, AdventureRules_FindEvent(rules, ADV_EVENT_BOSS, hub, ADV_RULES_OXIDE_PORTAL));
}
