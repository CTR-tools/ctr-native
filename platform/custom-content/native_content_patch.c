#include <platform/custom-content/native_content_patch.h>
#include <platform/custom-tracks/native_track_import.h>
#include <platform/custom-tracks/native_track_library.h>
#include <platform/custom-tracks/native_track_validate.h>
#include <platform/native_external_file.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include <platform/custom-characters/native_character_import.h>
#include <platform/custom-characters/native_character_model.h>

#include "native_patch_disc.c"
#include "../custom-tracks/native_track_patch_audio.c"

enum { PATCH_PATH_BYTES = 1024, PATCH_NAME_BYTES = 200, PATCH_TRACK_COUNT = 18, PATCH_TRACK_LIMIT = 64,
       PATCH_TRACK_GROUPS = 25, PATCH_FILES_PER_GROUP = 8 };
enum { PATCH_AUTHOR_BYTES = 256, PATCH_AUTHOR_FILE_LIMIT = 16 * 1024 * 1024 };

#include "native_patch_extract.c"
#include "../custom-characters/native_character_patch_voices.c"
#include "../custom-tracks/native_track_patch.c"


struct TrackPatchJob
{
	bool installedTracks;
	SDL_Thread *thread;
	SDL_AtomicInt done, cancel, stage;
	int succeeded;
	int review, reviewReady;
	int musicGenerated, musicSkipped, resultCount;
	struct NativeTrackRegistry *replacement;
	char assets[PATCH_PATH_BYTES], patch[PATCH_PATH_BYTES], name[PATCH_NAME_BYTES];
	char work[PATCH_PATH_BYTES];
	enum ExpandedLngString result;
	/* A failed track search that left the character search to complete. */
	enum ExpandedLngString trackError;
	struct TrackPatchSelection tracks;
	NativeCharacterRetailLookup retail;
	struct NativeCharacterImport *characters;
	size_t characterCount;
};

static struct TrackPatchJob s_trackPatchJob;

size_t NativeContentPatch_CharacterCount(void)
{
	return s_trackPatchJob.thread == NULL && s_trackPatchJob.reviewReady ? NativeCharacterImport_Count(s_trackPatchJob.characters) : 0;
}

size_t NativeContentPatch_IncludedCharacterCount(void)
{
	return NativeContentPatch_CharacterCount() != 0 ? NativeCharacterImport_IncludedCount(s_trackPatchJob.characters) : 0;
}

const struct NativeCharacterImportCandidate *NativeContentPatch_Character(size_t index)
{
	return index < NativeContentPatch_CharacterCount() ? NativeCharacterImport_Get(s_trackPatchJob.characters, index) : NULL;
}

int NativeContentPatch_UpdateCharacter(size_t index, const struct NativeCharacterImportFields *fields, bool included)
{
	return index < NativeContentPatch_CharacterCount() &&
	       NativeCharacterImport_Update(s_trackPatchJob.characters, index, fields, included);
}

int NativeContentPatch_SetCharacterModel(size_t index, int detail, const char *relativePath)
{
	return index < NativeContentPatch_CharacterCount() && NativeCharacterImport_SetModel(s_trackPatchJob.characters, index, detail, relativePath);
}

int NativeContentPatch_SetCharacterAnimation(size_t index, int animation, int source)
{
	return index < NativeContentPatch_CharacterCount() &&
	       NativeCharacterImport_SetAnimation(s_trackPatchJob.characters, index, animation, source);
}

int NativeContentPatch_SetCharacterVoices(size_t index, int source, bool muteMissing)
{
	return index < NativeContentPatch_CharacterCount() &&
	       NativeCharacterImport_SetVoices(s_trackPatchJob.characters, index, source, muteMissing);
}

