#include <shared/ctr_test.h>
#include <common.h>
#include <game/LOAD/LOAD_Roster.h>
#include <race_field.h>
#include <platform/config/native_config.h>

struct sData sdata_static;
struct Data data;
NativeConfig g_config;
// More than the retail grid shows, so the roster is visibly not capped by it.
static struct NativeCharacterMetadata s_characters[CHARACTER_SELECT_EXTRA_SLOT_CAPACITY + 4];
static size_t s_characterCount;

size_t NativeCharacterLibrary_Count(void) { return s_characterCount; }
const struct NativeCharacterMetadata *NativeCharacterLibrary_Get(size_t index)
{
	return index < s_characterCount ? &s_characters[index] : NULL;
}

const char *NativeCharacterLibrary_ModelPath(const struct NativeCharacterMetadata *entry, int detail)
{
	return entry != NULL && detail == NATIVE_CHARACTER_MODEL_HI && entry->models[NATIVE_CHARACTER_MODEL_HI][0] != '\0' ? entry->models[NATIVE_CHARACTER_MODEL_HI] : NULL;
}

static b32 IsUnlocked(s16 characterID)
{
	return characterID < 8;
}

static const struct NativeCharacterMetadata *s_active[len(s_characters)];
static size_t s_activeCount;
void NativeCharacterLibrary_PrepareActive(int (*resolveBase)(const char *))
{
	s_activeCount = 0;
	for (size_t i = 0; i < s_characterCount; i++)
	{
		if (s_characters[i].active && resolveBase(s_characters[i].base) >= 0) { s_active[s_activeCount++] = &s_characters[i]; }
	}
}
size_t NativeCharacterLibrary_ActiveCount(void) { return s_activeCount; }
const struct NativeCharacterMetadata *NativeCharacterLibrary_GetActive(size_t index) { return s_active[index]; }
const struct NativeCharacterMetadata *NativeCharacterLibrary_Find(const char *identity)
{
	for (size_t i = 0; identity != NULL && i < s_characterCount; i++)
	{
		if (strcmp(s_characters[i].identity, identity) == 0) { return &s_characters[i]; }
	}
	return NULL;
}
size_t NativeCharacterLibrary_IndexOf(const struct NativeCharacterMetadata *entry)
{
	return entry != NULL && entry >= s_characters && entry < s_characters + s_characterCount ? (size_t)(entry - s_characters) : SIZE_MAX;
}
// The library's rule: an active skin of a retail name, or of an active custom that is no skin.
bool NativeCharacterLibrary_SkinParent(const struct NativeCharacterMetadata *entry, int *retailID,
                                       const struct NativeCharacterMetadata **custom)
{
	*retailID = -1;
	*custom = NULL;
	if (entry == NULL || !entry->active || entry->skinOf[0] == '\0') { return false; }
	const struct NativeCharacterMetadata *parent = NativeCharacterLibrary_Find(entry->skinOf);
	if (parent != NULL)
	{
		*custom = parent != entry && parent->active && parent->skinOf[0] == '\0' ? parent : NULL;
		return *custom != NULL;
	}
	*retailID = CustomCharacter_GetBaseID(entry->skinOf);
	return *retailID >= 0;
}

static int s_randomCalls;
s32 RngDeadCoed(struct RngDeadCoedState *state) { (void)state; s_randomCalls++; return 0; }
b32 MM_Characters_IsCharacterUnlocked(s16 characterID) { return IsUnlocked(characterID); }

// Exercise the actual loader selection loop, not a copy of its roster logic.
#include <game/LOAD/LOAD_RaceBots.c>

// Each preparation allocates its entries, so release the previous ones first.
static void PrepareRoster(struct LOAD_Roster *roster, int occupiedDrivers, bool includeCustom, bool unlockedOnly, b32 (*isUnlocked)(s16))
{
	LOAD_RosterRelease(roster);
	LOAD_RosterPrepareAvailable(roster, occupiedDrivers, includeCustom, unlockedOnly, isUnlocked);
}

