#include <platform/custom-content/native_content_import.h>
#include <platform/custom-tracks/native_track_import.h>
#include <platform/custom-tracks/native_track_library.h>
#include <platform/custom-tracks/native_track_validate.h>
#include <platform/native_external_file.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include <platform/custom-characters/native_character_import.h>
#include <platform/custom-characters/native_character_model.h>

#include "xdelta/patch_disc.c"
#include "../custom-tracks/import/xdelta/track_patch_music.c"

enum { PATCH_PATH_BYTES = 1024, PATCH_NAME_BYTES = 200, PATCH_TRACK_COUNT = 18, PATCH_TRACK_LIMIT = 64,
       PATCH_TRACK_GROUPS = 25, PATCH_FILES_PER_GROUP = 8 };
enum { PATCH_AUTHOR_BYTES = 256, PATCH_AUTHOR_FILE_LIMIT = 16 * 1024 * 1024 };

static int ContentImport_Path(char *out, const char *directory, const char *name)
{
	int length = SDL_snprintf(out, PATCH_PATH_BYTES, "%s/%s", directory, name);
	return length >= 0 && length < PATCH_PATH_BYTES;
}

static enum ExpandedLngString ContentImport_Error(SDL_AtomicInt *cancel, enum ExpandedLngString error)
{
	return SDL_GetAtomicInt(cancel) ? LNG_EXPANDED_PATCH_CANCELLED : error;
}

enum { CONTENT_IMPORT_LOG_LINES = 128 };

/* What the import has done so far, shared with the interface thread. Each line is a
   message with the number it reports, if any. Only the worker appends; a line is
   published by raising count after it is written. */
struct ContentImportProgress
{
	SDL_AtomicInt stage, count;
	enum ExpandedLngString messages[CONTENT_IMPORT_LOG_LINES];
	int values[CONTENT_IMPORT_LOG_LINES];
};

static enum ExpandedLngString ContentImportProgress_StageMessage(int stage)
{
	static const enum ExpandedLngString stages[] = {LNG_EXPANDED_TRACKS_COPY_ROM, LNG_EXPANDED_TRACKS_APPLY_PATCH, LNG_EXPANDED_TRACKS_EXTRACT_ROM,
	                                     LNG_EXPANDED_TRACKS_FIND_CIRCUITS, LNG_EXPANDED_CONTENT_FIND_CHARACTERS,
	                                     LNG_EXPANDED_CONTENT_INSTALLING, LNG_EXPANDED_TRACKS_REMOVE_TEMP};
	return stages[stage];
}

static void ContentImportProgress_Add(struct ContentImportProgress *progress, enum ExpandedLngString message, int value)
{
	int index = SDL_GetAtomicInt(&progress->count);
	if (index >= CONTENT_IMPORT_LOG_LINES) { return; }
	progress->messages[index] = message;
	progress->values[index] = value;
	SDL_AddAtomicInt(&progress->count, 1);
}

static void ContentImportProgress_Stage(struct ContentImportProgress *progress, enum NativeContentImportStage stage)
{
	SDL_SetAtomicInt(&progress->stage, stage);
	ContentImportProgress_Add(progress, ContentImportProgress_StageMessage(stage), 0);
}

#include "xdelta/patch_extract.c"
#include "../custom-characters/import/xdelta/character_collect_short_voices.c"
#include "../custom-characters/import/xdelta/character_attempt_memory_pack.c"
#include "../custom-characters/import/xdelta/character_extract_appended_entries.c"
#include "../custom-tracks/import/track_review_choices.c"
#include "../custom-tracks/import/xdelta/track_slots.c"
#include "../custom-tracks/import/xdelta/track_prepare_pair.c"
#include "../custom-tracks/import/xdelta/track_attempt_named_levels.c"
#include "../custom-tracks/import/xdelta/track_attempt_loader_tables.c"
#include "../custom-tracks/import/xdelta/track_attempt_appended_entries.c"
#include "../custom-tracks/import/xdelta/track_complete.c"
#include "../custom-characters/import/xdelta/character_patch_advc_skins.c"
#include "xdelta/xdelta_adventure.c"
#include "../custom-tracks/import/track_install_prepared.c"


