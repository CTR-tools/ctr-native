#include <shared/ctr_test.h>
#include <string.h>
#include "retail_fixture.h"
#include <ovr_232.h>
#include <game/adventure-rules/AdventureRules.c>
#include <platform/custom-tracks/native_track_registry.c>
#include <game/TrackIdentity.c>
#include <platform/adventure-rules/native_adventure_rules_toml.h>

static char s_text[NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE];

static bool Decode(const char *text, struct AdventureRules *rules, struct NativeAdventureRulesTomlError *error)
{
	return NativeAdventureRulesToml_Decode(text, strlen(text), NULL, rules, error);
}

// A one-event adventure to build the error cases from: hub 2 is N. Sanity Beach, and its
// first portal's track is replaced by Dragon Mines.
#define HEADER "schemaVersion = 1\n[destinations.2]\n1 = \"retail:dragon-mines\"\n"
#define TROPHY "[[event]]\nkind = \"trophy-race\"\nhub = 2\nportal = 1\nrewards = [\"trophy\"]\n"
// Oxide's garage is the portal after the arena, which follows the last race portal.
#define BOSS_PORTAL "6"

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
	struct NativeAdventureRulesTomlError error;
	CTR_TEST_CHECK(NativeAdventureRulesToml_Decode(s_text, needed, NULL, &decoded, &error), "the encoded retail rules decode");
	if (error.message[0] != '\0') { printf("    %s (line %d)\n", error.message, error.line); }
	CTR_TEST_CHECK(memcmp(&original, &decoded, sizeof(original)) == 0, "decoding gives back the same rules, lookups included");
	char again[NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE];
	CTR_TEST_CHECK(NativeAdventureRulesToml_Encode(&decoded, NULL, again, sizeof(again)) == needed && strcmp(again, s_text) == 0, "encoding is stable");

	CTR_TEST_SECTION("Edits survive");
	struct AdventureRules edited = original;
	int relic = RetailFixture_FindEventByPad(&retail, &edited, ADV_EVENT_RELIC_RACE, TIGER_TEMPLE);
	AdventureRules_RemoveEvent(&edited, relic);
	int trophy = RetailFixture_FindEventByPad(&retail, &edited, ADV_EVENT_TROPHY_RACE, TIGER_TEMPLE);
	edited.events[trophy].level = ROO_TUBES;
	edited.events[RetailFixture_FindEventByPad(&retail, &edited, ADV_EVENT_CTR_CHALLENGE, TIGER_TEMPLE)].level = ROO_TUBES;
	edited.doors[ADV_DOOR_BEACH_TO_GLACIER_PARK].requirement.clauses[0].amount = 3;
	needed = NativeAdventureRulesToml_Encode(&edited, NULL, s_text, sizeof(s_text));
	CTR_TEST_CHECK(NativeAdventureRulesToml_Decode(s_text, needed, NULL, &decoded, &error) && memcmp(&edited, &decoded, sizeof(edited)) == 0,
	               "a removed event, a new destination and a new requirement come back");

	CTR_TEST_SECTION("Readable names");
	NativeAdventureRulesToml_Encode(&original, NULL, s_text, sizeof(s_text));
	CTR_TEST_CHECK(strstr(s_text, "[destinations.2]\n1 = \"retail:crash-cove\"") != NULL && strstr(s_text, "5 = \"retail:skull-rock\"") != NULL,
	               "tracks and arenas are named, once per portal");
	CTR_TEST_CHECK(strstr(s_text, "kind = \"final-boss\"\nrewards") != NULL && strstr(s_text, "pad") == NULL,
	               "the final challenge has no place and pads are not written");
	CTR_TEST_CHECK(strstr(s_text, "rewards = [\"purple-token\"]") != NULL && strstr(s_text, "color = \"red\"") != NULL,
	               "token colors are named in rewards and requirements");

	CTR_TEST_SECTION("Custom destinations");
	struct NativeTrackRegistry *tracks = NativeTrackRegistry_Create();
	struct NativeTrackMetadata metadata = {.identity = "my \"odd\" track", .title = "Custom", .levPath = "track.lev", .vrmPath = "track.vrm"};
	int customID = -1;
	CTR_TEST_CHECK(NativeTrackRegistry_Add(tracks, &metadata, &customID), "a custom track is installed");
	edited = original;
	const int padKinds[] = {ADV_EVENT_TROPHY_RACE, ADV_EVENT_CTR_CHALLENGE, ADV_EVENT_RELIC_RACE};
	for (int i = 0; i < 3; i++)
	{
		edited.events[RetailFixture_FindEventByPad(&retail, &edited, padKinds[i], TIGER_TEMPLE)].level = (int16_t)customID;
	}
	needed = NativeAdventureRulesToml_Encode(&edited, tracks, s_text, sizeof(s_text));
	CTR_TEST_CHECK(needed > 0 && NativeAdventureRulesToml_Decode(s_text, needed, tracks, &decoded, &error) &&
	               memcmp(&edited, &decoded, sizeof(edited)) == 0,
	               "a custom destination comes back by identity");
	CTR_TEST_CHECK(!NativeAdventureRulesToml_Decode(s_text, needed, NULL, &decoded, &error) && strstr(error.message, "custom:") != NULL,
	               "a destination that is not installed is refused by name");
	CTR_TEST_CHECK_EQ(NativeAdventureRulesToml_Encode(&edited, NULL, s_text, sizeof(s_text)), 0, "rules with an unnamed destination are not written");
	NativeTrackRegistry_Destroy(tracks);

	CTR_TEST_SECTION("Truncated output");
	char tiny[32];
	CTR_TEST_CHECK(NativeAdventureRulesToml_Encode(&original, NULL, tiny, sizeof(tiny)) > sizeof(tiny) && tiny[sizeof(tiny) - 1] == '\0',
	               "a short buffer reports the size needed and stays terminated");

	CTR_TEST_SECTION("Portal activations");
