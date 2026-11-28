#include <shared/ctr_test_scratch.h>
#include <common.h>
#include <custom-characters/character_resources.h>
#include <platform/custom-characters/native_character_library.h>

struct sData sdata_static;
struct Data data;
static u32 s_buffer[1024];
static int s_freeBytes;
static int s_allocations;
static int s_relocations;
static int s_warnings;
static int s_reserve;
unsigned char oxideModel[128];
static struct NativeCharacterMetadata s_character;
static struct NativeCharacterMetadata s_otherCharacters[CHARACTER_SELECT_EXTRA_SLOT_CAPACITY - 1];
static size_t s_characterCount = 1;
static size_t s_bufferUsed;
static struct Model s_retailModel;
static int s_iconPreparations;

void LOAD_FinalizeCharacterIcons(void) { s_iconPreparations++; }

size_t NativeCharacterLibrary_Count(void) { return s_characterCount; }

const struct NativeCharacterMetadata *NativeCharacterLibrary_Get(size_t index)
{
	return index >= s_characterCount ? NULL : index == 0 ? &s_character : &s_otherCharacters[index - 1];
}

struct Model *LOAD_GetExtraCharacterModelByName(char *name)
{
	(void)name;
	return &s_retailModel;
}

s32 MEMPACK_GetFreeBytes(void) { return s_freeBytes; }

void *MEMPACK_AllocMem(s32 size, const char *name)
{
	(void)name;
	int aligned = MEMPACK_ALIGN_SIZE(size);
	if (aligned > s_freeBytes || aligned > (int)(sizeof(s_buffer) - s_bufferUsed))
	{
		CtrTest_Bail("the loader called the trapping allocator without enough memory");
	}
	s_allocations++;
	s_freeBytes -= aligned;
	void *buffer = (char *)s_buffer + s_bufferUsed;
	s_bufferUsed += aligned;
	return buffer;
}

void LOAD_RunPtrMap(char *origin, int *offsets, int count)
{
	s_relocations++;
	for (int i = 0; i < count; i++)
	{
		u32 *slot = (u32 *)(origin + (offsets[i] & ~3));
		*slot += (u32)origin;
	}
}

int MainInit_GetPlayerModelMemoryReserve(struct GameTracker *tracker)
{
	(void)tracker;
	return s_reserve;
}

int LOAD_GetBigfileIndex(u32 level, int lod, int type)
{
	(void)lod;
	(void)type;
	return level - GEM_STONE_VALLEY;
}

void Platform_LogWarn(const char *format, ...)
{
	(void)format;
	s_warnings++;
}

#include <game/LOAD/custom-characters/LOAD_CharacterModels.c>

static void Write32(unsigned char *bytes, u32 value)
{
	for (int i = 0; i < 4; i++)
	{
		bytes[i] = (unsigned char)(value >> (i * 8));
	}
}

static void WriteModel(const char *path, bool valid)
{
	// 101 source bytes require 104 arena bytes, not the 2048-byte host read buffer.
	unsigned char bytes[101] = {0};
	Write32(bytes, 88);
	bytes[4 + 18] = valid ? 1 : 0;
	Write32(bytes + 4 + 20, 24);
	Write32(bytes + 92, 4);
	Write32(bytes + 96, 20);
	FILE *file = fopen(path, "wb");
	if (file == NULL || fwrite(bytes, 1, sizeof(bytes), file) != sizeof(bytes) || fclose(file) != 0)
	{
		CtrTest_Bail("could not write the model fixture");
	}
}