static enum ExpandedLngString ContentPatch_Install(struct TrackPatchJob *job, const char *prepared, const char *library)
{
	int selectedTracks = 0;
	size_t selectedCharacters = NativeCharacterImport_IncludedCount(job->characters);
	if (job->resultCount != 0)
	{
		struct NativeTrackRegistry *tracks = NativeTrackLibrary_Scan(prepared, NULL);
		if (tracks == NULL) { return LNG_EXPANDED_PATCH_READ_PREPARED_FAILED; }
		for (size_t i = 0; i < NativeTrackRegistry_Count(tracks); i++)
		{
			const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(tracks, NATIVE_TRACK_CUSTOM_ID_BASE + (int)i);
			if (track != NULL && TrackPatch_Included(&job->tracks, track->identity)) { selectedTracks++; }
		}
		NativeTrackRegistry_Destroy(tracks);
	}
	if (selectedTracks == 0 && selectedCharacters == 0) { return LNG_EXPANDED_PATCH_NONE_SELECTED; }
	enum ExpandedLngString error = selectedCharacters != 0 ? NativeCharacterImport_Preflight(job->characters, job->assets) : LNG_TRACK_RESULT_OK;
	if (error == LNG_TRACK_RESULT_OK && selectedCharacters != 0) { error = NativeCharacterImport_Publish(job->characters, &job->cancel); }
	if (error == LNG_TRACK_RESULT_OK && selectedTracks != 0) { error = TrackPatch_InstallPrepared(&job->tracks, &job->cancel, prepared, library); }
	if (error == LNG_TRACK_RESULT_OK && selectedTracks == 0 && SDL_GetAtomicInt(&job->cancel)) { error = LNG_EXPANDED_PATCH_CANCELLED; }
	if (error != LNG_TRACK_RESULT_OK && !NativeCharacterImport_Rollback(job->characters)) { error = LNG_EXPANDED_PATCH_ROLLBACK_FAILED; }
	if (error == LNG_TRACK_RESULT_OK) { job->installedTracks = selectedTracks != 0; }
	return error;
}

/* A failed track search keeps no partial tracks; characters are still searched. */
static enum ExpandedLngString ContentPatch_DropTracks(struct TrackPatchJob *job, const char *prepared, int *count,
    struct PatchMusic *music, enum ExpandedLngString error)
{
	job->trackError = error;
	*count = 0;
	music->generated = music->skipped = 0;
	if (!NativeExternalFile_RemoveTree(prepared) || !SDL_CreateDirectory(prepared)) { return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED; }
	return LNG_TRACK_RESULT_OK;
}

/* A patch whose BIGFILE has more entries than retail loads content through code of its own. */
static bool ContentPatch_AddsEntries(const char *work)
{
	char original[PATCH_PATH_BYTES], patched[PATCH_PATH_BYTES];
	return TrackPatch_Path(original, work, "original.big") && TrackPatch_Path(patched, work, "patched.big") &&
	       PatchExtract_BigCount(patched) > PatchExtract_BigCount(original);
}

/* Writes the appended BIGFILE entries a character needs, named by index, for the character
   importer: those that start like a racer model to work/appended-models, and VRAM
   rectangle sets ("CTV1") to work/appended-textures. */
static enum ExpandedLngString ContentPatch_ExtractAppendedModels(const char *work, SDL_AtomicInt *cancel)
{
	static const unsigned char textureSetMagic[] = {'C', 'T', 'V', '1'};
	char original[PATCH_PATH_BYTES], patched[PATCH_PATH_BYTES], directory[PATCH_PATH_BYTES], textures[PATCH_PATH_BYTES];
	if (!TrackPatch_Path(original, work, "original.big") || !TrackPatch_Path(patched, work, "patched.big") ||
	    !TrackPatch_Path(directory, work, "appended-models") || !TrackPatch_Path(textures, work, "appended-textures"))
	{
		return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	}
	unsigned int retail = PatchExtract_BigCount(original), total = PatchExtract_BigCount(patched);
	if (retail == 0 || total <= retail) { return LNG_TRACK_RESULT_OK; }
	if (!SDL_CreateDirectory(directory) || !SDL_CreateDirectory(textures)) { return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED; }
	for (unsigned int index = retail; index < total; index++)
	{
		if (SDL_GetAtomicInt(cancel)) { return LNG_EXPANDED_PATCH_CANCELLED; }
		size_t size = 0;
		unsigned char *bytes = PatchExtract_BigLoad(patched, index, &size);
		bool written = true;
		bool model = bytes != NULL && NativeCharacterModel_RacerNames(bytes, size, NULL, NULL);
		bool textureSet = bytes != NULL && size >= sizeof(textureSetMagic) && memcmp(bytes, textureSetMagic, sizeof(textureSetMagic)) == 0;
		if (model || textureSet)
		{
			char name[32], path[PATCH_PATH_BYTES];
			SDL_snprintf(name, sizeof(name), model ? "%04u.ctr" : "%04u.ctv", index);
			written = TrackPatch_Path(path, model ? directory : textures, name) && SDL_SaveFile(path, bytes, size);
		}
		SDL_free(bytes);
		if (!written) { return LNG_EXPANDED_PATCH_EXTRACT_EXTRA_FAILED; }
	}
	return LNG_TRACK_RESULT_OK;
}