#define CTR_EVENT "[[event]]\nkind = \"ctr-challenge\"\nhub = 2\nportal = 1\nrewards = [\"blue-token\"]\n"
#define RELIC_EVENT "[[event]]\nkind = \"relic-race\"\nhub = 2\nportal = 1\nrewards = [\"sapphire-relic\", \"gold-relic\", \"platinum-relic\"]\n"
#define KEYS(n) "requirement = [{ counter = \"keys\", amount = " #n " }]\n"
	CTR_TEST_CHECK(Decode(HEADER RELIC_EVENT KEYS(1) CTR_EVENT KEYS(1), &decoded, &error) &&
	               AdventureRules_Activation(&decoded, 1) == 0 && decoded.eventRequirement[1].clauseCount == 0,
	               "legacy duplicates collapse to one lock regardless of event order");
	CTR_TEST_CHECK(Decode(HEADER CTR_EVENT RELIC_EVENT KEYS(2), &decoded, &error) &&
	               decoded.eventRequirement[0].clauses[0].amount == 2, "one requirement applies to both challenges");
	CTR_TEST_CHECK(!Decode(HEADER CTR_EVENT KEYS(1) RELIC_EVENT KEYS(2), &decoded, &error), "conflicting locks are refused");
	CTR_TEST_CHECK(!Decode("schemaVersion = 1\n" TROPHY, &decoded, &error), "a race needs a destination");
	CTR_TEST_CHECK(!Decode(HEADER "[[event]]\nkind = \"crystal-arena\"\nhub = 2\nportal = 1\nrewards = [\"key\"]\n", &decoded, &error),
	               "a crystal challenge cannot run on a race track");
	CTR_TEST_CHECK(!Decode("schemaVersion = 1\n[destinations.2]\n1 = \"retail:skull-rock\"\n" TROPHY, &decoded, &error),
	               "an arena cannot host a trophy race");

	CTR_TEST_SECTION("Refused files");
	CTR_TEST_CHECK(!Decode("schemaVersion = 1\n[[event]\n", &decoded, &error) && error.message[0] != '\0', "malformed TOML is refused with a message");
	CTR_TEST_CHECK(!Decode(HEADER, &decoded, &error), "an adventure without events is refused");
	CTR_TEST_CHECK(!Decode("schemaVersion = 2\n" TROPHY, &decoded, &error), "another schema version is refused");
	CTR_TEST_CHECK(!Decode(TROPHY, &decoded, &error), "a missing schema version is refused");
	CTR_TEST_CHECK(Decode(HEADER TROPHY, &decoded, &error), "the minimal adventure decodes");
	CTR_TEST_CHECK_EQ(decoded.positionTotal, 1, "its positions are counted");
	CTR_TEST_CHECK(!Decode(HEADER TROPHY TROPHY, &decoded, &error), "the same portal twice is refused");
	CTR_TEST_CHECK(!Decode(HEADER TROPHY "extra = 1\n", &decoded, &error), "an unknown field is refused");
	CTR_TEST_CHECK(!Decode(HEADER "[[event]]\nkind = \"nope\"\nhub = 2\nportal = 1\n", &decoded, &error), "an unknown kind is refused");
	CTR_TEST_CHECK(!Decode(HEADER "[[event]]\nkind = \"boss\"\nhub = 2\nportal = 99\n", &decoded, &error), "a portal out of range is refused");
	CTR_TEST_CHECK(!Decode(HEADER "[[event]]\nkind = \"trophy-race\"\nhub = 2\nportal = 0\n", &decoded, &error), "numbering starts at 1");
	CTR_TEST_CHECK(!Decode(HEADER "[[event]]\nkind = \"trophy-race\"\nhub = 1\nportal = 3\n", &decoded, &error), "a portal the game lacks is refused");
	CTR_TEST_CHECK(!Decode(HEADER TROPHY "requirement = [{ counter = \"event-won\", event = { kind = \"boss\", hub = 2, portal = " BOSS_PORTAL " } }]\n", &decoded, &error),
	               "a requirement on an event that does not exist is refused");
	CTR_TEST_CHECK(Decode(HEADER TROPHY "requirement = [{ counter = \"event-won\", event = { kind = \"trophy-race\", hub = 2, portal = 1 } }]\n",
	                      &decoded, &error),
	               "a requirement on an existing event decodes");
	CTR_TEST_CHECK(!Decode(HEADER TROPHY "requirement = [{ counter = \"keys\", amount = 1 }, { counter = \"keys\", amount = 1 }, { counter = \"keys\", amount = 1 }, "
	                                     "{ counter = \"keys\", amount = 1 }, { counter = \"keys\", amount = 1 }]\n",
	                       &decoded, &error),
	               "more clauses than a requirement holds are refused");
	CTR_TEST_CHECK(!Decode(HEADER TROPHY "requirement = [{ counter = \"keys\", amount = 99999 }]\n", &decoded, &error), "an amount out of range is refused");
	CTR_TEST_CHECK(!Decode(HEADER TROPHY "requirement = [{ counter = \"hub-trophies\", amount = 1 }]\n", &decoded, &error), "a clause missing its hub is refused");
	CTR_TEST_CHECK(!Decode(HEADER "[[event]]\nkind = \"boss\"\nhub = 2\nportal = " BOSS_PORTAL "\nrewards = [\"token\"]\n", &decoded, &error),
	               "a token without a color is refused");
	CTR_TEST_CHECK(!Decode(HEADER TROPHY "enabled = false\n", &decoded, &error), "events cannot be switched off");
	CTR_TEST_CHECK(!Decode("schemaVersion = 1\n[destinations.2]\n6 = \"retail:crash-cove\"\n" TROPHY, &decoded, &error), "a destination for a portal that plays no track is refused");
	CTR_TEST_CHECK(!Decode("schemaVersion = 1\n[destinations.9]\n1 = \"retail:crash-cove\"\n" TROPHY, &decoded, &error), "and one for a hub that does not exist");
	CTR_TEST_CHECK(!Decode("schemaVersion = 1\n[destinations.2]\nfirst = \"retail:crash-cove\"\n" TROPHY, &decoded, &error), "portals are numbers");
	CTR_TEST_CHECK(!Decode(HEADER TROPHY "[[event]]\nkind = \"final-boss\"\nhub = 2\nportal = 1\n", &decoded, &error), "the final challenge cannot be placed");
	CTR_TEST_CHECK(Decode(HEADER TROPHY "[[event]]\nkind = \"final-boss\"\n", &decoded, &error), "but needs no place");
	CTR_TEST_CHECK(!Decode(HEADER TROPHY "[[door]]\ndoor = \"nowhere\"\n", &decoded, &error), "an unknown door is refused");
	Decode(HEADER TROPHY "extra = 1\n", &decoded, &error);
	CTR_TEST_CHECK(error.line > 0, "the error names the line of the field");
	CTR_TEST_CHECK(!NativeAdventureRulesToml_Decode(s_text, NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE + 1, NULL, &decoded, &error), "an oversized file is refused");

	CTR_TEST_SECTION("Digest");
	CTR_TEST_CHECK(NativeAdventureRulesToml_Digest("a", 1) != NativeAdventureRulesToml_Digest("b", 1), "a changed byte changes the digest");
	CTR_TEST_CHECK(NativeAdventureRulesToml_Digest("abc", 3) == NativeAdventureRulesToml_Digest("abc", 3), "the same bytes give the same digest");

	return CtrTest_Summary();
}
