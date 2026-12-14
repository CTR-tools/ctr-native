#include <shared/ctr_test.h>
#include <game/custom-characters/character_policy.h>
#include <game/custom-characters/character_adventure.h>
#include <game/custom-characters/character_podium.h>
#include <game/custom-characters/character_records.h>
#include <platform/native_memcard.h>
#include <ovr_232.h>

struct sData sdata_static;
struct Data data;
struct OverlayDATA_232 D232;
static struct GameTracker s_tracker;
static struct NativeCharacterMetadata s_character;
static struct NativeCharacterMetadata s_secondCharacter;
static bool s_hasCharacter;
static bool s_hasSecondCharacter;
static int s_libraryReads;
static int s_voiceIndex;

const char *NativeCharacterLibrary_GetVoicePath(const char *directory, int index, int xa)
{
	(void)xa;
	s_voiceIndex = index;
	return directory;
}

const char *NativeCharacterLibrary_VoicePath(const struct NativeCharacterMetadata *entry, int index, bool xa)
{
	const char *path = xa ? entry->xaVoices[index] : entry->shortVoices[index];
	return path[0] != '\0' ? path : NULL;
}

// A library larger than the retail grid's custom slots replaces the one or two
// fixtures while activation is tested.
static struct NativeCharacterMetadata s_roster[CHARACTER_SELECT_EXTRA_SLOT_CAPACITY + 3];
static size_t s_rosterCount;

const struct NativeCharacterMetadata *NativeCharacterLibrary_Get(size_t index)
{
	s_libraryReads++;
	if (s_rosterCount > 0) { return index < s_rosterCount ? &s_roster[index] : NULL; }
	if (s_hasCharacter && index == 0) { return &s_character; }
	return s_hasSecondCharacter && index == 1 ? &s_secondCharacter : NULL;
}

size_t NativeCharacterLibrary_Count(void)
{
	if (s_rosterCount > 0) { return s_rosterCount; }
	return s_hasCharacter ? (s_hasSecondCharacter ? 2 : 1) : 0;
}

const struct NativeCharacterMetadata *NativeCharacterLibrary_Find(const char *identity)
{
	for (size_t i = 0; i < NativeCharacterLibrary_Count(); i++)
	{
		const struct NativeCharacterMetadata *entry = NativeCharacterLibrary_Get(i);
		if (strcmp(entry->identity, identity) == 0) { return entry; }
	}
	return NULL;
}

const char *NativeCharacterLibrary_ModelPath(const struct NativeCharacterMetadata *entry, int detail)
{
	if (entry == NULL || detail < 0 || detail >= NATIVE_CHARACTER_MODEL_DETAILS) { return NULL; }
	return entry->models[detail][0] != '\0' ? entry->models[detail] : NULL;
}

static int s_activationWrites;
static const struct NativeCharacterMetadata *s_active[len(s_roster)];
static size_t s_activeCount;
void NativeCharacterLibrary_PrepareActive(int (*resolveBase)(const char *))
{
	s_activeCount = 0;
	for (size_t item = 0; item < NativeCharacterLibrary_Count(); item++)
	{
		struct NativeCharacterMetadata *entry = (struct NativeCharacterMetadata *)NativeCharacterLibrary_Get(item);
		entry->active = entry->active && resolveBase(entry->base) >= 0;
		if (entry->active) { s_active[s_activeCount++] = entry; }
	}
}
size_t NativeCharacterLibrary_ActiveCount(void) { return s_activeCount; }
const struct NativeCharacterMetadata *NativeCharacterLibrary_GetActive(size_t index) { return s_active[index]; }
int NativeCharacterLibrary_SetActive(const struct NativeCharacterMetadata *entry, bool active)
{
	if (active && CustomCharacter_GetBaseID(entry->base) < 0) { return 0; }
	s_activationWrites++;
	((struct NativeCharacterMetadata *)entry)->active = active;
	NativeCharacterLibrary_PrepareActive(CustomCharacter_GetBaseID);
	return 1;
}

// The real native adapter runs against an in-memory card, never a user's files.
static u8 s_card[16384];
static int s_cardSize;
int NativeMemcard_FileExists(const char *name) { (void)name; return s_cardSize > 0; }
int NativeMemcard_FindFirstFile(const char *pattern, char *name, int size)
{ (void)pattern; (void)name; (void)size; return 0; }
int NativeMemcard_FindNextFile(char *name, int size) { (void)name; (void)size; return 0; }
enum NativeMemcardResult NativeMemcard_RemoveFile(const char *name)
{ (void)name; s_cardSize = 0; return NATIVE_MEMCARD_OK; }
enum NativeMemcardResult NativeMemcard_ReadSaveData(const char *name, u8 *dst, int size, int offset)
{
	(void)name;
	if (offset < 0 || size < 0 || offset > s_cardSize || size > s_cardSize - offset) { return NATIVE_MEMCARD_IO_ERROR; }
	memcpy(dst, s_card + offset, size);
	return NATIVE_MEMCARD_OK;
}
static bool s_cardWriteFails;
enum NativeMemcardResult NativeMemcard_WriteSaveData(const char *name, const void *icon, int iconSize, const u8 *src, int size)
{
	(void)name;
	if (s_cardWriteFails) { return NATIVE_MEMCARD_IO_ERROR; }
	if (iconSize + size > (int)sizeof(s_card)) { CtrTest_Bail("card fixture is too small"); }
	memcpy(s_card, icon, iconSize);
	memcpy(s_card + iconSize, src, size);
	s_cardSize = iconSize + size;
	return NATIVE_MEMCARD_OK;
}
void MEMCARD_StringSet(char *dst, int slot, char *src) { snprintf(dst, 64, "bu%d:%s", slot, src); }
#include <game/MEMCARD/MEMCARD_Checksum.c>
#include <game/adventure-rules/AdventureRules.c>
const struct NativeTrackRegistry *NativeTrackLibrary_Current(void) { return NULL; }
const struct NativeTrackMetadata *NativeTrackRegistry_Get(const struct NativeTrackRegistry *registry, int levelID) { (void)registry; (void)levelID; return NULL; }
int NativeTrackLibrary_AllowsDetectedMode(const struct NativeTrackMetadata *track, unsigned int mode) { (void)track; (void)mode; return 0; }
#include <game/adventure-rules/AdventureProgress.c>
#include <game/adventure-rules/AdventureValidation.c>
#include <game/adventure-rules/AdventureRetailBits.c>
#include <game/adventure-rules/AdventureSave.c>
#include <game/adventure-rules/AdventureSession.c>
#include <game/adventure-rules/AdventureSlots.c>
enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Load(int slot, uint32_t digest, struct AdventureRules *rules)
{
	(void)slot;
	(void)digest;
	(void)rules;
	return NATIVE_ADVENTURE_RULES_NOT_FOUND;
}
enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Save(int slot, const struct AdventureRules *rules, uint32_t *digest)
{
	(void)slot;
	(void)rules;
	*digest = 123;
	return NATIVE_ADVENTURE_RULES_OK;
}
static int s_abortedWrites;
void NativeAdventureRulesStorage_Finish(int slot, const uint32_t *previous, const uint32_t *next, bool committed)
{
	(void)next;
	if (!committed && slot == 2 && previous && *previous == 0xCAFEF00Du) { s_abortedWrites++; }
}
#include <platform/native_memcard_adapter.c>

