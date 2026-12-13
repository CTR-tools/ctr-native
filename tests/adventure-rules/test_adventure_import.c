#include <shared/ctr_test.h>
#include <string.h>
#include "retail_fixture.h"
#include <common.h>
#include <game/adventure-rules/AdventureRules.c>
#include <game/adventure-rules/AdventureProgress.c>
#include <game/adventure-rules/AdventureValidation.c>

static struct RetailFixture s_fixture;
static struct AdventureRules s_retail;
const struct AdventureRules *AdventureSession_RetailRules(void) { return &s_retail; }
int AdventureSession_TokenColor(int level) { return level < ADV_RULES_RETAIL_LEVEL_COUNT ? s_fixture.source.tokenColorByLevel[level] : 0; }

#include <game/adventure-rules/AdventureImport.c>

static struct AdventureRules s_rules;

// The route the original campaign would have.
static struct NativeImportAdventure RetailAdventure(void)
{
	struct NativeImportAdventure adventure = {.name = "Patch"};
	for (int stop = 0; stop < NATIVE_IMPORT_ADVENTURE_STOPS; stop++)
	{
		const int group = stop / NATIVE_IMPORT_ADVENTURE_HUB_STOPS;
		const int race = stop % NATIVE_IMPORT_ADVENTURE_HUB_STOPS;
		const int hub = stop == NATIVE_IMPORT_ADVENTURE_STOPS - 1 ? ADV_HUB_GEM_STONE_VALLEY : ADV_HUB_N_SANITY_BEACH + group;
		const bool garage = hub == ADV_HUB_GEM_STONE_VALLEY || race == ADV_RULES_HUB_PORTAL_COUNT;
		adventure.stops[stop].retailLevel = s_retail.portals[hub][garage ? ADV_RULES_OXIDE_PORTAL : race].level;
		adventure.bosses[group].character = s_retail.bosses[hub].character;
	}
	return adventure;
}

static enum AdventureImportResult Build(const struct NativeImportAdventure *adventure)
{
	return AdventureImport_Build(adventure, &s_rules);
}

static void SetCustom(struct NativeImportAdventureTrack *stop, const char *identity)
{
	stop->retailLevel = -1;
	snprintf(stop->identity, sizeof(stop->identity), "%s", identity);
	snprintf(stop->title, sizeof(stop->title), "%s title", identity);
}

static void TestDestinations(void)
{
	CTR_TEST_SECTION("Where the patch's tracks go");
	struct NativeImportAdventure adventure = RetailAdventure();
	CTR_TEST_CHECK_EQ(Build(&adventure), ADV_IMPORT_UNCHANGED, "the original route is no custom adventure");

	SetCustom(&adventure.stops[0], "local:one");
	SetCustom(&adventure.stops[4], "local:one");
	SetCustom(&adventure.stops[NATIVE_IMPORT_ADVENTURE_STOPS - 1], "local:two");
	int one = -1, two = -1;
	NativeTrackRegistry_Find(s_fixtureTracks, "local:one", &one);
	NativeTrackRegistry_Find(s_fixtureTracks, "local:two", &two);
	CTR_TEST_CHECK_EQ(Build(&adventure), ADV_IMPORT_READY, "installed tracks make one");
	CTR_TEST_CHECK_EQ(s_rules.portals[ADV_HUB_N_SANITY_BEACH][0].level, one, "a race goes to its portal");
	CTR_TEST_CHECK_EQ(s_rules.portals[ADV_HUB_N_SANITY_BEACH][ADV_RULES_OXIDE_PORTAL].level, one, "a hub's boss to its garage, even on the same track");
	CTR_TEST_CHECK_EQ(s_rules.portals[ADV_HUB_GEM_STONE_VALLEY][ADV_RULES_OXIDE_PORTAL].level, two, "the last boss to Oxide's");
	CTR_TEST_CHECK_EQ(s_rules.portals[ADV_HUB_GEM_STONE_VALLEY][ADV_RULES_SLIDE_PORTAL].level, SLIDE_COLISEUM, "other portals stay");
	CTR_TEST_CHECK_EQ(s_rules.portals[ADV_HUB_CITADEL_CITY][ADV_RULES_ARENA_PORTAL].level, NITRO_COURT, "with the arenas");
}

