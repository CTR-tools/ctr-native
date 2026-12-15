#pragma once

#include <platform/native_gpu.h>
#include <platform/native_renderer_types.h>
#include <stdlib.h>
#include <string.h>

// The confirmed pass owns history. A sample only edits vertices in the
// transient GPU batch, never the source primitives or their text bindings.
struct NativeScreenStream
{
	GrVertex *vertices;
	size_t count, capacity, cursor;
};

static inline void NativeScreen_Append(struct NativeScreenStream *stream, const GrVertex *vertices, size_t count)
{
	size_t need = stream->count + count;
	if (need > MAX_VERTEX_BUFFER_SIZE)
	{
		return;
	}
	if (need > stream->capacity)
	{
		enum { INITIAL_VERTICES = 256 };
		size_t capacity = stream->capacity ? stream->capacity : INITIAL_VERTICES;
		while (capacity < need)
		{
			capacity *= 2;
		}
		GrVertex *buffer = realloc(stream->vertices, capacity * sizeof(*buffer));
		if (!buffer)
		{
			return;
		}
		stream->vertices = buffer;
		stream->capacity = capacity;
	}
	memcpy(stream->vertices + stream->count, vertices, count * sizeof(*vertices));
	stream->count = need;
}

static inline void NativeScreen_SampleFade(struct NativeScreenStream *stream, GrVertex *vertices, size_t count, float fraction)
{
	size_t first = stream->cursor;
	stream->cursor += count;
	if (stream->cursor > stream->count)
	{
		return;
	}
	for (size_t i = 0; i < count; i++)
	{
		const GrVertex *a = &stream->vertices[first + i];
		if (vertices[i].x != a->x || vertices[i].y != a->y)
		{
			return;
		}
	}
	for (size_t i = 0; i < count; i++)
	{
		const GrVertex *a = &stream->vertices[first + i];
		GrVertex *b = &vertices[i];
		b->r = a->r + (b->r - a->r) * fraction;
		b->g = a->g + (b->g - a->g) * fraction;
		b->b = a->b + (b->b - a->b) * fraction;
	}
}

// Each frame has its own identity index. No ordering-table position or
// primitive address survives as an identity when the buffers swap.
struct NativeScreenPose
{
	uint64_t key;
	size_t next;
	bool duplicate;
	unsigned count;
	GrVertex vertices[6];
};

struct NativeScreenFrame
{
	struct NativeScreenPose *poses;
	size_t *heads;
	size_t capacity;
	uint64_t context;
};

static inline struct NativeScreenPose *NativeScreen_Find(struct NativeScreenFrame *frame, uint64_t key)
{
	if (!frame->capacity)
	{
		return NULL;
	}
	size_t slot = (key ^ (key >> 32)) % frame->capacity;
	for (size_t n = frame->heads[slot]; n; n = frame->poses[n - 1].next)
	{
		if (frame->poses[n - 1].key == key)
		{
			return &frame->poses[n - 1];
		}
	}
	return NULL;
}

static inline void NativeScreen_Clear(struct NativeScreenFrame *frame)
{
	free(frame->heads);
	free(frame->poses);
	*frame = (struct NativeScreenFrame){0};
}

static inline void NativeScreen_Index(struct NativeScreenFrame *frame, const struct NativeScreenLayers *layers)
{
	if (layers->elementCount > frame->capacity)
	{
		NativeScreen_Clear(frame);
		size_t capacity = layers->elementCount * 2;
		frame->poses = malloc(capacity * sizeof(*frame->poses));
		frame->heads = malloc(capacity * sizeof(*frame->heads));
		if (!frame->poses || !frame->heads)
		{
			NativeScreen_Clear(frame);
			return;
		}
		frame->capacity = capacity;
	}
	frame->context = layers->context;
	if (frame->capacity)
	{
		memset(frame->heads, 0, frame->capacity * sizeof(*frame->heads));
	}
	for (size_t i = 0; i < layers->elementCount; i++)
	{
		uint64_t key = layers->elements[i].key;
		struct NativeScreenPose *other = NativeScreen_Find(frame, key);
		if (other)
		{
			other->duplicate = true;
		}
		size_t slot = (key ^ (key >> 32)) % frame->capacity;
		struct NativeScreenPose *pose = &frame->poses[i];
		pose->next = frame->heads[slot];
		pose->key = key;
		pose->duplicate = other != NULL;
		pose->count = 0;
		frame->heads[slot] = i + 1;
	}
}

static inline void NativeScreen_Transform(struct NativeScreenFrame *current, struct NativeScreenFrame *previous,
                                          const struct NativeScreenLayers *layers, uintptr_t address,
                                          GrVertex *vertices, size_t count, int phase)
{
	size_t lo = 0, hi = layers->elementCount;
	if (!hi || hi > current->capacity || address < layers->elements[0].address || address > layers->elements[hi - 1].address)
	{
		return;
	}
	while (lo < hi)
	{
		size_t mid = lo + (hi - lo) / 2;
		if (layers->elements[mid].address < address)
		{
			lo = mid + 1;
		}
		else
		{
			hi = mid;
		}
	}
	struct NativeScreenPose *pose = &current->poses[lo];
	if (layers->elements[lo].address != address || pose->duplicate || count > len(pose->vertices))
	{
		return;
	}
	if (phase == FP_ONE)
	{
		memcpy(pose->vertices, vertices, count * sizeof(*vertices));
		pose->count = count;
		return;
	}
	if (previous->context != current->context)
	{
		return;
	}
	const struct NativeScreenPose *from = NativeScreen_Find(previous, pose->key);
	if (!from || from->duplicate || from->count != count)
	{
		return;
	}
	for (size_t i = 0; i < count; i++)
	{
		const GrVertex *a = &from->vertices[i], *b = &vertices[i];
		if (a->page != b->page || a->clut != b->clut || a->u != b->u || a->v != b->v ||
		    a->format != b->format || a->w || b->w)
		{
			return;
		}
	}
	float fraction = (float)phase / FP_ONE;
	for (size_t i = 0; i < count; i++)
	{
		const GrVertex *a = &from->vertices[i];
		GrVertex *b = &vertices[i];
		b->x = a->x + (b->x - a->x) * fraction;
		b->y = a->y + (b->y - a->y) * fraction;
		b->r = a->r + (b->r - a->r) * fraction;
		b->g = a->g + (b->g - a->g) * fraction;
		b->b = a->b + (b->b - a->b) * fraction;
	}
}