static void ResetSelection(void)
{
	memset(&s_tracker, 0, sizeof(s_tracker));
	memset(sdata->customCharacters, 0, sizeof(sdata->customCharacters));
	sdata->customCharacterAudioDriver = 1;
	sdata->gGT = &s_tracker;
	s_tracker.gameMode1 = ARCADE_MODE;
	s_tracker.numPlyrNextGame = 1;
	s_tracker.numPlyrCurrGame = 1;
	data.characterIDs[0] = POLAR;
	sdata->customCharacters[0].baseID = POLAR;
	data.MetaDataCharacters[POLAR].name_Debug = "polar";
	data.MetaDataCharacters[CRASH_BANDICOOT].name_Debug = "crash";
	data.MetaDataCharacters[PAPU_PAPU].name_Debug = "papu";
	data.MetaDataCharacters[RIPPER_ROO].name_Debug = "roo";
	strcpy(sdata->customCharacters[0].identity, "fixture");
	strcpy(sdata->customCharacters[0].audioDirectory, "fixture-voices");
	strcpy(s_character.base, "polar");
	s_character.active = true;
	s_hasCharacter = true;
	s_hasSecondCharacter = false;
	s_libraryReads = 0;
}

static bool RosterContains(const struct NativeCharacterMetadata *const *entries, int count, const struct NativeCharacterMetadata *entry)
{
	for (int i = 0; i < count; i++)
	{
		if (entries[i] == entry) { return true; }
	}
	return false;
}

static void TestActivation(void)
{
	CTR_TEST_SECTION("manual activation has no capacity and keeps library order");
	ResetSelection();
	enum { COUNT = len(s_roster) };
	s_rosterCount = COUNT;
	for (size_t i = 0; i < s_rosterCount; i++)
	{
		memset(&s_roster[i], 0, sizeof(s_roster[i]));
		snprintf(s_roster[i].identity, sizeof(s_roster[i].identity), "roster-%zu", i);
		strcpy(s_roster[i].base, "polar");
		s_roster[i].active = i < COUNT - 1;
	}
	int count = CustomCharacter_PrepareAvailableCount();
	CTR_TEST_CHECK(count == COUNT - 1 && CustomCharacter_AvailableEntry(0) == &s_roster[0] &&
	               CustomCharacter_AvailableEntry(count - 1) == &s_roster[COUNT - 2],
	               "the shared indexed roster follows library order past the retail grid's custom slots");
	s_activationWrites = 0;
	CTR_TEST_CHECK(CustomCharacter_SetActive(&s_roster[COUNT - 1], true) && s_activationWrites == 1 &&
	               CustomCharacter_ActiveCount() == COUNT,
	               "an installed character can always be enabled");
	CTR_TEST_CHECK(CustomCharacter_SetActive(&s_roster[1], false) && !CustomCharacter_IsActive(&s_roster[1]) &&
	               CustomCharacter_ActiveCount() == COUNT - 1,
	               "disabling removes only that character");
	const struct NativeCharacterMetadata *entries[COUNT];
	count = CustomCharacter_PrepareAvailableCount();
	for (int i = 0; i < count; i++) { entries[i] = CustomCharacter_AvailableEntry(i); }
	CTR_TEST_CHECK(entries[0] == &s_roster[0] && entries[1] == &s_roster[2] && entries[count - 1] == &s_roster[COUNT - 1] &&
	               !RosterContains(entries, count, &s_roster[1]),
	               "the admitted roster keeps library order rather than activation order");
	strcpy(s_roster[2].base, "invalid");
	CustomCharacter_PrepareLibrary();
	CTR_TEST_CHECK(!CustomCharacter_IsActive(&s_roster[2]) && !CustomCharacter_SetActive(&s_roster[2], true),
	               "a character without a valid retail base can be neither active nor enabled");
	s_rosterCount = 0;
}

static void TestAdventureSelections(void)
{
	CTR_TEST_SECTION("Adventure identities survive profile switches and missing installations");
	ResetSelection();
	sdata->advMultiplayer.numPlayers = ADV_MULTIPLAYER_NUM_PLAYERS_MAX;
	strcpy(s_character.identity, "adventure-one");
	strcpy(s_character.models[NATIVE_CHARACTER_MODEL_HI], "one.ctr");
	strcpy(s_character.iconPixels, "one.bin");
	strcpy(s_character.directory, "one-audio");
	s_secondCharacter = s_character;
	strcpy(s_secondCharacter.identity, "adventure-two");
	strcpy(s_secondCharacter.models[NATIVE_CHARACTER_MODEL_HI], "two.ctr");
	s_hasSecondCharacter = true;
	for (int player = 0; player < ADV_MULTIPLAYER_NUM_PLAYERS_MAX; player++)
	{
		data.characterIDs[player] = POLAR;
		CustomCharacter_Select(player, player == 0 ? &s_character : &s_secondCharacter);
	}
	CustomCharacter_CaptureAdventure();
	CustomCharacter_SaveAdventure(0);
	struct AdvProgress cardProfile = {.characterID = POLAR};
	strcpy(sdata->customCharacterAdventure.identity[0], "live-only");
	CTR_TEST_CHECK(strcmp(CustomCharacter_GetAdventureIdentity(&sdata->advProgress, 0, 0), "live-only") == 0 &&
	               strcmp(CustomCharacter_GetAdventureIdentity(&cardProfile, 0, 0), "adventure-one") == 0 &&
	               strcmp(CustomCharacter_GetAdventureIdentity(&cardProfile, 0, 1), "adventure-two") == 0,
	               "the live summary and both portraits of a saved slot resolve their own identities even on the same base");
	CTR_TEST_CHECK(CustomCharacter_GetAdventureIdentity(&cardProfile, -1, 0) == NULL &&
	               CustomCharacter_GetAdventureIdentity(&cardProfile, 0, ADV_MULTIPLAYER_NUM_PLAYERS_MAX) == NULL,
	               "invalid profile and partner indices do not borrow another portrait");
	CustomCharacter_ClearAdventureSlot(1);
	CustomCharacter_ClearDriversFrom(0);
	CustomCharacter_LoadAdventure(0);
	CTR_TEST_CHECK(strcmp(sdata->customCharacters[0].identity, "adventure-one") == 0 &&
	               strcmp(sdata->customCharacters[1].identity, "adventure-two") == 0,
	               "both Adventure humans restore distinct identities sharing the same retail base");
	CTR_TEST_CHECK(strcmp(sdata->customCharacters[0].modelPaths[NATIVE_CHARACTER_MODEL_HI], "one.ctr") == 0 &&
	               strcmp(sdata->customCharacters[1].modelPaths[NATIVE_CHARACTER_MODEL_HI], "two.ctr") == 0 &&
	               strcmp(sdata->customCharacters[0].audioDirectory, "one-audio") == 0,
	               "profile loading reconstructs complete resource snapshots from installed identities");
	CustomCharacter_LoadAdventure(1);
	CTR_TEST_CHECK(!CustomCharacter_IsSelected(0) && !CustomCharacter_IsSelected(1),
	               "a legacy retail profile cannot inherit current customs on the same base");
	s_hasCharacter = false;
	CustomCharacter_LoadAdventure(0);
	CTR_TEST_CHECK(!CustomCharacter_IsSelected(0) && data.characterIDs[0] == POLAR &&
	               strcmp(sdata->customCharacterAdventure.identity[0], "adventure-one") == 0,
	               "a missing installation uses the saved retail base without erasing the Adventure identity");
	CustomCharacter_SaveAdventure(0);
	s_hasCharacter = true;
	CustomCharacter_LoadAdventure(0);
	CTR_TEST_CHECK(CustomCharacter_IsSelected(0) && CustomCharacter_IsSelected(1),
	               "saving while missing does not prevent restoration after reinstalling the characters");
	strcpy(s_character.base, "papu");
	CustomCharacter_LoadAdventure(0);
	CTR_TEST_CHECK(data.characterIDs[0] == PAPU_PAPU && CustomCharacter_IsSelected(0),
	               "stable identity resolves the installed retail compatibility base rather than a library index");
	sdata->advMultiplayer.numPlayers = 1;
	CustomCharacter_CaptureAdventure();
	CTR_TEST_CHECK(sdata->customCharacterAdventure.identity[1][0] == '\0',
	               "a solo Adventure never captures a stale second driver as a partner");
	CustomCharacter_ClearAdventureSlot(0);
	CustomCharacter_LoadAdventure(0);
	CTR_TEST_CHECK(!CustomCharacter_IsSelected(0), "deleting or replacing a slot removes its old custom identity");
	CustomCharacter_ResetAdventure();
	CustomCharacter_ResetAdventureCard();
	CTR_TEST_CHECK(sdata->customCharacterAdventure.identity[0][0] == '\0' &&
	               sdata->customCharacterAdventureSaved[0].identity[0][0] == '\0',
	               "new Adventure and new card lifecycles reset their own identity state");
}