static void TestCups(void)
{
	CTR_TEST_SECTION("Gem cups");
	// The first two portals trade places.
	struct NativeImportAdventure adventure = RetailAdventure();
	adventure.stops[0].retailLevel = ROO_TUBES;
	adventure.stops[1].retailLevel = CRASH_COVE;
	CTR_TEST_CHECK_EQ(Build(&adventure), ADV_IMPORT_READY, "a permutation can be completed");
	for (int cup = 0; cup < ADV_REWARD_GEM_COUNT; cup++)
	{
		for (int race = 0; race < ADV_RULES_CUP_RACE_COUNT; race++)
		{
			const int original = s_retail.cupTracks[cup][race];
			const int expected = original == CRASH_COVE ? ROO_TUBES : original == ROO_TUBES ? CRASH_COVE : original;
			CTR_TEST_CHECK_EQ(s_rules.cupTracks[cup][race], expected, "a cup races what its portals play now");
		}
	}
}

static void TestRefusals(void)
{
	CTR_TEST_SECTION("What cannot be played");
	struct NativeImportAdventure adventure = RetailAdventure();
	SetCustom(&adventure.stops[7], "local:gone");
	CTR_TEST_CHECK_EQ(Build(&adventure), ADV_IMPORT_TRACK_MISSING, "a track that is not installed");
}

static void TestBosses(void)
{
	CTR_TEST_SECTION("Who waits in the garages");
	struct NativeImportAdventure adventure = RetailAdventure();
	adventure.bosses[1].character = DINGODILE;
	snprintf(adventure.bosses[1].identity, sizeof(adventure.bosses[1].identity), "folder:kart");
	adventure.bosses[NATIVE_IMPORT_ADVENTURE_BOSSES - 1].character = PENTA_PENGUIN;
	CTR_TEST_CHECK_EQ(Build(&adventure), ADV_IMPORT_READY, "other bosses alone make a custom adventure");
	const struct AdventureBoss *second = &s_rules.bosses[ADV_HUB_N_SANITY_BEACH + 1];
	CTR_TEST_CHECK(second->character == DINGODILE && strcmp(second->custom, "folder:kart") == 0, "an imported character races in its hub");
	CTR_TEST_CHECK_EQ(second->weapons, s_retail.bosses[ADV_HUB_N_SANITY_BEACH + 1].weapons, "with the weapons of the garage");
	const struct AdventureBoss *last = &s_rules.bosses[ADV_HUB_GEM_STONE_VALLEY];
	CTR_TEST_CHECK(last->character == PENTA_PENGUIN && last->custom[0] == '\0', "a racer of the game replaces Oxide");

	for (int i = 0; i < NATIVE_IMPORT_ADVENTURE_BOSSES; i++)
	{
		adventure.bosses[i] = (struct NativeImportAdventureBoss){.character = -1};
	}
	CTR_TEST_CHECK_EQ(Build(&adventure), ADV_IMPORT_UNCHANGED, "unknown bosses stay the original ones");
}

static void Install(const char *identity)
{
	const struct NativeTrackMetadata track = {.identity = identity, .title = identity, .levPath = "track.lev", .vrmPath = "track.vrm",
	                                          .detectionKnown = 1, .detectedModes = NATIVE_TRACK_DETECTED_RELIC | NATIVE_TRACK_DETECTED_CTR};
	NativeTrackRegistry_Add(s_fixtureTracks, &track, NULL);
}

int main(void)
{
	RetailFixture_Init(&s_fixture);
	AdventureRules_InitRetail(&s_retail, &s_fixture.source);
	s_fixtureTracks = NativeTrackRegistry_Create();
	Install("local:one");
	Install("local:two");
	TestDestinations();
	TestCups();
	TestRefusals();
	TestBosses();
	NativeTrackRegistry_Destroy(s_fixtureTracks);
	return CtrTest_Summary();
}
