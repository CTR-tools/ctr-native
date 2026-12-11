#ifndef CTR_NATIVE_CONTENT_IMPORT_H
#define CTR_NATIVE_CONTENT_IMPORT_H

#include <text/namespace_Lng.h>
#include <platform/custom-characters/native_character_import.h>

enum NativeContentImportStage
{
	NATIVE_CONTENT_IMPORT_COPY,
	NATIVE_CONTENT_IMPORT_APPLY,
	NATIVE_CONTENT_IMPORT_EXTRACT,
	NATIVE_CONTENT_IMPORT_TRACKS,
	NATIVE_CONTENT_IMPORT_CHARACTERS,
	NATIVE_CONTENT_IMPORT_INSTALL,
	NATIVE_CONTENT_IMPORT_CLEANUP,
	NATIVE_CONTENT_IMPORT_CANCELLING,
	NATIVE_CONTENT_IMPORT_DONE,
	NATIVE_CONTENT_IMPORT_STAGE_COUNT
};

/* The Xdelta job coordinates both libraries. These snapshots are private to
   review, independent of installed-library refreshes. Tracks are reviewed first. */
size_t NativeContentImport_CharacterCount(void);
size_t NativeContentImport_IncludedCharacterCount(void);
const struct NativeCharacterImportCandidate *NativeContentImport_Character(size_t index);
int NativeContentImport_UpdateCharacter(size_t index, const struct NativeCharacterImportFields *fields, bool included);
int NativeContentImport_SetCharacterModel(size_t index, int detail, const char *relativePath);
int NativeContentImport_SetCharacterAnimation(size_t index, int animation, int source);
int NativeContentImport_SetCharacterVoices(size_t index, int source, bool muteMissing);

/* One local import job at a time. All returned text remains owned by the job. */
int NativeContentImport_Start(const char *assets, const char *patch, NativeCharacterRetailLookup retail);
/* Review jobs keep their validated candidates private until Commit or Discard. */
int NativeContentImport_StartReview(const char *assets, const char *patch, NativeCharacterRetailLookup retail);
/* Folder imports use the same temporary review and publication transaction. */
enum ExpandedLngString NativeContentImport_PrepareFolder(const char *assets, const char *source);
enum ExpandedLngString NativeContentImport_PrepareCharacterFolder(const char *assets, const char *source, NativeCharacterRetailLookup retail);
/* The track search error of a review that kept only its characters, or OK. */
enum ExpandedLngString NativeContentImport_TrackError(void);
const char *NativeContentImport_ReviewDirectory(void);
size_t NativeContentImport_ReviewTrackCount(void);
/* identity is the candidate's stable registry identity, not its transient ID. */
enum ExpandedLngString NativeContentImport_ReviewUpdate(const char *identity, const char *title, const char *author);
int NativeContentImport_ReviewSetMusic(const char *identity, const char *source);
const char *NativeContentImport_ReviewMusic(const char *identity);
int NativeContentImport_ReviewIncluded(const char *identity);
int NativeContentImport_ReviewSetIncluded(const char *identity, int included);
enum ExpandedLngString NativeContentImport_ReviewCommit(void);
int NativeContentImport_ReviewCommitStart(void);
/* Transfers a completed background scan to the caller. */
struct NativeTrackRegistry *NativeContentImport_TakeRegistry(void);
int NativeContentImport_ReviewDiscard(void);
int NativeContentImport_ReviewDiscardStart(void);
/* The lines the import has logged, oldest first: a message and the number it reports,
   which the message shows as {count} when it has one. */
size_t NativeContentImport_LogCount(void);
enum ExpandedLngString NativeContentImport_LogMessage(size_t index);
int NativeContentImport_LogValue(size_t index);
int NativeContentImport_Poll(void); /* 0 running, 1 success, -1 failure/cancel */
enum ExpandedLngString NativeContentImport_Message(void);
int NativeContentImport_ResultCount(void);
int NativeContentImport_SkippedMusicCount(void);
void NativeContentImport_Cancel(void);
void NativeContentImport_Shutdown(void);

#endif