static int FindEntry(const struct LOAD_Roster *roster, int baseID, const char *identity)
{
	for (int i = 0; i < roster->count; i++)
	{
		const struct LOAD_RosterEntry *entry = &roster->entries[i];
		if (entry->baseID == baseID && (identity == NULL ? entry->custom == NULL :
		    entry->custom != NULL && strcmp(entry->custom->identity, identity) == 0)) { return i; }
	}
	return -1;
}

static void TestRetailRoster(void)
{
	CTR_TEST_SECTION("retail roster availability and field prediction");
	const s16 humans[] = {0, 7, 12, 12};
	memcpy(data.characterIDs, humans, sizeof(humans));
	struct LOAD_Roster roster = {0};
	PrepareRoster(&roster, len(humans), true, false, IsUnlocked);
	CTR_TEST_CHECK_EQ(roster.count, 13, "duplicate human selections exclude only one retail candidate");
	CTR_TEST_CHECK(FindEntry(&roster, 0, NULL) < 0 && FindEntry(&roster, 12, NULL) < 0,
	               "human characters are unavailable to bots");
	CTR_TEST_CHECK(FindEntry(&roster, 9, NULL) >= 0, "Random All permits locked retail characters");
	int allBots = roster.count;
	PrepareRoster(&roster, len(humans), true, true, IsUnlocked);
	CTR_TEST_CHECK_EQ(roster.count, 6, "locked humans do not reduce the unlocked pool");
	CTR_TEST_CHECK(FindEntry(&roster, 9, NULL) < 0 && FindEntry(&roster, 1, NULL) >= 0,
	               "Random Unlocked filters only locked characters");
	int unlockedBots = roster.count;
	CTR_TEST_CHECK_EQ(RaceField_ConfiguredRacerCount(ARCADE_MODE, 0, 4, true, 16, unlockedBots), 10,
	                  "the unlocked field includes four humans and six bots");
	CTR_TEST_CHECK_EQ(RaceField_ConfiguredRacerCount(ARCADE_MODE, 0, 4, true, 16, allBots), 16,
	                  "the full roster fills the configured field");
	CTR_TEST_CHECK_EQ(RaceField_ConfiguredRacerCount(ARCADE_MODE, 0, 4, false, 16, allBots), 4,
	                  "retail four-player races remain bot-free");
	PrepareRoster(&roster, 2, true, true, IsUnlocked);
	CTR_TEST_CHECK_EQ(RaceField_ConfiguredRacerCount(ADVENTURE_MODE, 0, 2, true, 16, roster.count), 8,
	                  "the available pool also limits Adventure fields");
	CTR_TEST_CHECK_EQ(RaceField_ConfiguredRacerCount(ADVENTURE_MODE, 0, 2, false, 16, roster.count), 6,
	                  "the retail two-player cap remains unchanged");
	PrepareRoster(&roster, 0, true, true, IsUnlocked);
	CTR_TEST_CHECK_EQ(roster.count, 8, "all unlocked characters are available without humans");
	CTR_TEST_CHECK_EQ(RaceField_ConfiguredRacerCount(ARCADE_MODE, 0, 1, true, 16, 0), 1,
	                  "a player is retained when the pool supplies no bots");
	LOAD_RosterRelease(&roster);
}

