#pragma once

#include <platform/native_renderer_types.h>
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
