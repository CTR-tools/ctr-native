#ifndef CTR_NATIVE_TRACK_PREVIEW_H
#define CTR_NATIVE_TRACK_PREVIEW_H

#include <platform/custom-tracks/native_track_registry.h>

/* Game units cannot include SDL headers. */
struct SDL_Surface;

/* Saved previews are always this size; the track select box is close to 4:3. */
enum
{
	NATIVE_TRACK_PREVIEW_WIDTH = 640,
	NATIVE_TRACK_PREVIEW_HEIGHT = 480,
};

/* These run the game as a helper that only writes one track's preview and exits:
   "--capture-preview <track folder>" unseen, from the start line, and
   "--acquire-preview <track folder>" in a window, from wherever the player flies. */
#define NATIVE_TRACK_PREVIEW_CAPTURE_ARG "--capture-preview"
#define NATIVE_TRACK_PREVIEW_ACQUIRE_ARG "--acquire-preview"
/* A helper's exit status. Closing its window exits with 0, which cancels. */
enum
{
	NATIVE_TRACK_PREVIEW_EXIT_CANCELLED = 0,
	NATIVE_TRACK_PREVIEW_EXIT_FAILED = 1,
	NATIVE_TRACK_PREVIEW_EXIT_SAVED = 10,
};
/* Reads the argument and remembers the program to start captures with.
   Returns false for an argument without a folder. */
bool NativeTrackPreview_ParseCaptureArgs(int argc, char **argv);
/* The folder to capture, or NULL when the game runs normally. */
const char *NativeTrackPreview_CaptureDirectory(void);
/* True for the helper the player flies around in. */
bool NativeTrackPreview_Acquiring(void);
/* A registry holding only the track in that folder, owned by the caller. */
struct NativeTrackRegistry *NativeTrackPreview_CaptureRegistry(void);

enum NativeTrackPreviewCapture
{
	NATIVE_TRACK_PREVIEW_CAPTURE_IDLE,
	NATIVE_TRACK_PREVIEW_CAPTURE_RUNNING,
	NATIVE_TRACK_PREVIEW_CAPTURE_SAVED,
	NATIVE_TRACK_PREVIEW_CAPTURE_FAILED,
	NATIVE_TRACK_PREVIEW_CAPTURE_CANCELLED,
};

/* Write the track's preview in a helper process, one at a time. */
bool NativeTrackPreview_StartCapture(const struct NativeTrackMetadata *track);
bool NativeTrackPreview_StartAcquire(const struct NativeTrackMetadata *track);
/* An end state is reported once, then IDLE. */
enum NativeTrackPreviewCapture NativeTrackPreview_PollCapture(void);
void NativeTrackPreview_CancelCapture(void);

/* The preview lives beside the track files: preview.png, which the game writes,
   takes precedence over an author's preview.jpg. */
int NativeTrackPreview_Exists(const struct NativeTrackMetadata *track);
/* Fit the image into preview.png with black bars, keeping its proportions.
   Failure leaves any previous preview in place. */
int NativeTrackPreview_Save(const struct NativeTrackMetadata *track, struct SDL_Surface *image);
/* Save the frame requested from the renderer on the previous frame. */
int NativeTrackPreview_SaveCapture(const struct NativeTrackMetadata *track);
/* Save a PNG, JPEG or BMP file chosen by the player. */
int NativeTrackPreview_Import(const struct NativeTrackMetadata *track, const char *source);
/* The loaded preview: one host texture and where it sits inside a menu box. */
struct NativeTrackPreviewImage
{
	unsigned int texture;
	int x, y, width, height;
	unsigned int serial;
};

/* Load the track's preview at full colour for a box measured in menu pixels. */
int NativeTrackPreview_Load(const struct NativeTrackMetadata *track, int width, int height, int widescreenFactor,
                            struct NativeTrackPreviewImage *shown);
/* False once a later load has reused the texture. */
bool NativeTrackPreview_IsCurrent(const struct NativeTrackPreviewImage *shown);

#endif