static void TestAdventureCardStorage(void)
{
	CTR_TEST_SECTION("native Adventure identity trailer preserves retail card bytes");
	sdata->ptrToMemcardBuffer1 = sdata->memcardBytes;
	u8 *bytes = (u8 *)sdata->memcardBytes;
	memset(bytes, 0x42, sizeof(sdata->memcardBytes));
	memset(sdata->customCharacterAdventureSaved, 0, sizeof(sdata->customCharacterAdventureSaved));
	for (int slot = 0; slot < MEMCARD_ADV_PROFILE_COUNT; slot++)
	{
		for (int player = 0; player < ADV_MULTIPLAYER_NUM_PLAYERS_MAX; player++)
		{
			snprintf(sdata->customCharacterAdventureSaved[slot].identity[player],
			         sizeof(sdata->customCharacterAdventureSaved[slot].identity[player]), "slot-%d-player-%d", slot, player);
		}
	}
	struct CustomCharacterAdventureSelection expected[MEMCARD_ADV_PROFILE_COUNT];
	memcpy(expected, sdata->customCharacterAdventureSaved, sizeof(expected));
	CTR_TEST_CHECK(MEMCARD_Save(0, "SLOTS", NULL, bytes, MEMCARD_FILE_DATA_SIZE, 0) == MC_RETURN_IOE,
	               "the native save writes retail data and all identity slots together");
	CTR_TEST_CHECK(s_cardSize == 0x100 + MEMCARD_FILE_DATA_SIZE + (int)sizeof(struct NativeMemcardCharacterTrailer) + (int)sizeof(struct NativeMemcardAdventureTrailer) &&
	               memcmp(s_card + 0x100, bytes, MEMCARD_FILE_DATA_SIZE) == 0,
	               "the original payload, padding and checksum remain byte-identical before the native trailer");
	memset(sdata->customCharacterAdventureSaved, 0, sizeof(sdata->customCharacterAdventureSaved));
	memset(bytes, 0, MEMCARD_FILE_DATA_SIZE);
	CTR_TEST_CHECK(MEMCARD_Load(0, "SLOTS", bytes, MEMCARD_FILE_DATA_SIZE, 0) == MC_RETURN_IOE &&
	               memcmp(expected, sdata->customCharacterAdventureSaved, sizeof(expected)) == 0,
	               "a cold card reload restores every profile and both human identities");
	struct
	{
		u8 tag[MEMCARD_TAG_SIZE];
		struct
		{
			u8 custom;
			u8 record[ADV_SAVE_REWARDS_ENCODED_SIZE];
		} slots[MEMCARD_ADV_PROFILE_COUNT];
		u8 checksum[MEMCARD_FILE_CHECKSUM_SIZE];
	} older = {0};
	memcpy(older.tag, s_memcardAdventureTag, MEMCARD_TAG_VERSION_BYTE);
	older.tag[MEMCARD_TAG_VERSION_BYTE] = ADV_SAVE_VERSION_REWARDS;
	older.slots[1].custom = 1;
	older.slots[1].record[0] = ADV_SAVE_VERSION_REWARDS;
	older.slots[1].record[ADV_SAVE_REWARDS_ENCODED_SIZE - ADV_RULES_DOOR_COUNT] = 1;
	MEMCARD_ChecksumSave((u8 *)&older, sizeof(older));
	const int olderOffset = 0x100 + MEMCARD_FILE_DATA_SIZE + (int)sizeof(struct NativeMemcardCharacterTrailer);
	memcpy(s_card + olderOffset, &older, sizeof(older));
	s_cardSize = olderOffset + (int)sizeof(older);
	struct AdventureSaveRecord olderRecord;
	CTR_TEST_CHECK(MEMCARD_Load(0, "SLOTS", bytes, MEMCARD_FILE_DATA_SIZE, 0) == MC_RETURN_IOE && AdventureSlots_Record(1, &olderRecord) &&
	               olderRecord.doorOpened[0] && !AdventureSlots_Record(0, &olderRecord),
	               "custom adventures saved before Surprise Mode still load");
	AdventureSlots_ResetCard();
	s_card[0x100 + MEMCARD_FILE_DATA_SIZE + sizeof(struct NativeMemcardCharacterTrailer) - 1] ^= 1;
	CTR_TEST_CHECK(MEMCARD_Load(0, "SLOTS", bytes, MEMCARD_FILE_DATA_SIZE, 0) == MC_RETURN_IOE &&
	               sdata->customCharacterAdventureSaved[0].identity[0][0] == '\0',
	               "a damaged identity checksum cannot invalidate the retail progress or leak previous identities");
	struct NativeMemcardCharacterTrailer invalid = {0};
	memcpy(invalid.tag, s_memcardCharacterTag, sizeof(invalid.tag));
	memset(invalid.slots[0].identity[0], 'A', sizeof(invalid.slots[0].identity[0]));
	MEMCARD_ChecksumSave((u8 *)&invalid, sizeof(invalid));
	memcpy(s_card + 0x100 + MEMCARD_FILE_DATA_SIZE, &invalid, sizeof(invalid));
	memcpy(sdata->customCharacterAdventureSaved, expected, sizeof(expected));
	CTR_TEST_CHECK(MEMCARD_Load(0, "SLOTS", bytes, MEMCARD_FILE_DATA_SIZE, 0) == MC_RETURN_IOE &&
	               sdata->customCharacterAdventureSaved[0].identity[0][0] == '\0',
	               "a checksummed but unterminated identity is rejected without affecting the retail save");
	s_cardSize = 0x100 + MEMCARD_FILE_DATA_SIZE;
	memcpy(sdata->customCharacterAdventureSaved, expected, sizeof(expected));
	CTR_TEST_CHECK(MEMCARD_Load(0, "SLOTS", bytes, MEMCARD_FILE_DATA_SIZE, 0) == MC_RETURN_IOE &&
	               sdata->customCharacterAdventureSaved[MEMCARD_ADV_PROFILE_COUNT - 1].identity[1][0] == '\0',
	               "an old card without a trailer loads retail identities instead of inheriting the previous card");
	memcpy(sdata->customCharacterAdventureSaved, expected, sizeof(expected));
	u8 ghost[64] = {0};
	CTR_TEST_CHECK(MEMCARD_Save(0, "GHOST", NULL, ghost, sizeof(ghost), 0) == MC_RETURN_IOE &&
	               s_cardSize == 0x100 + (int)sizeof(ghost),
	               "ghost saves keep their existing format and never receive an Adventure trailer");
	CTR_TEST_CHECK(MEMCARD_Load(0, "GHOST", ghost, sizeof(ghost), 0) == MC_RETURN_IOE &&
	               memcmp(expected, sdata->customCharacterAdventureSaved, sizeof(expected)) == 0,
	               "loading a ghost does not clear the loaded Adventure card identities");
}

