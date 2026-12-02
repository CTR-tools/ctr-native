#include <shared/ctr_test_scratch.h>
#include <common.h>
#include <custom-characters/character_resources.h>
#include <platform/custom-characters/native_character_library.h>

struct sData sdata_static;
struct Data data;
NativeConfig g_config;
static u32 s_buffer[1024];
static int s_freeBytes;
static int s_allocations;
static int s_relocations;
static int s_warnings;
static int s_reserve;
unsigned char oxideModel[128];
static struct NativeCharacterMetadata s_character;
// More preview identities than the preview cache holds, so browsing them must evict.
enum { TEST_PREVIEW_CHARACTER_COUNT = 12 };
static struct NativeCharacterMetadata s_otherCharacters[TEST_PREVIEW_CHARACTER_COUNT - 1];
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

const struct NativeCharacterMetadata *NativeCharacterLibrary_Find(const char *identity)
{
	for (size_t index = 0; identity != NULL && index < s_characterCount; index++)
	{
		if (strcmp(NativeCharacterLibrary_Get(index)->identity, identity) == 0) { return NativeCharacterLibrary_Get(index); }
	}
	return NULL;
}

const char *NativeCharacterLibrary_ModelPath(const struct NativeCharacterMetadata *entry, int detail)
{
	if (entry == NULL || detail < 0 || detail >= NATIVE_CHARACTER_MODEL_DETAILS) { return NULL; }
	return entry->models[detail][0] != '\0' ? entry->models[detail] : NULL;
}