static enum ExpandedLngString TrackPatch_Run(struct TrackPatchJob *job, const char *work, int *count)
{
	/* Work only on temporary images: decode, extract both BIGFILEs, discover
	 * and validate candidates in prepared, then publish the whole batch. */
	char copy[PATCH_PATH_BYTES], patched[PATCH_PATH_BYTES], prepared[PATCH_PATH_BYTES], library[PATCH_PATH_BYTES];
	if (!TrackPatch_Path(copy, work, "source.bin") || !TrackPatch_Path(patched, work, "patched.bin") ||
	    !TrackPatch_Path(prepared, work, "prepared") || !TrackPatch_Path(library, job->assets, "tracks"))
	{
		return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	}
	enum ExpandedLngString error = PatchExtract_Images(job->assets, job->patch, work, &job->cancel, &job->stage);
	if (error != LNG_TRACK_RESULT_OK) { return error; }
	struct PatchMusic music;
	PatchMusic_Open(&music, copy, patched, &job->cancel);
	unsigned char vrm[27], lev[27];
	int adventureLoader = PatchMusic_AdventureFiles(&music.exe, vrm, lev);
	int extracted = PatchExtract_Named(job->assets, work, &job->cancel);
	/* bigtool supplies named 1P folders for the generic strategy. A recognized
	 * adventure can still use direct BIGFILE indices if that extraction fails. */
	if (!extracted && (!adventureLoader || SDL_GetAtomicInt(&job->cancel)))
	{
		PatchMusic_Close(&music);
		return TrackPatch_Error(&job->cancel, LNG_EXPANDED_PATCH_BIGTOOL_FAILED);
	}
	SDL_SetAtomicInt(&job->stage, NATIVE_CONTENT_PATCH_TRACKS);
	*count = 0;
	if (!SDL_CreateDirectory(prepared)) { PatchMusic_Close(&music); return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED; }
	if (extracted)
	{
		struct TrackPatchUnlimited unlimited;
		TrackPatchUnlimited_Open(&unlimited, patched, &job->cancel);
		error = TrackPatch_Collect(job->name, &job->cancel, work, count, &music, &unlimited);
		TrackPatchUnlimited_Close(&unlimited);
	}
	/* Try the loader-specific strategy in addition to the generic scan. Both
	 * prepare validated pairs before publication; failures leave the library untouched. */
	if (error == LNG_TRACK_RESULT_OK) { error = TrackPatch_CollectAdventure(job->name, &job->cancel, work, count, &music); }
	if (error == LNG_TRACK_RESULT_OK) { error = TrackPatch_CollectAppended(job->name, &job->cancel, work, count, &music); }
	if (error != LNG_TRACK_RESULT_OK && error != LNG_EXPANDED_PATCH_CANCELLED && extracted)
	{
		error = ContentPatch_DropTracks(job, prepared, count, &music, error);
	}
	/* Phase two is independent of track discovery, including an empty track set.
	   Only named extraction can currently identify standalone racer resources. */
	if (error == LNG_TRACK_RESULT_OK && extracted)
	{
		SDL_SetAtomicInt(&job->stage, NATIVE_CONTENT_PATCH_CHARACTERS);
		job->characters = NativeCharacterImport_Create(job->retail);
		error = job->characters != NULL ? NativeCharacterImport_Discover(job->characters, work, job->name, &job->cancel) : LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED;
		job->characterCount = NativeCharacterImport_Count(job->characters);
		if (error == LNG_TRACK_RESULT_OK) { error = ContentPatch_CollectShortVoices(job->characters, &music, &job->cancel); }
		if (error == LNG_TRACK_RESULT_OK) { error = ContentPatch_ExtractAppendedModels(work, &job->cancel); }
		if (error == LNG_TRACK_RESULT_OK) { error = NativeCharacterImport_DiscoverAppended(job->characters, work, &job->cancel); }
		if (error == LNG_TRACK_RESULT_OK) { error = NativeCharacterImport_CollectResources(job->characters, work, &job->cancel); }
		if (error == LNG_TRACK_RESULT_OK) { error = NativeCharacterImport_CollectTextures(job->characters, work, &job->cancel); }
		job->characterCount = NativeCharacterImport_Count(job->characters);
	}
	if (error == LNG_TRACK_RESULT_OK && *count == 0 && job->characterCount == 0)
	{
		bool customLoader = job->trackError == LNG_TRACK_RESULT_OK && ContentPatch_AddsEntries(work);
		error = job->trackError != LNG_TRACK_RESULT_OK ? job->trackError :
		        customLoader ? LNG_EXPANDED_CONTENT_UNSUPPORTED_CUSTOM_CODE : LNG_EXPANDED_CONTENT_NO_CANDIDATES;
	}
	job->musicGenerated = music.generated;
	job->musicSkipped = music.skipped;
	PatchMusic_Close(&music);
	if (error != LNG_TRACK_RESULT_OK) { return error; }
	if (job->review) { return LNG_TRACK_RESULT_OK; }
	SDL_SetAtomicInt(&job->stage, NATIVE_CONTENT_PATCH_INSTALL);
	job->resultCount = *count;
	return ContentPatch_Install(job, prepared, library);
}