static void TestCustomRoster(void)
{
	CTR_TEST_SECTION("shared active roster and identity-aware random pools");
	memset(sdata->customCharacters, 0, sizeof(sdata->customCharacters));
	data.MetaDataCharacters[POLAR].name_Debug = "polar";
	data.MetaDataCharacters[PAPU_PAPU].name_Debug = "papu";
	s_characterCount = len(s_characters);
	for (size_t i = 0; i < s_characterCount; i++)
	{
		snprintf(s_characters[i].identity, sizeof(s_characters[i].identity), "custom-%u", (unsigned)i);
		strcpy(s_characters[i].base, "papu");
		strcpy(s_characters[i].models[NATIVE_CHARACTER_MODEL_HI], "model.ctr");
		strcpy(s_characters[i].directory, "voices");
		s_characters[i].active = true;
	}
	strcpy(s_characters[0].base, "invalid");
	const struct NativeCharacterMetadata *active[len(s_characters) - 1];
	CTR_TEST_CHECK_EQ(CustomCharacter_PrepareAvailableCount(), len(active), "invalid bases are skipped from the active roster");
	for (size_t i = 0; i < len(active); i++) { active[i] = CustomCharacter_AvailableEntry((int)i); }
	CTR_TEST_CHECK(active[0] == &s_characters[1] && active[len(active) - 1] == &s_characters[len(active)],
	               "menu and opponents share every valid active entry, without a capacity");
	struct LOAD_Roster roster = {0};
	PrepareRoster(&roster, 0, true, true, IsUnlocked);
	CTR_TEST_CHECK_EQ(roster.count, 8 + len(active), "all active customs are unlocked even with a locked retail base");
	CTR_TEST_CHECK(FindEntry(&roster, PAPU_PAPU, NULL) < 0 && FindEntry(&roster, PAPU_PAPU, active[0]->identity) >= 0,
	               "custom unlock eligibility does not inherit the base's locked state");
	data.characterIDs[0] = PAPU_PAPU;
	CustomCharacter_Select(0, active[0]);
	data.characterIDs[1] = POLAR;
	data.characterIDs[2] = PAPU_PAPU;
	CustomCharacter_Select(2, active[0]);
	PrepareRoster(&roster, 3, true, false, IsUnlocked);
	CTR_TEST_CHECK_EQ(roster.count, GAME_CHARACTER_COUNT - 1 + len(active) - 1,
	                  "duplicate human customs exclude one identity, not their retail base");
	CTR_TEST_CHECK(FindEntry(&roster, PAPU_PAPU, NULL) >= 0 && FindEntry(&roster, PAPU_PAPU, active[0]->identity) < 0 &&
	               FindEntry(&roster, PAPU_PAPU, active[1]->identity) >= 0,
	               "retail bases and different customs sharing a base coexist in the pool");
	PrepareRoster(&roster, 3, true, true, IsUnlocked);
	CTR_TEST_CHECK_EQ(roster.count, 7 + len(active) - 1, "Random Unlocked excludes human customs by identity too");
	CTR_TEST_CHECK_EQ(RaceField_ConfiguredRacerCount(ARCADE_MODE, 0, 3, true, 16, roster.count), 16,
	                  "field prediction includes custom opponents instead of shrinking to the retail pool");

	CTR_TEST_SECTION("assignment, cup retention and stale opponent cleanup");
	CustomCharacter_BackupSelections();
	int index = FindEntry(&roster, PAPU_PAPU, active[1]->identity);
	LOAD_RosterSelectDriver(&roster.entries[index], 3);
	CTR_TEST_CHECK(CustomCharacter_IsSelected(3) &&
	               strcmp(sdata->customCharacters[3].modelPaths[NATIVE_CHARACTER_MODEL_HI], "model.ctr") == 0,
	               "assigning an AI prepares its identity and complete resource snapshot");
	int before = roster.count;
	CTR_TEST_CHECK(LOAD_RosterRetainDriver(&roster, 3) && roster.count == before - 1,
	               "later cup rounds retain the exact opponent and consume its candidate");
	CTR_TEST_CHECK(!LOAD_RosterRetainDriver(&roster, 3), "a retained custom cannot be selected again for another bot");
	CustomCharacter_RestoreSelections();
	CTR_TEST_CHECK(!CustomCharacter_IsSelected(3) && CustomCharacter_IsSelected(0) && CustomCharacter_IsSelected(2),
	               "returning to selection restores the backed-up human choices instead of AI assignments");
	PrepareRoster(&roster, 3, false, false, IsUnlocked);
	CTR_TEST_CHECK_EQ(roster.count, GAME_CHARACTER_COUNT - 1, "Vanilla never adds custom opponents");
	for (int i = 0; i < roster.count; i++)
	{
		CTR_TEST_CHECK(roster.entries[i].custom == NULL, "every Vanilla candidate is retail");
	}
	LOAD_RosterSelectDriver(&roster.entries[0], 3);
	CTR_TEST_CHECK(!CustomCharacter_IsSelected(3),
	               "retail reassignment clears custom resources");
	CustomCharacter_Select(3, active[1]);
	CustomCharacter_Select(len(sdata->customCharacters) - 1, active[2]);
	LOAD_RosterFinalize(3, 0);
	CTR_TEST_CHECK(!CustomCharacter_IsSelected(3) && sdata->customCharacters[len(sdata->customCharacters) - 1].identity[0] == '\0' &&
	               CustomCharacter_IsSelected(0) && sdata->loadedRaceFieldSize == 0,
	               "managed rosters discard stale custom opponents and reset the configured field without clearing humans");

	CTR_TEST_SECTION("roster finalization commits the admitted field once");
	struct CustomCharacterSelection saved = sdata->customCharacters[0];
	for (int driver = 3; driver < (int)len(sdata->customCharacters); driver++)
	{
		data.characterIDs[driver] = PAPU_PAPU;
		CustomCharacter_Select(driver, active[1]);
	}
	LOAD_RosterFinalize(3, 6);
	CTR_TEST_CHECK(sdata->loadedRaceFieldSize == 6 && CustomCharacter_IsSelected(3) && CustomCharacter_IsSelected(5),
	               "admitted opponents retain their custom resources in the published field");
	CTR_TEST_CHECK(!CustomCharacter_IsSelected(6) && !CustomCharacter_IsSelected(len(sdata->customCharacters) - 1),
	               "opponents excluded by the model queue are pruned using the final field, not the requested count");
	CTR_TEST_CHECK(memcmp(&saved, &sdata->customCharacters[0], sizeof(saved)) == 0,
	               "finalization leaves human resource snapshots unchanged");
	LOAD_RosterFinalize(3, 3);
	CTR_TEST_CHECK(sdata->loadedRaceFieldSize == 3 && !CustomCharacter_IsSelected(3) && CustomCharacter_IsSelected(2),
	               "a configured human-only field clears all former AI selections");
	LOAD_RosterFinalize(2, 0);
	CTR_TEST_CHECK(sdata->loadedRaceFieldSize == 0 && CustomCharacter_IsSelected(0) && !CustomCharacter_IsSelected(2),
	               "unconfigured modes preserve their explicit human count, including co-op hub slots");
	LOAD_RosterRelease(&roster);
}

