#pragma once

#include <common.h>
#include <platform/graphics/native_screen_draw.h>

static inline struct NativeScreenImage *ScreenImage_Init(void *start, const struct Icon *icon, const Point *points,
                                                          u16 page, bool blend, u8 code)
{
	struct NativeScreenImage *image = start;
	image->code = code;
	image->blend = blend;
	image->page = page;
	image->clut = icon->texLayout.clut;
	image->reserved = 0;
	memcpy(image->points, points, sizeof(image->points));
	memcpy(image->uv[0], &icon->texLayout.u0, 2);
	memcpy(image->uv[1], &icon->texLayout.u1, 2);
	memcpy(image->uv[2], &icon->texLayout.u2, 2);
	memcpy(image->uv[3], &icon->texLayout.u3, 2);
	return image;
}

static inline u16 ScreenImage_Page(const struct Icon *icon, int transparency)
{
	const u16 page = icon->texLayout.tpage;
	enum { BLEND_MASK = 0x60, BLEND_SHIFT = 5 };
	return transparency ? (page & ~BLEND_MASK) | ((u32)(transparency - 1) << BLEND_SHIFT) : page;
}

static inline struct NativeScreenFlat *ScreenImage_Flat(void *start, const struct Icon *icon, Point a, Point b,
                                                       u16 page, bool blend, u32 color)
{
	const Point points[] = {a, {b.x, a.y}, {a.x, b.y}, b};
	struct NativeScreenFlat *flat = start;
	ScreenImage_Init(start, icon, points, page, blend, NATIVE_SCREEN_FLAT);
	flat->color = color;
	CTR_GPU_WriteTagWord(flat, NativeCommand_Header(NATIVE_SCREEN_FLAT_WORDS));
	return flat;
}

static inline void ScreenImage_Rect(struct NativeScreenFlat *flat, Point a, Point b, u16 page, bool blend, u32 color,
                                    u8 u0, u8 v0, u8 u1, u8 v1)
{
	*flat = (struct NativeScreenFlat){
	    .image = {.code = NATIVE_SCREEN_FLAT, .page = page, .blend = blend,
	              .points = {a, {b.x, a.y}, {a.x, b.y}, b}, .uv = {{u0, v0}, {u1, v0}, {u0, v1}, {u1, v1}}},
	    .color = color,
	};
	CTR_GPU_WriteTagWord(flat, NativeCommand_Header(NATIVE_SCREEN_FLAT_WORDS));
}

static inline void ScreenImage_Rotate(Point *out, const Point *corners, int turns)
{
	static const u8 order[4][4] = {{0, 1, 2, 3}, {2, 0, 3, 1}, {3, 2, 1, 0}, {1, 3, 0, 2}};
	for (int i = 0; i < 4; i++)
	{
		out[i] = corners[order[turns & 3][i]];
	}
}
