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
/* Decode the track's preview into a VRAM rectangle. */
int NativeTrackPreview_Load(const struct NativeTrackMetadata *track, int x, int y, int width, int height, int widescreenFactor);

#endif