static void TestMaskAndEngine(void)
{
	CTR_TEST_SECTION("selection snapshots the custom mask and engine, falling back to the base");
	ResetSelection();
	data.MetaDataCharacters[POLAR].engineID = TURN;
	data.MetaDataCharacters[PAPU_PAPU].engineID = SPEED;
	strcpy(s_character.mask, "uka");
	strcpy(s_character.engine, "max");
	CustomCharacter_Select(0, &s_character);
	CTR_TEST_CHECK(!sdata->customCharacters[0].maskAku && sdata->customCharacters[0].engine == CUSTOM_MAX,
	               "manifest names override the base's mask and engine");
	strcpy(s_character.mask, "");
	strcpy(s_character.engine, "unknown");
	CustomCharacter_Select(0, &s_character);
	CTR_TEST_CHECK(sdata->customCharacters[0].maskAku && sdata->customCharacters[0].engine == TURN,
	               "missing or unknown names follow the retail base");
	strcpy(s_character.base, "papu");
	CTR_TEST_CHECK(!CustomCharacter_UsesAku(&s_character) && CustomCharacter_GetEngine(&s_character) == SPEED,
	               "the fallback follows a changed base");
	struct NativeCharacterRetailSource source = {0};
	CTR_TEST_CHECK(CustomCharacter_ImportSource(POLAR, &source) && strcmp(source.mask, "aku") == 0 &&
	               strcmp(source.engine, "turn") == 0, "the importer receives the retail mask and engine names");
	strcpy(s_character.mask, "");
	strcpy(s_character.engine, "");
}

static void TestWheels(void)
{
	CTR_TEST_SECTION("selection snapshots the custom wheels, falling back to the base");
	ResetSelection();
	strcpy(s_character.wheels, "");
	CustomCharacter_Select(0, &s_character);
	CTR_TEST_CHECK(sdata->customCharacters[0].wheels && Character_DriverHasWheels(0),
	               "a missing value gives a retail base's wheels");
	strcpy(s_character.wheels, "off");
	CustomCharacter_Select(0, &s_character);
	CTR_TEST_CHECK(!sdata->customCharacters[0].wheels && !Character_DriverHasWheels(0),
	               "a custom character can hide the wheels of a base that has them");
	data.MetaDataCharacters[NITROS_OXIDE].name_Debug = "oxide";
	data.characterIDs[0] = NITROS_OXIDE;
	strcpy(s_character.base, "oxide");
	strcpy(s_character.wheels, "");
	CTR_TEST_CHECK(!CustomCharacter_HasWheels(&s_character), "a missing value follows Oxide's floating kart");
	strcpy(s_character.wheels, "on");
	CustomCharacter_Select(0, &s_character);
	CTR_TEST_CHECK(CustomCharacter_HasWheels(&s_character) && Character_DriverHasWheels(0),
	               "a custom character on Oxide's base can draw wheels");
	strcpy(s_character.wheels, "");
	data.characterIDs[0] = POLAR;
}

static void TestMapColor(void)
{
	CTR_TEST_SECTION("selection snapshots the minimap colour, following the base when unset");
	ResetSelection();
	unsigned rgb = 0;
	strcpy(s_character.mapColor, "");
	CustomCharacter_Select(0, &s_character);
	CTR_TEST_CHECK(!sdata->customCharacters[0].hasMapColor && !Character_DriverMapColor(0, &rgb), "a missing value follows the base");
	strcpy(s_character.mapColor, "FF8000");
	CustomCharacter_Select(0, &s_character);
	CTR_TEST_CHECK(Character_DriverMapColor(0, &rgb) && rgb == 0xff8000u, "a custom character wears its own colour");
	strcpy(s_character.mapColor, "0a0B0c");
	CTR_TEST_CHECK(CustomCharacter_GetMapColor(&s_character, &rgb) && rgb == 0x0a0b0cu, "digits are accepted in either case");
	const char *malformed[] = {"FF80", "FF80000", "GG0000", "#FF8000"};
	for (size_t i = 0; i < len(malformed); i++)
	{
		strcpy(s_character.mapColor, malformed[i]);
		CTR_TEST_CHECK(!CustomCharacter_GetMapColor(&s_character, &rgb), "a malformed value follows the base");
	}
	char text[CUSTOM_CHARACTER_MAP_COLOR_BYTES];
	CustomCharacter_FormatMapColor(text, 0x00ab12u);
	CTR_TEST_CHECK(strcmp(text, "00AB12") == 0, "the colour is written as six digits");
	const Color color = Character_RgbToColor(0x00ab12u);
	CTR_TEST_CHECK(color.r == 0x00 && color.g == 0xab && color.b == 0x12 && Character_ColorToRgb(color) == 0x00ab12u,
	               "the colour converts to the draw colour and back");
	strcpy(s_character.mapColor, "");
}

static void TestPodium(void)
{
	CTR_TEST_SECTION("podium ranks resolve custom poses, then the HI model");
	ResetSelection();
	memset(s_character.models, 0, sizeof(s_character.models));
	strcpy(s_character.identity, "fixture");
	strcpy(s_character.models[NATIVE_CHARACTER_MODEL_HI], "hi.ctr");
	CustomCharacter_Select(0, &s_character);
	CustomCharacter_ClearPodium();
	CustomCharacter_CapturePodium(0, 0);
	CustomCharacter_CapturePodium(1, 1);
	bool pose = true;
	const char *path = CustomCharacter_PodiumModelPath(0, true, 1, &pose);
	CTR_TEST_CHECK(path != NULL && strcmp(path, "hi.ctr") == 0 && !pose, "a custom without poses stands on the podium as its HI model");
	CTR_TEST_CHECK(CustomCharacter_PodiumModelPath(1, false, 0, &pose) == NULL && !pose,
	               "a retail racer on the podium keeps its retail dance");
	strcpy(s_character.models[NATIVE_CHARACTER_MODEL_PODIUM_WIN_2], "win2.ctr");
	CustomCharacter_Select(0, &s_character);
	CustomCharacter_CapturePodium(2, 0);
	path = CustomCharacter_PodiumModelPath(2, false, 0, &pose);
	CTR_TEST_CHECK(path != NULL && strcmp(path, "win2.ctr") == 0 && pose,
	               "a missing loss pose uses the win pose, from the other VRAM variant when needed");
	strcpy(s_character.models[NATIVE_CHARACTER_MODEL_PODIUM_LOSE], "lose.ctr");
	CustomCharacter_Select(0, &s_character);
	CustomCharacter_CapturePodium(2, 0);
	path = CustomCharacter_PodiumModelPath(2, false, 1, &pose);
	CTR_TEST_CHECK(path != NULL && strcmp(path, "lose.ctr") == 0 && pose, "losing ranks prefer the loss pose");
	data.characterIDs[0] = CRASH_BANDICOOT;
	CustomCharacter_ClearPodium();
	CustomCharacter_CapturePodium(0, 0);
	CTR_TEST_CHECK(CustomCharacter_PodiumModelPath(0, true, 0, &pose) == NULL,
	               "clearing the podium, or a driver no longer racing as its base, keeps retail models");
	memset(s_character.models, 0, sizeof(s_character.models));
}

