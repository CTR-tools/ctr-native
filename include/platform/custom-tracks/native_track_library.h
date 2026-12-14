#ifndef CTR_NATIVE_TRACK_LIBRARY_H
#define CTR_NATIVE_TRACK_LIBRARY_H

#include <stddef.h>
#include <platform/custom-tracks/native_track_registry.h>

/* Retail level ID of Crash Cove, the fallback when no local SCA exists. */
enum { NATIVE_TRACK_DEFAULT_RETAIL_MUSIC = 3 };
/* Retail level IDs with their own music: the circuits, then the battle arenas. */
enum { NATIVE_TRACK_RETAIL_MUSIC_COUNT = 25 };
/* "track:" and the hashes of the LEV and the VRM. */
enum { NATIVE_TRACK_CONTENT_IDENTITY_BYTES = 40 };
enum { NATIVE_TRACK_RELIC_COUNT = 3, NATIVE_TRACK_RELIC_TEXT_BYTES = 9 };

struct NativeTrackScanResult
{
	size_t installed;
	size_t rejected;
};

/* Reads optional track.ini and filesystem metadata only, never track content.
   The caller owns the returned registry. An unreadable directory returns NULL. */
struct NativeTrackRegistry *NativeTrackLibrary_Scan(const char *directory, struct NativeTrackScanResult *result);

/* Add one prepared directory using name for its fallback title and identity. */
int NativeTrackLibrary_ReadDirectory(struct NativeTrackRegistry *registry, const char *directory, const char *name);

/* Replace the scan outside gameplay, with no retained metadata pointers.
   Failure leaves the previous registry live. */
int NativeTrackLibrary_Refresh(const char *directory, struct NativeTrackScanResult *result);
/* Reads one track again after an edit, without scanning the others. A NULL registry is the
   installed library. `track` is freed on success. */
int NativeTrackLibrary_Reload(struct NativeTrackRegistry *registry, const struct NativeTrackMetadata *track);
/* Takes ownership on the main thread, after an off-thread scan completes.
   Invalid explicit music values are replaced by the local SCA or Crash Cove;
   manifest write failures are logged and retried on the next publication. */
void NativeTrackLibrary_Replace(struct NativeTrackRegistry *replacement);
const struct NativeTrackRegistry *NativeTrackLibrary_Current(void);
/* Make Current() answer with a borrowed registry, such as a review candidate
 * about to be loaded as a level. NULL returns to the installed library. */
void NativeTrackLibrary_Override(const struct NativeTrackRegistry *registry);
/* Trims trailing separators in place and returns the last component. */
const char *NativeTrackLibrary_FolderName(char *path);
/* A file inside the track's own folder; an empty name gives the folder. */
int NativeTrackLibrary_TrackPath(const struct NativeTrackMetadata *track, const char *name, char *path, size_t size);
int NativeTrackLibrary_IsEnabled(const struct NativeTrackMetadata *track);
int NativeTrackLibrary_SetEnabled(const struct NativeTrackMetadata *track, int enabled);
/* Delete an installed track directory and refresh the registry. */
int NativeTrackLibrary_Delete(const struct NativeTrackMetadata *track, const char *directory);
/* Missing or invalid selections retain the original custom-audio fallback. */
int NativeTrackLibrary_Music(const struct NativeTrackMetadata *track);
int NativeTrackLibrary_SetDetails(const struct NativeTrackMetadata *track, const char *title, const char *author);
/* Saves an identity made from the LEV and the VRM, the same wherever the track comes from. Only while
   importing: saves and records refer to installed identities. */
int NativeTrackLibrary_SetContentIdentity(const struct NativeTrackMetadata *track, char identity[NATIVE_TRACK_CONTENT_IDENTITY_BYTES]);
int NativeTrackLibrary_ValidText(const char *text, int allowEmpty);
int NativeTrackLibrary_WriteMetadata(const struct NativeTrackMetadata *track, const char *title, const char *author,
                                     int retail, int custom);
int NativeTrackLibrary_SetMusic(const struct NativeTrackMetadata *track, int retail, int custom);
int NativeTrackLibrary_ParseRelicTime(const char *text, unsigned int *hundredths);
void NativeTrackLibrary_FormatRelicTime(unsigned int hundredths, char *text, size_t size);
unsigned int NativeTrackLibrary_RelicTime(const struct NativeTrackMetadata *track, int tier);
int NativeTrackLibrary_RelicTargetTime(const struct NativeTrackMetadata *track, int tier);
int NativeTrackLibrary_SetRelicTime(const struct NativeTrackMetadata *track, int tier, const char *text);
int NativeTrackLibrary_TrackRomLod(const struct NativeTrackMetadata *track);
int NativeTrackLibrary_SetTrackRomLod(const struct NativeTrackMetadata *track, int mode);
int NativeTrackLibrary_SetMinimap(const struct NativeTrackMetadata *track, int choice);
/* Unknown source modes remain selectable; explicit lists must include time_trial. */
/* Arcade and VS require positive LEV detection, not just source tags. */
int NativeTrackLibrary_AllowsDetectedMode(const struct NativeTrackMetadata *track, unsigned int mode);
// Whether menus may offer the track for a mode.
static inline int NativeTrackLibrary_IsOffered(const struct NativeTrackMetadata *track, unsigned int mode)
{
	return NativeTrackLibrary_IsEnabled(track) && NativeTrackLibrary_AllowsDetectedMode(track, mode);
}
void NativeTrackLibrary_Shutdown(void);

#endif
