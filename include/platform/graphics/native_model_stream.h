#pragma once

#include <platform/native_pgxp.h>
#include <stdlib.h>

// A sampled ordering table can contain both rebuilt models and retained
// confirmed models. Each link identifies its own stream, even after realloc.
enum
{
	NATIVE_MODEL_TRI = 0xd8,
	NATIVE_MODEL_TEXTURE = 1,
	NATIVE_MODEL_BLEND = 2,
	NATIVE_MODEL_SAMPLE = 1u << 23,
	NATIVE_MODEL_WORDS = 1,
};

struct NativeModelCommand
{
	u32 link;
	u8 index[3], code;
};

struct NativeModelTriangle
{
	NativePgxpVertex position[3];
	u32 color[3], uv[3];
};

struct NativeModelStream
{
	struct NativeModelTriangle *triangles;
	size_t used, capacity;
};

static struct NativeModelStream nativeModels[2];

static inline struct NativeModelStream *NativeModels_Begin(bool sample)
{
	struct NativeModelStream *stream = &nativeModels[sample];
	stream->used = 0;
	return stream;
}

static inline void NativeModels_Release(void)
{
	for (size_t i = 0; i < len(nativeModels); i++)
	{
		free(nativeModels[i].triangles);
		nativeModels[i] = (struct NativeModelStream){0};
	}
}

static inline struct NativeModelTriangle *NativeModels_Append(struct NativeModelStream *stream, struct NativeModelCommand *cmd)
{
	if (stream->used == stream->capacity)
	{
		enum { INITIAL_TRIANGLES = 1024 };
		if (stream->capacity >= NATIVE_MODEL_SAMPLE)
		{
			return NULL;
		}
		size_t count = stream->capacity ? stream->capacity * 2 : INITIAL_TRIANGLES;
		struct NativeModelTriangle *data = realloc(stream->triangles, count * sizeof(*data));
		if (!data)
		{
			return NULL;
		}
		stream->triangles = data;
		stream->capacity = count;
	}
	u32 index = stream->used | (stream == &nativeModels[1] ? NATIVE_MODEL_SAMPLE : 0);
	cmd->index[0] = (u8)index;
	cmd->index[1] = (u8)(index >> 8);
	cmd->index[2] = (u8)(index >> 16);
	return &stream->triangles[stream->used++];
}

static inline struct NativeModelTriangle *NativeModels_Get(const struct NativeModelCommand *cmd)
{
	u32 index = cmd->index[0] | (cmd->index[1] << 8) | (cmd->index[2] << 16);
	struct NativeModelStream *stream = &nativeModels[(index & NATIVE_MODEL_SAMPLE) != 0];
	index &= ~NATIVE_MODEL_SAMPLE;
	return index < stream->used ? &stream->triangles[index] : NULL;
}