static void TestSelectionBackup(void)
{
	CTR_TEST_SECTION("menu backup restores IDs and custom resource snapshots together");
	ResetSelection();
	struct CustomCharacterSelection expected[len(s_tracker.pushBuffer)];
	for (int driver = 0; driver < (int)len(expected); driver++)
	{
		data.characterIDs[driver] = PAPU_PAPU;
		strcpy(s_character.base, "papu");
		snprintf(s_character.identity, sizeof(s_character.identity), "human-%d", driver);
		snprintf(s_character.models[NATIVE_CHARACTER_MODEL_HI], sizeof(s_character.models[NATIVE_CHARACTER_MODEL_HI]), "model-%d.ctr", driver);
		snprintf(s_character.iconPixels, sizeof(s_character.iconPixels), "pixels-%d.bin", driver);
		snprintf(s_character.iconClut, sizeof(s_character.iconClut), "palette-%d.bin", driver);
		snprintf(s_character.directory, sizeof(s_character.directory), "voices-%d", driver);
		CustomCharacter_Select(driver, driver == 2 ? NULL : &s_character);
		expected[driver] = sdata->customCharacters[driver];
	}
	CustomCharacter_BackupSelections();
	strcpy(s_character.identity, "opponent");
	strcpy(s_character.models[NATIVE_CHARACTER_MODEL_HI], "opponent.ctr");
	strcpy(s_character.directory, "opponent-voices");
	for (int driver = 0; driver < (int)len(sdata->customCharacters); driver++)
	{
		data.characterIDs[driver] = PAPU_PAPU;
		CustomCharacter_Select(driver, &s_character);
	}
	data.characterIDs[0] = CRASH_BANDICOOT;
	CustomCharacter_Select(0, NULL);
	CustomCharacter_RestoreSelections();
	for (int driver = 0; driver < (int)len(expected); driver++)
	{
		CTR_TEST_CHECK(data.characterIDs[driver] == PAPU_PAPU &&
		               memcmp(&sdata->customCharacters[driver], &expected[driver], sizeof(expected[driver])) == 0,
		               "returning from a race restores each human's ID, identity and every resource path");
	}
	CTR_TEST_CHECK(!CustomCharacter_IsSelected(2) && CustomCharacter_IsSelected(1),
	               "a backed-up retail selection never inherits an AI custom on the same base");
	CTR_TEST_CHECK(sdata->customCharacters[len(sdata->customCharacters) - 1].identity[0] == '\0',
	               "restoring the retail menu roster clears custom snapshots beyond its backed-up slots");
	CTR_TEST_CHECK(s_libraryReads == 0, "menu restoration does not reconstruct resources from mutable library entries");
	CustomCharacter_Select(1, NULL);
	data.characterIDs[1] = POLAR;
	CustomCharacter_BackupSelections();
	CustomCharacter_Select(1, &s_character);
	data.characterIDs[1] = PAPU_PAPU;
	CustomCharacter_RestoreSelections();
	CTR_TEST_CHECK(data.characterIDs[1] == POLAR && !CustomCharacter_IsSelected(1),
	               "a later backup replaces an earlier custom choice with the newly selected retail character");
}

static void TestVoiceChoices(void)
{
	CTR_TEST_SECTION("voice choices decide custom, retail or silent voices");
	CTR_TEST_CHECK(CustomCharacter_VoiceChoice(NATIVE_CHARACTER_SOURCE_CUSTOM, false, true) == CUSTOM_CHARACTER_VOICE_CUSTOM &&
	               CustomCharacter_VoiceChoice(NATIVE_CHARACTER_SOURCE_CUSTOM, false, false) == CUSTOM_CHARACTER_VOICE_RETAIL &&
	               CustomCharacter_VoiceChoice(NATIVE_CHARACTER_SOURCE_CUSTOM, true, false) == CUSTOM_CHARACTER_VOICE_MUTE,
	               "a custom source plays its own voices and the missing choice for the rest");
	CTR_TEST_CHECK(CustomCharacter_VoiceChoice(NATIVE_CHARACTER_SOURCE_FALLBACK, true, true) == CUSTOM_CHARACTER_VOICE_RETAIL &&
	               CustomCharacter_VoiceChoice(NATIVE_CHARACTER_SOURCE_OFF, false, true) == CUSTOM_CHARACTER_VOICE_MUTE,
	               "fallback and off ignore the package's voices");
	// The speaking driver's snapshot decides: the selected Ripper Roo mutes its voices.
	sdata->customCharacters[0].voices = NATIVE_CHARACTER_SOURCE_OFF;
	CTR_TEST_CHECK(CustomCharacter_XAVoiceMuted(2, 200) && CustomCharacter_ResolveXAVoice(2, 200) == NULL &&
	               CustomCharacter_ShortVoiceMuted(28 + RIPPER_ROO) && !CustomCharacter_ShortVoiceMuted(28 + POLAR),
	               "muted voices are silent only for the custom character's base");
	sdata->customCharacters[0].voices = NATIVE_CHARACTER_SOURCE_CUSTOM;
	// A previewed entry speaks for its base, with only its first voice line.
	static struct NativeCharacterMetadata preview;
	memset(&preview, 0, sizeof(preview));
	strcpy(preview.base, "roo");
	strcpy(preview.directory, "preview");
	strcpy(preview.xaVoices[0], "preview/voices/boost_1.xa");
	preview.muteMissingVoices = true;
	sdata->customCharacterVoicePreview = &preview;
	CTR_TEST_CHECK(strcmp(CustomCharacter_ResolveXAVoice(2, 200), preview.xaVoices[0]) == 0 && CustomCharacter_XAVoiceMuted(2, 192),
	               "a menu preview resolves the entry's own voices and choices before any driver's");
	sdata->customCharacterVoicePreview = NULL;
	CTR_TEST_CHECK(CustomCharacter_ResolveXAVoice(2, 200) != NULL && s_voiceIndex == 0 && !CustomCharacter_XAVoiceMuted(2, 192),
	               "the driver's voices return once the preview ends");
}