static int SDLCALL TrackPatch_Worker(void *userdata)
{
	struct TrackPatchJob *job = userdata;
	char work[PATCH_PATH_BYTES];
	int length = SDL_snprintf(work, sizeof(work), "%s/.import-xdelta-%llu", job->assets,
	                          (unsigned long long)SDL_GetTicksNS());
	SDL_PathInfo info;
	enum ExpandedLngString error = LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED;
	int count = 0;
	if (length >= 0 && length < (int)sizeof(work) && !SDL_GetPathInfo(work, &info) && SDL_CreateDirectory(work))
	{
		error = TrackPatch_Run(job, work, &count);
		if (error == LNG_TRACK_RESULT_OK && job->review && !SDL_GetAtomicInt(&job->cancel))
		{
			SDL_strlcpy(job->work, work, sizeof(job->work));
			job->reviewReady = 1;
		}
		else
		{
			if (error == LNG_TRACK_RESULT_OK && job->review) { error = LNG_EXPANDED_PATCH_CANCELLED; }
			SDL_SetAtomicInt(&job->stage, NATIVE_CONTENT_PATCH_CLEANUP);
			int removed = NativeExternalFile_RemoveTree(work);
			if (!removed) { error = LNG_EXPANDED_PATCH_TEMP_CLEANUP_FAILED; }
			NativeCharacterImport_Destroy(job->characters);
			job->characters = NULL;
		}
	}
	job->succeeded = error == LNG_TRACK_RESULT_OK;
	job->resultCount = count;
	if (error != LNG_TRACK_RESULT_OK) { job->result = error; }
	else if (job->reviewReady)
	{
		job->result = job->characterCount != 0 ? LNG_EXPANDED_CONTENT_READY : LNG_EXPANDED_PATCH_READY_COUNT;
	}
	else if (job->characterCount != 0) { job->result = LNG_EXPANDED_CONTENT_IMPORTED; }
	else if (job->musicSkipped != 0)
	{
		job->result = LNG_TRACK_RESULT_SKIPPED;
	}
	else { job->result = LNG_EXPANDED_PATCH_IMPORTED_MUSIC_COUNT; }
	SDL_SetAtomicInt(&job->done, 1);
	return 0;
}

