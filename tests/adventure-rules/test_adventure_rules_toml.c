#include <shared/ctr_test.h>
#include <string.h>
#include "retail_fixture.h"
#include <ovr_232.h>
#include <game/adventure-rules/AdventureRules.c>
#include <game/TrackIdentity.c>
#include <platform/adventure-rules/native_adventure_rules_toml.h>

static char s_text[NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE];

static bool Decode(const char *text, struct AdventureRules *rules, struct NativeAdventureRulesError *error)
{
	struct NativeAdventureDetails details;
	return NativeAdventureRulesToml_Decode(text, strlen(text), NULL, rules, &details, error);
}

// A one-event adventure to build the error cases from: hub 2 is N. Sanity Beach, and its
// first portal's track is replaced by Dragon Mines.
#define HEADER "schemaVersion = 2\n[[portal]]\nhub = 2\nid = 1\ntrack = \"retail:dragon-mines\"\n"
#define TROPHY "[[event]]\nkind = \"trophy-race\"\nhub = 2\nportal = 1\nrewards = [\"trophy\"]\n"
// Oxide's garage is the portal after the arena, which follows the last race portal.
#define BOSS_PORTAL "6"

#define GARAGE "[[portal]]\nhub = 1\nid = " BOSS_PORTAL "\ntrack = \"retail:roo-tubes\"\n"