static void SetModelPaths(struct CustomCharacterSelection *selection, const char *path)
{
	for (int detail = 0; detail < NATIVE_CHARACTER_MODEL_DETAILS; detail++)
	{
		snprintf(selection->modelPaths[detail], sizeof(selection->modelPaths[detail]), "%s", path);
	}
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

void *LOAD_ReadFile_ex(struct BigHeader *bigfile, u32 loadType, int subfileIndex, void *ptrDst, u32 *sizePtr,
                       void (*callback)(struct LoadQueueSlot *))
{
	(void)bigfile; (void)loadType; (void)subfileIndex; (void)ptrDst; (void)sizePtr; (void)callback;
	return NULL;
}

void Platform_LogWarn(const char *format, ...)
{
	(void)format;
	s_warnings++;
}

#include <game/LOAD/custom-characters/LOAD_CharacterModels.c>

CTR_STATIC_ASSERT((int)TEST_PREVIEW_CHARACTER_COUNT > (int)LOAD_CHARACTER_PREVIEW_CACHE_COUNT);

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

static void TestModelDetails(const char *path)
{
	CTR_TEST_SECTION("each driver loads the detail its level would use");
	sdata->gGT->numPlyrCurrGame = 4;
	struct CustomCharacterSelection *selection = &sdata->customCharacters[0];
	SetModelPaths(selection, "");
	snprintf(selection->modelPaths[NATIVE_CHARACTER_MODEL_LOW], sizeof(selection->modelPaths[0]), "%s", path);
	sdata->levelLOD = LOAD_LEVEL_LOD_4P;
	LOAD_ResetCharacterModelCache();
	s_freeBytes = s_reserve + 104;
	LOAD_FinalizeCharacterModels(NULL);
	CTR_TEST_CHECK(LOAD_GetDriverModel(0, PAPU_PAPU) != &s_retailModel && LOAD_GetDriverModel(0, PAPU_PAPU) != NULL,
	               "a four-player level loads the low-detail choice");
	sdata->levelLOD = LOAD_LEVEL_LOD_1P;
	sdata->gGT->numPlyrCurrGame = 1;
	LOAD_ResetCharacterModelCache();
	s_freeBytes = s_reserve + 104;
	LOAD_FinalizeCharacterModels(NULL);
	CTR_TEST_CHECK(LOAD_GetDriverModel(0, PAPU_PAPU) == &s_retailModel && s_freeBytes == s_reserve + 104,
	               "a solo human whose high-detail choice is the fallback keeps the retail model");
	sdata->levelLOD = 0;
	SetModelPaths(selection, path);
	LOAD_ResetCharacterModelCache();
}

static void TestSharedModelDetail(const char *path)
{
	CTR_TEST_SECTION("retail and custom models share configured detail and cache identity");
	struct GameTracker *gGT = sdata->gGT;
	gGT->gameMode1 = ARCADE_MODE;
	gGT->numPlyrCurrGame = 2;
	sdata->levelLOD = LOAD_LEVEL_LOD_2P;
	g_config.extendedMultiplayer = false;
	CTR_TEST_CHECK(LOAD_CharacterModelFile(0, sdata->levelLOD) == BI_RACERMODELMED &&
	               LOAD_CharacterModelDetail(1, sdata->levelLOD) == NATIVE_CHARACTER_MODEL_MED,
	               "ordinary two-player racers use the same MED request for both resource types");
	sdata->highDetailSplitScreenLevel = true;
	CTR_TEST_CHECK(LOAD_CharacterModelFile(1, sdata->levelLOD) == BI_RACERMODELHI &&
	               LOAD_CharacterModelDetail(0, sdata->levelLOD) == NATIVE_CHARACTER_MODEL_HI,
	               "High Detail Split Screen upgrades both custom humans as well as retail requests");
	sdata->highDetailSplitScreenLevel = false;
	g_config.extendedMultiplayer = true;
	CTR_TEST_CHECK(LOAD_CharacterModelDetail(0, sdata->levelLOD) == NATIVE_CHARACTER_MODEL_HI &&
	               LOAD_CharacterModelFile(1, sdata->levelLOD) == BI_RACERMODELMED,
	               "an extended grid keeps the solo pack's HI first player and MED partner");
	data.characterIDs[0] = data.characterIDs[1] = PAPU_PAPU;
	sdata->customCharacters[1] = sdata->customCharacters[0];
	SetModelPaths(&sdata->customCharacters[0], path);
	SetModelPaths(&sdata->customCharacters[1], path);
	LOAD_ResetCharacterModelCache();
	s_freeBytes = s_reserve + 2 * 104;
	int allocations = s_allocations;
	LOAD_FinalizeCharacterModels(NULL);
	CTR_TEST_CHECK(s_allocations == allocations + 2 && LOAD_GetDriverModel(0, PAPU_PAPU) != LOAD_GetDriverModel(1, PAPU_PAPU),
	               "the same identity at HI and MED gets distinct prepared models rather than sharing the first detail");
	CustomCharacter_Select(1, NULL);
	g_config.extendedMultiplayer = false;
	gGT->numPlyrCurrGame = 1;
	sdata->levelLOD = 0;
	LOAD_ResetCharacterModelCache();
}

static void TestModelCandidates(const char *path)
{
	CTR_TEST_SECTION("content management previews one candidate outside the menu arena");
	int allocations = s_allocations;
	struct Model *candidate = LOAD_GetCharacterModelCandidate(PAPU_PAPU, path, NULL);
	CTR_TEST_CHECK(candidate != NULL && candidate != &s_retailModel && s_allocations == allocations,
	               "a candidate model is loaded without spending MEMPACK");
	CTR_TEST_CHECK(LOAD_GetCharacterModelCandidate(PAPU_PAPU, path, NULL) == candidate,
	               "redrawing the same candidate reuses the loaded model");
	CTR_TEST_CHECK(LOAD_GetCharacterModelCandidate(PAPU_PAPU, NULL, NULL) == &s_retailModel,
	               "the fallback choice previews the retail base");
	LOAD_ReleaseCharacterModelCandidate();
	CTR_TEST_CHECK(LOAD_GetCharacterModelCandidate(-1, path, NULL) == NULL, "an invalid base has nothing to preview");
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
		SetModelPaths(selection, path);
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
	s_characterCount = TEST_PREVIEW_CHARACTER_COUNT;
	s_freeBytes = 0;
	before = s_allocations;
	struct Model *previews[TEST_PREVIEW_CHARACTER_COUNT];
	for (size_t index = 0; index < s_characterCount; index++)
	{
		struct NativeCharacterMetadata *entry = index == 0 ? &s_character : &s_otherCharacters[index - 1];
		snprintf(entry->identity, sizeof(entry->identity), "preview-%u", (unsigned int)index);
		memcpy(entry->models[NATIVE_CHARACTER_MODEL_HI], path, strlen(path) + 1);
		previews[index] = LOAD_GetCharacterPreviewModel(index % len(tracker->pushBuffer), PAPU_PAPU, entry->identity);
		CTR_TEST_CHECK(previews[index] != NULL && previews[index] != &s_retailModel,
		               "every viewport can load each custom preview");
	}
	CTR_TEST_CHECK(s_allocations == before, "previews live in host memory, never in the menu's pack");
	const size_t newest = s_characterCount - LOAD_CHARACTER_PREVIEW_CACHE_COUNT;
	for (size_t index = newest; index < s_characterCount; index++)
	{
		const struct NativeCharacterMetadata *entry = NativeCharacterLibrary_Get(index);
		CTR_TEST_CHECK(LOAD_GetCharacterPreviewModel((index + 1) % len(tracker->pushBuffer), PAPU_PAPU, entry->identity) == previews[index],
		               "the most recently shown previews stay cached, also when another viewport asks for them");
	}
	CTR_TEST_CHECK(LOAD_GetCharacterPreviewModel(0, PAPU_PAPU, NativeCharacterLibrary_Get(0)->identity) != NULL,
	               "an evicted preview is read again when it is shown");
	bool recentKept = true;
	for (size_t index = newest + 1; index < s_characterCount; index++)
	{
		const struct NativeCharacterMetadata *entry = NativeCharacterLibrary_Get(index);
		recentKept = recentKept && LOAD_GetCharacterPreviewModel(0, PAPU_PAPU, entry->identity) == previews[index];
	}
	CTR_TEST_CHECK(recentKept, "reloading one preview evicts only the least recently used entry");
	LOAD_ResetCharacterModelCache();
}

enum { TEST_ANIM_WORDS = 256, TEST_ANIM_RETAIL_SHIFT = 10, TEST_ANIM_RETAIL_FRAMES = 2 };

// A detail drawing count vertices, each read once, from uncompressed frames.
struct TestAnimDetail
{
	struct Model model;
	struct ModelHeader header;
	u32 commands[8];
	u32 frames[TEST_ANIM_WORDS];
	struct ModelAnim *table[NATIVE_CHARACTER_ANIMATIONS];
};

// Stored bytes are X, depth and height above a zero origin.
static void TestAnim_WriteFrame(struct ModelFrame *frame, const u8 (*vertices)[3], int count, int shift)
{
	memset(frame, 0, sizeof(*frame));
	frame->vertexOffset = sizeof(*frame);
	u8 *bytes = (u8 *)frame + sizeof(*frame);
	for (int i = 0; i < count; i++)
	{
		bytes[i * 3] = (u8)(vertices[i][0] + shift);
		bytes[i * 3 + 1] = vertices[i][2];
		bytes[i * 3 + 2] = vertices[i][1];
	}
}

static void TestAnim_Init(struct TestAnimDetail *detail, int count, s16 scale)
{
	memset(detail, 0, sizeof(*detail));
	detail->model.numHeaders = 1;
	detail->model.headers = &detail->header;
	detail->header.scale = (SVec3){scale, scale, scale};
	detail->commands[0] = 0;
	for (int i = 0; i < count; i++) { detail->commands[1 + i] = 1u << 16; }
	detail->commands[1 + count] = 0xffffffffu;
	detail->header.ptrCommandList = (u32)(uintptr_t)detail->commands;
}

// Retail: four vertices, every animation moving them all along X by its second frame.
static void TestAnim_BuildRetail(struct TestAnimDetail *retail)
{
	static const u8 vertices[4][3] = {{0, 0, 0}, {100, 0, 0}, {0, 100, 0}, {0, 0, 100}};
	TestAnim_Init(retail, 4, 16);
	int frameBytes = MEMPACK_ALIGN_SIZE((int)sizeof(struct ModelFrame) + 4 * 3);
	int animBytes = (int)sizeof(struct ModelAnim) + TEST_ANIM_RETAIL_FRAMES * frameBytes;
	for (int a = 0; a < NATIVE_CHARACTER_ANIMATIONS; a++)
	{
		struct ModelAnim *anim = (struct ModelAnim *)((u8 *)retail->frames + a * animBytes);
		memset(anim, 0, sizeof(*anim));
		anim->numFrames = TEST_ANIM_RETAIL_FRAMES;
		anim->frameSize = (s16)frameBytes;
		for (int f = 0; f < TEST_ANIM_RETAIL_FRAMES; f++)
		{
			TestAnim_WriteFrame(CharacterAnim_Frame(anim, f), vertices, 4, f * TEST_ANIM_RETAIL_SHIFT);
		}
		retail->table[a] = anim;
	}
	retail->header.numAnimations = NATIVE_CHARACTER_ANIMATIONS;
	retail->header.ptrAnimations = retail->table;
}

// Custom: three vertices at retail positions, in a coarser scale, with no animations.
static void TestAnim_BuildCustom(struct TestAnimDetail *custom)
{
	static const u8 vertices[3][3] = {{0, 0, 0}, {50, 0, 0}, {0, 50, 0}};
	TestAnim_Init(custom, 3, 32);
	struct ModelFrame *rest = (struct ModelFrame *)custom->frames;
	TestAnim_WriteFrame(rest, vertices, 3, 0);
	custom->header.ptrFrameData = rest;
}

static void TestModelFootprint(void)
{
	CTR_TEST_SECTION("a model's footprint follows its outline seen from above");
	// A tapered body: narrow at the rear (z 0), wide at the front (z 100); height is ignored.
	static const u8 vertices[4][3] = {{40, 5, 0}, {60, 9, 0}, {0, 3, 100}, {100, 1, 100}};
	static struct TestAnimDetail detail;
	struct ModelFootprint footprint;
	// A scale of 1024 keeps model units, so the outline can be read off the vertices.
	TestAnim_Init(&detail, 4, 1 << MODEL_FOOTPRINT_SCALE_SHIFT);
	TestAnim_WriteFrame((struct ModelFrame *)detail.frames, vertices, 4, 0);
	detail.header.ptrFrameData = (struct ModelFrame *)detail.frames;
	CTR_TEST_CHECK(LOAD_GetModelFootprint(&detail.model, &footprint) && footprint.count == MODEL_FOOTPRINT_MAX_ROWS,
	               "a model gives rows from rear to front");
	int last = footprint.count - 1;
	int middle = footprint.count / 2;
	int rearWidth = footprint.right[0] - footprint.left[0];
	int middleWidth = footprint.right[middle] - footprint.left[middle];
	int frontWidth = footprint.right[last] - footprint.left[last];
	CTR_TEST_CHECK(footprint.forward[0] == 0 && footprint.forward[last] == 100 && rearWidth < middleWidth && middleWidth < frontWidth,
	               "the outline widens from the narrow rear to the wide front instead of boxing the model");
	// A second model, narrower at the front: each model keeps its own outline.
	static const u8 narrow[4][3] = {{40, 5, 0}, {60, 9, 0}, {30, 3, 100}, {70, 1, 100}};
	static struct TestAnimDetail other;
	struct ModelFootprint otherFootprint;
	TestAnim_Init(&other, 4, 1 << MODEL_FOOTPRINT_SCALE_SHIFT);
	TestAnim_WriteFrame((struct ModelFrame *)other.frames, narrow, 4, 0);
	other.header.ptrFrameData = (struct ModelFrame *)other.frames;
	CTR_TEST_CHECK(LOAD_GetModelFootprint(&other.model, &otherFootprint) &&
	               otherFootprint.right[footprint.count - 1] - otherFootprint.left[footprint.count - 1] <
	                   footprint.right[footprint.count - 1] - footprint.left[footprint.count - 1],
	               "details of different shapes get their own outlines");
	struct ModelFootprint again;
	TestAnim_WriteFrame((struct ModelFrame *)detail.frames, narrow, 4, 0);
	CTR_TEST_CHECK(LOAD_GetModelFootprint(&detail.model, &again) && again.right[0] == footprint.right[0] && again.right[last] == footprint.right[last],
	               "a measured model keeps its outline instead of being measured again");
	LOAD_ResetModelFootprints();
	CTR_TEST_CHECK(LOAD_GetModelFootprint(&detail.model, &again) && again.right[last] - again.left[last] < frontWidth,
	               "resetting forgets the outlines, as when a level reloads its models");
	detail.model.numHeaders = 0;
	LOAD_ResetModelFootprints();
	CTR_TEST_CHECK(!LOAD_GetModelFootprint(&detail.model, &footprint) && !LOAD_GetModelFootprint(NULL, &footprint),
	               "a model without details has no footprint, so the retail shadow stays");
	CTR_TEST_CHECK(!LOAD_GetModelFootprint(&detail.model, &footprint), "a model without an outline is remembered too");
	LOAD_ResetModelFootprints();
}

static void TestAnimationTransfer(void)
{
	CTR_TEST_SECTION("racing animations rebuilt from custom, fallback and off sources");
	static struct TestAnimDetail retail, custom;
	static u32 destination[1024];
	TestAnim_BuildRetail(&retail);
	TestAnim_BuildCustom(&custom);
	unsigned char choices[NATIVE_CHARACTER_ANIMATIONS] = {0};
	CTR_TEST_CHECK(LOAD_CharacterAnimationBytes(&custom.model, &retail.model, choices) == 0,
	               "custom choices on a model without frames leave it unchanged");
	choices[NATIVE_CHARACTER_ANIMATION_TURN] = NATIVE_CHARACTER_SOURCE_FALLBACK;
	CTR_TEST_CHECK(LOAD_CharacterAnimationBytes(&custom.model, NULL, choices) == 0,
	               "a fallback without the base's model plays nothing new");
	choices[NATIVE_CHARACTER_ANIMATION_REVERSE] = NATIVE_CHARACTER_SOURCE_OFF;
	int bytes = LOAD_CharacterAnimationBytes(&custom.model, &retail.model, choices);
	CTR_TEST_CHECK(bytes > 0 && bytes <= (int)sizeof(destination) &&
	               LOAD_BuildCharacterAnimations(&custom.model, &retail.model, choices, destination),
	               "a transferred animation rebuilds the detail into the supplied memory");
	const struct ModelAnim *turn = CharacterAnim_Get(&custom.header, NATIVE_CHARACTER_ANIMATION_TURN);
	const struct ModelAnim *reverse = CharacterAnim_Get(&custom.header, NATIVE_CHARACTER_ANIMATION_REVERSE);
	CTR_TEST_CHECK(custom.header.numAnimations == NATIVE_CHARACTER_ANIMATIONS && turn != NULL && reverse != NULL &&
	               turn->numFrames == TEST_ANIM_RETAIL_FRAMES && reverse->numFrames == 1 && turn->ptrDeltaArray == NULL,
	               "fallback keeps the base's frame count; off and unavailable custom hold one frame");
	struct CharacterAnimPoint first[3], moved[3];
	CharacterAnim_Decode(CharacterAnim_Frame(turn, 0), NULL, 3, &custom.header.scale, first);
	CharacterAnim_Decode(CharacterAnim_Frame(turn, 1), NULL, 3, &custom.header.scale, moved);
	bool follows = true;
	for (int i = 0; i < 3; i++)
	{
		follows = follows && moved[i].axis[0] - first[i].axis[0] == TEST_ANIM_RETAIL_SHIFT * 16 &&
		          moved[i].axis[1] == first[i].axis[1] && moved[i].axis[2] == first[i].axis[2];
	}
	CTR_TEST_CHECK(follows && moved[1].axis[0] == 50 * 32 && moved[2].axis[1] == 50 * 32,
	               "custom vertices follow the displacement of the base's vertices in model space");
	CTR_TEST_CHECK(LOAD_CharacterAnimationsUseFallback(choices) && !LOAD_CharacterAnimationsUseFallback((unsigned char[4]){0}),
	               "only fallback choices need the base's model");

	// One delta-compressed vertex: three full-width fields, stored most significant bit first.
	static u32 compressed[16];
	struct ModelFrame *frame = (struct ModelFrame *)compressed;
	memset(compressed, 0, sizeof(compressed));
	frame->vertexOffset = sizeof(*frame);
	u8 *stream = (u8 *)frame + sizeof(*frame);
	stream[3] = 5;
	stream[2] = 6;
	stream[1] = 7;
	const u32 temporal = 7u << 6 | 7u << 3 | 7u;
	const SVec3 unit = {1, 1, 1};
	struct CharacterAnimPoint point;
	CharacterAnim_Decode(frame, &temporal, 1, &unit, &point);
	CTR_TEST_CHECK(point.axis[0] == 5 && point.axis[1] == 6 && point.axis[2] == 7,
	               "delta frames decode as the renderer reads them");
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
	if (strlen(path) >= sizeof(sdata->customCharacters[0].modelPaths[0]))
	{
		CtrTest_Bail("scratch path does not fit in the model path field");
	}
	SetModelPaths(&sdata->customCharacters[0], path);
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
	memcpy(s_character.models[NATIVE_CHARACTER_MODEL_HI], path, strlen(path) + 1);
	strcpy(s_retailModel.name, "papu");
	struct Model *previewModels[] = {&s_retailModel, NULL};
	struct Level menu = {.ptrModelsPtrArray = previewModels};
	tracker.level1 = &menu;
	s_freeBytes = 0;
	struct Model *preview = LOAD_GetCharacterPreviewModel(0, PAPU_PAPU, "fixture");
	CTR_TEST_CHECK(preview != NULL && preview != &s_retailModel,
	               "a preview uses the same custom reader without the menu's pack");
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
	CTR_TEST_CHECK(sdata->customDriverModels[0].model == NULL && sdata->customDriverModels[0].identity[0] == '\0' &&
	               s_characterPreviews[0].model == NULL && s_characterPreviews[0].identity[0] == '\0',
	               "the model owner resets both cache contexts and their identities");
	CTR_TEST_CHECK(strcmp(sdata->customCharacters[0].identity, "fixture") == 0 && sdata->customCharacters[0].baseID == PAPU_PAPU &&
	               strcmp(sdata->customCharacters[0].modelPaths[NATIVE_CHARACTER_MODEL_HI], path) == 0,
	               "level cache teardown preserves the selected character snapshot");
	TestModelDetails(path);
	TestSharedModelDetail(path);
	TestModelCandidates(path);
	TestAnimationTransfer();
	TestModelFootprint();
	TestMultiplayerModels(path, &tracker);

	WriteModel(path, false);
	s_freeBytes = 4096;
	int allocations = s_allocations;
	CTR_TEST_CHECK(LOAD_ReadCustomCharacterModel(path, 1024) == NULL && s_allocations == allocations, "invalid models are rejected before committing arena memory");
	CTR_TEST_CHECK(s_warnings == 5, "each rejected model emits one fallback warning");
	CtrTestScratch_Remove("test-character-load", "model.ctr");
	return CtrTest_Summary();
}
