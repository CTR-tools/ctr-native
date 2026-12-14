#include <shared/ctr_test.h>
#include <shared/ctr_test_scratch.h>
#include <string.h>
#include "retail_fixture.h"
#include <ovr_232.h>
#include <platform/custom-tracks/native_track_library.h>
#include <platform/native_memcard.h>

static char s_base[512];
int NativeMemcard_BuildPathFromDeviceName(char *dst, int dst_size, const char *save_name, int ensureSlotRoot)
{
	(void)ensureSlotRoot;
	return snprintf(dst, (size_t)dst_size, "%s%s", s_base, save_name) < dst_size;
}

#include <game/adventure-rules/AdventureRules.c>
#include <game/TrackIdentity.c>
#include <platform/adventure-rules/native_adventure_rules_storage.c>
const char *NativeAssets_GetBaseDir(void) { return s_base; }
#include <platform/native_id_files.c>
#include <platform/adventure-rules/native_adventure_library.c>

static const struct NativeAdventureEntry *EntryOf(const struct NativeAdventureEntry *entries, int count, const char *id)
{
	for (int i = 0; i < count; i++)
	{
		if (strcmp(entries[i].id, id) == 0)
		{
			return &entries[i];
		}
	}
	return NULL;
}

static void TestLibrary(const struct AdventureRules *rules, const struct AdventureRules *other)
{
	CTR_TEST_SECTION("Library");
	struct AdventureRules loaded;
	struct NativeAdventureRulesError error;
	struct NativeAdventureEntry *entries;
	int count = -1;
	CTR_TEST_CHECK(NativeAdventureLibrary_List(&entries, &count) && count == 0 && entries == NULL, "it starts empty");

	const struct NativeAdventureDetails details = {.name = "Citt\xC3\xA0 \"2\"", .author = "Ann"};
	struct NativeAdventureDetails read;
	const char cleaned[] = "Citt\xC3\xA0 _2_";
	char first[NATIVE_FILE_NAME_SIZE] = "";
	char second[NATIVE_FILE_NAME_SIZE] = "";
	CTR_TEST_CHECK(NativeAdventureLibrary_Save(first, rules, &details) == NATIVE_ADVENTURE_RULES_OK && strcmp(first, cleaned) == 0,
	               "a new entry's file takes its name, without what a file cannot have");
	CTR_TEST_CHECK(NativeAdventureLibrary_Save(second, other, &(struct NativeAdventureDetails){.name = "Citt\xC3\xA0 \"2\"", .author = "Bob"}) == NATIVE_ADVENTURE_RULES_OK &&
	                   strncmp(second, cleaned, strlen(cleaned)) == 0 && strcmp(second + strlen(cleaned), " (2)") == 0,
	               "another can share its name, with a number");
	CTR_TEST_CHECK(NativeAdventureLibrary_Load(first, &loaded, &read, &error) == NATIVE_ADVENTURE_RULES_OK && memcmp(&loaded, rules, sizeof(loaded)) == 0 &&
	                   strcmp(read.name, details.name) == 0 && strcmp(read.author, details.author) == 0,
	               "rules, name and author come back");

	CTR_TEST_CHECK(NativeAdventureLibrary_Save(second, other, &(struct NativeAdventureDetails){.name = "Citt\xC3\xA0 \"2\""}) == NATIVE_ADVENTURE_RULES_OK &&
	                   strcmp(second + strlen(cleaned), " (2)") == 0,
	               "which it keeps while the name does not change");
	CTR_TEST_CHECK(NativeAdventureLibrary_Save(first, other, &(struct NativeAdventureDetails){.name = "Renamed"}) == NATIVE_ADVENTURE_RULES_OK &&
	                   strcmp(first, "Renamed") == 0 &&
	                   NativeAdventureLibrary_Load(first, &loaded, &read, &error) == NATIVE_ADVENTURE_RULES_OK && strcmp(read.name, "Renamed") == 0 &&
	                   read.author[0] == '\0' && memcmp(&loaded, other, sizeof(loaded)) == 0,
	               "an entry's file follows its name");
	CTR_TEST_CHECK(NativeAdventureLibrary_List(&entries, &count) && count == 2, "leaving none behind");
	if (count == 2)
	{
		entries[1].details = (struct NativeAdventureDetails){.name = "Alpha"};
		CTR_TEST_CHECK(NativeAdventureLibrary_Reposition(entries, count, 1) == 0 && strcmp(entries[0].id, first) == 0,
		               "a rename can move the selected adventure to the front");
		entries[0].details = (struct NativeAdventureDetails){.name = "Zulu"};
		CTR_TEST_CHECK(NativeAdventureLibrary_Reposition(entries, count, 0) == 1 && strcmp(entries[0].id, second) == 0 &&
		               strcmp(entries[1].id, first) == 0, "moving it back preserves both identities");
	}
	free(entries);
	CTR_TEST_CHECK(NativeAdventureLibrary_Save(first, other, &(struct NativeAdventureDetails){.name = "renamed"}) == NATIVE_ADVENTURE_RULES_OK &&
	                   strcmp(first, "Renamed") == 0 && NativeAdventureLibrary_Load(first, &loaded, &read, &error) == NATIVE_ADVENTURE_RULES_OK &&
	                   strcmp(read.name, "renamed") == 0,
	               "but not when only its case changes");
	char id[NATIVE_FILE_NAME_SIZE] = "";
	CTR_TEST_CHECK(NativeAdventureLibrary_Save(id, rules, &(struct NativeAdventureDetails){.name = " "}) == NATIVE_ADVENTURE_RULES_INVALID && id[0] == '\0',
	               "an entry needs a name");
	struct AdventureRules unknownTrack = *rules;
	unknownTrack.cupTracks[0][0] = NATIVE_TRACK_CUSTOM_ID_BASE;
	CTR_TEST_CHECK(NativeAdventureLibrary_Save(first, &unknownTrack, &details) != NATIVE_ADVENTURE_RULES_OK &&
	                   NativeAdventureLibrary_Load(first, &loaded, &read, &error) == NATIVE_ADVENTURE_RULES_OK && strcmp(read.name, "renamed") == 0,
	               "a failed save keeps the previous file");

	char path[NATIVE_ID_FILE_PATH_SIZE];
	static const char missing[] = "name = \"Lost\"\nschemaVersion = 2\n[[event]]\nkind = \"trophy-race\"\nhub = 2\nportal = 1\n"
	                              "[[portal]]\nhub = 2\nid = 1\ntrack = \"custom:gone\"\n";
	CTR_TEST_CHECK(NativeIdFiles_Path(&s_adventureFolder, second, path, sizeof(path)) && SDL_SaveFile(path, missing, sizeof(missing) - 1),
	               "an entry loses a track");
	CTR_TEST_CHECK(NativeAdventureLibrary_List(&entries, &count) && count == 2 && strcmp(entries[0].details.name, "Lost") == 0, "both are listed by name");
	const struct NativeAdventureEntry *lost = EntryOf(entries, count, second);
	CTR_TEST_CHECK(lost != NULL && lost->result == NATIVE_ADVENTURE_RULES_INVALID && strcmp(lost->error.missingTrack, "gone") == 0,
	               "the broken one with its name and the track it needs");
	free(entries);

	CTR_TEST_CHECK(NativeAdventureLibrary_Delete(second) && NativeAdventureLibrary_Delete(first), "any entry can be deleted, broken or not");
	CTR_TEST_CHECK(!NativeAdventureLibrary_Delete("../library") && !NativeAdventureLibrary_Delete(""), "but nothing else");
	CTR_TEST_CHECK(NativeAdventureLibrary_Save(first, rules, &details) == NATIVE_ADVENTURE_RULES_NOT_FOUND, "nor does an update bring one back");
	snprintf(path, sizeof(path), "%s/custom-adventures", s_base);
	SDL_RemovePath(path);
}

