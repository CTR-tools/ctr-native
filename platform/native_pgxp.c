#include <macros.h>
#include <platform/native_pgxp.h>

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>

#include "platform/native_log.h"
#include "graphics/native_projection.h"

// Recently read or stored GTE results, for CPU code that copies SXY words around
// by value before writing them into a packet.
#define NATIVE_PGXP_RECENT_COUNT 64
// Precise vertices stored outside primitive memory (scratchpad, stack, small
// packet buffers). These are consumed quickly, so a direct-mapped cache is
// enough; a collision only costs the evicted vertex its precision.
#define NATIVE_PGXP_CACHE_BITS  12
#define NATIVE_PGXP_CACHE_COUNT (1u << NATIVE_PGXP_CACHE_BITS)

typedef struct
{
	NativePgxpVertex vertex;
	u32 generation;
} NativePgxpPrimSlot;

typedef struct
{
	const void *key;
	NativePgxpVertex vertex;
	u32 generation;
} NativePgxpCacheSlot;

typedef struct
{
	const void *start;
	size_t size;
	NativePgxpPrimSlot *slots;
	u32 generation;
} NativePgxpPrimRegion;

global_variable NativePgxpVertex s_pgxpRecent[NATIVE_PGXP_RECENT_COUNT];
global_variable u32 s_pgxpRecentGeneration[NATIVE_PGXP_RECENT_COUNT];
global_variable u32 s_pgxpRecentHead;
global_variable NativePgxpCacheSlot s_pgxpCache[NATIVE_PGXP_CACHE_COUNT];
global_variable NativePgxpPrimRegion s_pgxpRegions[NATIVE_PGXP_PRIM_REGION_COUNT];
// Shadow entries are only trusted for the frame that wrote them; the GPU parses
// every frame's packets before the next frame starts building one.
global_variable u32 s_pgxpGeneration = 1;
global_variable b32 s_pgxpWorldPhase;

void NativePgxp_SetPrimRegion(int index, const void *start, size_t size)
{
	if ((index < 0) || (index >= NATIVE_PGXP_PRIM_REGION_COUNT))
	{
		return;
	}

	NativePgxpPrimRegion *region = &s_pgxpRegions[index];
	const size_t regionSize = (start != NULL) ? (size & ~(size_t)3) : 0;

	if ((region->start == start) && (region->size == regionSize) && ((region->slots != NULL) || (regionSize == 0)))
	{
		return;
	}

	free(region->slots);
	region->start = start;
	region->generation = 1;
	region->slots = (regionSize != 0) ? (NativePgxpPrimSlot *)calloc(regionSize / sizeof(u32), sizeof(NativePgxpPrimSlot)) : NULL;
	region->size = (region->slots != NULL) ? regionSize : 0;
}

internal NativePgxpPrimSlot *NativePgxp_PrimSlot(const void *addr, u32 *generation)
{
	const uintptr_t value = (uintptr_t)addr;

	for (int i = 0; i < NATIVE_PGXP_PRIM_REGION_COUNT; i++)
	{
		const NativePgxpPrimRegion *region = &s_pgxpRegions[i];

		if ((region->slots != NULL) && (value >= (uintptr_t)region->start) && ((value - (uintptr_t)region->start) < region->size))
		{
			if (generation)
			{
				*generation = i == NATIVE_PGXP_SAMPLE_REGION ? region->generation : s_pgxpGeneration;
			}
			return &region->slots[(value - (uintptr_t)region->start) / sizeof(u32)];
		}
	}

	return NULL;
}

// The slots of the largest packet (a textured quad, tag included), for warming
// the caches before its vertices are looked up.
enum
{
	NATIVE_PGXP_PREFETCH_WORDS = 13,
	NATIVE_PGXP_CACHE_LINE = 64,
};

void NativePgxp_PrefetchShadow(const void *packet, unsigned words)
{
	const NativePgxpPrimSlot *slot = NativePgxp_PrimSlot(packet, NULL);

	if (slot == NULL)
	{
		return;
	}

	const char *bytes = (const char *)slot;
	if (words > NATIVE_PGXP_PREFETCH_WORDS)
	{
		words = NATIVE_PGXP_PREFETCH_WORDS;
	}
	for (size_t offset = 0; offset < words * sizeof(*slot); offset += NATIVE_PGXP_CACHE_LINE)
	{
		_mm_prefetch(bytes + offset, _MM_HINT_T0);
	}
}

