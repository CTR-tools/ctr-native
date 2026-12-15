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

static inline bool NativeScreen_Matches(const GrVertex *a, const GrVertex *b, size_t count)
{
	// A changed glyph, reordered icon or new panel must not fly in from
	// the former occupant of the same stream position.
	enum { MAX_STEP = 80 };
	float dx = b->x - a->x;
	float dy = b->y - a->y;
	if (dx < -MAX_STEP || dx > MAX_STEP || dy < -MAX_STEP || dy > MAX_STEP)
	{
		return false;
	}
	for (size_t i = 0; i < count; i++)
	{
		if (a[i].page != b[i].page || a[i].clut != b[i].clut || a[i].u != b[i].u || a[i].v != b[i].v ||
		    a[i].bright != b[i].bright || b[i].x - a[i].x != dx || b[i].y - a[i].y != dy)
		{
			return false;
		}
	}
	return true;
}

static inline void NativeScreen_Sample(struct NativeScreenStream *stream, GrVertex *vertices, size_t count, float fraction, bool fade)
{
	size_t first = stream->cursor;
	stream->cursor += count;
	if (!count || stream->cursor > stream->count || !NativeScreen_Matches(stream->vertices + first, vertices, count))
	{
		return;
	}
	for (size_t i = 0; i < count; i++)
	{
		const GrVertex *a = &stream->vertices[first + i];
		GrVertex *b = &vertices[i];
		b->x = a->x + (b->x - a->x) * fraction;
		b->y = a->y + (b->y - a->y) * fraction;
		if (fade)
		{
			b->r = a->r + (b->r - a->r) * fraction;
			b->g = a->g + (b->g - a->g) * fraction;
			b->b = a->b + (b->b - a->b) * fraction;
		}
	}
}