struct ContentImportJob
{
	bool installedTracks;
	SDL_Thread *thread;
	SDL_AtomicInt done, cancel;
	struct ContentImportProgress progress;
	int succeeded;
	int review, reviewReady;
	int musicGenerated, musicSkipped, resultCount;
	/* What TakeRegistry hands over. */
	struct NativeTrackRegistry *registry;
	char assets[PATCH_PATH_BYTES], patch[PATCH_PATH_BYTES], name[PATCH_NAME_BYTES];
	char work[PATCH_PATH_BYTES];
	enum ExpandedLngString result;
	/* A failed track search that left the character search to complete. */
	enum ExpandedLngString trackError;
	struct TrackReviewSelection tracks;
	bool adventureFound;
	struct NativeImportAdventure adventure;
	NativeCharacterRetailLookup retail;
	NativeTrackMinimapSlowTerrain isSlow;
	struct NativeCharacterImport *characters;
	size_t characterCount;
};

static struct ContentImportJob s_contentImportJob;

#include "xdelta/xdelta_attempts.c"

size_t NativeContentImport_CharacterCount(void)
{
	return s_contentImportJob.thread == NULL && s_contentImportJob.reviewReady ? NativeCharacterImport_Count(s_contentImportJob.characters) : 0;
}

size_t NativeContentImport_IncludedCharacterCount(void)
{
	return NativeContentImport_CharacterCount() != 0 ? NativeCharacterImport_IncludedCount(s_contentImportJob.characters) : 0;
}

const struct NativeCharacterImportCandidate *NativeContentImport_Character(size_t index)
{
	return index < NativeContentImport_CharacterCount() ? NativeCharacterImport_Get(s_contentImportJob.characters, index) : NULL;
}

int NativeContentImport_UpdateCharacter(size_t index, const struct NativeCharacterImportFields *fields, bool included)
{
	return index < NativeContentImport_CharacterCount() &&
	       NativeCharacterImport_Update(s_contentImportJob.characters, index, fields, included);
}

int NativeContentImport_SetCharacterModel(size_t index, int detail, const char *relativePath)
{
	return index < NativeContentImport_CharacterCount() && NativeCharacterImport_SetModel(s_contentImportJob.characters, index, detail, relativePath);
}

int NativeContentImport_SetCharacterAnimation(size_t index, int animation, int source)
{
	return index < NativeContentImport_CharacterCount() &&
	       NativeCharacterImport_SetAnimation(s_contentImportJob.characters, index, animation, source);
}

int NativeContentImport_SetCharacterVoices(size_t index, int source, bool muteMissing)
{
	return index < NativeContentImport_CharacterCount() &&
	       NativeCharacterImport_SetVoices(s_contentImportJob.characters, index, source, muteMissing);
}

static struct NativeTrackRegistry *ContentImport_ScanWithMinimaps(const char *prepared, NativeTrackMinimapSlowTerrain isSlow)
{
	struct NativeTrackRegistry *tracks = NativeTrackLibrary_Scan(prepared, NULL);
	bool changed = false;
	for (int i = 0; i < (int)NativeTrackRegistry_Count(tracks); i++)
	{
		changed = NativeTrackMinimap_Prepare(NativeTrackRegistry_Get(tracks, NATIVE_TRACK_CUSTOM_ID_BASE + i), isSlow) || changed;
	}
	if (!changed) { return tracks; }
	NativeTrackRegistry_Destroy(tracks);
	return NativeTrackLibrary_Scan(prepared, NULL);
}

/* Leaves the tracks ready to show, and out of the review what the libraries already have. */
static void ContentImport_PrepareReview(struct ContentImportJob *job)
{
	char prepared[PATCH_PATH_BYTES], library[PATCH_PATH_BYTES];
	NativeCharacterImport_ExcludeInstalled(job->characters, job->assets);
	if (!ContentImport_Path(prepared, job->work, "prepared") || !ContentImport_Path(library, job->assets, "tracks")) { return; }
	struct NativeTrackRegistry *installed = NativeTrackLibrary_Scan(library, NULL);
	struct NativeTrackRegistry *tracks = ContentImport_ScanWithMinimaps(prepared, job->isSlow);
	for (size_t i = 0; i < NativeTrackRegistry_Count(tracks); i++)
	{
		const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(tracks, NATIVE_TRACK_CUSTOM_ID_BASE + (int)i);
		if (NativeTrackRegistry_Find(installed, track->identity, NULL)) { TrackReview_SetIncluded(&job->tracks, track->identity, 0); }
	}
	job->registry = tracks;
	NativeTrackRegistry_Destroy(installed);
}