static int TrackPatch_Start(const char *assets, const char *patch, int review, NativeCharacterRetailLookup retail)
{
	struct TrackPatchJob *job = &s_trackPatchJob;
	if (job->thread != NULL || job->reviewReady || assets == NULL || patch == NULL || strlen(assets) >= sizeof(job->assets) ||
	    strlen(patch) >= sizeof(job->patch))
	{
		return 0;
	}
	memset(job, 0, sizeof(*job));
	job->review = review;
	job->retail = retail;
	SDL_strlcpy(job->assets, assets, sizeof(job->assets));
	SDL_strlcpy(job->patch, patch, sizeof(job->patch));
	const char *name = patch;
	for (const char *p = patch; *p; p++)
	{
		if (*p == '/' || *p == '\\') { name = p + 1; }
	}
	size_t length = strlen(name);
	if (length <= 7 || SDL_strcasecmp(name + length - 7, ".xdelta") != 0 || length - 7 > sizeof(job->name) - 24)
	{
		return 0;
	}
	memcpy(job->name, name, length - 7);
	/* Keep display-independent directory/identity names valid for local import. */
	for (char *p = job->name; *p; p++)
	{
		if ((unsigned char)*p < 32 || strchr(":<>\"|?*", *p) != NULL || (p == job->name && *p == '.')) { *p = '_'; }
	}
	job->thread = SDL_CreateThread(TrackPatch_Worker, "content-xdelta", job);
	return job->thread != NULL;
}

int NativeContentPatch_Start(const char *assets, const char *patch, NativeCharacterRetailLookup retail)
{
	return TrackPatch_Start(assets, patch, 0, retail);
}

int NativeContentPatch_StartReview(const char *assets, const char *patch, NativeCharacterRetailLookup retail)
{
	return TrackPatch_Start(assets, patch, 1, retail);
}

/* Opens a folder review job with its temporary directory; name is the folder's last component. */
static enum ExpandedLngString ContentPatch_BeginFolder(struct TrackPatchJob *job, const char *assets, const char *source,
    char trimmed[PATCH_PATH_BYTES], const char **name)
{
	if (job->thread != NULL || job->reviewReady) { return LNG_EXPANDED_PATCH_ALREADY_ACTIVE; }
	if (assets == NULL || source == NULL || strlen(assets) >= sizeof(job->assets) || strlen(source) >= PATCH_PATH_BYTES)
	{
		return LNG_EXPANDED_PATCH_INVALID_PATH;
	}
	SDL_strlcpy(trimmed, source, PATCH_PATH_BYTES);
	*name = NativeTrackLibrary_FolderName(trimmed);
	if (**name == '\0') { return LNG_EXPANDED_IMPORT_INVALID_SOURCE; }
	memset(job, 0, sizeof(*job));
	SDL_strlcpy(job->assets, assets, sizeof(job->assets));
	int n = SDL_snprintf(job->work, sizeof(job->work), "%s/.import-folder-%llu", assets,
	                     (unsigned long long)SDL_GetTicksNS());
	SDL_PathInfo info;
	if (n < 0 || (size_t)n >= sizeof(job->work) || SDL_GetPathInfo(job->work, &info) || !SDL_CreateDirectory(job->work))
	{
		job->work[0] = '\0';
		return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED;
	}
	return LNG_TRACK_RESULT_OK;
}

/* Publishes the prepared folder for review, or removes it with its error. */
static enum ExpandedLngString ContentPatch_FinishFolder(struct TrackPatchJob *job, enum ExpandedLngString error)
{
	if (error != LNG_TRACK_RESULT_OK)
	{
		NativeCharacterImport_Destroy(job->characters);
		job->characters = NULL;
		if (!NativeExternalFile_RemoveTree(job->work)) { return LNG_EXPANDED_PATCH_TEMP_CLEANUP_FAILED; }
		job->work[0] = '\0';
		return error;
	}
	job->reviewReady = 1;
	return LNG_TRACK_RESULT_OK;
}

