#include <common.h>
#include <custom-characters/character_resources.h>
#include <platform/custom-characters/native_character_model.h>
#include <platform/native_external_file.h>
#include <platform/native_log.h>
#include <game/custom-characters/character_policy.h>
#include <limits.h>
#include <game/LOAD/LOAD_CharacterDetail.h>

void LOAD_ResetCharacterModelCache(void)
{
	memset(sdata->customDriverModels, 0, sizeof(sdata->customDriverModels));
	memset(sdata->customPreviewModels, 0, sizeof(sdata->customPreviewModels));
}

// Reads a validated model envelope into host memory. maxBytes bounds the file size.
static void *LOAD_ReadCustomCharacterFile(const char *path, size_t maxBytes, size_t *size)
{
	struct NativeExternalFile *file = NativeExternalFile_Open(path);
	if (file == NULL)
	{
		Platform_LogWarn("[Custom Characters] Cannot open %s; using the retail base\n", path);
		return NULL;
	}
	size_t capacity = NativeExternalFile_SectorBytes(file);
	*size = NativeExternalFile_Size(file);
	void *bytes = NULL;
	if (MEMPACK_ALIGN_SIZE(*size) > maxBytes)
	{
		Platform_LogWarn("[Custom Characters] Not enough memory for %s; using the retail base\n", path);
	}
	else
	{
		bytes = malloc(capacity);
		if (bytes != NULL && !NativeCharacterModel_Read(file, bytes, capacity))
		{
			free(bytes);
			bytes = NULL;
		}
		if (bytes == NULL) { Platform_LogWarn("[Custom Characters] Cannot load %s; using the retail base\n", path); }
	}
	NativeExternalFile_Close(file);
	return bytes;
}

// Resolves the model's internal offsets in place.
static struct Model *LOAD_RelocateCustomCharacterModel(char *buffer)
{
	char *payload = buffer + sizeof(u32);
	struct DramPointerMap *map = (struct DramPointerMap *)(payload + *(u32 *)buffer);
	LOAD_RunPtrMap(payload, (int *)DRAM_GETOFFSETS(map), map->numBytes / sizeof(u32));
	return (struct Model *)payload;
}

// Copies a validated model file into the current pack, leaving reservedBytes free.
static char *LOAD_ReadCustomCharacterBuffer(const char *path, int reservedBytes, const char *label)
{
	int freeBytes = MEMPACK_GetFreeBytes();
	size_t available = reservedBytes < 0 || freeBytes < reservedBytes ? 0 : (size_t)(freeBytes - reservedBytes);
	size_t size;
	void *temporary = LOAD_ReadCustomCharacterFile(path, available, &size);
	if (temporary == NULL) { return NULL; }
	char *buffer = MEMPACK_AllocMem((int)size, (char *)label);
	memcpy(buffer, temporary, size);
	free(temporary);
	return buffer;
}

static struct Model *LOAD_ReadCustomCharacterModel(const char *path, int reservedBytes)
{
	char *buffer = LOAD_ReadCustomCharacterBuffer(path, reservedBytes, "custom player model");
	return buffer != NULL ? LOAD_RelocateCustomCharacterModel(buffer) : NULL;
}

// Replaces a racer model's animations with the middle frame of its driving
// animation, the straight pose racing shows, so cutscene scripts cannot play them.
static void LOAD_FreezeCharacterModel(struct Model *model)
{
	enum { CHARACTER_DRIVE_ANIM = 0, CHARACTER_ANIM_FRAME_COUNT_MASK = 0x7fff };
	for (int i = 0; i < model->numHeaders; i++)
	{
		struct ModelHeader *header = &model->headers[i];
		if (header->numAnimations <= CHARACTER_DRIVE_ANIM || header->ptrAnimations == NULL) { continue; }
		struct ModelAnim *drive = header->ptrAnimations[CHARACTER_DRIVE_ANIM];
		if (drive == NULL || (drive->numFrames & CHARACTER_ANIM_FRAME_COUNT_MASK) == 0) { continue; }
		int frame = (drive->numFrames & CHARACTER_ANIM_FRAME_COUNT_MASK) >> 1;
		// Interpolated animations store every other frame.
		if ((s16)drive->numFrames < 0) { frame >>= 1; }
		header->ptrFrameData = (struct ModelFrame *)((u8 *)drive + sizeof(*drive) + frame * (u16)drive->frameSize);
		header->unk3 = (u32)(uintptr_t)drive->ptrDeltaArray;
		header->numAnimations = 0;
		header->ptrAnimations = NULL;
	}
}

void *LOAD_ReadCustomPodiumModel(const char *path, int modelID, bool racer, int reservedBytes)
{
	char *buffer = path != NULL ? LOAD_ReadCustomCharacterBuffer(path, reservedBytes, "custom podium model") : NULL;
	if (buffer == NULL) { return NULL; }
	struct Model *model = LOAD_RelocateCustomCharacterModel(buffer);
	model->id = (s16)modelID;
	if (racer) { LOAD_FreezeCharacterModel(model); }
	return buffer;
}