static void TestMultiplayerModels(const char *path, struct GameTracker *tracker)
{
	CTR_TEST_SECTION("independent multiplayer models and shared identity caches");
	LOAD_ResetCharacterModelCache();
	tracker->numPlyrCurrGame = len(tracker->pushBuffer);
	s_freeBytes = s_reserve + (int)len(sdata->customCharacters) * 104;
	int before = s_allocations;
	for (int player = 0; player < (int)len(sdata->customCharacters); player++)
	{
		struct CustomCharacterSelection *selection = &sdata->customCharacters[player];
		snprintf(selection->identity, sizeof(selection->identity), "player-%d", player);
		memcpy(selection->modelPath, path, strlen(path) + 1);
		selection->baseID = data.characterIDs[player] = PAPU_PAPU;
	}
	LOAD_FinalizeCharacterModels(NULL);
	CTR_TEST_CHECK(s_iconPreparations > 0, "race loading prepares portraits alongside the selected character resources");
	CTR_TEST_CHECK(s_allocations == before + (int)len(sdata->customCharacters) && s_freeBytes == s_reserve,
	               "human and AI custom identities are admitted without spending the initialization reserve");
	for (int player = 0; player < (int)len(sdata->customCharacters); player++)
	{
		CTR_TEST_CHECK(LOAD_GetDriverModel(player, PAPU_PAPU) == sdata->customDriverModels[player].model &&
		               sdata->customDriverModels[player].model != NULL &&
		               (player == 0 || sdata->customDriverModels[player].model != sdata->customDriverModels[player - 1].model),
		               "human and AI drivers sharing a retail base retain their own custom models");
	}
	int prepared = s_allocations;
	sdata->customCharacters[3] = sdata->customCharacters[0];
	CTR_TEST_CHECK(LOAD_GetDriverModel(3, PAPU_PAPU) == LOAD_GetDriverModel(0, PAPU_PAPU) && s_allocations == prepared,
	               "a repeated identity reuses its prepared model without spawning allocations");
	CustomCharacter_Select(1, NULL);
	CustomCharacter_Select(4, NULL);
	CTR_TEST_CHECK(LOAD_GetDriverModel(1, PAPU_PAPU) == &s_retailModel && LOAD_GetDriverModel(4, PAPU_PAPU) == &s_retailModel,
	               "retail humans and AI sharing a custom base keep the retail model");

	LOAD_ResetCharacterModelCache();
	s_characterCount = CHARACTER_SELECT_EXTRA_SLOT_CAPACITY;
	s_freeBytes = (int)s_characterCount * 104;
	before = s_allocations;
	for (size_t index = 0; index < s_characterCount; index++)
	{
		struct NativeCharacterMetadata *entry = index == 0 ? &s_character : &s_otherCharacters[index - 1];
		snprintf(entry->identity, sizeof(entry->identity), "preview-%u", (unsigned int)index);
		memcpy(entry->modelHi, path, strlen(path) + 1);
		CTR_TEST_CHECK(LOAD_GetCharacterPreviewModel(index % len(tracker->pushBuffer), PAPU_PAPU, entry->identity) != &s_retailModel,
		               "every viewport can load each custom preview");
	}
	CTR_TEST_CHECK(s_allocations == before + (int)s_characterCount && s_freeBytes == 0,
	               "eight distinct preview identities occupy eight model allocations");
	prepared = s_allocations;
	for (size_t index = 0; index < s_characterCount; index++)
	{
		const struct NativeCharacterMetadata *entry = NativeCharacterLibrary_Get(index);
		CTR_TEST_CHECK(LOAD_GetCharacterPreviewModel((index + 1) % len(tracker->pushBuffer), PAPU_PAPU, entry->identity) ==
		               sdata->customPreviewModels[index].model && s_allocations == prepared,
		               "switching identities between viewports reuses cached previews without thrashing");
	}
}