internal NativePgxpCacheSlot *NativePgxp_CacheSlot(const void *addr, bool write);

internal void NativePgxp_SetShadow(const void *dst, NativePgxpVertex vertex)
{
	u32 generation;
	NativePgxpPrimSlot *primSlot = NativePgxp_PrimSlot(dst, &generation);

	if (primSlot != NULL)
	{
		primSlot->vertex = vertex;
		primSlot->generation = generation;
		return;
	}

	NativePgxpCacheSlot *cacheSlot = NativePgxp_CacheSlot(dst, true);
	cacheSlot->key = dst;
	cacheSlot->vertex = vertex;
	cacheSlot->generation = s_pgxpGeneration;
}

internal void NativePgxp_ClearShadow(const void *dst)
{
	NativePgxpPrimSlot *primSlot = NativePgxp_PrimSlot(dst, NULL);

	if (primSlot != NULL)
	{
		primSlot->generation = 0;
		return;
	}

	const NativePgxpCacheSlot *cacheSlot = NativePgxp_CacheSlot(dst, false);
	if (cacheSlot->key == dst)
	{
		*NativePgxp_CacheSlot(dst, true) = (NativePgxpCacheSlot){.key = dst};
	}
}

internal const NativePgxpVertex *NativePgxp_FindShadow(const void *addr, u32 value)
{
	u32 generation;
	const NativePgxpPrimSlot *primSlot = NativePgxp_PrimSlot(addr, &generation);

	if (primSlot != NULL)
	{
		return ((primSlot->generation == generation) && (primSlot->vertex.value == value)) ? &primSlot->vertex : NULL;
	}

	const NativePgxpCacheSlot *cacheSlot = NativePgxp_CacheSlot(addr, false);
	if ((cacheSlot->key == addr) && (cacheSlot->generation == s_pgxpGeneration) && (cacheSlot->vertex.value == value))
	{
		return &cacheSlot->vertex;
	}

	return NULL;
}

internal const NativePgxpVertex *NativePgxp_FindRecent(u32 value)
{
	for (u32 i = 1; i <= NATIVE_PGXP_RECENT_COUNT; i++)
	{
		const u32 index = (s_pgxpRecentHead - i) & (NATIVE_PGXP_RECENT_COUNT - 1);

		if ((s_pgxpRecentGeneration[index] == s_pgxpGeneration) && (s_pgxpRecent[index].value == value))
		{
			return &s_pgxpRecent[index];
		}
	}

	return NULL;
}

internal void NativePgxp_RememberRecent(const NativePgxpVertex *vertex)
{
	const u32 last = (s_pgxpRecentHead - 1) & (NATIVE_PGXP_RECENT_COUNT - 1);

	// Culling helpers read the same SXY registers right before the packet writer
	// does; do not let those repeats flush the history.
	if ((s_pgxpRecentGeneration[last] == s_pgxpGeneration) && (s_pgxpRecent[last].value == vertex->value) && (s_pgxpRecent[last].x == vertex->x) &&
	    (s_pgxpRecent[last].y == vertex->y) && (s_pgxpRecent[last].w == vertex->w))
	{
		return;
	}

	const u32 index = s_pgxpRecentHead++ & (NATIVE_PGXP_RECENT_COUNT - 1);
	s_pgxpRecent[index] = *vertex;
	s_pgxpRecentGeneration[index] = s_pgxpGeneration;
}

// Exact positions for vertices the game builds itself, keyed by the address of
// the s16 xyz triplet they live in. Direct-mapped: the scratchpad slots are
// reused constantly, so a collision only costs that vertex its precision until
// the next frame rewrites the slot.
#define NATIVE_PGXP_POSITION_BITS  13
#define NATIVE_PGXP_POSITION_COUNT (1u << NATIVE_PGXP_POSITION_BITS)

typedef struct
{
	const void *key;
	s16 vector[3];
	float precise[3];
	u32 generation;
} NativePgxpPositionSlot;