enum ExpandedLngString NativeContentPatch_PrepareFolder(const char *assets, const char *source)
{
	struct TrackPatchJob *job = &s_trackPatchJob;
	char trimmed[PATCH_PATH_BYTES], prepared[PATCH_PATH_BYTES];
	const char *name;
	enum ExpandedLngString error = ContentPatch_BeginFolder(job, assets, source, trimmed, &name);
	if (error != LNG_TRACK_RESULT_OK) { return error; }
	error = TrackPatch_Path(prepared, job->work, "prepared") ? NativeTrackImport_Directory(prepared, trimmed, name) : LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	job->resultCount = 1;
	return ContentPatch_FinishFolder(job, error);
}

enum ExpandedLngString NativeContentPatch_PrepareCharacterFolder(const char *assets, const char *source, NativeCharacterRetailLookup retail)
{
	struct TrackPatchJob *job = &s_trackPatchJob;
	char trimmed[PATCH_PATH_BYTES];
	const char *name;
	enum ExpandedLngString error = ContentPatch_BeginFolder(job, assets, source, trimmed, &name);
	if (error != LNG_TRACK_RESULT_OK) { return error; }
	job->characters = NativeCharacterImport_Create(retail);
	error = job->characters != NULL ? NativeCharacterImport_AddFolder(job->characters, job->work, trimmed, name, &job->cancel)
	                                : LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED;
	job->characterCount = NativeCharacterImport_Count(job->characters);
	return ContentPatch_FinishFolder(job, error);
}

enum ExpandedLngString NativeContentPatch_TrackError(void)
{
	bool failed = s_trackPatchJob.thread == NULL && s_trackPatchJob.trackError != LNG_TRACK_RESULT_OK;
	return failed ? LNG_EXPANDED_CONTENT_TRACK_SEARCH_FAILED : LNG_TRACK_RESULT_OK;
}

size_t NativeContentPatch_ReviewTrackCount(void)
{
	return s_trackPatchJob.thread == NULL && s_trackPatchJob.reviewReady ? (size_t)s_trackPatchJob.resultCount : 0;
}

const char *NativeContentPatch_ReviewDirectory(void)
{
	static char prepared[PATCH_PATH_BYTES];
	struct TrackPatchJob *job = &s_trackPatchJob;
	return job->thread == NULL && job->reviewReady && TrackPatch_Path(prepared, job->work, "prepared") ? prepared : NULL;
}

const char *NativeContentPatch_ReviewMusic(const char *identity)
{
	return TrackPatch_MusicChoice(&s_trackPatchJob.tracks, identity);
}

int NativeContentPatch_ReviewIncluded(const char *identity)
{
	return TrackPatch_Included(&s_trackPatchJob.tracks, identity);
}

/* Review choices change only while a review is open and idle. */
static bool ContentPatch_ReviewIdle(void)
{
	return s_trackPatchJob.reviewReady && s_trackPatchJob.thread == NULL;
}

int NativeContentPatch_ReviewSetIncluded(const char *identity, int included)
{
	return ContentPatch_ReviewIdle() && TrackPatch_SetIncluded(&s_trackPatchJob.tracks, identity, included);
}

int NativeContentPatch_ReviewSetMusic(const char *identity, const char *source)
{
	return ContentPatch_ReviewIdle() && TrackPatch_SetMusic(&s_trackPatchJob.tracks, identity, source);
}