static void TestRecordCardStorage(void)
{
	CTR_TEST_SECTION("custom adventures travel in their own card trailer");
	{
		sdata->ptrToMemcardBuffer1 = sdata->memcardBytes;
		u8 *profile = (u8 *)sdata->memcardBytes;
		memset(profile, 0, MEMCARD_FILE_DATA_SIZE);
		struct AdventureSaveRecord record = {0};
		struct AdventureSaveRecord loaded = {0};
		record.rulesDigest = 0xCAFEF00Du;
		record.granted[3][1] = true;
		record.doorOpened[2] = true;
		record.origin = (struct AdventureOrigin){.randomized = true, .details = {.name = "Mine"}};
		AdventureSlots_ResetCard();
		AdventureSlots_SetRecord(2, &record);
		MEMCARD_Save(0, "SLOTS", NULL, profile, MEMCARD_FILE_DATA_SIZE, 0);
		AdventureSlots_ResetCard();
		CTR_TEST_CHECK(MEMCARD_Load(0, "SLOTS", profile, MEMCARD_FILE_DATA_SIZE, 0) == MC_RETURN_IOE &&
		                   AdventureSlots_Record(2, &loaded) && loaded.rulesDigest == 0xCAFEF00Du && loaded.granted[3][1] && loaded.doorOpened[2],
		               "a custom slot comes back from the card with its rules fingerprint and progress");
		CTR_TEST_CHECK(loaded.origin.randomized && strcmp(loaded.origin.details.name, "Mine") == 0, "and with what the list calls it");
		CTR_TEST_CHECK(!AdventureSlots_Record(0, &loaded) && !AdventureSlots_Record(3, &loaded), "the other slots stay retail");

		CTR_TEST_SECTION("Failed custom overwrite, retail overwrite and deletion");
		static const struct AdventureRules replacement;
		s_cardWriteFails = true;
		for (int attempt = 0; attempt < 3; attempt++)
		{
			if (attempt == 0) { AdventureSession_BeginCustom(&replacement); }
			else { AdventureSession_EndCustom(); }
			if (attempt == 2) { AdventureSlots_Clear(2); }
			else { CTR_TEST_CHECK(AdventureSlots_Save(2), "the rules write succeeds before the card fails"); }
			profile[0] = 42;
			CTR_TEST_CHECK_EQ(MEMCARD_Save(0, "SLOTS", NULL, profile, MEMCARD_FILE_DATA_SIZE, 0), MC_RETURN_TIMEOUT, "the main write fails");
			CTR_TEST_CHECK(profile[0] == 0 && AdventureSlots_Record(2, &loaded) && loaded.rulesDigest == record.rulesDigest && loaded.granted[3][1],
			               "the listed profile and its custom record roll back together");
			AdventureSlots_ResetCard();
			CTR_TEST_CHECK(MEMCARD_Load(0, "SLOTS", profile, MEMCARD_FILE_DATA_SIZE, 0) == MC_RETURN_IOE &&
			               AdventureSlots_Record(2, &loaded) && loaded.rulesDigest == record.rulesDigest, "the original record reloads from the card");
		}
		s_cardWriteFails = false;
		CTR_TEST_CHECK_EQ(s_abortedWrites, 3, "all three failures preserve the old rules");

		s_card[0x100 + MEMCARD_FILE_DATA_SIZE + sizeof(struct NativeMemcardCharacterTrailer) + 9] ^= 1;
		MEMCARD_Load(0, "SLOTS", profile, MEMCARD_FILE_DATA_SIZE, 0);
		CTR_TEST_CHECK(!AdventureSlots_Record(2, &loaded), "a damaged adventure trailer leaves every slot retail");

		AdventureSlots_ResetCard();
		AdventureSlots_SetRecord(2, &record);
		MEMCARD_Save(0, "SLOTS", NULL, profile, MEMCARD_FILE_DATA_SIZE, 0);
		s_cardSize = 0x100 + MEMCARD_FILE_DATA_SIZE + (int)sizeof(struct NativeMemcardCharacterTrailer);
		AdventureSlots_SetRecord(2, &record);
		MEMCARD_Load(0, "SLOTS", profile, MEMCARD_FILE_DATA_SIZE, 0);
		CTR_TEST_CHECK(!AdventureSlots_Record(2, &loaded), "a card from a build without the trailer loads retail slots, not the previous card's");
	}

	CTR_TEST_SECTION("record identities travel in the card trailer and old trailers still load");
	sdata->ptrToMemcardBuffer1 = sdata->memcardBytes;
	u8 *bytes = (u8 *)sdata->memcardBytes;
	memset(bytes, 0x42, sizeof(sdata->memcardBytes));
	memset(sdata->customCharacterAdventureSaved, 0, sizeof(sdata->customCharacterAdventureSaved));
	strcpy(sdata->customCharacterAdventureSaved[0].identity[0], "adventurer");
	memset(sdata->customRecordIdentitiesSaved, 0, sizeof(sdata->customRecordIdentitiesSaved));
	sdata->customRecordIdentitiesSaved[MEMCARD_HIGH_SCORE_TRACK_COUNT - 1][1][MEMCARD_HIGH_SCORE_ENTRIES_PER_MODE - 1] = 0x1234;
	MEMCARD_Save(0, "SLOTS", NULL, bytes, MEMCARD_FILE_DATA_SIZE, 0);
	memset(sdata->customRecordIdentitiesSaved, 0, sizeof(sdata->customRecordIdentitiesSaved));
	CTR_TEST_CHECK(MEMCARD_Load(0, "SLOTS", bytes, MEMCARD_FILE_DATA_SIZE, 0) == MC_RETURN_IOE &&
	               sdata->customRecordIdentitiesSaved[MEMCARD_HIGH_SCORE_TRACK_COUNT - 1][1][MEMCARD_HIGH_SCORE_ENTRIES_PER_MODE - 1] == 0x1234,
	               "a card reload restores every record identity");
	struct NativeMemcardCharacterTrailerV1 legacy = {0};
	memcpy(legacy.tag, s_memcardCharacterTag, sizeof(legacy.tag));
	legacy.tag[MEMCARD_TAG_VERSION_BYTE] = MEMCARD_CHARACTER_TRAILER_ADVENTURE;
	strcpy(legacy.slots[0].identity[0], "older-build");
	MEMCARD_ChecksumSave((u8 *)&legacy, sizeof(legacy));
	memcpy(s_card + 0x100 + MEMCARD_FILE_DATA_SIZE, &legacy, sizeof(legacy));
	s_cardSize = 0x100 + MEMCARD_FILE_DATA_SIZE + (int)sizeof(legacy);
	CTR_TEST_CHECK(MEMCARD_Load(0, "SLOTS", bytes, MEMCARD_FILE_DATA_SIZE, 0) == MC_RETURN_IOE &&
	               strcmp(sdata->customCharacterAdventureSaved[0].identity[0], "older-build") == 0 &&
	               sdata->customRecordIdentitiesSaved[MEMCARD_HIGH_SCORE_TRACK_COUNT - 1][1][MEMCARD_HIGH_SCORE_ENTRIES_PER_MODE - 1] == 0,
	               "a version 1 trailer keeps its Adventure identities and loads retail records");
}

