#include <common.h>
#include <custom-characters/character_resources.h>
#include <platform/custom-characters/native_character_model.h>
#include <platform/custom-characters/native_character_textures.h>
#include <platform/native_external_file.h>
#include <platform/native_log.h>
#include <platform/native_memory.h>
#include <platform/native_task.h>
#if defined(CTR_INTERNAL)
#include <platform/native_replay_scheduler.h>
#endif
#include <game/custom-characters/character_policy.h>
#include <game/LOAD/LOAD_CharacterDetail.h>
#include "LOAD_CharacterAnimations.c"
#include "../LOAD_ModelFootprint.c"

// Largest model file the game reads: previews, candidates and drivers.
enum { LOAD_CHARACTER_MODEL_HOST_MAX_BYTES = 1024 * 1024 };

// Custom previews live in host memory, so browsing any number of characters cannot
// exhaust the menu's pack. Every viewport requests its current preview each frame,
// so with more entries than viewports the least recently used one is never shown.
enum { LOAD_CHARACTER_PREVIEW_CACHE_COUNT = 2 * len(((struct GameTracker *)0)->pushBuffer) };

struct LOAD_CharacterPreview
{
	char identity[NATIVE_CHARACTER_TEXT_BYTES];
	char path[NATIVE_CHARACTER_PATH_BYTES];
	bool textures;
	void *buffer;
	// NULL when the model could not be loaded: the retail base is shown instead.
	struct Model *model;
	u32 lastUse;
};

static struct LOAD_CharacterPreview s_characterPreviews[LOAD_CHARACTER_PREVIEW_CACHE_COUNT];
static u32 s_characterPreviewClock;

static void LOAD_ReleaseCharacterPreview(struct LOAD_CharacterPreview *preview)
{
	if (preview->textures) { NativeCharacterTextures_Release(preview->path); }
	free(preview->buffer);
	memset(preview, 0, sizeof(*preview));
}

// The rebuild of one model's animations. It touches only its own memory, so it can
// run beside the game.
struct CharacterAnimationJob
{
	struct Model *model;
	struct Model *retail;
	void *retailFile;
	const unsigned char *choices;
	void *destination;
	struct NativeTask *task;
	bool built;
};

static struct CharacterAnimationJob s_animationJobs[len(((struct sData *)0)->customDriverModels)];
static int s_animationJobCount;
static bool s_deferAnimations;

static void LOAD_RunAnimationJob(void *context)
{
	struct CharacterAnimationJob *job = context;
	job->built = LOAD_BuildCharacterAnimations(job->model, job->retail, job->choices, job->destination);
}

static void LOAD_CompleteAnimationJob(const struct CharacterAnimationJob *job)
{
	if (!job->built)
	{
		Platform_LogWarn("[Custom Characters] Cannot build the animations of %.16s; keeping its own\n", job->model->name);
	}
	free(job->retailFile);
}

void LOAD_ResetCharacterModelCache(void)
{
	LOAD_FinishCharacterModelBuilds();
	NativeCharacterTextures_Reset();
	memset(sdata->customDriverModels, 0, sizeof(sdata->customDriverModels));
	LOAD_ResetModelFootprints();
	for (size_t index = 0; index < len(s_characterPreviews); index++)
	{
		LOAD_ReleaseCharacterPreview(&s_characterPreviews[index]);
	}
	s_characterPreviewClock = 0;
}