int main(void)
{
	CtrTestScratch_Open(s_base, sizeof(s_base), "adventure-rules-storage", NULL);
	struct RetailFixture retail;
	RetailFixture_Init(&retail);
	struct AdventureRules rules, loaded;
	AdventureRules_InitRetail(&rules, &retail.source);

	CTR_TEST_SECTION("Save and load");
	uint32_t digest = 0;
	CTR_TEST_CHECK(NativeAdventureRulesStorage_Save(1, &rules, &digest) == NATIVE_ADVENTURE_RULES_OK, "a slot's rules are written");
	NativeAdventureRulesStorage_Finish(1, NULL, &digest, true);
	CTR_TEST_CHECK(NativeAdventureRulesStorage_Load(1, digest, &loaded) == NATIVE_ADVENTURE_RULES_OK &&
	               memcmp(&rules, &loaded, sizeof(rules)) == 0,
	               "and come back");
	CTR_TEST_CHECK_EQ(NativeAdventureRulesStorage_Load(0, digest, &loaded), NATIVE_ADVENTURE_RULES_NOT_FOUND, "another slot has no file");

	CTR_TEST_SECTION("Failed card write");
	struct AdventureRules other = rules;
	other.cupTracks[0][0] = other.cupTracks[0][0] == ROO_TUBES ? CRASH_COVE : ROO_TUBES;
	uint32_t next = 0;
	CTR_TEST_CHECK(NativeAdventureRulesStorage_Save(1, &other, &next) == NATIVE_ADVENTURE_RULES_OK && next != digest, "different rules can be staged");
	CTR_TEST_CHECK(NativeAdventureRulesStorage_Load(1, digest, &loaded) == NATIVE_ADVENTURE_RULES_OK, "the old card still loads while staging");
	CTR_TEST_CHECK(NativeAdventureRulesStorage_Load(1, next, &loaded) == NATIVE_ADVENTURE_RULES_OK, "a committed card can recover before the final rename");
	NativeAdventureRulesStorage_Finish(1, &digest, &next, false);
	NativeAdventureRulesStorage_Finish(1, &digest, NULL, false);
	CTR_TEST_CHECK(NativeAdventureRulesStorage_Load(1, digest, &loaded) == NATIVE_ADVENTURE_RULES_OK && memcmp(&rules, &loaded, sizeof(rules)) == 0,
	               "failed overwrite and delete leave the original rules readable");
	CTR_TEST_CHECK_EQ(NativeAdventureRulesStorage_Load(1, next, &loaded), NATIVE_ADVENTURE_RULES_CHANGED, "the abandoned replacement is removed");

	CTR_TEST_SECTION("Refusals and deletion");
	char path[NATIVE_ADVENTURE_RULES_PATH_SIZE];
	CTR_TEST_CHECK(NativeAdventureRulesStorage_Path(path, sizeof(path), 1, NULL, 0), "the file has a path");
	FILE *file = fopen(path, "ab");
	CTR_TEST_CHECK(file != NULL && fputs("# edited\n", file) >= 0 && fclose(file) == 0, "the file is edited");
	CTR_TEST_CHECK_EQ(NativeAdventureRulesStorage_Load(1, digest, &loaded), NATIVE_ADVENTURE_RULES_CHANGED, "an edited file is noticed");
	CTR_TEST_CHECK(NativeAdventureRulesStorage_Save(1, &rules, &digest) == NATIVE_ADVENTURE_RULES_OK, "the replacement is staged");
	NativeAdventureRulesStorage_Finish(1, &digest, &digest, true);
	CTR_TEST_CHECK(NativeAdventureRulesStorage_Load(1, digest, &loaded) == NATIVE_ADVENTURE_RULES_OK,
	               "saving again replaces it");
	NativeAdventureRulesStorage_Finish(1, &digest, NULL, true);
	CTR_TEST_CHECK_EQ(NativeAdventureRulesStorage_Load(1, digest, &loaded), NATIVE_ADVENTURE_RULES_NOT_FOUND, "a deleted file is gone");

	CTR_TEST_SECTION("Export and import");
	char missing[NATIVE_ADVENTURE_RULES_PATH_SIZE];
	char written[NATIVE_ADVENTURE_RULES_PATH_SIZE];
	snprintf(missing, sizeof(missing), "%smissing.toml", s_base);
	snprintf(written, sizeof(written), "%smy adventur\xC3\xA9.toml", s_base);
	CTR_TEST_CHECK_EQ(NativeAdventureRulesStorage_Export(written, &rules, NULL), NATIVE_ADVENTURE_RULES_OK, "a copy is written under any UTF-8 name");
	CTR_TEST_CHECK_EQ(NativeAdventureRulesStorage_Export(written, &rules, NULL), NATIVE_ADVENTURE_RULES_OK, "and replaces itself");
	struct NativeAdventureDetails details;
	struct NativeAdventureRulesError error;
	memset(&loaded, 0, sizeof(loaded));
	CTR_TEST_CHECK(NativeAdventureRulesStorage_Import(written, &loaded, &details, &error) == NATIVE_ADVENTURE_RULES_OK && memcmp(&rules, &loaded, sizeof(rules)) == 0 &&
	                   strcmp(details.name, "my adventur\xC3\xA9") == 0,
	               "it imports as it was, named after its file when it states no name");
	CTR_TEST_CHECK(NativeAdventureRulesStorage_Import(missing, &loaded, &details, &error) == NATIVE_ADVENTURE_RULES_IO_ERROR && error.message[0] == '\0',
	               "a missing file is reported, with nothing to explain");
	CTR_TEST_CHECK(SDL_SaveFile(written, "not = [", 7), "the copy is damaged");
	CTR_TEST_CHECK(NativeAdventureRulesStorage_Import(written, &loaded, &details, &error) == NATIVE_ADVENTURE_RULES_INVALID && error.message[0] != '\0',
	               "and refused with a reason");
	CTR_TEST_CHECK(SDL_RemovePath(written), "the copy is removed");

	TestLibrary(&rules, &other);
	CtrTestScratch_Remove("adventure-rules-storage", NULL);
	return CtrTest_Summary();
}