int main(void)
{
	char directory[1024], path[1200];
	CtrTestScratch_Open(directory, sizeof(directory), "test-character-load", "model.ctr");
	snprintf(path, sizeof(path), "%smodel.ctr", directory);
	WriteModel(path, true);

	CTR_TEST_SECTION("custom model memory reserve");
	s_freeBytes = 1024 + 104;
	struct Model *model = LOAD_ReadCustomCharacterModel(path, 1024);
	CTR_TEST_CHECK(model == (struct Model *)((char *)s_buffer + 4), "a model fitting exactly beside the reserve is loaded");
	CTR_TEST_CHECK(s_freeBytes == 1024 && s_allocations == 1 && s_relocations == 1, "the aligned allocation retains the complete reserve");
	CTR_TEST_CHECK(model != NULL && model->headers == (struct ModelHeader *)((char *)model + 24), "accepted models are relocated before use");

	s_freeBytes = 1024 + 103;
	CTR_TEST_CHECK(LOAD_ReadCustomCharacterModel(path, 1024) == NULL, "alignment cannot consume the last bytes of the reserve");
	CTR_TEST_CHECK(s_freeBytes == 1127 && s_allocations == 1 && s_relocations == 1, "a rejected model never reaches allocation or relocation");
	s_freeBytes = 1023;
	CTR_TEST_CHECK(LOAD_ReadCustomCharacterModel(path, 1024) == NULL, "a reserve larger than free memory cannot wrap into available space");
	CTR_TEST_CHECK(LOAD_ReadCustomCharacterModel(path, -1) == NULL, "a negative reserve is rejected");
	s_freeBytes = 104;
	CTR_TEST_CHECK(LOAD_ReadCustomCharacterModel(path, 0) != NULL && s_freeBytes == 0, "a menu preview only needs the actual aligned model allocation");

	CTR_TEST_SECTION("race admission and fallback");
	static struct GameTracker tracker;
	sdata->gGT = &tracker;
	tracker.gameMode1 = ARCADE_MODE;
	tracker.numPlyrCurrGame = 1;
	data.characterIDs[0] = PAPU_PAPU;
	sdata->customCharacters[0].baseID = PAPU_PAPU;
	data.MetaDataCharacters[PAPU_PAPU].name_Debug = "papu";
	strcpy(sdata->customCharacters[0].identity, "fixture");
	if (strlen(path) >= sizeof(sdata->customCharacters[0].modelPath))
	{
		CtrTest_Bail("scratch path does not fit in the model path field");
	}
	memcpy(sdata->customCharacters[0].modelPath, path, strlen(path) + 1);
	s_reserve = 1024;
	s_freeBytes = s_reserve + 104;
	LOAD_FinalizeCharacterModels(NULL);
	CTR_TEST_CHECK(sdata->customDriverModels[0].model != NULL && s_freeBytes == s_reserve, "race loading uses the remaining level initialization budget");
	int preparedAllocations = s_allocations;
	CTR_TEST_CHECK(LOAD_GetDriverModel(0, PAPU_PAPU) == sdata->customDriverModels[0].model && s_allocations == preparedAllocations,
	               "spawning resolves the prepared custom model without allocating");
	CTR_TEST_CHECK(LOAD_GetDriverModel(1, PAPU_PAPU) == &s_retailModel,
	               "another driver with the same base keeps the retail model");
	LOAD_ResetCharacterModelCache();
	s_freeBytes = s_reserve + 103;
	LOAD_FinalizeCharacterModels(NULL);
	CTR_TEST_CHECK(sdata->customDriverModels[0].model == NULL && s_freeBytes == s_reserve + 103, "an oversized model leaves the retail fallback and the arena intact");
	CTR_TEST_CHECK(LOAD_GetDriverModel(0, PAPU_PAPU) == &s_retailModel,
	               "the same driver resolver falls back after a rejected custom load");

	CTR_TEST_SECTION("Adventure hub prepares custom models through the shared driver loader");
	tracker.gameMode1 = ADVENTURE_MODE | ADVENTURE_ARENA;
	LOAD_ResetCharacterModelCache();
	struct { struct BigHeader header; struct BigEntry entries[LOAD_ADV_HUB_COUNT]; } hubFiles = {0};
	hubFiles.header.numEntry = len(hubFiles.entries);
	hubFiles.entries[0].size = 2049;
	hubFiles.entries[LOAD_ADV_HUB_COUNT - 1].size = 4097;
	int hubReserve = LOAD_ADV_ARENA_FIRST_PACK_BYTES + LOAD_ADV_ARENA_SECOND_PACK_BYTES + 6144;
	s_freeBytes = hubReserve + 104;
	CTR_TEST_CHECK(LOAD_CharacterModelMemoryReserve(&hubFiles.header) == hubReserve,
	               "hub admission reserves both reusable packs and the largest sector-rounded pointer table across all hubs");
	LOAD_FinalizeCharacterModels(&hubFiles.header);
	CTR_TEST_CHECK(sdata->customDriverModels[0].model != NULL && s_freeBytes == hubReserve &&
	               LOAD_GetDriverModel(0, PAPU_PAPU) == sdata->customDriverModels[0].model,
	               "the hub prepares the common driver model before reserving its separate hub packs");
	CTR_TEST_CHECK(LOAD_CharacterModelMemoryReserve(NULL) == s_freeBytes,
	               "missing hub file metadata cannot admit a custom model without a safe reserve");
	hubFiles.entries[0].size = INT_MAX;
	CTR_TEST_CHECK(LOAD_CharacterModelMemoryReserve(&hubFiles.header) == s_freeBytes,
	               "an overflowing pointer-table size cannot wrap into a smaller reserve");
	hubFiles.header.numEntry = 0;
	CTR_TEST_CHECK(LOAD_CharacterModelMemoryReserve(&hubFiles.header) == s_freeBytes,
	               "an absent pointer-table entry cannot leave the hub packs unreserved");
	tracker.gameMode1 = ARCADE_MODE;

	CTR_TEST_SECTION("preview requests share resolution but retain a separate cache");
	strcpy(s_character.identity, "fixture");
	memcpy(s_character.modelHi, path, strlen(path) + 1);
	strcpy(s_retailModel.name, "papu");
	struct Model *previewModels[] = {&s_retailModel, NULL};
	struct Level menu = {.ptrModelsPtrArray = previewModels};
	tracker.level1 = &menu;
	s_freeBytes = 104;
	struct Model *preview = LOAD_GetCharacterPreviewModel(0, PAPU_PAPU, "fixture");
	CTR_TEST_CHECK(preview != NULL && preview != &s_retailModel && s_freeBytes == 0,
	               "a preview uses the same custom reader without a race reserve");
	preparedAllocations = s_allocations;
	CTR_TEST_CHECK(LOAD_GetCharacterPreviewModel(0, PAPU_PAPU, "fixture") == preview && s_allocations == preparedAllocations,
	               "repeated preview requests reuse the identity's model");
	CTR_TEST_CHECK(LOAD_GetCharacterPreviewModel(0, PAPU_PAPU, NULL) == &s_retailModel,
	               "retail preview identity does not inherit the custom model");
	CTR_TEST_CHECK(LOAD_GetCharacterPreviewModel(0, PAPU_PAPU, "missing") == &s_retailModel,
	               "an unavailable custom preview uses the menu's retail model");
	CTR_TEST_CHECK(LOAD_GetCharacterPreviewModel(-1, PAPU_PAPU, "fixture") == NULL &&
	               LOAD_GetCharacterPreviewModel(4, PAPU_PAPU, "fixture") == NULL,
	               "preview requests reject player indices outside the viewport slots");
	sdata->customDriverModels[0].model = preview;
	strcpy(sdata->customDriverModels[0].identity, "fixture");
	LOAD_ResetCharacterModelCache();
	CTR_TEST_CHECK(sdata->customDriverModels[0].model == NULL && sdata->customPreviewModels[0].model == NULL &&
	               !sdata->customPreviewModels[0].attempted && sdata->customDriverModels[0].identity[0] == '\0' &&
	               sdata->customPreviewModels[0].identity[0] == '\0',
	               "the model owner resets both cache contexts and their identities");
	CTR_TEST_CHECK(strcmp(sdata->customCharacters[0].identity, "fixture") == 0 && sdata->customCharacters[0].baseID == PAPU_PAPU &&
	               strcmp(sdata->customCharacters[0].modelPath, path) == 0,
	               "level cache teardown preserves the selected character snapshot");
	TestMultiplayerModels(path, &tracker);

	WriteModel(path, false);
	s_freeBytes = 4096;
	int allocations = s_allocations;
	CTR_TEST_CHECK(LOAD_ReadCustomCharacterModel(path, 1024) == NULL && s_allocations == allocations, "invalid models are rejected before committing arena memory");
	CTR_TEST_CHECK(s_warnings == 5, "each rejected model emits one fallback warning");
	CtrTestScratch_Remove("test-character-load", "model.ctr");
	return CtrTest_Summary();
}
