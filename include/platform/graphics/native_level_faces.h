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
enum { NATIVE_LEVEL_GENERATED = 0x80, NATIVE_LEVEL_BASE_LIMIT = 1u << 24 };
struct NativeLevelPoint
{
	float pos[3];
	u8 rgb[3];
};

// Direct level packets are allocated in ascending address order but consumed
// in OT order. Keep the references outside the game's packet memory.
struct NativeLevelFace
{
	uintptr_t packet;
	u32 slot[4];
	u8 rgb[4][3];
	int count;
};

struct NativeLevelFaces
{
	float viewRows[4][3][4];
	float lens[4][3];
	unsigned viewCount, currentView;
	float offset[2];
	bool hasProjection, hasOffset;
	bool direct;
	struct NativeLevelFace *items;
	struct NativeLevelPoint *points;
	size_t pointCount, pointCapacity;
	size_t capacity, used;
	uintptr_t first;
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
	free(faces->items);
	free(faces->points);
	*faces = (struct NativeLevelFaces){0};
}

static inline void NativeLevelFaces_Begin(struct NativeLevelFaces *faces)
{
	faces->used = 0;
	faces->viewCount = 0;
	faces->currentView = 0;
	faces->pointCount = 0;
	faces->hasProjection = false;
	faces->hasOffset = false;
	faces->direct = false;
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

static inline void NativeLevelFaces_Add(struct NativeLevelFaces *faces, const struct NativeLevelFace *face)
{
	if (!faces->used)
	{
		faces->first = face->packet;
	}
	if (face->packet < faces->first)
	{
		return;
	}
	size_t index = (face->packet - faces->first) / sizeof(POLY_GT3);
	if (index < faces->used || index >= SIZE_MAX / sizeof(*faces->items))
	{
		return;
	}
	if (index >= faces->capacity)
	{
		enum { INITIAL_FACE_CAPACITY = 256 };
		size_t capacity = faces->capacity ? faces->capacity * 2 : INITIAL_FACE_CAPACITY;
		if (capacity <= index)
		{
			capacity = index + 1;
		}
		if (capacity > SIZE_MAX / sizeof(*faces->items))
		{
			return;
		}
		struct NativeLevelFace *items = realloc(faces->items, capacity * sizeof(*items));
		if (!items)
		{
			return;
		}
		faces->items = items;
		faces->capacity = capacity;
	}
	while (faces->used < index)
	{
		faces->items[faces->used++].packet = 0;
	}
	faces->items[index] = *face;
	faces->used = index + 1;
#if defined(CTR_DIAGNOSTICS)
	faces->matched++;
#endif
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
static inline void NativeLevelFaces_Apply(struct NativeLevelFaces *faces, const void *packet, GrVertex *vertices, int count)
{
	size_t index = ((uintptr_t)packet - faces->first) / sizeof(POLY_GT3);
	if (index >= faces->used)
	{
		return;
	}
	const struct NativeLevelFace *face = &faces->items[index];
	if (face->packet != (uintptr_t)packet || face->count != count)
	{
		return;
	}
	for (int i = 0; i < count; i++)
	{
		if (memcmp(&vertices[i].r, face->rgb[i], 3) || vertices[i].a != 255)
		{
			return;
		}
	}
	// The probe shader decodes the index-buffer offset from RGB. Classic
	// vertex colors always have full alpha, including unshaded polygons.
	for (int i = 0; i < count; i++)
	{
		u32 slot = face->slot[i];
		vertices[i].r = (u8)slot;
		vertices[i].g = (u8)(slot >> 8);
		vertices[i].b = (u8)(slot >> 16);
		vertices[i].a = 0;
	}
#if defined(CTR_DIAGNOSTICS)
	NativeLevelFaces_CountDraw(faces);
#endif
}

#endif