global_variable NativePgxpPositionSlot s_pgxpPositions[NATIVE_PGXP_POSITION_COUNT];

// Transform shadows. Address plus a full integer snapshot keep a stale
// scratch/stack matrix from applying to another one; register writes retire the
// banks they could have landed in.
#define NATIVE_PGXP_TRANSFORM_COUNT 4096

typedef struct
{
	const void *key;
	s16 rotation[9];
	s32 translation[3];
	double preciseRotation[9]; // Q12 units, without rounding
	double preciseTranslation[3];
	u32 generation;
} NativePgxpTransform;

static NativePgxpTransform s_pgxpTransforms[NATIVE_PGXP_TRANSFORM_COUNT];

// A sample overlays the live direct-mapped tables. Track writes by slot,
// not key: a hash collision must hide the old entry until the sample ends.
struct NativePgxpSampleWrites
{
	bool cache[NATIVE_PGXP_CACHE_COUNT];
	bool positions[NATIVE_PGXP_POSITION_COUNT];
	bool transforms[NATIVE_PGXP_TRANSFORM_COUNT];
};

struct NativePgxpSampleBackup
{
	struct NativePgxpSampleWrites writes;
	NativeProjectionState projection;
	NativePgxpVertex recent[NATIVE_PGXP_RECENT_COUNT];
	u32 recentGeneration[NATIVE_PGXP_RECENT_COUNT];
	u32 recentHead;
	NativePgxpCacheSlot cache[NATIVE_PGXP_CACHE_COUNT];
	b32 worldPhase;
	NativePgxpPositionSlot positions[NATIVE_PGXP_POSITION_COUNT];
	NativePgxpTransform transforms[NATIVE_PGXP_TRANSFORM_COUNT];
};

static struct NativePgxpSampleBackup *s_sampleBackup;
static struct NativePgxpSampleBackup *s_sample;

internal NativePgxpCacheSlot *NativePgxp_CacheSlot(const void *addr, bool write)
{
	const u32 hash = (u32)((uintptr_t)addr >> 1) * 2654435761u;
	const u32 index = hash >> (32 - NATIVE_PGXP_CACHE_BITS);
	if (s_sample && (write || s_sample->writes.cache[index]))
	{
		s_sample->writes.cache[index] = true;
		return &s_sample->cache[index];
	}
	return &s_pgxpCache[index];
}

static void NativePgxp_CopyScratch(void *live, void *saved, size_t size, bool save)
{
	memcpy(save ? saved : live, save ? live : saved, size);
}

static void NativePgxp_TransferScratch(bool save)
{
	NativePgxp_CopyScratch(&s_projection, &s_sampleBackup->projection, sizeof(s_projection), save);
	NativePgxp_CopyScratch(&s_pgxpRecent, &s_sampleBackup->recent, sizeof(s_pgxpRecent), save);
	NativePgxp_CopyScratch(&s_pgxpRecentGeneration, &s_sampleBackup->recentGeneration, sizeof(s_pgxpRecentGeneration), save);
	NativePgxp_CopyScratch(&s_pgxpRecentHead, &s_sampleBackup->recentHead, sizeof(s_pgxpRecentHead), save);
	NativePgxp_CopyScratch(&s_pgxpWorldPhase, &s_sampleBackup->worldPhase, sizeof(s_pgxpWorldPhase), save);
}

bool NativePgxp_BeginSample(const void *start, size_t size)
{
	if (!NATIVE_PGXP_ACTIVE())
	{
		return true;
	}
	if (!s_sampleBackup)
	{
		s_sampleBackup = malloc(sizeof(*s_sampleBackup));
		if (!s_sampleBackup)
		{
			return false;
		}
	}
	NativePgxp_SetPrimRegion(NATIVE_PGXP_SAMPLE_REGION, start, size);
	NativePgxpPrimRegion *region = &s_pgxpRegions[NATIVE_PGXP_SAMPLE_REGION];
	if (!region->slots)
	{
		return false;
	}
	NativePgxp_TransferScratch(true);
	s_sample = s_sampleBackup;
	memset(&s_sample->writes, 0, sizeof(s_sample->writes));
	// A custom track can reserve millions of slots while using only a small fraction.
	if (++region->generation == 0)
	{
		memset(region->slots, 0, region->size / sizeof(u32) * sizeof(*region->slots));
		region->generation = 1;
	}
	NativePgxp_SetWorldPhase(1);
	return true;
}