#include "xdelta/content_xdelta_job.c"

#include "folder/content_folder_job.c"

enum ExpandedLngString NativeContentImport_TrackError(void)
{
	bool failed = s_contentImportJob.thread == NULL && s_contentImportJob.trackError != LNG_RESULT_OK;
	return failed ? LNG_EXPANDED_CONTENT_TRACK_SEARCH_FAILED : LNG_RESULT_OK;
}

const struct NativeImportAdventure *NativeContentImport_Adventure(void)
{
	return s_contentImportJob.thread == NULL && s_contentImportJob.adventureFound ? &s_contentImportJob.adventure : NULL;
}

size_t NativeContentImport_ReviewTrackCount(void)
{
	return s_contentImportJob.thread == NULL && s_contentImportJob.reviewReady ? (size_t)s_contentImportJob.resultCount : 0;
}

const char *NativeContentImport_ReviewDirectory(void)
{
	static char prepared[PATCH_PATH_BYTES];
	struct ContentImportJob *job = &s_contentImportJob;
	return job->thread == NULL && job->reviewReady && ContentImport_Path(prepared, job->work, "prepared") ? prepared : NULL;
}

const char *NativeContentImport_ReviewMusic(const char *identity)
{
	return TrackReview_MusicChoice(&s_contentImportJob.tracks, identity);
}

int NativeContentImport_ReviewIncluded(const char *identity)
{
	return TrackReview_Included(&s_contentImportJob.tracks, identity);
}

/* Review choices change only while a review is open and idle. */
static bool ContentImport_ReviewIdle(void)
{
	return s_contentImportJob.reviewReady && s_contentImportJob.thread == NULL;
}

int NativeContentImport_ReviewSetIncluded(const char *identity, int included)
{
	return ContentImport_ReviewIdle() && TrackReview_SetIncluded(&s_contentImportJob.tracks, identity, included);
}

int NativeContentImport_ReviewSetMusic(const char *identity, const char *source)
{
	return ContentImport_ReviewIdle() && TrackReview_SetMusic(&s_contentImportJob.tracks, identity, source);
}

enum ExpandedLngString NativeContentImport_ReviewUpdate(const char *identity, const char *title, const char *author)
{
	const char *prepared = NativeContentImport_ReviewDirectory();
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
	return ok ? LNG_RESULT_OK : LNG_EXPANDED_PATCH_WRITE_METADATA_FAILED;
}

static enum ExpandedLngString ContentImport_Commit(struct ContentImportJob *job, int scan)
{
	char prepared[PATCH_PATH_BYTES], library[PATCH_PATH_BYTES];
	if (!ContentImport_Path(prepared, job->work, "prepared") || !ContentImport_Path(library, job->assets, "tracks")) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
	ContentImportProgress_Stage(&job->progress, NATIVE_CONTENT_IMPORT_INSTALL);
	enum ExpandedLngString error = XdeltaJob_Install(job, prepared, library);
	if (error != LNG_RESULT_OK) { return error; }
	job->reviewReady = 0;
	NativeCharacterImport_Destroy(job->characters);
	job->characters = NULL;
	if (scan && job->installedTracks) { job->registry = NativeTrackLibrary_Scan(library, NULL); }
	ContentImportProgress_Stage(&job->progress, NATIVE_CONTENT_IMPORT_CLEANUP);
	if (!NativeExternalFile_RemoveTree(job->work)) { return LNG_EXPANDED_PATCH_IMPORTED_CLEANUP_FAILED; }
	job->work[0] = '\0';
	if (scan && job->installedTracks && job->registry == NULL) { return LNG_EXPANDED_PATCH_IMPORTED_RESTART; }
	return LNG_RESULT_OK;
}

enum ExpandedLngString NativeContentImport_ReviewCommit(void)
{
	if (NativeContentImport_ReviewDirectory() == NULL) { return LNG_EXPANDED_PATCH_NO_CONFIRM; }
	return ContentImport_Commit(&s_contentImportJob, 0);
}

static int SDLCALL ContentImport_CommitWorker(void *userdata)
{
	struct ContentImportJob *job = userdata;
	enum ExpandedLngString error = ContentImport_Commit(job, 1);
	job->succeeded = error == LNG_RESULT_OK || !job->reviewReady;
	job->result = error != LNG_RESULT_OK ? error : LNG_EXPANDED_CONTENT_IMPORTED;
	SDL_SetAtomicInt(&job->done, 1);
	return 0;
}