static void TestGhostIdentity(void)
{
	CTR_TEST_SECTION("ghosts replay as the custom character that recorded them");
	ResetSelection();
	s_hasCharacter = true;
	data.characterIDs[0] = POLAR;
	CustomCharacter_Select(0, &s_character);
	struct GhostHeader ghost = {.characterID = POLAR};
	memset(ghost.emptyPadding, 0x5a, sizeof(ghost.emptyPadding));
	CustomCharacter_WriteGhostIdentity(&ghost, 0);
	CustomCharacter_Select(CUSTOM_CHARACTER_GHOST_DRIVER, NULL);
	CustomCharacter_SelectGhost(&ghost);
	CTR_TEST_CHECK(CustomCharacter_IsSelected(CUSTOM_CHARACTER_GHOST_DRIVER) &&
	               strcmp(sdata->customCharacters[CUSTOM_CHARACTER_GHOST_DRIVER].identity, s_character.identity) == 0,
	               "the human ghost driver takes the recording character's selection");
	s_hasCharacter = false;
	CustomCharacter_SelectGhost(&ghost);
	CTR_TEST_CHECK(!CustomCharacter_IsSelected(CUSTOM_CHARACTER_GHOST_DRIVER) && data.characterIDs[CUSTOM_CHARACTER_GHOST_DRIVER] == POLAR &&
	               CustomCharacter_GhostIdentity(&ghost) != CUSTOM_CHARACTER_RECORD_RETAIL,
	               "a ghost of a missing character shows its base but keeps the identity");
	CustomCharacter_Select(0, NULL);
	CustomCharacter_WriteGhostIdentity(&ghost, 0);
	CTR_TEST_CHECK(CustomCharacter_GhostIdentity(&ghost) == CUSTOM_CHARACTER_RECORD_RETAIL && ghost.emptyPadding[0] == 0,
	               "a retail ghost leaves the header bytes cleared, as retail writes them");
	s_hasCharacter = true;
}

