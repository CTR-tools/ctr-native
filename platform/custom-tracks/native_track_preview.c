#include <platform/custom-tracks/native_track_preview.h>
#include <platform/custom-tracks/native_track_library.h>
#include <platform/native_renderer.h>
#include <psx/libgte.h>
#include <psx/libgpu.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "native_track_jpeg_decoder.h"

enum
{
	NATIVE_TRACK_PREVIEW_PATH_BYTES = 1024,
	/* Applies to installed previews and to the files a player imports. */
	NATIVE_TRACK_PREVIEW_FILE_LIMIT = 32 * 1024 * 1024,
	/* The 512x216 menu is presented at 4:3, so its pixels are not square. */
	NATIVE_TRACK_PREVIEW_PIXEL_ASPECT_NUM = 9,
	NATIVE_TRACK_PREVIEW_PIXEL_ASPECT_DEN = 16,
	NATIVE_TRACK_PREVIEW_FACTOR_SCALE = 1000,
	NATIVE_TRACK_PREVIEW_CAPTURE_TIMEOUT_MS = 60 * 1000,
};

/* Largest size of the given aspect inside a box. */
static void TrackPreview_Fit(long long aspectWidth, long long aspectHeight, int boxWidth, int boxHeight, int *width, int *height)
{
	*width = boxWidth;
	*height = boxHeight;
	if (aspectWidth * boxHeight > aspectHeight * boxWidth)
	{
		*height = SDL_max(1, (int)(boxWidth * aspectHeight / aspectWidth));
	}
	else
	{
		*width = SDL_max(1, (int)(boxHeight * aspectWidth / aspectHeight));
	}
}

/* The installed preview file, preferring the one the game writes. */
static int TrackPreview_Find(const struct NativeTrackMetadata *track, char *path, size_t size)
{
	static const char *names[] = {"preview.png", "preview.jpg"};
	for (size_t i = 0; i < SDL_arraysize(names); i++)
	{
		SDL_PathInfo info;
		if (NativeTrackLibrary_TrackPath(track, names[i], path, size) && SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE)
		{
			return 1;
		}
	}
	return 0;
}

/* SDL reads PNG and BMP but not JPEG. The caller destroys the surface. */
static SDL_Surface *TrackPreview_DecodeJpeg(const unsigned char *bytes, int size)
{
	int width, height, components;
	unsigned char *pixels = stbi_load_from_memory(bytes, size, &width, &height, &components, 3);
	if (pixels == NULL)
	{
		return NULL;
	}
	SDL_Surface *view = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_RGB24, pixels, width * 3);
	SDL_Surface *owned = view != NULL ? SDL_DuplicateSurface(view) : NULL;
	SDL_DestroySurface(view);
	stbi_image_free(pixels);
	return owned;
}

/* Returns an RGB24 surface chosen by content, not by file extension. */
static SDL_Surface *TrackPreview_Decode(const char *path)
{
	SDL_PathInfo info;
	if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE || info.size == 0 || info.size > NATIVE_TRACK_PREVIEW_FILE_LIMIT)
	{
		return NULL;
	}
	size_t size;
	unsigned char *bytes = SDL_LoadFile(path, &size);
	if (bytes == NULL)
	{
		return NULL;
	}
	SDL_Surface *image = size >= 2 && bytes[0] == 0xff && bytes[1] == 0xd8 ? TrackPreview_DecodeJpeg(bytes, (int)size) : SDL_LoadSurface(path);
	SDL_free(bytes);
	if (image == NULL)
	{
		return NULL;
	}
	SDL_Surface *rgb = SDL_ConvertSurface(image, SDL_PIXELFORMAT_RGB24);
	SDL_DestroySurface(image);
	return rgb;
}

int NativeTrackPreview_Exists(const struct NativeTrackMetadata *track)
{
	char path[NATIVE_TRACK_PREVIEW_PATH_BYTES];
	return TrackPreview_Find(track, path, sizeof(path));
}