int NativeContentImport_ReviewCommitStart(void)
{
	struct ContentImportJob *job = &s_contentImportJob;
	if (job->thread != NULL || !job->reviewReady) { return 0; }
	SDL_SetAtomicInt(&job->done, 0);
	SDL_SetAtomicInt(&job->cancel, 0);
	ContentImportProgress_Stage(&job->progress, NATIVE_CONTENT_IMPORT_INSTALL);
	job->thread = SDL_CreateThread(ContentImport_CommitWorker, "track-install", job);
	return job->thread != NULL;
}

struct NativeTrackRegistry *NativeContentImport_TakeRegistry(void)
{
	if (s_contentImportJob.thread != NULL) { return NULL; }
	struct NativeTrackRegistry *registry = s_contentImportJob.registry;
	s_contentImportJob.registry = NULL;
	return registry;
}

int NativeContentImport_ReviewDiscard(void)
{
	struct ContentImportJob *job = &s_contentImportJob;
	if (job->thread != NULL || !job->reviewReady) { return 0; }
	if (!NativeExternalFile_RemoveTree(job->work)) { return 0; }
	job->reviewReady = 0;
	job->work[0] = '\0';
	NativeTrackRegistry_Destroy(NativeContentImport_TakeRegistry());
	NativeCharacterImport_Destroy(job->characters);
	job->characters = NULL;
	return 1;
}

static int SDLCALL ContentImport_DiscardWorker(void *userdata)
{
	struct ContentImportJob *job = userdata;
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

int NativeContentImport_ReviewDiscardStart(void)
{
	struct ContentImportJob *job = &s_contentImportJob;
	if (job->thread != NULL || !job->reviewReady) { return 0; }
	SDL_SetAtomicInt(&job->done, 0);
	SDL_SetAtomicInt(&job->cancel, 0);
	ContentImportProgress_Stage(&job->progress, NATIVE_CONTENT_IMPORT_CLEANUP);
	job->thread = SDL_CreateThread(ContentImport_DiscardWorker, "track-discard", job);
	return job->thread != NULL;
}

int NativeContentImport_Poll(void)
{
	if (s_contentImportJob.thread == NULL) { return s_contentImportJob.succeeded ? 1 : -1; }
	if (!SDL_GetAtomicInt(&s_contentImportJob.done)) { return 0; }
	SDL_WaitThread(s_contentImportJob.thread, NULL);
	s_contentImportJob.thread = NULL;
	return s_contentImportJob.succeeded ? 1 : -1;
}

enum ExpandedLngString NativeContentImport_Message(void)
{
	if (SDL_GetAtomicInt(&s_contentImportJob.done)) { return s_contentImportJob.result; }
	if (SDL_GetAtomicInt(&s_contentImportJob.cancel)) { return LNG_EXPANDED_TRACKS_CANCELLING; }
	return ContentImportProgress_StageMessage(SDL_GetAtomicInt(&s_contentImportJob.progress.stage));
}

size_t NativeContentImport_LogCount(void)
{
	return (size_t)SDL_GetAtomicInt(&s_contentImportJob.progress.count);
}

enum ExpandedLngString NativeContentImport_LogMessage(size_t index)
{
	return index < NativeContentImport_LogCount() ? s_contentImportJob.progress.messages[index] : LNG_RESULT_OK;
}

int NativeContentImport_LogValue(size_t index)
{
	return index < NativeContentImport_LogCount() ? s_contentImportJob.progress.values[index] : 0;
}

int NativeContentImport_ResultCount(void) { return s_contentImportJob.resultCount; }
int NativeContentImport_SkippedMusicCount(void) { return s_contentImportJob.musicSkipped; }

void NativeContentImport_Cancel(void)
{
	SDL_SetAtomicInt(&s_contentImportJob.cancel, 1);
}

void NativeContentImport_Shutdown(void)
{
	NativeContentImport_Cancel();
	if (s_contentImportJob.thread != NULL)
	{
		SDL_WaitThread(s_contentImportJob.thread, NULL);
		s_contentImportJob.thread = NULL;
	}
	if (s_contentImportJob.reviewReady) { NativeContentImport_ReviewDiscard(); }
	NativeTrackRegistry_Destroy(NativeContentImport_TakeRegistry());
	NativeCharacterImport_Destroy(s_contentImportJob.characters);
	s_contentImportJob.characters = NULL;
}