static void TestSkinRoster(void)
{
	CTR_TEST_SECTION("skins join their parent's family");
	memset(sdata->customCharacters, 0, sizeof(sdata->customCharacters));
	struct NativeCharacterMetadata *polarSkin = &s_characters[2], *customSkin = &s_characters[3];
	struct NativeCharacterMetadata *chained = &s_characters[4], *parent = &s_characters[1];
	struct NativeCharacterMetadata *secondPolarSkin = &s_characters[5];
	strcpy(polarSkin->skinOf, "polar");
	strcpy(customSkin->skinOf, parent->identity);
	strcpy(chained->skinOf, customSkin->identity);
	strcpy(secondPolarSkin->skinOf, "polar");
	int active = CustomCharacter_PrepareAvailableCount();
	struct LOAD_Roster roster = {0};
	PrepareRoster(&roster, 0, true, false, IsUnlocked);
	CTR_TEST_CHECK_EQ(roster.count, GAME_CHARACTER_COUNT + active - 3, "skins are not families of their own");
	CTR_TEST_CHECK_EQ(CustomCharacter_RosterCount(), roster.count, "the roster count counts families");
	CTR_TEST_CHECK(FindEntry(&roster, PAPU_PAPU, chained->identity) >= 0, "a skin of a skin is standalone");
	int polar = FindEntry(&roster, POLAR, NULL);
	CTR_TEST_CHECK(polar >= 0 && LOAD_RosterMemberCount(&roster.entries[polar]) == 3, "a retail family lists its skins");
	struct LOAD_RosterEntry member = LOAD_RosterMember(&roster.entries[polar], 1);
	CTR_TEST_CHECK(member.custom == polarSkin && member.baseID == PAPU_PAPU, "a skin member keeps its own base");
	member = LOAD_RosterMember(&roster.entries[polar], 0);
	CTR_TEST_CHECK(member.custom == NULL && member.baseID == POLAR, "member 0 is the parent");
	CTR_TEST_CHECK(LOAD_RosterMember(&roster.entries[polar], 1).custom == polarSkin &&
	               LOAD_RosterMember(&roster.entries[polar], 2).custom == secondPolarSkin &&
	               CustomCharacter_FamilySkin(POLAR, 2) == NULL,
	               "family members follow the parent in active library order");
	int custom = FindEntry(&roster, PAPU_PAPU, parent->identity);
	CTR_TEST_CHECK(custom >= 0 && LOAD_RosterMember(&roster.entries[custom], 1).custom == customSkin,
	               "a custom family lists its skin");

	data.characterIDs[0] = PAPU_PAPU;
	CustomCharacter_Select(0, polarSkin);
	PrepareRoster(&roster, 1, true, false, IsUnlocked);
	CTR_TEST_CHECK(FindEntry(&roster, POLAR, NULL) < 0 && FindEntry(&roster, PAPU_PAPU, NULL) >= 0,
	               "a human's skin excludes its family, not its compatibility base");
	PrepareRoster(&roster, 1, true, true, IsUnlocked);
	CTR_TEST_CHECK(FindEntry(&roster, POLAR, NULL) < 0, "Random Unlocked also excludes the family");
	data.characterIDs[3] = PAPU_PAPU;
	CustomCharacter_Select(3, customSkin);
	struct CustomCharacterSelection retained = sdata->customCharacters[3];
	int before = roster.count;
	CTR_TEST_CHECK(LOAD_RosterRetainDriver(&roster, 3) && roster.count == before - 1 &&
	               FindEntry(&roster, PAPU_PAPU, parent->identity) < 0,
	               "a retained skin consumes its family");
	CTR_TEST_CHECK(memcmp(&retained, &sdata->customCharacters[3], sizeof(retained)) == 0 &&
	               strcmp(sdata->customCharacters[3].identity, customSkin->identity) == 0 && data.characterIDs[3] == PAPU_PAPU,
	               "cup retention preserves the exact skin and its resource snapshot");

	PrepareRoster(&roster, 1, false, false, IsUnlocked);
	CTR_TEST_CHECK(FindEntry(&roster, POLAR, NULL) < 0 && roster.count == GAME_CHARACTER_COUNT - 1,
	               "the retail-only pool excludes the human's whole family even with skins installed");
	for (int i = 0; i < roster.count; i++)
	{
		CTR_TEST_CHECK(roster.entries[i].custom == NULL, "the predetermined pool contains only retail candidates");
	}
	struct GameTracker tracker = {0};
	sdata->gGT = &tracker;
	g_config.botSelectionMode = BOT_SELECTION_PREDETERMINED;
	s_randomCalls = 0;
	CustomCharacter_Select(1, customSkin);
	int selected = LOAD_SelectRaceBots(1, 5, 0);
	CTR_TEST_CHECK(selected == 5 && s_randomCalls == 0,
	               "predetermined selection fills the field without drawing random family members");
	for (int driver = 1; driver < selected; driver++)
	{
		CTR_TEST_CHECK(!CustomCharacter_IsSelected(driver) && data.characterIDs[driver] == driver - 1,
		               "predetermined selection assigns retail racers in roster order and clears stale skins");
	}
	CTR_TEST_CHECK(strcmp(sdata->customCharacters[0].identity, polarSkin->identity) == 0,
	               "predetermined opponents do not change the human's selected skin");
	sdata->gGT = NULL;

	parent->active = false;
	CustomCharacter_PrepareAvailableCount();
	CTR_TEST_CHECK(!CustomCharacter_IsSkin(customSkin), "a skin of an inactive parent is standalone");
	parent->active = true;
	polarSkin->skinOf[0] = customSkin->skinOf[0] = chained->skinOf[0] = secondPolarSkin->skinOf[0] = '\0';
	LOAD_RosterRelease(&roster);
}

int main(void)
{
	TestRetailRoster();
	TestCustomRoster();
	TestSkinRoster();
	return CtrTest_Summary();
}