void NativePgxp_EndSample(void)
{
	if (s_sample)
	{
		s_sample = NULL;
		NativePgxp_TransferScratch(false);
	}
}

void NativePgxp_ReleaseSample(void)
{
	NativePgxp_SetPrimRegion(NATIVE_PGXP_SAMPLE_REGION, NULL, 0);
	NativePgxp_EndSample();
	free(s_sampleBackup);
	s_sampleBackup = NULL;
}


static NativePgxpTransform *NativePgxp_TransformSlot(const void *key, bool write)
{
	const u32 index = ((u32)((uintptr_t)key >> 2) * 2654435761u) >> 20;
	if (s_sample && (write || s_sample->writes.transforms[index]))
	{
		s_sample->writes.transforms[index] = true;
		return &s_sample->transforms[index];
	}
	return &s_pgxpTransforms[index];
}

void NativePgxp_SetTransform(const void *key, const s16 *rotation, const s32 *translation, const double *preciseRotation,
                             const double *preciseTranslation)
{
	NativePgxpTransform *slot = NativePgxp_TransformSlot(key, true);

	slot->key = key;
	memcpy(slot->rotation, rotation, sizeof(slot->rotation));
	memcpy(slot->translation, translation, sizeof(slot->translation));
	memcpy(slot->preciseRotation, preciseRotation, sizeof(slot->preciseRotation));
	memcpy(slot->preciseTranslation, preciseTranslation, sizeof(slot->preciseTranslation));
	slot->generation = s_pgxpGeneration;
}

// Stated once for both accessors below, so a new condition cannot be added to one
// and forgotten in the other.
static const NativePgxpTransform *NativePgxp_TrustedTransform(const void *key, const s16 *rotation, const s32 *translation, b32 *rotationValid,
                                                              b32 *translationValid)
{
	const NativePgxpTransform *slot = NativePgxp_TransformSlot(key, false);

	*rotationValid = 0;
	*translationValid = 0;

	if ((slot->key != key) || (slot->generation != s_pgxpGeneration))
	{
		return NULL;
	}

	*rotationValid = memcmp(slot->rotation, rotation, sizeof(slot->rotation)) == 0;
	*translationValid = memcmp(slot->translation, translation, sizeof(slot->translation)) == 0;
	return slot;
}

void NativePgxp_GetTransform(const void *key, const s16 *rotation, const s32 *translation, double *preciseRotation, double *preciseTranslation)
{
	b32 rotationValid;
	b32 translationValid;
	const NativePgxpTransform *slot = NativePgxp_TrustedTransform(key, rotation, translation, &rotationValid, &translationValid);

	for (int i = 0; i < 9; i++)
	{
		preciseRotation[i] = rotationValid ? slot->preciseRotation[i] : rotation[i];
	}
	for (int i = 0; i < 3; i++)
	{
		preciseTranslation[i] = translationValid ? slot->preciseTranslation[i] : translation[i];
	}
}

void NativePgxp_LoadTransform(const void *key, const s16 *rotation, const s32 *translation, int bank)
{
	const int index = bank & 3;
	b32 rotationValid;
	b32 translationValid;
	const NativePgxpTransform *slot;

	if (index >= 3)
	{
		return;
	}

	slot = NativePgxp_TrustedTransform(key, rotation, translation, &rotationValid, &translationValid);

	NativeProjection_LoadBank(bank, rotationValid ? slot->preciseRotation : NULL, translationValid ? slot->preciseTranslation : NULL);
}

void NativePgxp_CameraRotation(const float *angles, double *rotation)
{
	const double radians = 6.28318530717958647692 / 4096.0;
	const double sx = sin(angles[0] * radians), cx = cos(angles[0] * radians);
	const double sy = sin(angles[1] * radians), cy = cos(angles[1] * radians);
	const double sz = sin(angles[2] * radians), cz = cos(angles[2] * radians);
	// ConvertRotToMatrix composes Ry * Rx * Rz.
	const double camera[9] = {cy * cz + sy * sx * sz, -cy * sz + sy * sx * cz, sy * cx, cx * sz, cx * cz, -sx,
	                          -sy * cz + cy * sx * sz, sy * sz + cy * sx * cz, cy * cx};

	memcpy(rotation, camera, sizeof(camera));
}