int main(void)
{
	struct RetailFixture retail;
	RetailFixture_Init(&retail);
	struct AdventureRules original;
	AdventureRules_InitRetail(&original, &retail.source);

	CTR_TEST_SECTION("Round trip");
	size_t needed = NativeAdventureRulesToml_Encode(&original, NULL, s_text, sizeof(s_text));
	CTR_TEST_CHECK(needed > 0 && needed < sizeof(s_text), "the retail rules fit the size limit");
	struct AdventureRules decoded;
	struct NativeAdventureDetails details;
	struct NativeAdventureRulesError error;
	CTR_TEST_CHECK(NativeAdventureRulesToml_Decode(s_text, needed, NULL, &decoded, &details, &error), "the encoded retail rules decode");
	if (error.message[0] != '\0') { printf("    %s (line %d)\n", error.message, error.line); }
	CTR_TEST_CHECK(memcmp(&original, &decoded, sizeof(original)) == 0, "decoding gives back the same rules, lookups included");
	char again[NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE];
	CTR_TEST_CHECK(NativeAdventureRulesToml_Encode(&decoded, NULL, again, sizeof(again)) == needed && strcmp(again, s_text) == 0, "encoding is stable");

	CTR_TEST_SECTION("Edits survive");
	struct AdventureRules edited = original;
	int relic = RetailFixture_FindEventByPad(&retail, &edited, ADV_EVENT_RELIC_RACE, TIGER_TEMPLE);
	AdventureRules_RemoveEvent(&edited, relic);
	RetailFixture_Portal(&retail, &edited, TIGER_TEMPLE)->level = ROO_TUBES;
	edited.doors[ADV_DOOR_BEACH_TO_GLACIER_PARK].requirement.clauses[0].amount = 3;
	needed = NativeAdventureRulesToml_Encode(&edited, NULL, s_text, sizeof(s_text));
	CTR_TEST_CHECK(NativeAdventureRulesToml_Decode(s_text, needed, NULL, &decoded, &details, &error) && memcmp(&edited, &decoded, sizeof(edited)) == 0,
	               "a removed event, a new destination and a new requirement come back");

	edited = original;
	const struct AdventurePortal *emptied = RetailFixture_Portal(&retail, &edited, SKULL_ROCK);
	AdventureRules_RemoveEvent(&edited, emptied->events[ADV_EVENT_CRYSTAL_ARENA]);
	needed = NativeAdventureRulesToml_Encode(&edited, NULL, s_text, sizeof(s_text));
	CTR_TEST_CHECK(NativeAdventureRulesToml_Decode(s_text, needed, NULL, &decoded, &details, &error) && memcmp(&edited, &decoded, sizeof(edited)) == 0,
	               "so does a portal without events");

	edited = original;
	edited.bosses[ADV_HUB_CITADEL_CITY] = (struct AdventureBoss){.character = NITROS_OXIDE, .weapons = ADV_BOSS_PAPU_PAPU};
	edited.portals[ADV_HUB_CITADEL_CITY][ADV_RULES_OXIDE_PORTAL].level = COCO_PARK;
	needed = NativeAdventureRulesToml_Encode(&edited, NULL, s_text, sizeof(s_text));
	CTR_TEST_CHECK(NativeAdventureRulesToml_Decode(s_text, needed, NULL, &decoded, &details, &error) && memcmp(&edited, &decoded, sizeof(edited)) == 0,
	               "a garage keeps its boss, weapons and track");
	CTR_TEST_CHECK(strstr(s_text, "track = \"retail:coco-park\"\nboss = \"nitros-oxide\"\nweapons = \"papu-papu\"") != NULL, "named in its portal");
	edited.bosses[ADV_HUB_CITADEL_CITY] = (struct AdventureBoss){.character = PURA, .weapons = ADV_BOSS_PAPU_PAPU, .custom = "my \"odd\" cat"};
	edited.bosses[ADV_HUB_GLACIER_PARK].character = CRASH_BANDICOOT;
	needed = NativeAdventureRulesToml_Encode(&edited, NULL, s_text, sizeof(s_text));
	CTR_TEST_CHECK(NativeAdventureRulesToml_Decode(s_text, needed, NULL, &decoded, &details, &error) && memcmp(&edited, &decoded, sizeof(edited)) == 0,
	               "any character can be a boss, custom ones by identity");

	edited = original;
	edited.cupTracks[ADV_REWARD_GEM_COUNT - 1][0] = SLIDE_COLISEUM;
	edited.portals[ADV_HUB_GEM_STONE_VALLEY][0].access[ADV_ACTIVATION_MAIN] = (struct AdventureRequirement){0};
	needed = NativeAdventureRulesToml_Encode(&edited, NULL, s_text, sizeof(s_text));
	CTR_TEST_CHECK(NativeAdventureRulesToml_Decode(s_text, needed, NULL, &decoded, &details, &error) && memcmp(&edited, &decoded, sizeof(edited)) == 0,
	               "a cup keeps its tracks, even one that asks for nothing");
	CTR_TEST_CHECK(strstr(s_text, "tracks = [\"retail:slide-coliseum\", \"retail:papu-pyramid\", \"retail:dragon-mines\", \"retail:hot-air-skyway\"]") != NULL,
	               "listed in racing order");
	CTR_TEST_CHECK(strstr(s_text, "one-lap-cups") == NULL, "files say nothing of laps unless they change");
	edited.oneLapCups = true;
	needed = NativeAdventureRulesToml_Encode(&edited, NULL, s_text, sizeof(s_text));
	CTR_TEST_CHECK(NativeAdventureRulesToml_Decode(s_text, needed, NULL, &decoded, &details, &error) && memcmp(&edited, &decoded, sizeof(edited)) == 0,
	               "cups of a single lap come back");
	char *flag = strstr(s_text, "one-lap-cups = true");
	CTR_TEST_CHECK(flag != NULL, "named before the portals");
	if (flag != NULL)
	{
		memcpy(flag, "one-lap-cups = 1   ", strlen("one-lap-cups = true"));
		CTR_TEST_CHECK(!NativeAdventureRulesToml_Decode(s_text, needed, NULL, &decoded, &details, &error) && error.line > 0, "which must be true or false");
	}

	edited = original;
	edited.portals[ADV_HUB_N_SANITY_BEACH][0].level = (int16_t)AdventureRules_CupLevel(4);
	edited.portals[ADV_HUB_GEM_STONE_VALLEY][4].level = CRASH_COVE;
	AdventureRules_RemoveEvent(&edited, AdventureRules_FindEvent(&edited, ADV_EVENT_CTR_CHALLENGE, ADV_HUB_N_SANITY_BEACH, 0));
	AdventureRules_RemoveEvent(&edited, AdventureRules_FindEvent(&edited, ADV_EVENT_RELIC_RACE, ADV_HUB_N_SANITY_BEACH, 0));
	AdventureRules_ChangeKind(&edited, AdventureRules_FindEvent(&edited, ADV_EVENT_TROPHY_RACE, ADV_HUB_N_SANITY_BEACH, 0), ADV_EVENT_GEM_CUP);
	AdventureRules_ChangeKind(&edited, AdventureRules_FindEvent(&edited, ADV_EVENT_GEM_CUP, ADV_HUB_GEM_STONE_VALLEY, 4), ADV_EVENT_TROPHY_RACE);
	needed = NativeAdventureRulesToml_Encode(&edited, NULL, s_text, sizeof(s_text));
	CTR_TEST_CHECK(NativeAdventureRulesToml_Decode(s_text, needed, NULL, &decoded, &details, &error) && memcmp(&edited, &decoded, sizeof(edited)) == 0,
	               "a cup and a track that change places come back");
	CTR_TEST_CHECK(strstr(s_text, "hub = 2\nid = 1\ncup = \"purple\"") != NULL, "the portal names its cup");

	CTR_TEST_SECTION("Readable names");
	NativeAdventureRulesToml_Encode(&original, NULL, s_text, sizeof(s_text));
	CTR_TEST_CHECK(strstr(s_text, "[[portal]]\nhub = 2\nid = 1\ntrack = \"retail:crash-cove\"") != NULL && strstr(s_text, "id = 5\ntrack = \"retail:skull-rock\"") != NULL,
	               "tracks and arenas are named, once per portal");
	CTR_TEST_CHECK(strstr(s_text, "kind = \"final-boss\"\nrewards") != NULL && strstr(s_text, "pad") == NULL,
	               "the final challenge uses the implicit Oxide garage");
	CTR_TEST_CHECK(strstr(s_text, "rewards = [\"purple-token\"]") != NULL && strstr(s_text, "color = \"red\"") != NULL,
	               "token colors are named in rewards and requirements");

	CTR_TEST_SECTION("Custom destinations");
	struct NativeTrackRegistry *tracks = NativeTrackRegistry_Create();
	struct NativeTrackMetadata metadata = {.identity = "my \"odd\" track", .title = "Custom", .levPath = "track.lev", .vrmPath = "track.vrm",
	                                       .detectedModes = NATIVE_TRACK_DETECTED_CTR | NATIVE_TRACK_DETECTED_RELIC};
	int customID = -1;
	CTR_TEST_CHECK(NativeTrackRegistry_Add(tracks, &metadata, &customID), "a custom track is installed");
	s_fixtureTracks = tracks;
	edited = original;
	RetailFixture_Portal(&retail, &edited, TIGER_TEMPLE)->level = (int16_t)customID;
	edited.cupTracks[0][1] = (int16_t)customID;
	needed = NativeAdventureRulesToml_Encode(&edited, tracks, s_text, sizeof(s_text));
	CTR_TEST_CHECK(needed > 0 && NativeAdventureRulesToml_Decode(s_text, needed, tracks, &decoded, &details, &error) &&
	               memcmp(&edited, &decoded, sizeof(edited)) == 0,
	               "a custom destination comes back by identity");
	CTR_TEST_CHECK(!NativeAdventureRulesToml_Decode(s_text, needed, NULL, &decoded, &details, &error) && strcmp(error.missingTrack, "my \"odd\" track") == 0 && error.line > 0,
	               "a destination that is not installed is refused by name");
	CTR_TEST_CHECK_EQ(NativeAdventureRulesToml_Encode(&edited, NULL, s_text, sizeof(s_text)), 0, "rules with an unnamed destination are not written");
	NativeTrackRegistry_Destroy(tracks);
	s_fixtureTracks = NULL;

	CTR_TEST_SECTION("Truncated output");
	char tiny[32];
	CTR_TEST_CHECK(NativeAdventureRulesToml_Encode(&original, NULL, tiny, sizeof(tiny)) > sizeof(tiny) && tiny[sizeof(tiny) - 1] == '\0',
	               "a short buffer reports the size needed and stays terminated");

	CTR_TEST_SECTION("Portal activations");
#define CTR_EVENT "[[event]]\nkind = \"ctr-challenge\"\nhub = 2\nportal = 1\nrewards = [\"blue-token\"]\n"
#define RELIC_EVENT "[[event]]\nkind = \"relic-race\"\nhub = 2\nportal = 1\nrewards = [\"sapphire-relic\", \"gold-relic\", \"platinum-relic\"]\n"
#define GATE "challenge = [{ counter = \"keys\", amount = 2 }]\n"
	CTR_TEST_CHECK(Decode(HEADER GATE RELIC_EVENT TROPHY CTR_EVENT, &decoded, &error) &&
	               AdventureRules_Access(&decoded, 0) == AdventureRules_Access(&decoded, 2) &&
	               AdventureRules_Access(&decoded, 0)->clauses[0].amount == 2 && !AdventureRules_Access(&decoded, 1)->clauseCount,
	               "challenge access belongs to the portal regardless of event order");
	CTR_TEST_CHECK(!Decode(HEADER CTR_EVENT "requirement = []\n", &decoded, &error), "version 2 rejects event-owned requirements");
	CTR_TEST_CHECK(!Decode(HEADER CTR_EVENT GATE, &decoded, &error), "events cannot specify activation requirements");
	CTR_TEST_CHECK(!Decode(HEADER "[[portal]]\nhub = 2\nid = 1\n" TROPHY, &decoded, &error), "duplicate portals are rejected");
	CTR_TEST_CHECK(!Decode("schemaVersion = 2\n" TROPHY, &decoded, &error), "a race needs a destination");
	CTR_TEST_CHECK(!Decode(HEADER "[[event]]\nkind = \"crystal-arena\"\nhub = 2\nportal = 1\nrewards = [\"key\"]\n", &decoded, &error),
	               "a crystal challenge cannot run on a race track");
	CTR_TEST_CHECK(!Decode("schemaVersion = 2\n[[portal]]\nhub = 2\nid = 1\ntrack = \"retail:skull-rock\"\n" TROPHY, &decoded, &error),
	               "an arena cannot host a trophy race");

	CTR_TEST_SECTION("Refused files");
	CTR_TEST_CHECK(!Decode("schemaVersion = 2\n[[event]\n", &decoded, &error) && error.message[0] != '\0', "malformed TOML is refused with a message");
	CTR_TEST_CHECK(error.line == 2 && error.message[0] != '(', "on its line");
	CTR_TEST_CHECK(!Decode("schemaVersion = 2\n[[portal]]\nhub = 2\nid = 1\ntrack = \"retail:nowhere\"\n" TROPHY, &decoded, &error) &&
	               error.missingTrack[0] == '\0' && error.line == 5,
	               "a track the game never had is a mistake of the file, not one to install");
	CTR_TEST_CHECK(!Decode(HEADER, &decoded, &error), "an adventure without events is refused");
	CTR_TEST_CHECK(!Decode("schemaVersion = 3\n" TROPHY, &decoded, &error), "another schema version is refused");
	CTR_TEST_CHECK(!Decode(TROPHY, &decoded, &error), "a missing schema version is refused");
	CTR_TEST_CHECK(Decode(HEADER TROPHY, &decoded, &error), "the minimal adventure decodes");
	CTR_TEST_CHECK_EQ(decoded.positionTotal, 1, "its positions are counted");
	CTR_TEST_CHECK(!Decode(HEADER TROPHY TROPHY, &decoded, &error), "the same portal twice is refused");
	CTR_TEST_CHECK(!Decode(HEADER TROPHY "extra = 1\n", &decoded, &error), "an unknown field is refused");
	CTR_TEST_CHECK(!Decode(HEADER "[[event]]\nkind = \"nope\"\nhub = 2\nportal = 1\n", &decoded, &error), "an unknown kind is refused");
	CTR_TEST_CHECK(!Decode(HEADER "[[event]]\nkind = \"boss\"\nhub = 2\nportal = 99\n", &decoded, &error), "a portal out of range is refused");
	CTR_TEST_CHECK(!Decode(HEADER "[[event]]\nkind = \"trophy-race\"\nhub = 2\nportal = 0\n", &decoded, &error), "numbering starts at 1");
	CTR_TEST_CHECK(!Decode(HEADER "[[event]]\nkind = \"trophy-race\"\nhub = 1\nportal = 3\n", &decoded, &error), "a portal the game lacks is refused");
	CTR_TEST_CHECK(!Decode(HEADER "main = [{ counter = \"event-won\", event = { kind = \"boss\", hub = 2, portal = " BOSS_PORTAL " } }]\n" TROPHY, &decoded, &error),
	               "a requirement on an event that does not exist is refused");
	CTR_TEST_CHECK(Decode(HEADER "main = [{ counter = \"event-won\", event = { kind = \"trophy-race\", hub = 2, portal = 1 } }]\n" TROPHY,
	                      &decoded, &error),
	               "a requirement on an existing event decodes");
	CTR_TEST_CHECK(!Decode(HEADER "main = [{ counter = \"keys\", amount = 1 }, { counter = \"keys\", amount = 1 }, { counter = \"keys\", amount = 1 }, "
	                                     "{ counter = \"keys\", amount = 1 }, { counter = \"keys\", amount = 1 }]\n" TROPHY,
	                       &decoded, &error),
	               "more clauses than a requirement holds are refused");
	CTR_TEST_CHECK(!Decode(HEADER "main = [{ counter = \"keys\", amount = 99999 }]\n" TROPHY, &decoded, &error), "an amount out of range is refused");
	CTR_TEST_CHECK(!Decode(HEADER "main = [{ counter = \"hub-trophies\", amount = 1 }]\n" TROPHY, &decoded, &error), "a clause missing its hub is refused");
	CTR_TEST_CHECK(!Decode(HEADER "[[event]]\nkind = \"trophy-race\"\nhub = 2\nportal = 1\nrewards = [\"none\"]\n", &decoded, &error),
	               "a position without a reward is refused");
	CTR_TEST_CHECK(!Decode(HEADER "[[event]]\nkind = \"boss\"\nhub = 2\nportal = " BOSS_PORTAL "\nrewards = [\"token\"]\n", &decoded, &error),
	               "a token without a color is refused");
	CTR_TEST_CHECK(!Decode(HEADER TROPHY "enabled = false\n", &decoded, &error), "events cannot be switched off");
	CTR_TEST_CHECK(!Decode("schemaVersion = 2\n[[portal]]\nhub = 2\nid = 6\ntrack = \"retail:skull-rock\"\n" TROPHY, &decoded, &error), "a boss does not race in an arena");
	CTR_TEST_CHECK(Decode(HEADER "[[portal]]\nhub = 1\nid = 1\ntrack = \"retail:crash-cove\"\n" TROPHY, &decoded, &error), "a portal of the cups' room can play a track");
	CTR_TEST_CHECK(!Decode(HEADER "[[portal]]\nhub = 2\nid = 7\ntrack = \"retail:crash-cove\"\n" TROPHY, &decoded, &error), "a destination for a portal the game lacks is refused");
	CTR_TEST_CHECK(!Decode("schemaVersion = 2\n[[portal]]\nhub = 9\nid = 1\ntrack = \"retail:crash-cove\"\n" TROPHY, &decoded, &error), "and one for a hub that does not exist");
	CTR_TEST_CHECK(!Decode("schemaVersion = 2\n[[portal]]\nhub = 2\nid = first\ntrack = \"retail:crash-cove\"\n" TROPHY, &decoded, &error), "portals are numbers");
	CTR_TEST_CHECK(!Decode(HEADER TROPHY "[[event]]\nkind = \"final-boss\"\nhub = 2\nportal = 1\n", &decoded, &error), "the final challenge cannot be placed");
	CTR_TEST_CHECK(Decode(HEADER GARAGE TROPHY "[[event]]\nkind = \"final-boss\"\n", &decoded, &error), "but needs no place");
	CTR_TEST_CHECK(!Decode(HEADER TROPHY "[[door]]\ndoor = \"nowhere\"\n", &decoded, &error), "an unknown door is refused");
	Decode(HEADER TROPHY "extra = 1\n", &decoded, &error);
	CTR_TEST_CHECK(error.line > 0, "the error names the line of the field");
	CTR_TEST_CHECK(!NativeAdventureRulesToml_Decode(s_text, NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE + 1, NULL, &decoded, &details, &error), "an oversized file is refused");

	CTR_TEST_SECTION("Garages");
#define BOSS "[[event]]\nkind = \"boss\"\nhub = 1\nportal = " BOSS_PORTAL "\nrewards = [\"key\"]\n"
	CTR_TEST_CHECK(Decode("schemaVersion = 2\n" GARAGE "weapons = \"komodo-joe\"\n" BOSS, &decoded, &error) &&
	               decoded.bosses[ADV_HUB_GEM_STONE_VALLEY].character == NITROS_OXIDE &&
	               decoded.bosses[ADV_HUB_GEM_STONE_VALLEY].weapons == ADV_BOSS_KOMODO_JOE, "a boss left out is the hub's own");
	CTR_TEST_CHECK(!Decode("schemaVersion = 2\n" GARAGE "boss = \"crash\"\n" BOSS, &decoded, &error), "a boss is a character of the game");
	CTR_TEST_CHECK(!Decode("schemaVersion = 2\n" GARAGE "weapons = \"pura\"\n" BOSS, &decoded, &error), "only the original bosses have weapons");
	CTR_TEST_CHECK(!Decode("schemaVersion = 2\n" GARAGE "custom-boss = \"\"\n" BOSS, &decoded, &error), "a custom boss has an identity");
	CTR_TEST_CHECK(!Decode(HEADER "boss = \"pinstripe\"\n" TROPHY, &decoded, &error), "a race portal has no boss");
	CTR_TEST_CHECK(!Decode("schemaVersion = 2\n" BOSS, &decoded, &error), "a boss needs a track");

	CTR_TEST_SECTION("Gem cups");
#define CUP_PORTAL "schemaVersion = 2\n[[portal]]\nhub = 1\nid = 1\ncup = \"red\"\n"
#define CUP_EVENT "[[event]]\nkind = \"gem-cup\"\nhub = 1\nportal = 1\nrewards = [\"red-gem\"]\n"
#define THREE_TRACKS "\"retail:roo-tubes\", \"retail:roo-tubes\", \"retail:turbo-track\""
	CTR_TEST_CHECK(Decode(CUP_PORTAL "tracks = [" THREE_TRACKS ", \"retail:coco-park\"]\n" CUP_EVENT, &decoded, &error) &&
	               decoded.cupTracks[0][1] == ROO_TUBES && decoded.cupTracks[0][3] == COCO_PARK, "a cup races the four tracks it lists, even one twice");
	CTR_TEST_CHECK(!Decode(CUP_PORTAL CUP_EVENT, &decoded, &error), "a cup needs its tracks");
	CTR_TEST_CHECK(!Decode(CUP_PORTAL "track = \"retail:roo-tubes\"\n" CUP_EVENT, &decoded, &error), "a portal plays one thing");
	CTR_TEST_CHECK(!Decode("schemaVersion = 2\n[[portal]]\nhub = 1\nid = 6\ncup = \"red\"\n" CUP_EVENT, &decoded, &error), "a garage has no cup");
	CTR_TEST_CHECK(!Decode(CUP_PORTAL "tracks = [" THREE_TRACKS "]\n" CUP_EVENT, &decoded, &error), "all four of them");
	CTR_TEST_CHECK(!Decode(CUP_PORTAL "tracks = [" THREE_TRACKS ", \"retail:skull-rock\"]\n" CUP_EVENT, &decoded, &error), "none of them an arena");

	CTR_TEST_SECTION("Digest");
	CTR_TEST_CHECK(NativeAdventureRulesToml_Digest("a", 1) != NativeAdventureRulesToml_Digest("b", 1), "a changed byte changes the digest");
	CTR_TEST_CHECK(NativeAdventureRulesToml_Digest("abc", 3) == NativeAdventureRulesToml_Digest("abc", 3), "the same bytes give the same digest");

	return CtrTest_Summary();
}