enum ExpandedLngString NativeContentPatch_ReviewUpdate(const char *identity, const char *title, const char *author)
{
	const char *prepared = NativeContentPatch_ReviewDirectory();
	if (prepared == NULL) { return LNG_EXPANDED_PATCH_NO_REVIEW; }
	if (!NativeTrackLibrary_ValidText(identity, 0) || !NativeTrackLibrary_ValidText(title, 0) ||
	    !NativeTrackLibrary_ValidText(author, 1)) { return LNG_EXPANDED_PATCH_INVALID_METADATA; }
	struct NativeTrackRegistry *registry = NativeTrackLibrary_Scan(prepared, NULL);
	int level;
	if (registry == NULL || !NativeTrackRegistry_Find(registry, identity, &level))
	{
		NativeTrackRegistry_Destroy(registry);
		return LNG_EXPANDED_PATCH_TRACK_NOT_FOUND;
	}
	const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(registry, level);
	int retailMusic = NativeTrackLibrary_Music(track);
	int custom = retailMusic < 0 && track->scaPath != NULL;
	if (retailMusic < 0 && !custom && track->music != NULL) { retailMusic = NATIVE_TRACK_DEFAULT_RETAIL_MUSIC; }
	int ok = NativeTrackLibrary_WriteMetadata(track, title, author, retailMusic, custom);
	NativeTrackRegistry_Destroy(registry);
	return ok ? LNG_TRACK_RESULT_OK : LNG_EXPANDED_PATCH_WRITE_METADATA_FAILED;
}

static enum ExpandedLngString TrackPatch_Commit(struct TrackPatchJob *job, int scan)
{
	char prepared[PATCH_PATH_BYTES], library[PATCH_PATH_BYTES];
	if (!TrackPatch_Path(prepared, job->work, "prepared") || !TrackPatch_Path(library, job->assets, "tracks")) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
	SDL_SetAtomicInt(&job->stage, NATIVE_CONTENT_PATCH_INSTALL);
	enum ExpandedLngString error = ContentPatch_Install(job, prepared, library);
	if (error != LNG_TRACK_RESULT_OK) { return error; }
	job->reviewReady = 0;
	NativeCharacterImport_Destroy(job->characters);
	job->characters = NULL;
	if (scan && job->installedTracks) { job->replacement = NativeTrackLibrary_Scan(library, NULL); }
	SDL_SetAtomicInt(&job->stage, NATIVE_CONTENT_PATCH_CLEANUP);
	if (!NativeExternalFile_RemoveTree(job->work)) { return LNG_EXPANDED_PATCH_IMPORTED_CLEANUP_FAILED; }
	job->work[0] = '\0';
	if (scan && job->installedTracks && job->replacement == NULL) { return LNG_EXPANDED_PATCH_IMPORTED_RESTART; }
	return LNG_TRACK_RESULT_OK;
}

enum ExpandedLngString NativeContentPatch_ReviewCommit(void)
{
	if (NativeContentPatch_ReviewDirectory() == NULL) { return LNG_EXPANDED_PATCH_NO_CONFIRM; }
	return TrackPatch_Commit(&s_trackPatchJob, 0);
}

static int SDLCALL TrackPatch_CommitWorker(void *userdata)
{
	struct TrackPatchJob *job = userdata;
	enum ExpandedLngString error = TrackPatch_Commit(job, 1);
	job->succeeded = error == LNG_TRACK_RESULT_OK || !job->reviewReady;
	job->result = error != LNG_TRACK_RESULT_OK ? error : LNG_EXPANDED_CONTENT_IMPORTED;
	SDL_SetAtomicInt(&job->done, 1);
	return 0;
}

int NativeContentPatch_ReviewCommitStart(void)
{
	struct TrackPatchJob *job = &s_trackPatchJob;
	if (job->thread != NULL || !job->reviewReady) { return 0; }
	SDL_SetAtomicInt(&job->done, 0);
	SDL_SetAtomicInt(&job->cancel, 0);
	SDL_SetAtomicInt(&job->stage, NATIVE_CONTENT_PATCH_INSTALL);
	job->thread = SDL_CreateThread(TrackPatch_CommitWorker, "track-install", job);
	return job->thread != NULL;
}

struct NativeTrackRegistry *NativeContentPatch_TakeRegistry(void)
{
	if (s_trackPatchJob.thread != NULL) { return NULL; }
	struct NativeTrackRegistry *registry = s_trackPatchJob.replacement;
	s_trackPatchJob.replacement = NULL;
	return registry;
}

