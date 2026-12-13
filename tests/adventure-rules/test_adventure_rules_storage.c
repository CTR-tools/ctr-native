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
	char exported[NATIVE_ADVENTURE_RULES_PATH_SIZE];
	char written[NATIVE_ADVENTURE_RULES_PATH_SIZE + sizeof(".toml")];
	snprintf(exported, sizeof(exported), "%s%s", s_base, "my adventur\xC3\xA9");
	snprintf(written, sizeof(written), "%s.toml", exported);
	CTR_TEST_CHECK_EQ(NativeAdventureRulesStorage_Export(exported, &rules), NATIVE_ADVENTURE_RULES_OK, "a copy is written under any UTF-8 name");
	CTR_TEST_CHECK_EQ(NativeAdventureRulesStorage_Export(written, &rules), NATIVE_ADVENTURE_RULES_OK, "and replaces itself");
	struct NativeAdventureRulesError error;
	memset(&loaded, 0, sizeof(loaded));
	CTR_TEST_CHECK(NativeAdventureRulesStorage_Import(written, &loaded, &error) == NATIVE_ADVENTURE_RULES_OK && memcmp(&rules, &loaded, sizeof(rules)) == 0,
	               "with the extension added, it imports as it was");
	CTR_TEST_CHECK(NativeAdventureRulesStorage_Import(exported, &loaded, &error) == NATIVE_ADVENTURE_RULES_IO_ERROR && error.message[0] == '\0',
	               "a missing file is reported, with nothing to explain");
	CTR_TEST_CHECK(SDL_SaveFile(written, "not = [", 7), "the copy is damaged");
	CTR_TEST_CHECK(NativeAdventureRulesStorage_Import(written, &loaded, &error) == NATIVE_ADVENTURE_RULES_INVALID && error.message[0] != '\0',
	               "and refused with a reason");
	CTR_TEST_CHECK(SDL_RemovePath(written), "the copy is removed");

	CtrTestScratch_Remove("adventure-rules-storage", NULL);
	return CtrTest_Summary();
}
