#include <platform/custom-tracks/native_track_preview.h>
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
};

static int TrackPreview_Path(const struct NativeTrackMetadata *track, const char *name, char *path, size_t size)
{
	if (track == NULL || track->vrmPath == NULL)
	{
		return 0;
	}
	const char *slash = strrchr(track->vrmPath, '/');
	const char *backslash = strrchr(track->vrmPath, '\\');
	if (backslash != NULL && (slash == NULL || backslash > slash))
	{
		slash = backslash;
	}
	if (slash == NULL)
	{
		return 0;
	}
	int length = snprintf(path, size, "%.*s%s", (int)(slash - track->vrmPath + 1), track->vrmPath, name);
	return length >= 0 && (size_t)length < size;
}

/* The installed preview file, preferring the one the game writes. */
static int TrackPreview_Find(const struct NativeTrackMetadata *track, char *path, size_t size)
{
	static const char *names[] = {"preview.png", "preview.jpg"};
	for (size_t i = 0; i < SDL_arraysize(names); i++)
	{
		SDL_PathInfo info;
		if (TrackPreview_Path(track, names[i], path, size) && SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE)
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
	if (image == NULL || image->w <= 0 || image->h <= 0 || !TrackPreview_Path(track, "preview.png", path, sizeof(path)) ||
	    !TrackPreview_Path(track, "preview.tmp", temporary, sizeof(temporary)))
	{
		return 0;
	}
	SDL_Surface *canvas = SDL_CreateSurface(NATIVE_TRACK_PREVIEW_WIDTH, NATIVE_TRACK_PREVIEW_HEIGHT, SDL_PIXELFORMAT_RGB24);
	if (canvas == NULL)
	{
		return 0;
	}
	SDL_Rect target = {0, 0, canvas->w, canvas->h};
	if ((long long)image->w * canvas->h > (long long)image->h * canvas->w)
	{
		target.h = SDL_max(1, (int)((long long)canvas->w * image->h / image->w));
		target.y = (canvas->h - target.h) / 2;
	}
	else
	{
		target.w = SDL_max(1, (int)((long long)canvas->h * image->w / image->h));
		target.x = (canvas->w - target.w) / 2;
	}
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
	int drawWidth = width;
	int drawHeight = height;
	if ((long long)imageWidth * height * pixelHeight > (long long)imageHeight * width * pixelWidth)
	{
		drawHeight = (int)((long long)width * pixelWidth * imageHeight / (pixelHeight * imageWidth));
	}
	else
	{
		drawWidth = (int)((long long)height * pixelHeight * imageWidth / (pixelWidth * imageHeight));
	}
	if (drawWidth < 1)
	{
		drawWidth = 1;
	}
	if (drawHeight < 1)
	{
		drawHeight = 1;
	}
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