int NativeContentPatch_ReviewDiscard(void)
{
	struct TrackPatchJob *job = &s_trackPatchJob;
	if (job->thread != NULL || !job->reviewReady) { return 0; }
	if (!NativeExternalFile_RemoveTree(job->work)) { return 0; }
	job->reviewReady = 0;
	job->work[0] = '\0';
	NativeCharacterImport_Destroy(job->characters);
	job->characters = NULL;
	return 1;
}

static int SDLCALL TrackPatch_DiscardWorker(void *userdata)
{
	struct TrackPatchJob *job = userdata;
	job->succeeded = NativeExternalFile_RemoveTree(job->work);
	if (job->succeeded)
	{
		job->reviewReady = 0;
		job->work[0] = '\0';
		NativeCharacterImport_Destroy(job->characters);
		job->characters = NULL;
	}
	job->result = job->succeeded ? LNG_EXPANDED_PATCH_CANCELLED : LNG_EXPANDED_TRACKS_DISCARD_FAILED;
	SDL_SetAtomicInt(&job->done, 1);
	return 0;
}

int NativeContentPatch_ReviewDiscardStart(void)
{
	struct TrackPatchJob *job = &s_trackPatchJob;
	if (job->thread != NULL || !job->reviewReady) { return 0; }
	SDL_SetAtomicInt(&job->done, 0);
	SDL_SetAtomicInt(&job->cancel, 0);
	SDL_SetAtomicInt(&job->stage, NATIVE_CONTENT_PATCH_CLEANUP);
	job->thread = SDL_CreateThread(TrackPatch_DiscardWorker, "track-discard", job);
	return job->thread != NULL;
}

int NativeContentPatch_Poll(void)
{
	if (s_trackPatchJob.thread == NULL) { return s_trackPatchJob.succeeded ? 1 : -1; }
	if (!SDL_GetAtomicInt(&s_trackPatchJob.done)) { return 0; }
	SDL_WaitThread(s_trackPatchJob.thread, NULL);
	s_trackPatchJob.thread = NULL;
	return s_trackPatchJob.succeeded ? 1 : -1;
}

enum ExpandedLngString NativeContentPatch_Message(void)
{
	static const enum ExpandedLngString stages[] = {LNG_EXPANDED_TRACKS_COPY_ROM, LNG_EXPANDED_TRACKS_APPLY_PATCH, LNG_EXPANDED_TRACKS_EXTRACT_ROM,
	                                     LNG_EXPANDED_TRACKS_FIND_CIRCUITS, LNG_EXPANDED_CONTENT_FIND_CHARACTERS,
	                                     LNG_EXPANDED_CONTENT_INSTALLING, LNG_EXPANDED_TRACKS_REMOVE_TEMP};
	if (SDL_GetAtomicInt(&s_trackPatchJob.done)) { return s_trackPatchJob.result; }
	if (SDL_GetAtomicInt(&s_trackPatchJob.cancel)) { return LNG_EXPANDED_TRACKS_CANCELLING; }
	return stages[SDL_GetAtomicInt(&s_trackPatchJob.stage)];
}

int NativeContentPatch_ResultCount(void) { return s_trackPatchJob.resultCount; }
int NativeContentPatch_SkippedMusicCount(void) { return s_trackPatchJob.musicSkipped; }

void NativeContentPatch_Cancel(void)
{
	SDL_SetAtomicInt(&s_trackPatchJob.cancel, 1);
}

void NativeContentPatch_Shutdown(void)
{
	NativeContentPatch_Cancel();
	if (s_trackPatchJob.thread != NULL)
	{
		SDL_WaitThread(s_trackPatchJob.thread, NULL);
		s_trackPatchJob.thread = NULL;
	}
	if (s_trackPatchJob.reviewReady) { NativeContentPatch_ReviewDiscard(); }
	NativeTrackRegistry_Destroy(s_trackPatchJob.replacement);
	s_trackPatchJob.replacement = NULL;
	NativeCharacterImport_Destroy(s_trackPatchJob.characters);
	s_trackPatchJob.characters = NULL;
}
