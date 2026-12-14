#ifndef CTR_NATIVE_CONTENT_IMPORT_H
#define CTR_NATIVE_CONTENT_IMPORT_H

#include <text/namespace_Lng.h>
#include <platform/adventure-rules/native_adventure_details.h>
#include <platform/custom-characters/native_character_import.h>
#include <platform/custom-tracks/native_track_minimap.h>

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

/* The adventure a patch plays, in the order it is played: four hubs of four races and a boss, then
   the last boss. */
enum
{
	NATIVE_IMPORT_ADVENTURE_HUB_STOPS = 5,
	NATIVE_IMPORT_ADVENTURE_STOPS = 4 * NATIVE_IMPORT_ADVENTURE_HUB_STOPS + 1,
	NATIVE_IMPORT_ADVENTURE_BOSSES = 5,
	NATIVE_IMPORT_ADVENTURE_TRACK_BYTES = 256,
};

struct NativeImportAdventureTrack
{
	/* A retail level the patch leaves as it was, or -1 for the track with this identity. */
	int retailLevel;
	char identity[NATIVE_IMPORT_ADVENTURE_TRACK_BYTES], title[NATIVE_IMPORT_ADVENTURE_TRACK_BYTES];
};

struct NativeImportAdventureBoss
{
	/* A retail racer, or -1 when the patch does not say who races. */
	int character;
	/* The imported character that races in its place; empty for none. */
	char identity[NATIVE_CHARACTER_TEXT_BYTES];
};

struct NativeImportAdventure
{
	/* From the patch's file name. */
	char name[NATIVE_ADVENTURE_TEXT_SIZE];
	struct NativeImportAdventureTrack stops[NATIVE_IMPORT_ADVENTURE_STOPS];
	struct NativeImportAdventureBoss bosses[NATIVE_IMPORT_ADVENTURE_BOSSES];
};

/* The adventure found in the last patch, or NULL. It outlives the review, until the next import. */
const struct NativeImportAdventure *NativeContentImport_Adventure(void);

/* The Xdelta job coordinates both libraries. These snapshots are private to
   review, independent of installed-library refreshes. Tracks are reviewed first. */
size_t NativeContentImport_CharacterCount(void);
size_t NativeContentImport_IncludedCharacterCount(void);
const struct NativeCharacterImportCandidate *NativeContentImport_Character(size_t index);
/* Characters already installed start out excluded, as tracks do. */
int NativeContentImport_UpdateCharacter(size_t index, const struct NativeCharacterImportFields *fields, bool included);
int NativeContentImport_SetCharacterModel(size_t index, int detail, const char *relativePath);
int NativeContentImport_SetCharacterAnimation(size_t index, int animation, int source);
int NativeContentImport_SetCharacterVoices(size_t index, int source, bool muteMissing);

/* One local import job at a time. All returned text remains owned by the job. */
int NativeContentImport_Start(const char *assets, const char *patch, NativeCharacterRetailLookup retail);
/* Review jobs keep their validated candidates private until Commit or Discard. The tracks get
   their minimaps, for which the game tells the slow terrain. */
int NativeContentImport_StartReview(const char *assets, const char *patch, NativeCharacterRetailLookup retail,
                                    NativeTrackMinimapSlowTerrain isSlow);
/* Folder imports use the same temporary review and publication transaction. */
enum ExpandedLngString NativeContentImport_PrepareFolder(const char *assets, const char *source, NativeTrackMinimapSlowTerrain isSlow);
enum ExpandedLngString NativeContentImport_PrepareCharacterFolder(const char *assets, const char *source, NativeCharacterRetailLookup retail);
/* The original diagnostic if the only candidate was the unchanged retail adventure. */
enum ExpandedLngString NativeContentImport_EmptyReviewError(void);
/* The track search error of a review that kept other candidates, or OK. */
enum ExpandedLngString NativeContentImport_TrackError(void);
const char *NativeContentImport_ReviewDirectory(void);
size_t NativeContentImport_ReviewTrackCount(void);
/* identity is the candidate's stable registry identity, not its transient ID. */
int NativeContentImport_ReviewSetMusic(const char *identity, const char *source);
const char *NativeContentImport_ReviewMusic(const char *identity);
/* Tracks already installed start out excluded, since they could not be installed again. */
int NativeContentImport_ReviewIncluded(const char *identity);
int NativeContentImport_ReviewSetIncluded(const char *identity, int included);
enum ExpandedLngString NativeContentImport_ReviewCommit(void);
int NativeContentImport_ReviewCommitStart(void);
/* Transfers a completed background scan to the caller: the tracks to review, or the library after installing. */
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