int main(void)
{
	CTR_TEST_SECTION("character availability is independent of mode and player count");
	const struct
	{
		u32 mode;
		int players;
	} cases[] = {
		{ARCADE_MODE, 1},
		{ARCADE_MODE | MAIN_MENU, 1},
		{ARCADE_MODE, 2},
		{ARCADE_MODE, 3},
		{ARCADE_MODE, 4},
		{MAIN_MENU, 1},
		{TIME_TRIAL, 1},
		{ADVENTURE_MODE, 1},
		{BATTLE_MODE, 1},
	};
	for (u32 i = 0; i < len(cases); i++)
	{
		ResetSelection();
		s_tracker.gameMode1 = cases[i].mode;
		s_tracker.numPlyrNextGame = cases[i].players;
		CTR_TEST_CHECK(CustomCharacter_GetMenuEntry(0) != NULL,
		               "an installed character is available in every menu layout");
		CTR_TEST_CHECK(CustomCharacter_GetAudioDirectory(0) != NULL,
		               "selected character audio does not depend on mode or player count");
		CTR_TEST_CHECK(s_libraryReads == 1, "only menu entry lookup accesses the custom library");
	}

	CTR_TEST_SECTION("only selectable entries expand the menu and load icons");
	ResetSelection();
	CTR_TEST_CHECK(CustomCharacter_GetMenuEntry(0) == &s_character, "a Polar-based entry is selectable");
	strcpy(s_character.base, "crash");
	CTR_TEST_CHECK(CustomCharacter_GetMenuEntry(0) == &s_character, "a Crash-based entry is also selectable");
	strcpy(s_character.base, "papu");
	CTR_TEST_CHECK(CustomCharacter_GetMenuEntry(0) == &s_character, "a boss-based entry is selectable");
	strcpy(s_character.base, "unknown");
	CTR_TEST_CHECK(CustomCharacter_GetMenuEntry(0) == NULL, "an unknown retail base cannot index retail tables");
	s_hasCharacter = false;
	CTR_TEST_CHECK(CustomCharacter_GetMenuEntry(0) == NULL, "a missing entry does not expand the roster or load an icon");

	CTR_TEST_SECTION("audio follows the selected identity, not a library scan");
	ResetSelection();
	s_hasCharacter = false;
	CTR_TEST_CHECK(CustomCharacter_GetAudioDirectory(0) == sdata->customCharacters[0].audioDirectory && s_libraryReads == 0,
	               "a restored selection resolves audio without consulting the library");
	sdata->customCharacters[0].identity[0] = '\0';
	CTR_TEST_CHECK(CustomCharacter_GetAudioDirectory(0) == NULL, "retail Polar does not use custom audio");
	sdata->gGT = NULL;
	CTR_TEST_CHECK(CustomCharacter_GetAudioDirectory(0) == NULL, "an empty selection needs no initialized game tracker to use retail audio");
	ResetSelection();
	sdata->customCharacters[0].audioDirectory[0] = '\0';
	CTR_TEST_CHECK(CustomCharacter_GetAudioDirectory(0) == NULL, "a selection without a voice directory uses retail audio");
	ResetSelection();
	data.characterIDs[0] = CRASH_BANDICOOT;
	CTR_TEST_CHECK(CustomCharacter_GetAudioDirectory(0) == NULL, "other retail characters ignore a retained custom identity");
	ResetSelection();
	s_tracker.numPlyrCurrGame = 4;
	CTR_TEST_CHECK(CustomCharacter_GetAudioDirectory(0) != NULL, "audio is independent of the previous race's player count");

	CTR_TEST_SECTION("model admission and audio follow the selected retail base");
	data.characterIDs[0] = PAPU_PAPU;
	sdata->customCharacters[0].baseID = PAPU_PAPU;
	CTR_TEST_CHECK(CustomCharacter_IsSelected(0), "a non-Polar base retains the custom selection");
	CTR_TEST_CHECK(CustomCharacter_GetShortVoiceIndex(28 + PAPU_PAPU) == 0 &&
	               CustomCharacter_GetShortVoiceIndex(44 + PAPU_PAPU) == 1,
	               "short voices map the selected base to local indices");
	CTR_TEST_CHECK(CustomCharacter_GetShortVoiceIndex(28 + POLAR) == -1, "other bases do not inherit these custom short voices");
	s16 papuLines[] = {171, 172};
	data.voiceData[PAPU_PAPU].voiceSet[0].ptr = papuLines;
	data.voiceData[PAPU_PAPU].voiceSet[0].num = 2;
	CTR_TEST_CHECK(CustomCharacter_ResolveXAVoice(2, 172) != NULL && s_voiceIndex == 1,
	               "XA requests map through the selected base's voice sets");
	CTR_TEST_CHECK(CustomCharacter_ResolveXAVoice(2, 114) == NULL && CustomCharacter_ResolveXAVoice(1, 172) == NULL,
	               "other characters and XA categories keep their normal source");
	data.characterIDs[0] = RIPPER_ROO;
	sdata->customCharacters[0].baseID = RIPPER_ROO;
	s16 rooLines[] = {200, 201, 192, 193};
	data.voiceData[RIPPER_ROO].voiceSet[0].ptr = rooLines;
	data.voiceData[RIPPER_ROO].voiceSet[0].num = 2;
	data.voiceData[RIPPER_ROO].voiceSet[1].ptr = rooLines + 2;
	data.voiceData[RIPPER_ROO].voiceSet[1].num = 2;
	CTR_TEST_CHECK(CustomCharacter_ResolveXAVoice(2, 200) != NULL && s_voiceIndex == 0,
	               "Ripper Roo's out-of-order XA IDs map by voice role, not ID subtraction");
	CTR_TEST_CHECK(CustomCharacter_ResolveXAVoice(2, 192) != NULL && s_voiceIndex == 2,
	               "local indices continue across voice sets");
	CTR_TEST_CHECK(CustomCharacter_XAVoiceID(RIPPER_ROO, 2) == 192 && CustomCharacter_XAVoiceID(RIPPER_ROO, 0) == 200 &&
	               CustomCharacter_XAVoiceID(RIPPER_ROO, 4) == -1,
	               "a local index maps back to its retail XA voice for previews");
	TestVoiceChoices();

	CTR_TEST_SECTION("selection owns the complete resource snapshot");
	strcpy(s_character.identity, "selected-character");
	strcpy(s_character.base, "papu");
	strcpy(s_character.models[NATIVE_CHARACTER_MODEL_HI], "fixture/models/hi.ctr");
	strcpy(s_character.iconPixels, "fixture/icon/pixels.bin");
	strcpy(s_character.iconClut, "fixture/icon/palette.bin");
	strcpy(s_character.directory, "fixture/character");
	data.characterIDs[0] = PAPU_PAPU;
	CustomCharacter_Select(0, &s_character);
	CTR_TEST_CHECK(CustomCharacter_IsSelected(0) && sdata->customCharacters[0].baseID == PAPU_PAPU &&
	               strcmp(sdata->customCharacters[0].identity, s_character.identity) == 0,
	               "selecting an entry stores its identity and retail base together");
	CTR_TEST_CHECK(strcmp(sdata->customCharacters[0].iconPixels, s_character.iconPixels) == 0 &&
	               strcmp(sdata->customCharacters[0].iconClut, s_character.iconClut) == 0,
	               "selection snapshots its icon and palette paths independently of future library refreshes");
	CTR_TEST_CHECK(strcmp(sdata->customCharacters[0].modelPaths[NATIVE_CHARACTER_MODEL_HI], s_character.models[NATIVE_CHARACTER_MODEL_HI]) == 0 &&
	               strcmp(sdata->customCharacters[0].audioDirectory, s_character.directory) == 0,
	               "selection stores the model and audio resource paths together");
	strcpy(s_character.models[NATIVE_CHARACTER_MODEL_LOW], "fixture/models/low.ctr");
	CustomCharacter_Select(0, &s_character);
	CTR_TEST_CHECK(sdata->customCharacters[0].modelPaths[NATIVE_CHARACTER_MODEL_MED][0] == '\0' &&
	               strcmp(sdata->customCharacters[0].modelPaths[NATIVE_CHARACTER_MODEL_LOW], s_character.models[NATIVE_CHARACTER_MODEL_LOW]) == 0,
	               "each detail is snapshotted independently, with an empty path selecting the retail fallback");
	s_character.models[NATIVE_CHARACTER_MODEL_LOW][0] = '\0';
	CustomCharacter_Select(0, NULL);
	CTR_TEST_CHECK(!CustomCharacter_IsSelected(0) && sdata->customCharacters[0].baseID == -1 &&
	               sdata->customCharacters[0].modelPaths[NATIVE_CHARACTER_MODEL_HI][0] == '\0' && sdata->customCharacters[0].audioDirectory[0] == '\0',
	               "retail selection clears the complete custom snapshot");
	CustomCharacter_Select(0, &s_character);
	strcpy(s_character.base, "invalid");
	CustomCharacter_Select(0, &s_character);
	CTR_TEST_CHECK(sdata->customCharacters[0].identity[0] == '\0' && sdata->customCharacters[0].baseID == -1 &&
	               sdata->customCharacters[0].modelPaths[NATIVE_CHARACTER_MODEL_HI][0] == '\0' && sdata->customCharacters[0].audioDirectory[0] == '\0',
	               "an invalid retail base cannot leave stale custom resources selected");

	CTR_TEST_SECTION("multiplayer selections and speaker ownership are independent");
	ResetSelection();
	s_tracker.numPlyrCurrGame = len(s_tracker.pushBuffer);
	strcpy(s_character.base, "papu");
	for (int player = 0; player < s_tracker.numPlyrCurrGame; player++)
	{
		snprintf(s_character.identity, sizeof(s_character.identity), "character-%d", player);
		snprintf(s_character.directory, sizeof(s_character.directory), "voices-%d", player);
		data.characterIDs[player] = PAPU_PAPU;
		CustomCharacter_Select(player, &s_character);
		CTR_TEST_CHECK(CustomCharacter_IsSelected(player) &&
		               strcmp(sdata->customCharacters[player].identity, s_character.identity) == 0,
		               "each human keeps a separate custom identity even with the same retail base");
	}
	sdata->customCharacterAudioDriver = 0;
	CTR_TEST_CHECK(CustomCharacter_GetShortVoiceIndex(28 + PAPU_PAPU) == -1 &&
	               CustomCharacter_ResolveXAVoice(2, 172) == NULL,
	               "an ambiguous unowned voice never borrows an arbitrary player's assets");
	for (int player = 0; player < s_tracker.numPlyrCurrGame; player++)
	{
		sdata->customCharacterAudioDriver = player + 1;
		CTR_TEST_CHECK(CustomCharacter_GetAudioDriver(PAPU_PAPU) == player &&
		               CustomCharacter_GetShortVoiceIndex(28 + PAPU_PAPU) == 0 &&
		               CustomCharacter_ResolveXAVoice(2, 172) == sdata->customCharacters[player].audioDirectory,
		               "owned short and XA voices resolve the actual speaking player's directory");
	}
	CustomCharacter_Select(1, NULL);
	sdata->customCharacterAudioDriver = 2;
	CTR_TEST_CHECK(CustomCharacter_ResolveXAVoice(2, 172) == NULL && CustomCharacter_IsSelected(0) && CustomCharacter_IsSelected(3),
	               "a retail speaker sharing the custom base leaves the other selections and audio untouched");
	sdata->customCharacterAudioDriver = 5;
	CTR_TEST_CHECK(CustomCharacter_GetShortVoiceIndex(28 + PAPU_PAPU) == -1,
	               "AI speakers do not inherit human custom voices");
	data.characterIDs[4] = PAPU_PAPU;
	strcpy(s_character.identity, "custom-bot");
	strcpy(s_character.directory, "bot-voices");
	CustomCharacter_Select(4, &s_character);
	CTR_TEST_CHECK(CustomCharacter_GetShortVoiceIndex(28 + PAPU_PAPU) == 0 &&
	               CustomCharacter_ResolveXAVoice(2, 172) == sdata->customCharacters[4].audioDirectory,
	               "an explicitly selected custom AI resolves its own short and XA voices");
	int lastDriver = len(sdata->customCharacters) - 1;
	data.characterIDs[lastDriver] = PAPU_PAPU;
	CustomCharacter_Select(lastDriver, &s_character);
	sdata->customCharacterAudioDriver = lastDriver + 1;
	CTR_TEST_CHECK(CustomCharacter_GetAudioDriver(PAPU_PAPU) == lastDriver,
	               "custom speaker ownership covers the entire expanded race field");
	struct CustomCharacterSelection saved = sdata->customCharacters[0];
	CustomCharacter_Select(-1, NULL);
	CustomCharacter_Select(len(sdata->customCharacters), NULL);
	CTR_TEST_CHECK(memcmp(&saved, &sdata->customCharacters[0], sizeof(saved)) == 0 &&
	               !CustomCharacter_IsSelected(-1) && !CustomCharacter_IsSelected(len(sdata->customCharacters)),
	               "out-of-range player slots cannot change a real player's selection");
	TestMaskAndEngine();
	TestWheels();
	TestMapColor();
	TestPodium();
	TestSelectionBackup();
	TestActivation();
	TestAdventureSelections();
	TestAdventureCardStorage();
	TestRecordCardStorage();
	TestGhostIdentity();
	return CtrTest_Summary();
}