enum CharacterModelContext
{
	CHARACTER_MODEL_DRIVER,
	CHARACTER_MODEL_PREVIEW,
};

struct CharacterModelRequest
{
	int baseID;
	const char *identity;
	const char *modelPath;
	int detail;
	enum CharacterModelContext context;
};

extern unsigned char oxideModel[];

static struct Model *LOAD_GetOxidePreview(void)
{
	static bool initialized;
	struct Model *model = (struct Model *)&oxideModel[sizeof(u32)];
	if (!initialized)
	{
		u32 mapOffset;
		u32 pointerBytes;
		memcpy(&mapOffset, oxideModel, sizeof(mapOffset));
		u8 *map = (u8 *)model + mapOffset;
		memcpy(&pointerBytes, map, sizeof(pointerBytes));
		LOAD_RunPtrMap((char *)model, (int *)(map + sizeof(pointerBytes)), pointerBytes / sizeof(u32));
		initialized = true;
	}
	return model;
}

static struct Model *LOAD_FindCharacterModel(struct Model **models, const char *name)
{
	if (models != NULL)
	{
		for (; *models != NULL; models++)
		{
			if (strncmp((*models)->name, name, sizeof((*models)->name)) == 0) { return *models; }
		}
	}
	return NULL;
}

struct Model *LOAD_GetRetailCharacterModel(const char *name)
{
	for (size_t i = 0; i < len(data.driverModelExtras); i++)
	{
		struct Model *model = data.driverModelExtras[i].model;
		if (model != NULL && strncmp(model->name, name, sizeof(model->name)) == 0) { return model; }
	}
	struct Model *model = LOAD_FindCharacterModel((struct Model **)sdata->PLYROBJECTLIST, name);
	return model != NULL ? model : LOAD_GetExtraCharacterModelByName((char *)name);
}

static struct Model *LOAD_GetRetailPreviewModel(int baseID)
{
	const char *name = GAME_CHARACTER_METADATA[baseID].name_Debug;
	struct Level *level = sdata->gGT->level1;
	struct Model *model = LOAD_FindCharacterModel(level != NULL ? level->ptrModelsPtrArray : NULL, name);
	return model == NULL && baseID == NITROS_OXIDE ? LOAD_GetOxidePreview() : model;
}

static const char *LOAD_GetCustomModelPath(const struct CharacterModelRequest *request)
{
	if (request->identity == NULL || request->identity[0] == '\0') { return NULL; }
	if (request->context == CHARACTER_MODEL_DRIVER)
	{
		return request->modelPath != NULL && request->modelPath[0] != '\0' ? request->modelPath : NULL;
	}
	return NativeCharacterLibrary_ModelPath(NativeCharacterLibrary_Find(request->identity), NATIVE_CHARACTER_MODEL_HI);
}

static struct Model *LOAD_ResolveCharacterModel(const struct CharacterModelRequest *request, bool load, int reservedBytes)
{
	if (request->baseID < 0 || request->baseID >= GAME_CHARACTER_COUNT) { return NULL; }
	const char *path = LOAD_GetCustomModelPath(request);
	if (path != NULL)
	{
		bool preview = request->context == CHARACTER_MODEL_PREVIEW;
		struct CustomCharacterModelCache *caches = preview ? sdata->customPreviewModels : sdata->customDriverModels;
		int count = preview ? (int)len(sdata->customPreviewModels) : (int)len(sdata->customDriverModels);
		struct CustomCharacterModelCache *cached = NULL;
		for (int index = 0; index < count; index++)
		{
			if (caches[index].detail == request->detail && strcmp(caches[index].identity, request->identity) == 0)
			{
				cached = &caches[index];
				break;
			}
			if (cached == NULL && caches[index].identity[0] == '\0') { cached = &caches[index]; }
		}
		if (cached != NULL && load && !cached->attempted)
		{
			memcpy(cached->identity, request->identity, strlen(request->identity) + 1);
			cached->attempted = true;
			cached->detail = request->detail;
			cached->model = LOAD_ReadCustomCharacterModel(path, reservedBytes);
		}
		if (cached != NULL && strcmp(cached->identity, request->identity) == 0 && cached->model != NULL) { return cached->model; }
	}
	return request->context == CHARACTER_MODEL_PREVIEW ? LOAD_GetRetailPreviewModel(request->baseID) :
	       LOAD_GetRetailCharacterModel(GAME_CHARACTER_METADATA[request->baseID].name_Debug);
}