// Reads a validated model envelope into host memory and gives it its textures, which a
// caller that sets *textures must release with the path. maxBytes bounds the file size.
static void *LOAD_ReadCustomCharacterFile(const char *path, size_t maxBytes, size_t *size, bool *textures)
{
	if (textures != NULL) { *textures = false; }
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
		enum NativeCharacterTexturesBind bound = bytes != NULL ?
		    NativeCharacterTextures_Bind(path, bytes, *size, LOAD_UploadTexels) : NATIVE_CHARACTER_TEXTURES_NONE;
		if (bound == NATIVE_CHARACTER_TEXTURES_FAILED)
		{
			free(bytes);
			bytes = NULL;
		}
		else if (textures != NULL) { *textures = bound == NATIVE_CHARACTER_TEXTURES_BOUND; }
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

// Driver models live in the host model arena, so a full grid cannot exhaust MEMPACK.
static struct Model *LOAD_ReadCustomDriverModel(const char *path)
{
	size_t size;
	void *temporary = LOAD_ReadCustomCharacterFile(path, LOAD_CHARACTER_MODEL_HOST_MAX_BYTES, &size, NULL);
	if (temporary == NULL) { return NULL; }
	char *buffer = Platform_ModelArenaAlloc((int)size);
	if (buffer != NULL)
	{
		memcpy(buffer, temporary, size);
	}
	else
	{
		Platform_LogWarn("[Custom Characters] Not enough memory for %s; using the retail base\n", path);
	}
	free(temporary);
	return buffer != NULL ? LOAD_RelocateCustomCharacterModel(buffer) : NULL;
}

// Replaces a racer model's animations with its straight pose, so cutscene scripts cannot play them.
static void LOAD_FreezeCharacterModel(struct Model *model)
{
	for (int i = 0; i < model->numHeaders; i++)
	{
		struct ModelHeader *header = &model->headers[i];
		if (CharacterAnim_Get(header, NATIVE_CHARACTER_ANIMATION_TURN) == NULL) { continue; }
		const u32 *deltas;
		header->ptrFrameData = CharacterAnim_RestFrame(header, &deltas);
		header->unk3 = (u32)(uintptr_t)deltas;
		header->numAnimations = 0;
		header->ptrAnimations = NULL;
	}
}

// Host copy of the base's retail racer model for a detail, read synchronously from the
// bigfile; NULL when it cannot be read. *model points into the returned buffer.
static void *LOAD_ReadRetailCharacterModel(int baseID, int detail, struct Model **model)
{
	static const int files[NATIVE_CHARACTER_RACER_DETAILS] = {BI_RACERMODELHI, BI_RACERMODELMED, BI_RACERMODELLOW};
	struct BigHeader *bigfile = sdata->ptrBigfile1;
	int index = detail >= 0 && detail < NATIVE_CHARACTER_RACER_DETAILS ? files[detail] + baseID : -1;
	int bytes = bigfile != NULL && index >= 0 ? LOAD_GetBigfileEntryBytes(bigfile, index) : -1;
	char *buffer = bytes > 0 ? malloc((size_t)bytes) : NULL;
	u32 size = 0;
	if (buffer == NULL || LOAD_ReadFile_ex(bigfile, LT_GETADDR, index, buffer, &size, NULL) == NULL ||
	    !NativeCharacterModel_Validate(buffer, size))
	{
		free(buffer);
		return NULL;
	}
	*model = LOAD_RelocateCustomCharacterModel(buffer);
	return buffer;
}

// Rebuilds a loaded model's animations as chosen. Memory comes from the character
// arena, or from the host when host is set; the host block is returned for its owner
// to free. A model that cannot be rebuilt keeps its own animations.
static void *LOAD_AnimateCharacterModel(struct Model *model, int baseID, int detail, const unsigned char *choices,
                                        bool host)
{
	if (model == NULL || choices == NULL) { return NULL; }
	struct CharacterAnimationJob job = {.model = model, .choices = choices};
	job.retailFile = LOAD_CharacterAnimationsUseFallback(choices) ? LOAD_ReadRetailCharacterModel(baseID, detail, &job.retail) : NULL;
	int bytes = LOAD_CharacterAnimationBytes(model, job.retail, choices);
	if (bytes > 0)
	{
		job.destination = host ? malloc((size_t)bytes) : Platform_ModelArenaAlloc(bytes);
	}
	if (job.destination == NULL)
	{
		job.built = bytes <= 0;
		LOAD_CompleteAnimationJob(&job);
		return NULL;
	}
	if (s_deferAnimations && !host && s_animationJobCount < (int)len(s_animationJobs))
	{
		struct CharacterAnimationJob *deferred = &s_animationJobs[s_animationJobCount++];
		*deferred = job;
		deferred->task = NativeTask_Start(LOAD_RunAnimationJob, deferred);
		return NULL;
	}
	LOAD_RunAnimationJob(&job);
	LOAD_CompleteAnimationJob(&job);
	return host ? job.destination : NULL;
}

// Podium models share the driver arena, so the podium's retail files keep all of their pack.
// The result points at the file start, like a retail file loaded by address.
void *LOAD_ReadCustomPodiumModel(const char *path, int modelID, bool racer)
{
	struct Model *model = path != NULL ? LOAD_ReadCustomDriverModel(path) : NULL;
	if (model == NULL) { return NULL; }
	model->id = (s16)modelID;
	if (racer) { LOAD_FreezeCharacterModel(model); }
	return (char *)model - sizeof(u32);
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
	const unsigned char *animations;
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

// The request's own model from its cache, loading it once when load is set; NULL
// when it has none or it could not be loaded.
static struct Model *LOAD_ResolveCustomCharacterModel(const struct CharacterModelRequest *request, bool load)
{
	const char *path = LOAD_GetCustomModelPath(request);
	if (path == NULL) { return NULL; }
	struct CustomCharacterModelCache *caches = sdata->customDriverModels;
	int count = (int)len(sdata->customDriverModels);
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
		cached->model = LOAD_ReadCustomDriverModel(path);
		LOAD_AnimateCharacterModel(cached->model, request->baseID, request->detail, request->animations, false);
	}
	return cached != NULL && strcmp(cached->identity, request->identity) == 0 ? cached->model : NULL;
}

static struct Model *LOAD_ResolveCharacterModel(const struct CharacterModelRequest *request, bool load)
{
	if (request->baseID < 0 || request->baseID >= GAME_CHARACTER_COUNT) { return NULL; }
	struct Model *model = LOAD_ResolveCustomCharacterModel(request, load);
	return model != NULL ? model : LOAD_GetRetailCharacterModel(GAME_CHARACTER_METADATA[request->baseID].name_Debug);
}

static struct CharacterModelRequest LOAD_SelectionModelRequest(const struct CustomCharacterSelection *selection, int detail)
{
	return (struct CharacterModelRequest){
		.baseID = selection->baseID, .context = CHARACTER_MODEL_DRIVER, .identity = selection->identity,
		.modelPath = selection->modelPaths[detail], .animations = selection->animations, .detail = detail,
	};
}

static struct CharacterModelRequest LOAD_DriverModelRequest(int driverID, int baseID)
{
	bool menu = (sdata->gGT->gameMode1 & MAIN_MENU) != 0;
	bool custom = !menu && CustomCharacter_IsSelected(driverID) && baseID == sdata->customCharacters[driverID].baseID;
	int detail = LOAD_CharacterModelDetail(driverID, sdata->levelLOD);
	if (custom) { return LOAD_SelectionModelRequest(&sdata->customCharacters[driverID], detail); }
	return (struct CharacterModelRequest){.baseID = baseID, .context = CHARACTER_MODEL_DRIVER, .detail = detail};
}

struct Model *LOAD_GetDriverModel(int driverID, int baseID)
{
	struct CharacterModelRequest request = LOAD_DriverModelRequest(driverID, baseID);
	// Spawning only resolves prepared assets; it never allocates.
	return LOAD_ResolveCharacterModel(&request, false);
}

// One read attempt per cached identity; a failure is remembered as a NULL model.
static struct LOAD_CharacterPreview *LOAD_LoadCharacterPreview(const struct CharacterModelRequest *request, const char *path)
{
	struct LOAD_CharacterPreview *slot = &s_characterPreviews[0];
	for (size_t index = 1; index < len(s_characterPreviews) && slot->identity[0] != '\0'; index++)
	{
		struct LOAD_CharacterPreview *candidate = &s_characterPreviews[index];
		if (candidate->identity[0] == '\0' || candidate->lastUse < slot->lastUse) { slot = candidate; }
	}
	LOAD_ReleaseCharacterPreview(slot);
	snprintf(slot->identity, sizeof(slot->identity), "%s", request->identity);
	size_t size;
	// Previews hold the rest pose, which rebuilt animations leave unchanged.
	snprintf(slot->path, sizeof(slot->path), "%s", path);
	slot->buffer = LOAD_ReadCustomCharacterFile(path, LOAD_CHARACTER_MODEL_HOST_MAX_BYTES, &size, &slot->textures);
	if (slot->buffer != NULL) { slot->model = LOAD_RelocateCustomCharacterModel(slot->buffer); }
	return slot;
}

static struct Model *LOAD_GetCustomPreviewModel(const struct CharacterModelRequest *request)
{
	const char *path = LOAD_GetCustomModelPath(request);
	if (path == NULL) { return NULL; }
	struct LOAD_CharacterPreview *preview = NULL;
	for (size_t index = 0; index < len(s_characterPreviews) && preview == NULL; index++)
	{
		if (strcmp(s_characterPreviews[index].identity, request->identity) == 0) { preview = &s_characterPreviews[index]; }
	}
	if (preview == NULL) { preview = LOAD_LoadCharacterPreview(request, path); }
	preview->lastUse = ++s_characterPreviewClock;
	return preview->model;
}

struct Model *LOAD_GetCharacterPreviewModel(int driverID, int baseID, const char *identity)
{
	if (driverID < 0 || driverID >= (int)len(sdata->gGT->pushBuffer))
	{
		return NULL;
	}
	if (baseID < 0 || baseID >= GAME_CHARACTER_COUNT) { return NULL; }
	const struct CharacterModelRequest request = {
		.baseID = baseID, .identity = identity, .context = CHARACTER_MODEL_PREVIEW,
	};
	struct Model *model = LOAD_GetCustomPreviewModel(&request);
	return model != NULL ? model : LOAD_GetRetailPreviewModel(baseID);
}

// One candidate at a time for content management. It lives in host memory, not
// in the menu's MEMPACK, so browsing any number of candidates cannot exhaust it.
static struct
{
	char path[NATIVE_CHARACTER_PATH_BYTES];
	int baseID;
	unsigned char animations[NATIVE_CHARACTER_ANIMATIONS];
	bool animated;
	bool textures;
	void *buffer;
	void *animationBuffer;
	struct Model *model;
} s_characterModelCandidate;


void LOAD_ReleaseCharacterModelCandidate(void)
{
	if (s_characterModelCandidate.textures) { NativeCharacterTextures_Release(s_characterModelCandidate.path); }
	free(s_characterModelCandidate.buffer);
	free(s_characterModelCandidate.animationBuffer);
	memset(&s_characterModelCandidate, 0, sizeof(s_characterModelCandidate));
}

// The candidate is reloaded when its file, base or animation choices change.
static bool LOAD_CharacterModelCandidateMatches(int baseID, const char *modelPath, const unsigned char *animations)
{
	bool animated = animations != NULL;
	return strcmp(s_characterModelCandidate.path, modelPath) == 0 && s_characterModelCandidate.animated == animated &&
	       (!animated || (s_characterModelCandidate.baseID == baseID &&
	                      memcmp(s_characterModelCandidate.animations, animations, sizeof(s_characterModelCandidate.animations)) == 0));
}

struct Model *LOAD_GetCharacterModelCandidate(int baseID, const char *modelPath, const unsigned char *animations)
{
	if (baseID < 0 || baseID >= GAME_CHARACTER_COUNT) { return NULL; }
	if (modelPath == NULL || modelPath[0] == '\0') { return LOAD_GetRetailPreviewModel(baseID); }
	if (!LOAD_CharacterModelCandidateMatches(baseID, modelPath, animations))
	{
		LOAD_ReleaseCharacterModelCandidate();
		snprintf(s_characterModelCandidate.path, sizeof(s_characterModelCandidate.path), "%s", modelPath);
		s_characterModelCandidate.baseID = baseID;
		s_characterModelCandidate.animated = animations != NULL;
		if (animations != NULL) { memcpy(s_characterModelCandidate.animations, animations, sizeof(s_characterModelCandidate.animations)); }
		size_t size;
		s_characterModelCandidate.buffer = LOAD_ReadCustomCharacterFile(modelPath, LOAD_CHARACTER_MODEL_HOST_MAX_BYTES, &size,
		                                                                &s_characterModelCandidate.textures);
		if (s_characterModelCandidate.buffer != NULL)
		{
			s_characterModelCandidate.model = LOAD_RelocateCustomCharacterModel(s_characterModelCandidate.buffer);
			s_characterModelCandidate.animationBuffer = LOAD_AnimateCharacterModel(s_characterModelCandidate.model, baseID,
			    NATIVE_CHARACTER_MODEL_HI, animations, true);
		}
	}
	return s_characterModelCandidate.model != NULL ? s_characterModelCandidate.model : LOAD_GetRetailPreviewModel(baseID);
}

void LOAD_PrepareCustomCharacterModel(const struct CustomCharacterSelection *selection, int detail)
{
	const struct CharacterModelRequest request = LOAD_SelectionModelRequest(selection, detail);
	LOAD_ResolveCustomCharacterModel(&request, true);
}

struct Model *LOAD_GetCustomCharacterModel(const struct CustomCharacterSelection *selection, int detail)
{
	const struct CharacterModelRequest request = LOAD_SelectionModelRequest(selection, detail);
	return LOAD_ResolveCustomCharacterModel(&request, false);
}

void LOAD_StartCharacterModelBuilds(void)
{
	s_deferAnimations = true;
#if defined(CTR_INTERNAL)
	// Replays count loading frames, which must not depend on the host's speed.
	s_deferAnimations = !NativeReplayScheduler_IsCapturing();
#endif
	for (int driverID = 0; driverID < (int)len(sdata->customCharacters); driverID++)
	{
		struct CharacterModelRequest request = LOAD_DriverModelRequest(driverID, data.characterIDs[driverID]);
		LOAD_ResolveCharacterModel(&request, true);
	}
	s_deferAnimations = false;
}

bool LOAD_CharacterModelBuildsRunning(void)
{
	for (int index = 0; index < s_animationJobCount; index++)
	{
		if (!NativeTask_IsDone(s_animationJobs[index].task)) { return true; }
	}
	return false;
}

void LOAD_FinishCharacterModelBuilds(void)
{
	for (int index = 0; index < s_animationJobCount; index++)
	{
		NativeTask_Finish(s_animationJobs[index].task);
		LOAD_CompleteAnimationJob(&s_animationJobs[index]);
	}
	s_animationJobCount = 0;
}

void LOAD_FinalizeCharacterModels(void)
{
	struct GameTracker *gGT = sdata->gGT;
	if ((gGT->gameMode1 & MAIN_MENU) == 0) { LOAD_FinalizeCharacterIcons(); }
	for (int driverID = 0; driverID < (int)len(sdata->customCharacters); driverID++)
	{
		struct CharacterModelRequest request = LOAD_DriverModelRequest(driverID, data.characterIDs[driverID]);
		LOAD_ResolveCharacterModel(&request, true);
	}
}