int NativeTrackPreview_Save(const struct NativeTrackMetadata *track, SDL_Surface *image)
{
	char path[NATIVE_TRACK_PREVIEW_PATH_BYTES], temporary[NATIVE_TRACK_PREVIEW_PATH_BYTES];
	if (image == NULL || image->w <= 0 || image->h <= 0 || !NativeTrackLibrary_TrackPath(track, "preview.png", path, sizeof(path)) ||
	    !NativeTrackLibrary_TrackPath(track, "preview.tmp", temporary, sizeof(temporary)))
	{
		return 0;
	}
	SDL_Surface *canvas = SDL_CreateSurface(NATIVE_TRACK_PREVIEW_WIDTH, NATIVE_TRACK_PREVIEW_HEIGHT, SDL_PIXELFORMAT_RGB24);
	if (canvas == NULL)
	{
		return 0;
	}
	SDL_Rect target;
	TrackPreview_Fit(image->w, image->h, canvas->w, canvas->h, &target.w, &target.h);
	target.x = (canvas->w - target.w) / 2;
	target.y = (canvas->h - target.h) / 2;
	/* Copy rather than blend, so transparency cannot depend on the blank canvas. */
	int saved = SDL_FillSurfaceRect(canvas, NULL, SDL_MapSurfaceRGB(canvas, 0, 0, 0)) &&
	            SDL_SetSurfaceBlendMode(image, SDL_BLENDMODE_NONE) &&
	            SDL_BlitSurfaceScaled(image, NULL, canvas, &target, SDL_SCALEMODE_LINEAR) && SDL_SavePNG(canvas, temporary) &&
	            SDL_RenamePath(temporary, path);
	SDL_DestroySurface(canvas);
	if (!saved)
	{
		SDL_RemovePath(temporary);
	}
	return saved;
}

static const char *s_captureDirectory;
static const char *s_programName;
static SDL_Process *s_captureProcess;
static Uint64 s_captureStarted;
/* In a helper, and for the running child, respectively. */
static bool s_acquiring;
static bool s_captureInteractive;

bool NativeTrackPreview_ParseCaptureArgs(int argc, char **argv)
{
	/* Only the file name: SDL knows the folder, wherever we were started from. */
	s_programName = argc > 0 ? argv[0] : NULL;
	for (const char *c = s_programName; c != NULL && *c != 0; c++)
	{
		if (*c == '/' || *c == 92)
		{
			s_programName = c + 1;
		}
	}
	for (int i = 1; i < argc; i++)
	{
		bool acquire = strcmp(argv[i], NATIVE_TRACK_PREVIEW_ACQUIRE_ARG) == 0;
		if (acquire || strcmp(argv[i], NATIVE_TRACK_PREVIEW_CAPTURE_ARG) == 0)
		{
			if (i + 1 >= argc)
			{
				return false;
			}
			s_captureDirectory = argv[i + 1];
			s_acquiring = acquire;
		}
	}
	return true;
}

const char *NativeTrackPreview_CaptureDirectory(void)
{
	return s_captureDirectory;
}

bool NativeTrackPreview_Acquiring(void)
{
	return s_acquiring;
}

struct NativeTrackRegistry *NativeTrackPreview_CaptureRegistry(void)
{
	char path[1024];
	int length = s_captureDirectory != NULL ? snprintf(path, sizeof(path), "%s", s_captureDirectory) : -1;
	if (length <= 0 || (size_t)length >= sizeof(path))
	{
		return NULL;
	}
	while (length > 1 && (path[length - 1] == '/' || path[length - 1] == '\\'))
	{
		path[--length] = '\0';
	}
	/* The folder name is the fallback title and identity, as in a library scan. */
	char *name = path + length;
	while (name > path && name[-1] != '/' && name[-1] != '\\')
	{
		name--;
	}
	struct NativeTrackRegistry *registry = NativeTrackRegistry_Create();
	if (registry != NULL && (!NativeTrackLibrary_ReadDirectory(registry, path, name) ||
	                         NativeTrackRegistry_Count(registry) != 1))
	{
		NativeTrackRegistry_Destroy(registry);
		registry = NULL;
	}
	return registry;
}

static bool TrackPreview_StartHelper(const struct NativeTrackMetadata *track, const char *mode)
{
	char program[NATIVE_TRACK_PREVIEW_PATH_BYTES], directory[NATIVE_TRACK_PREVIEW_PATH_BYTES];
	const char *base = SDL_GetBasePath();
	if (s_captureProcess != NULL || base == NULL || s_programName == NULL || !NativeTrackLibrary_TrackPath(track, "", directory, sizeof(directory)))
	{
		return false;
	}
	int length = snprintf(program, sizeof(program), "%s%s", base, s_programName);
	if (length < 0 || (size_t)length >= sizeof(program))
	{
		return false;
	}
	const char *arguments[] = {program, mode, directory, NULL};
	s_captureProcess = SDL_CreateProcess(arguments, false);
	s_captureStarted = SDL_GetTicks();
	s_captureInteractive = strcmp(mode, NATIVE_TRACK_PREVIEW_ACQUIRE_ARG) == 0;
	return s_captureProcess != NULL;
}

bool NativeTrackPreview_StartCapture(const struct NativeTrackMetadata *track)
{
	return TrackPreview_StartHelper(track, NATIVE_TRACK_PREVIEW_CAPTURE_ARG);
}

bool NativeTrackPreview_StartAcquire(const struct NativeTrackMetadata *track)
{
	return TrackPreview_StartHelper(track, NATIVE_TRACK_PREVIEW_ACQUIRE_ARG);
}