void NativePgxp_ModelViewTranslation(const double *view, const s32 *position, const s16 *fraction,
                                     const s16 *camera, const float *preciseCamera, double *translation)
{
	double relative[3];

	for (int col = 0; col < 3; col++)
	{
		// QueueDraw writes the integer camera-relative position to IR1..IR3,
		// which sign-extend only the low 16 bits, so the integer input has to be
		// wrapped before the camera's residual is added back.
		relative[col] = (s16)((u32)position[col] - (u32)(s32)camera[col]);
		relative[col] += (double)fraction[col] / 4096.0;
		relative[col] -= (double)preciseCamera[col] - camera[col];
	}

	for (int row = 0; row < 3; row++)
	{
		translation[row] = 0.0;
		for (int col = 0; col < 3; col++)
		{
			translation[row] += view[row * 3 + col] * relative[col] / 4096.0;
		}
		// The view-position MVMVA saturates IR before the near/DRAW_HUGE scaling.
		translation[row] = translation[row] < -32768.0 ? -32768.0 : (translation[row] > 32767.0 ? 32767.0 : translation[row]);
	}
}

internal NativePgxpPositionSlot *NativePgxp_PositionSlot(const void *key, bool write)
{
	const u32 hash = (u32)((uintptr_t)key >> 1) * 2654435761u;

	const u32 index = hash >> (32 - NATIVE_PGXP_POSITION_BITS);
	if (s_sample && (write || s_sample->writes.positions[index]))
	{
		s_sample->writes.positions[index] = true;
		return &s_sample->positions[index];
	}
	return &s_pgxpPositions[index];
}

void NativePgxp_SetPosition(const void *key, const s16 *vector, const float *precise)
{
	NativePgxpPositionSlot *slot = NativePgxp_PositionSlot(key, true);

	slot->key = key;
	slot->vector[0] = vector[0];
	slot->vector[1] = vector[1];
	slot->vector[2] = vector[2];
	slot->precise[0] = precise[0];
	slot->precise[1] = precise[1];
	slot->precise[2] = precise[2];
	slot->generation = s_pgxpGeneration;
}

void NativePgxp_ClearPosition(const void *key)
{
	const NativePgxpPositionSlot *slot = NativePgxp_PositionSlot(key, false);

	if (slot->key == key)
	{
		*NativePgxp_PositionSlot(key, true) = (NativePgxpPositionSlot){.key = key};
	}
}

int NativePgxp_GetPosition(const void *key, const s16 *vector, float *out)
{
	const NativePgxpPositionSlot *slot = NativePgxp_PositionSlot(key, false);

	if ((slot->key == key) && (slot->generation == s_pgxpGeneration) && (slot->vector[0] == vector[0]) && (slot->vector[1] == vector[1]) &&
	    (slot->vector[2] == vector[2]))
	{
		out[0] = slot->precise[0];
		out[1] = slot->precise[1];
		out[2] = slot->precise[2];
		return 1;
	}

	out[0] = (float)vector[0];
	out[1] = (float)vector[1];
	out[2] = (float)vector[2];
	return 0;
}

void NativePgxp_CopyPosition(const void *dstKey, const void *srcKey, const s16 *vector)
{
	float precise[3];

	if (dstKey == srcKey)
	{
		return;
	}

	if (NativePgxp_GetPosition(srcKey, vector, precise))
	{
		NativePgxp_SetPosition(dstKey, vector, precise);
	}
	else
	{
		NativePgxp_ClearPosition(dstKey);
	}
}

