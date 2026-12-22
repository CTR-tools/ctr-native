#ifndef CTR_NATIVE_LEVEL_FACES_H
#define CTR_NATIVE_LEVEL_FACES_H

#include <platform/native_renderer_types.h>
#include <psx/libgpu.h>
#include <stdlib.h>
#include <string.h>

// Only the link participates in the OT. The payload addresses a resident
// block and its corners, in triangle-strip order, with the original UV words.
// Bits 0 and 4 identify the camera even when buckets interleave players.
enum { NATIVE_LEVEL_TRI = 0xc4, NATIVE_LEVEL_QUAD = 0xcc, NATIVE_LEVEL_BLEND = 2, NATIVE_LEVEL_VIEW_MASK = 0x11 };

static inline u8 NativeLevel_ViewBits(unsigned view)
{
	return (view & 1) | ((view & 2) << 3);
}

static inline unsigned NativeLevel_ViewIndex(u8 code)
{
	return (code & 1) | ((code >> 3) & 2);
}

struct NativeLevelCommand
{
	u32 link;
	u8 base[3], code;
	u8 corners[4];
	u32 uv[3];
};
enum { NATIVE_LEVEL_WORDS = sizeof(struct NativeLevelCommand) / sizeof(u32) - 1 };

// A generated command addresses shared points in a subdivision grid instead
// of resident corners. Its base is a 24-bit vertex index, never a borrowed pointer.
// Corner 1 reserves three high bits for depth bias in OT units.
enum { NATIVE_LEVEL_PRIORITY_SHIFT = 5, NATIVE_LEVEL_CORNER_MASK = (1 << NATIVE_LEVEL_PRIORITY_SHIFT) - 1 };
enum { NATIVE_LEVEL_BACKGROUND = 0x40, NATIVE_LEVEL_GENERATED = 0x80, NATIVE_LEVEL_BASE_LIMIT = 1u << 24 };
struct NativeLevelPoint
{
	float pos[3];
	u8 rgb[3];
};

struct NativeLevelTexture
{
	u16 page, clut;
	u8 format, left, top, right, bottom;
};

struct NativeLevelFaces
{
	struct NativeLevelTexture water;
	float viewRows[4][3][4];
	float lens[4][3];
	unsigned viewCount, currentView;
	struct NativeLevelPoint *points;
	size_t pointCount, pointCapacity;
#if defined(CTR_DIAGNOSTICS)
	unsigned generated, candidates, matched, draws, replayDraws;
	bool replay;
#endif
};

static struct NativeLevelFaces nativeLevelFaces;
static struct NativeLevelFaces nativeSampleFaces;

// Validation redraws can run before the confirmed OT is consumed.
static inline void NativeLevelFaces_SwapSample(bool redrawLevel)
{
	// HUD-only samples replay the confirmed track commands and their generated points.
	if (!redrawLevel)
	{
		return;
	}
	struct NativeLevelFaces saved = nativeLevelFaces;
	nativeLevelFaces = nativeSampleFaces;
	nativeSampleFaces = saved;
}

static inline void NativeLevelFaces_Release(struct NativeLevelFaces *faces)
{
	free(faces->points);
	*faces = (struct NativeLevelFaces){0};
}

static inline void NativeLevelFaces_Begin(struct NativeLevelFaces *faces)
{
	faces->water = (struct NativeLevelTexture){0};
	faces->viewCount = 0;
	faces->currentView = 0;
	faces->pointCount = 0;
}

static inline struct NativeLevelPoint *NativeLevelFaces_AppendPoints(struct NativeLevelFaces *faces, size_t count)
{
	if (count > NATIVE_LEVEL_BASE_LIMIT - faces->pointCount)
	{
		return NULL;
	}
	size_t end = faces->pointCount + count;
	if (end > faces->pointCapacity)
	{
		enum { INITIAL_POINT_CAPACITY = 1024 };
		size_t capacity = faces->pointCapacity ? faces->pointCapacity * 2 : INITIAL_POINT_CAPACITY;
		if (capacity < end)
		{
			capacity = end;
		}
		struct NativeLevelPoint *points = realloc(faces->points, capacity * sizeof(*points));
		if (!points)
		{
			return NULL;
		}
		faces->points = points;
		faces->pointCapacity = capacity;
	}
	faces->pointCount = end;
	return faces->points + end - count;
}

#if defined(CTR_DIAGNOSTICS)
static inline void NativeLevelFaces_CountDraw(struct NativeLevelFaces *faces)
{
	if (faces->replay)
	{
		faces->replayDraws++;
	}
	else
	{
		faces->draws++;
	}
}
#endif

#endif
