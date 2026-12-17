#pragma once

#include <platform/native_renderer_types.h>
#include <psx/libgpu.h>
#include <stdbool.h>
#include <string.h>

// The sample mirror persists across redraws. Writes to either CPU mirror
// (including GPU readbacks) make the same rows diverge until the next sample.
struct NativeVramMirror
{
	bool changed[VRAM_HEIGHT];
};

static inline void NativeVramMirror_Mark(struct NativeVramMirror *mirror, int y, int height)
{
	memset(mirror->changed + y, true, height * sizeof(*mirror->changed));
}

static inline void NativeVramMirror_Sync(struct NativeVramMirror *mirror, u16 *sample, const u16 *live)
{
	for (int y = 0; y < VRAM_HEIGHT;)
	{
		if (!mirror->changed[y])
		{
			y++;
			continue;
		}
		const int first = y;
		do
		{
			mirror->changed[y++] = false;
		} while (y < VRAM_HEIGHT && mirror->changed[y]);
		memcpy(sample + first * VRAM_WIDTH, live + first * VRAM_WIDTH, (y - first) * VRAM_WIDTH * sizeof(*live));
	}
}

// GPU writes can bypass the CPU mirror. Include uploads and framebuffer
// feedback from both sides in a single blit, preserving untouched texels.
static inline void NativeVram_IncludeWrite(RECT16 *bounds, RECT16 rect)
{
	if (!bounds->w)
	{
		*bounds = rect;
		return;
	}
	int right = bounds->x + bounds->w;
	int bottom = bounds->y + bounds->h;
	if (rect.x < bounds->x)
	{
		bounds->x = rect.x;
	}
	if (rect.y < bounds->y)
	{
		bounds->y = rect.y;
	}
	if (rect.x + rect.w > right)
	{
		right = rect.x + rect.w;
	}
	if (rect.y + rect.h > bottom)
	{
		bottom = rect.y + rect.h;
	}
	bounds->w = right - bounds->x;
	bounds->h = bottom - bounds->y;
}
