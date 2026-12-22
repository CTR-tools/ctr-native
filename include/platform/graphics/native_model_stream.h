#pragma once

#include <platform/native_pgxp.h>
#include <stdlib.h>

// A sampled ordering table can contain both rebuilt models and retained
// confirmed models. Each link identifies its own stream, even after realloc.
enum
{
	NATIVE_DEPTH_NEAR = 64,
	NATIVE_MODEL_TRI = 0xd8,
	NATIVE_MODEL_TEXTURE = 1,
	NATIVE_MODEL_BLEND = 2,
	NATIVE_MODEL_SAMPLE = 1u << 23,
	NATIVE_MODEL_WORDS = 1,
	NATIVE_GHOST_WORDS = NATIVE_MODEL_WORDS + 1,
};

struct NativeModelCommand
{
	u32 link;
	u8 index[3], code;
};

struct NativeGhostCommand
{
	struct NativeModelCommand model;
	u32 mask;
};

struct NativeModelTransform
{
	float rows[3][4];
	float lens[4]; // Screen center, focal length, model-to-world depth scale.
};

// CPU projection still drives culling and special model passes. Keep Q12
// products in double alongside the float rows uploaded to the GPU.
struct NativeModelProjection
{
	double rotation[9], translation[3];
	bool active;
};

struct NativeModelTriangle
{
	// Zero keeps projected vertices for effects with their own projection.
	u16 transform;
	bool projectedDepth;
	NativePgxpVertex position[3];
	u32 color[3], uv[3];
};

static inline bool NativeModel_UsesDepth(const struct NativeModelTriangle *triangle)
{
	return triangle->transform || triangle->projectedDepth;
}

struct NativeModelStream
{
	struct NativeModelTriangle *triangles;
	size_t used, capacity;
	struct NativeModelTransform *transforms;
	struct NativeModelProjection *projections;
	size_t transformCount, transformCapacity;
	bool transformsFull;
};

static struct NativeModelStream nativeModels[2];
static bool nativeModelUploadPending;

static inline struct NativeModelStream *NativeModels_Begin(bool sample)
{
	struct NativeModelStream *stream = &nativeModels[sample];
	if (!sample)
	{
		// A new confirmed frame retires every sample of the previous frame.
		nativeModels[1].used = 0;
		nativeModels[1].transformCount = 0;
	}
	stream->used = 0;
	stream->transformCount = 0;
	stream->transformsFull = false;
	return stream;
}

static inline void NativeModels_Release(void)
{
	nativeModelUploadPending = false;
	for (size_t i = 0; i < len(nativeModels); i++)
	{
		free(nativeModels[i].triangles);
		free(nativeModels[i].transforms);
		free(nativeModels[i].projections);
		nativeModels[i] = (struct NativeModelStream){0};
	}
}

static inline u32 NativeModels_AddTransform(struct NativeModelStream *stream, const struct NativeModelTransform *transform)
{
	// Four RGBA texels per matrix within the guaranteed texture buffer size.
	enum { MAX_TRANSFORMS = 65536 / 4 };
	if (stream->transformsFull || nativeModels[0].transformCount + nativeModels[1].transformCount >= MAX_TRANSFORMS)
	{
		return 0;
	}
	if (stream->transformCount == stream->transformCapacity)
	{
		enum { INITIAL_TRANSFORMS = 128 };
		size_t count = stream->transformCapacity ? stream->transformCapacity * 2 : INITIAL_TRANSFORMS;
		struct NativeModelTransform *data = realloc(stream->transforms, count * sizeof(*data));
		if (!data)
		{
			// A later allocation must never shift the queue-to-matrix correspondence.
			stream->transformsFull = true;
			return 0;
		}
		stream->transforms = data;
		struct NativeModelProjection *projections = realloc(stream->projections, count * sizeof(*projections));
		if (!projections)
		{
			stream->transformsFull = true;
			return 0;
		}
		stream->projections = projections;
		stream->transformCapacity = count;
	}
	stream->projections[stream->transformCount].active = false;
	stream->transforms[stream->transformCount++] = *transform;
	nativeModelUploadPending = true;
	return stream->transformCount;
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
	stream->triangles[stream->used].transform = 0;
	stream->triangles[stream->used].projectedDepth = false;
	return &stream->triangles[stream->used++];
}

static inline struct NativeModelTriangle *NativeModels_Get(const struct NativeModelCommand *cmd)
{
	u32 index = cmd->index[0] | (cmd->index[1] << 8) | (cmd->index[2] << 16);
	struct NativeModelStream *stream = &nativeModels[(index & NATIVE_MODEL_SAMPLE) != 0];
	index &= ~NATIVE_MODEL_SAMPLE;
	return index < stream->used ? &stream->triangles[index] : NULL;
}