static struct CharacterModelRequest LOAD_DriverModelRequest(int driverID, int baseID)
{
	bool menu = (sdata->gGT->gameMode1 & MAIN_MENU) != 0;
	bool custom = !menu && CustomCharacter_IsSelected(driverID) && baseID == sdata->customCharacters[driverID].baseID;
	int detail = LOAD_CharacterModelDetail(driverID, sdata->levelLOD);
	return (struct CharacterModelRequest){
		.baseID = baseID, .context = CHARACTER_MODEL_DRIVER,
		.identity = custom ? sdata->customCharacters[driverID].identity : NULL,
		.modelPath = custom ? sdata->customCharacters[driverID].modelPaths[detail] : NULL,
		.detail = detail,
	};
}

struct Model *LOAD_GetDriverModel(int driverID, int baseID)
{
	struct CharacterModelRequest request = LOAD_DriverModelRequest(driverID, baseID);
	// Spawning only resolves prepared assets; it never allocates from the race pools' bookmark.
	return LOAD_ResolveCharacterModel(&request, false, 0);
}

struct Model *LOAD_GetCharacterPreviewModel(int driverID, int baseID, const char *identity)
{
	if (driverID < 0 || driverID >= (int)len(sdata->gGT->pushBuffer))
	{
		return NULL;
	}
	const struct CharacterModelRequest request = {
		.baseID = baseID, .identity = identity, .context = CHARACTER_MODEL_PREVIEW,
	};
	return LOAD_ResolveCharacterModel(&request, true, 0);
}

// One candidate at a time for content management. It lives in host memory, not
// in the menu's MEMPACK, so browsing any number of candidates cannot exhaust it.
static struct
{
	char path[NATIVE_CHARACTER_PATH_BYTES];
	void *buffer;
	struct Model *model;
} s_characterModelCandidate;

enum { LOAD_CHARACTER_MODEL_CANDIDATE_MAX_BYTES = 1024 * 1024 };

void LOAD_ReleaseCharacterModelCandidate(void)
{
	free(s_characterModelCandidate.buffer);
	memset(&s_characterModelCandidate, 0, sizeof(s_characterModelCandidate));
}

struct Model *LOAD_GetCharacterModelCandidate(int baseID, const char *modelPath)
{
	if (baseID < 0 || baseID >= GAME_CHARACTER_COUNT) { return NULL; }
	if (modelPath == NULL || modelPath[0] == '\0') { return LOAD_GetRetailPreviewModel(baseID); }
	if (strcmp(s_characterModelCandidate.path, modelPath) != 0)
	{
		LOAD_ReleaseCharacterModelCandidate();
		snprintf(s_characterModelCandidate.path, sizeof(s_characterModelCandidate.path), "%s", modelPath);
		size_t size;
		s_characterModelCandidate.buffer = LOAD_ReadCustomCharacterFile(modelPath, LOAD_CHARACTER_MODEL_CANDIDATE_MAX_BYTES, &size);
		if (s_characterModelCandidate.buffer != NULL)
		{
			s_characterModelCandidate.model = LOAD_RelocateCustomCharacterModel(s_characterModelCandidate.buffer);
		}
	}
	return s_characterModelCandidate.model != NULL ? s_characterModelCandidate.model : LOAD_GetRetailPreviewModel(baseID);
}

static int LOAD_CharacterModelMemoryReserve(struct BigHeader *bigfile)
{
	if ((sdata->gGT->gameMode1 & ADVENTURE_ARENA) == 0)
	{
		return MainInit_GetPlayerModelMemoryReserve(sdata->gGT);
	}
	// Hub pools already exist. Models stay in the main pack, outside the two
	// reusable hub packs, leaving enough scratch for any hub's pointer table.
	if (bigfile == NULL) { return MEMPACK_GetFreeBytes(); }
	int patchBytes = 0;
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		int bytes = LOAD_GetBigfileEntryBytes(bigfile, LOAD_GetBigfileIndex(GEM_STONE_VALLEY + hub, LOAD_LEVEL_LOD_1P, LVI_PTR));
		if (bytes < 0) { return MEMPACK_GetFreeBytes(); }
		if (bytes > patchBytes) { patchBytes = bytes; }
	}
	if (patchBytes > INT_MAX - LOAD_ADV_ARENA_FIRST_PACK_BYTES - LOAD_ADV_ARENA_SECOND_PACK_BYTES)
	{
		return MEMPACK_GetFreeBytes();
	}
	return LOAD_ADV_ARENA_FIRST_PACK_BYTES + LOAD_ADV_ARENA_SECOND_PACK_BYTES + patchBytes;
}

void LOAD_FinalizeCharacterModels(struct BigHeader *bigfile)
{
	struct GameTracker *gGT = sdata->gGT;
	if ((gGT->gameMode1 & MAIN_MENU) == 0) { LOAD_FinalizeCharacterIcons(); }
	int reservedBytes = LOAD_CharacterModelMemoryReserve(bigfile);
	for (int driverID = 0; driverID < (int)len(sdata->customCharacters); driverID++)
	{
		struct CharacterModelRequest request = LOAD_DriverModelRequest(driverID, data.characterIDs[driverID]);
		LOAD_ResolveCharacterModel(&request, true, reservedBytes);
	}
}