void NativeTrackPreview_CancelCapture(void)
{
	if (s_captureProcess != NULL)
	{
		SDL_KillProcess(s_captureProcess, true);
		SDL_WaitProcess(s_captureProcess, true, NULL);
		SDL_DestroyProcess(s_captureProcess);
		s_captureProcess = NULL;
	}
}

enum NativeTrackPreviewCapture NativeTrackPreview_PollCapture(void)
{
	if (s_captureProcess == NULL)
	{
		return NATIVE_TRACK_PREVIEW_CAPTURE_IDLE;
	}
	int status = 0;
	if (!SDL_WaitProcess(s_captureProcess, false, &status))
	{
		/* The player takes as long as they like to find a view. */
		if (s_captureInteractive || SDL_GetTicks() - s_captureStarted < NATIVE_TRACK_PREVIEW_CAPTURE_TIMEOUT_MS)
		{
			return NATIVE_TRACK_PREVIEW_CAPTURE_RUNNING;
		}
		NativeTrackPreview_CancelCapture();
		return NATIVE_TRACK_PREVIEW_CAPTURE_FAILED;
	}
	SDL_DestroyProcess(s_captureProcess);
	s_captureProcess = NULL;
	if (status == NATIVE_TRACK_PREVIEW_EXIT_SAVED)
	{
		return NATIVE_TRACK_PREVIEW_CAPTURE_SAVED;
	}
	bool cancelled = s_captureInteractive && status == NATIVE_TRACK_PREVIEW_EXIT_CANCELLED;
	return cancelled ? NATIVE_TRACK_PREVIEW_CAPTURE_CANCELLED : NATIVE_TRACK_PREVIEW_CAPTURE_FAILED;
}

int NativeTrackPreview_SaveCapture(const struct NativeTrackMetadata *track)
{
	SDL_Surface *frame = NativeRenderer_TakeFrameCapture(NATIVE_TRACK_PREVIEW_WIDTH, NATIVE_TRACK_PREVIEW_HEIGHT);
	int saved = frame != NULL && NativeTrackPreview_Save(track, frame);
	SDL_DestroySurface(frame);
	return saved;
}

int NativeTrackPreview_Import(const struct NativeTrackMetadata *track, const char *source)
{
	SDL_Surface *image = source != NULL ? TrackPreview_Decode(source) : NULL;
	int saved = image != NULL && NativeTrackPreview_Save(track, image);
	SDL_DestroySurface(image);
	return saved;
}

int NativeTrackPreview_Load(const struct NativeTrackMetadata *track, int x, int y, int width, int height, int widescreenFactor)
{
	char path[NATIVE_TRACK_PREVIEW_PATH_BYTES];
	if (width <= 0 || height <= 0 || widescreenFactor <= 0 || x < 0 || y < 0 || x + width > 1024 || y + height > 512 ||
	    !TrackPreview_Find(track, path, sizeof(path)))
	{
		return 0;
	}
	SDL_Surface *image = TrackPreview_Decode(path);
	if (image == NULL)
	{
		return 0;
	}
	u16 *vram = malloc((size_t)width * height * sizeof(*vram));
	if (vram == NULL)
	{
		SDL_DestroySurface(image);
		return 0;
	}
	int imageWidth = image->w;
	int imageHeight = image->h;
	/* Fit the whole image, accounting for presentation and non-square pixels. */
	long long pixelWidth = NATIVE_TRACK_PREVIEW_PIXEL_ASPECT_NUM * NATIVE_TRACK_PREVIEW_FACTOR_SCALE;
	long long pixelHeight = (long long)NATIVE_TRACK_PREVIEW_PIXEL_ASPECT_DEN * widescreenFactor;
	int drawWidth, drawHeight;
	TrackPreview_Fit(imageWidth * pixelHeight, imageHeight * pixelWidth, width, height, &drawWidth, &drawHeight);
	int offsetX = (width - drawWidth) / 2;
	int offsetY = (height - drawHeight) / 2;
	for (int row = 0; row < height; row++)
	{
		for (int column = 0; column < width; column++)
		{
			if (column < offsetX || column >= offsetX + drawWidth || row < offsetY || row >= offsetY + drawHeight)
			{
				vram[row * width + column] = 0x8000;
				continue;
			}
			int sourceX = (column - offsetX) * imageWidth / drawWidth;
			int sourceY = (row - offsetY) * imageHeight / drawHeight;
			const unsigned char *pixel = (const unsigned char *)image->pixels + sourceY * image->pitch + sourceX * 3;
			vram[row * width + column] = (u16)((pixel[0] >> 3) | ((pixel[1] >> 3) << 5) | ((pixel[2] >> 3) << 10) | 0x8000);
		}
	}
	RECT16 rect = {(s16)x, (s16)y, (s16)width, (s16)height};
	LoadImage(&rect, vram);
	free(vram);
	SDL_DestroySurface(image);
	return 1;
}
