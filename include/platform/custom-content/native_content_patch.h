#ifndef CTR_NATIVE_CONTENT_PATCH_H
#define CTR_NATIVE_CONTENT_PATCH_H

#include <text/namespace_Lng.h>
#include <platform/custom-characters/native_character_import.h>

enum NativeContentPatchStage
{
	NATIVE_CONTENT_PATCH_COPY,
	NATIVE_CONTENT_PATCH_APPLY,
	NATIVE_CONTENT_PATCH_EXTRACT,
	NATIVE_CONTENT_PATCH_TRACKS,
	NATIVE_CONTENT_PATCH_CHARACTERS,
	NATIVE_CONTENT_PATCH_INSTALL,
	NATIVE_CONTENT_PATCH_CLEANUP,
	NATIVE_CONTENT_PATCH_CANCELLING,
	NATIVE_CONTENT_PATCH_DONE,
	NATIVE_CONTENT_PATCH_STAGE_COUNT
};

/* The Xdelta job coordinates both libraries. These snapshots are private to
   review, independent of installed-library refreshes. Tracks are reviewed first. */
size_t NativeContentPatch_CharacterCount(void);
size_t NativeContentPatch_IncludedCharacterCount(void);
const struct NativeCharacterImportCandidate *NativeContentPatch_Character(size_t index);
int NativeContentPatch_UpdateCharacter(size_t index, const struct NativeCharacterImportFields *fields, bool included);
int NativeContentPatch_SetCharacterModel(size_t index, int detail, const char *relativePath);
int NativeContentPatch_SetCharacterAnimation(size_t index, int animation, int source);
int NativeContentPatch_SetCharacterVoices(size_t index, int source, bool muteMissing);

/* One local import job at a time. All returned text remains owned by the job. */
int NativeContentPatch_Start(const char *assets, const char *patch, NativeCharacterRetailLookup retail);
/* Review jobs keep their validated candidates private until Commit or Discard. */
int NativeContentPatch_StartReview(const char *assets, const char *patch, NativeCharacterRetailLookup retail);
/* Folder imports use the same temporary review and publication transaction. */
enum ExpandedLngString NativeContentPatch_PrepareFolder(const char *assets, const char *source);
enum ExpandedLngString NativeContentPatch_PrepareCharacterFolder(const char *assets, const char *source, NativeCharacterRetailLookup retail);
/* The track search error of a review that kept only its characters, or OK. */
enum ExpandedLngString NativeContentPatch_TrackError(void);
const char *NativeContentPatch_ReviewDirectory(void);
size_t NativeContentPatch_ReviewTrackCount(void);
/* identity is the candidate's stable registry identity, not its transient ID. */
enum ExpandedLngString NativeContentPatch_ReviewUpdate(const char *identity, const char *title, const char *author);
int NativeContentPatch_ReviewSetMusic(const char *identity, const char *source);
const char *NativeContentPatch_ReviewMusic(const char *identity);
int NativeContentPatch_ReviewIncluded(const char *identity);
int NativeContentPatch_ReviewSetIncluded(const char *identity, int included);
enum ExpandedLngString NativeContentPatch_ReviewCommit(void);
int NativeContentPatch_ReviewCommitStart(void);
/* Transfers a completed background scan to the caller. */
struct NativeTrackRegistry *NativeContentPatch_TakeRegistry(void);
int NativeContentPatch_ReviewDiscard(void);
int NativeContentPatch_ReviewDiscardStart(void);
int NativeContentPatch_Poll(void); /* 0 running, 1 success, -1 failure/cancel */
enum ExpandedLngString NativeContentPatch_Message(void);
int NativeContentPatch_ResultCount(void);
int NativeContentPatch_SkippedMusicCount(void);
void NativeContentPatch_Cancel(void);
void NativeContentPatch_Shutdown(void);

#endif