void NativePgxp_GteWriteSXY(int reg, u32 value)
{
	NativeProjectionRegister written = {0};
	const NativePgxpVertex *source = NULL;

	// Game code saves and restores SXY registers around helper calls, or shuffles
	// them to continue a strip; recover the precise vertex the value came from.
	for (int i = 2; (i >= 0) && (source == NULL); i--)
	{
		if (s_projection.fifo[i].valid && (s_projection.fifo[i].vertex.value == value))
		{
			source = &s_projection.fifo[i].vertex;
		}
	}

	if (source == NULL)
	{
		source = NativePgxp_FindRecent(value);
	}

	if (source != NULL)
	{
		written.vertex = *source;
		written.valid = 1;
	}

	if (reg == 15)
	{
		s_projection.fifo[0] = s_projection.fifo[1];
		s_projection.fifo[1] = s_projection.fifo[2];
		s_projection.fifo[2] = written;
	}
	else
	{
		s_projection.fifo[reg - 12] = written;
	}
}

void NativePgxp_GteReadSXY(int reg, u32 value)
{
	const NativePgxpVertex *vertex = NativeProjection_FifoMatch(reg, value);

	if (vertex != NULL)
	{
		NativePgxp_RememberRecent(vertex);
	}
}

void NativePgxp_GteLoadSXY(int reg, const void *src, u32 value)
{
	const NativePgxpVertex *vertex = NativePgxp_FindShadow(src, value);
	NativeProjectionRegister *fifoReg = NativeProjection_FifoRegister(reg);

	if (vertex != NULL)
	{
		fifoReg->vertex = *vertex;
		fifoReg->valid = 1;
	}
}

void NativePgxp_LoadTriangle(const void *a, const void *b, const void *c, u32 sxy0, u32 sxy1, u32 sxy2)
{
	const NativePgxpVertex *vertices[3] = {
		NativePgxp_FindShadow(a, sxy0), NativePgxp_FindShadow(b, sxy1), NativePgxp_FindShadow(c, sxy2)
	};

	// A missing binding can recover from earlier writes, even when two
	// different precise vertices share one packed SXY. Preserve MTC2 order
	// on partial hits, then apply the address bindings.
	if (!vertices[0] || !vertices[1] || !vertices[2])
	{
		NativePgxp_GteWriteSXY(12, sxy0);
		NativePgxp_GteWriteSXY(13, sxy1);
		NativePgxp_GteWriteSXY(14, sxy2);
	}
	for (int i = 0; i < 3; i++)
	{
		if (vertices[i])
		{
			s_projection.fifo[i].vertex = *vertices[i];
			s_projection.fifo[i].valid = 1;
		}
	}
}

void NativePgxp_StoreGteSXY(const void *dst, int reg, u32 value)
{
	const NativePgxpVertex *vertex = NativeProjection_FifoMatch(reg, value);

	if (vertex != NULL)
	{
		NativePgxp_SetShadow(dst, *vertex);
	}
	else
	{
		NativePgxp_ClearShadow(dst);
	}
}

void NativePgxp_CopyXY(const void *dst, const void *src, u32 value)
{
	const NativePgxpVertex *vertex = NativePgxp_FindShadow(src, value);

	if (vertex != NULL)
	{
		NativePgxp_SetShadow(dst, *vertex);
	}
	else
	{
		NativePgxp_ClearShadow(dst);
	}
}

void NativePgxp_BindWrittenXY(const void *dst, u32 value)
{
	const NativePgxpVertex *vertex = s_pgxpWorldPhase ? NativePgxp_FindRecent(value) : NULL;

	if (vertex != NULL)
	{
		NativePgxp_SetShadow(dst, *vertex);
	}
	else
	{
		NativePgxp_ClearShadow(dst);
	}
}

void NativePgxp_SetWorldPhase(int active)
{
	s_pgxpWorldPhase = active != 0;
}

int NativePgxp_Lookup(const void *addr, u32 value, NativePgxpVertex *out)
{
	const NativePgxpVertex *vertex = NativePgxp_FindShadow(addr, value);

	if (vertex == NULL)
	{
		return 0;
	}

	*out = *vertex;
	return 1;
}

void NativePgxp_EndFrame(void)
{
	s_pgxpGeneration++;
	if (s_pgxpGeneration == 0)
	{
		s_pgxpGeneration = 1;
	}
	s_pgxpWorldPhase = 0;
	memset(&s_projection, 0, sizeof(s_projection));
}
