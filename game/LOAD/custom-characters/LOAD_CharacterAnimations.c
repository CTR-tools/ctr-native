#ifndef CTR_LOAD_CHARACTER_ANIMATIONS_C
#define CTR_LOAD_CHARACTER_ANIMATIONS_C

// Rebuilds a custom racer model's animations from its own frames, the retail base's
// frames transferred onto its vertices, or its straight pose. A frame stores every
// vertex in command-list order, so the base's frames cannot play on another mesh:
// each custom vertex follows the displacement of its nearest base vertices.
// Pure model processing: the loader supplies the models and the memory.

#include <common.h>
#include <platform/custom-characters/native_character_library.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>

// Command-list words: the terminator, and the flag of a command reusing a cached vertex.
static const u32 CHARACTER_ANIM_COMMAND_END = 0xffffffffu;
static const u32 CHARACTER_ANIM_COMMAND_CACHED = 0x04000000u;

enum
{
	CHARACTER_ANIM_NEIGHBOURS = 4,
	CHARACTER_ANIM_FRAME_COUNT_MASK = 0x7fff,
	CHARACTER_ANIM_INTERPOLATED = 0x8000,
	CHARACTER_ANIM_FULL_WIDTH = 7,
	CHARACTER_ANIM_AXES = 3,
	CHARACTER_ANIM_VERTEX_BYTES = 3,
	// A vertex byte spans this many scale units; one is kept for rounding.
	CHARACTER_ANIM_VERTEX_SPAN = 0xff - 1,
	CHARACTER_ANIM_OFF_FRAMES = 1,
};

// Retail resolution of an animation choice for one model detail.
enum CharacterAnimSource
{
	CHARACTER_ANIM_CUSTOM,
	CHARACTER_ANIM_FALLBACK,
	CHARACTER_ANIM_OFF,
};

// A vertex in model space: its packed coordinates times the detail's scale.
struct CharacterAnimPoint
{
	int axis[CHARACTER_ANIM_AXES];
};

struct CharacterAnimNeighbours
{
	int vertex[CHARACTER_ANIM_NEIGHBOURS];
	float weight[CHARACTER_ANIM_NEIGHBOURS];
};

static int CharacterAnim_StoredFrames(const struct ModelAnim *anim)
{
	int frames = anim->numFrames & CHARACTER_ANIM_FRAME_COUNT_MASK;
	// Interpolated animations store every other frame.
	return (anim->numFrames & CHARACTER_ANIM_INTERPOLATED) != 0 && frames > 0 ? ((frames - 1) >> 1) + 1 : frames;
}

static const struct ModelAnim *CharacterAnim_Get(const struct ModelHeader *header, int index)
{
	if (header == NULL || header->ptrAnimations == NULL || index < 0 || index >= (int)header->numAnimations) { return NULL; }
	const struct ModelAnim *anim = header->ptrAnimations[index];
	return anim != NULL && CharacterAnim_StoredFrames(anim) > 0 ? anim : NULL;
}

static struct ModelFrame *CharacterAnim_Frame(const struct ModelAnim *anim, int index)
{
	return (struct ModelFrame *)((u8 *)anim + sizeof(*anim) + index * (u16)anim->frameSize);
}

// The straight pose racing shows: the middle of the driving animation, or the static frame.
static struct ModelFrame *CharacterAnim_RestFrame(const struct ModelHeader *header, const u32 **deltas)
{
	const struct ModelAnim *drive = CharacterAnim_Get(header, NATIVE_CHARACTER_ANIMATION_TURN);
	if (drive == NULL)
	{
		*deltas = (const u32 *)(uintptr_t)header->unk3;
		return header->ptrFrameData;
	}
	int frame = (drive->numFrames & CHARACTER_ANIM_FRAME_COUNT_MASK) >> 1;
	if ((drive->numFrames & CHARACTER_ANIM_INTERPOLATED) != 0) { frame >>= 1; }
	*deltas = drive->ptrDeltaArray;
	return CharacterAnim_Frame(drive, frame);
}

// Vertices the command list reads from each frame; cached commands reuse one.
static int CharacterAnim_VertexCount(const struct ModelHeader *header)
{
	const u32 *command = (const u32 *)(uintptr_t)header->ptrCommandList;
	if (command == NULL) { return 0; }
	int count = 0;
	for (command++; *command != CHARACTER_ANIM_COMMAND_END; command++)
	{
		if ((*command >> 16) != 0 && (*command & CHARACTER_ANIM_COMMAND_CACHED) == 0) { count++; }
	}
	return count;
}

static int CharacterAnim_SignExtend(u32 value, int bits)
{
	int shift = 32 - bits;
	return (s32)(value << shift) >> shift;
}

// Most significant bit first, within little-endian words.
static int CharacterAnim_ReadBits(const u8 *stream, int *bit, int count)
{
	u32 value = 0;
	for (int i = 0; i < count; i++, (*bit)++)
	{
		int position = 31 - (*bit & 31);
		value = value << 1 | ((stream[(*bit >> 5) * sizeof(u32) + (position >> 3)] >> (position & 7)) & 1);
	}
	return CharacterAnim_SignExtend(value, count);
}

// Decodes a frame as RenderBucket_UncompressAnimationFrame does, then scales it.
static void CharacterAnim_Decode(const struct ModelFrame *frame, const u32 *deltas, int count, const SVec3 *scale,
                                 struct CharacterAnimPoint *out)
{
	const u8 *bytes = (const u8 *)frame + frame->vertexOffset;
	int bit = 0;
	int accumulator[CHARACTER_ANIM_AXES] = {0};
	for (int i = 0; i < count; i++)
	{
		int stored[CHARACTER_ANIM_VERTEX_BYTES];
		if (deltas == NULL)
		{
			for (int c = 0; c < CHARACTER_ANIM_VERTEX_BYTES; c++) { stored[c] = bytes[i * CHARACTER_ANIM_VERTEX_BYTES + c]; }
		}
		else
		{
			u32 temporal = deltas[i];
			const int widths[CHARACTER_ANIM_AXES] = {(temporal >> 6) & 7, (temporal >> 3) & 7, temporal & 7};
			const int bases[CHARACTER_ANIM_AXES] = {CharacterAnim_SignExtend(temporal >> 25, 7) * 2,
			    CharacterAnim_SignExtend(temporal >> 17, 8), CharacterAnim_SignExtend(temporal >> 9, 8)};
			for (int c = 0; c < CHARACTER_ANIM_AXES; c++)
			{
				int value = CharacterAnim_ReadBits(bytes, &bit, widths[c] + 1);
				accumulator[c] = (s8)(widths[c] == CHARACTER_ANIM_FULL_WIDTH ? value : accumulator[c] + value + bases[c]);
			}
			// The stream holds the first stored byte, then the third, then the second.
			stored[0] = (u8)accumulator[0];
			stored[1] = (u8)accumulator[2];
			stored[2] = (u8)accumulator[1];
		}
		// Stored bytes are X, depth and height above the frame origin.
		out[i].axis[0] = (stored[0] + frame->pos.x) * scale->x;
		out[i].axis[1] = (stored[2] + frame->pos.y) * scale->y;
		out[i].axis[2] = (stored[1] + frame->pos.z) * scale->z;
	}
}

static int CharacterAnim_Quantize(int value, int scale)
{
	return value >= 0 ? (value + scale / 2) / scale : -((-value + scale / 2) / scale);
}

static int CharacterAnim_ScaleAxis(const SVec3 *scale, int axis)
{
	return axis == 0 ? scale->x : axis == 1 ? scale->y : scale->z;
}

// Writes an uncompressed frame with its own origin, keeping the template's other fields.
static void CharacterAnim_Encode(const struct CharacterAnimPoint *points, int count, const SVec3 *scale,
                                 const struct ModelFrame *template, struct ModelFrame *frame)
{
	int origin[CHARACTER_ANIM_AXES] = {INT_MAX, INT_MAX, INT_MAX};
	for (int i = 0; i < count; i++)
	{
		for (int a = 0; a < CHARACTER_ANIM_AXES; a++)
		{
			int value = CharacterAnim_Quantize(points[i].axis[a], CharacterAnim_ScaleAxis(scale, a));
			if (value < origin[a]) { origin[a] = value; }
		}
	}
	*frame = *template;
	frame->pos = (SVec3){(s16)origin[0], (s16)origin[1], (s16)origin[2]};
	frame->vertexOffset = sizeof(*frame);
	// Byte order: X, height, depth offsets map back to stored X, depth, height.
	static const int storedAxis[CHARACTER_ANIM_VERTEX_BYTES] = {0, 2, 1};
	u8 *bytes = (u8 *)frame + frame->vertexOffset;
	for (int i = 0; i < count; i++)
	{
		for (int c = 0; c < CHARACTER_ANIM_VERTEX_BYTES; c++)
		{
			int a = storedAxis[c];
			int offset = CharacterAnim_Quantize(points[i].axis[a], CharacterAnim_ScaleAxis(scale, a)) - origin[a];
			bytes[i * CHARACTER_ANIM_VERTEX_BYTES + c] = (u8)(offset > 0xff ? 0xff : offset);
		}
	}
}

static int CharacterAnim_FrameBytes(int count)
{
	return MEMPACK_ALIGN_SIZE((int)sizeof(struct ModelFrame) + count * CHARACTER_ANIM_VERTEX_BYTES);
}

static bool CharacterAnim_CountFits(int count)
{
	return count > 0 && count <= (INT16_MAX - (int)sizeof(struct ModelFrame)) / CHARACTER_ANIM_VERTEX_BYTES - 1;
}

static enum CharacterAnimSource CharacterAnim_Resolve(const struct ModelHeader *header, const struct ModelHeader *retail,
                                                      int animation, int choice)
{
	if (choice == NATIVE_CHARACTER_ANIMATION_CUSTOM && CharacterAnim_Get(header, animation) != NULL) { return CHARACTER_ANIM_CUSTOM; }
	if (choice == NATIVE_CHARACTER_ANIMATION_FALLBACK && CharacterAnim_Get(retail, animation) != NULL &&
	    CharacterAnim_CountFits(CharacterAnim_VertexCount(retail))) { return CHARACTER_ANIM_FALLBACK; }
	return CHARACTER_ANIM_OFF;
}

// The retail detail at the same position, when the base has one.
static const struct ModelHeader *CharacterAnim_RetailHeader(const struct Model *retail, int index)
{
	return retail != NULL && index < retail->numHeaders ? &retail->headers[index] : NULL;
}

// A detail is rebuilt only when it plays transferred frames or loses its own.
static bool CharacterAnim_Rebuilds(const struct ModelHeader *header, const struct ModelHeader *retail, const unsigned char *choices)
{
	bool own = CharacterAnim_Get(header, NATIVE_CHARACTER_ANIMATION_TURN) != NULL;
	bool rebuilds = false;
	for (int animation = 0; !rebuilds && animation < NATIVE_CHARACTER_ANIMATIONS; animation++)
	{
		enum CharacterAnimSource source = CharacterAnim_Resolve(header, retail, animation, choices[animation]);
		rebuilds = source == CHARACTER_ANIM_FALLBACK || (source == CHARACTER_ANIM_OFF && own);
	}
	return rebuilds && CharacterAnim_CountFits(CharacterAnim_VertexCount(header));
}

static const struct ModelAnim *CharacterAnim_Source(const struct ModelHeader *header, const struct ModelHeader *retail,
                                                    enum CharacterAnimSource source, int animation)
{
	return source == CHARACTER_ANIM_CUSTOM ? CharacterAnim_Get(header, animation) :
	       source == CHARACTER_ANIM_FALLBACK ? CharacterAnim_Get(retail, animation) : NULL;
}

static int CharacterAnim_SourceFrames(const struct ModelAnim *anim)
{
	return anim != NULL ? CharacterAnim_StoredFrames(anim) : CHARACTER_ANIM_OFF_FRAMES;
}

static int CharacterAnim_HeaderBytes(const struct ModelHeader *header, const struct ModelHeader *retail, const unsigned char *choices)
{
	if (!CharacterAnim_Rebuilds(header, retail, choices)) { return 0; }
	int frameBytes = CharacterAnim_FrameBytes(CharacterAnim_VertexCount(header));
	int bytes = NATIVE_CHARACTER_ANIMATIONS * (int)sizeof(struct ModelAnim *);
	for (int animation = 0; animation < NATIVE_CHARACTER_ANIMATIONS; animation++)
	{
		enum CharacterAnimSource source = CharacterAnim_Resolve(header, retail, animation, choices[animation]);
		bytes += (int)sizeof(struct ModelAnim) + CharacterAnim_SourceFrames(CharacterAnim_Source(header, retail, source, animation)) * frameBytes;
	}
	return bytes;
}

int LOAD_CharacterAnimationBytes(const struct Model *model, const struct Model *retail, const unsigned char *choices)
{
	int bytes = 0;
	for (int i = 0; model != NULL && i < model->numHeaders; i++)
	{
		bytes += CharacterAnim_HeaderBytes(&model->headers[i], CharacterAnim_RetailHeader(retail, i), choices);
	}
	return bytes;
}

// Working set for one detail; points are in its original scale.
struct CharacterAnimDetail
{
	const struct ModelHeader *header, *retail;
	SVec3 scale;
	int count, retailCount;
	struct CharacterAnimPoint *rest, *retailRest, *retailFrame, *points;
	struct CharacterAnimNeighbours *neighbours;
};

static void CharacterAnim_FindNeighbours(const struct CharacterAnimPoint *point, const struct CharacterAnimPoint *targets, int count,
                                         struct CharacterAnimNeighbours *out)
{
	long long distance[CHARACTER_ANIM_NEIGHBOURS];
	for (int k = 0; k < CHARACTER_ANIM_NEIGHBOURS; k++)
	{
		distance[k] = LLONG_MAX;
		out->vertex[k] = 0;
	}
	for (int i = 0; i < count; i++)
	{
		long long squared = 0;
		for (int a = 0; a < CHARACTER_ANIM_AXES; a++)
		{
			long long delta = (long long)point->axis[a] - targets[i].axis[a];
			squared += delta * delta;
		}
		int k = CHARACTER_ANIM_NEIGHBOURS;
		while (k > 0 && squared < distance[k - 1]) { k--; }
		if (k == CHARACTER_ANIM_NEIGHBOURS) { continue; }
		for (int j = CHARACTER_ANIM_NEIGHBOURS - 1; j > k; j--)
		{
			distance[j] = distance[j - 1];
			out->vertex[j] = out->vertex[j - 1];
		}
		distance[k] = squared;
		out->vertex[k] = i;
	}
	// Inverse distance weights; the offset keeps a coincident vertex finite.
	float total = 0.0f;
	for (int k = 0; k < CHARACTER_ANIM_NEIGHBOURS; k++)
	{
		out->weight[k] = distance[k] == LLONG_MAX ? 0.0f : 1.0f / (sqrtf((float)distance[k]) + 1.0f);
		total += out->weight[k];
	}
	for (int k = 0; k < CHARACTER_ANIM_NEIGHBOURS; k++) { out->weight[k] /= total; }
}

static void CharacterAnim_FreeDetail(struct CharacterAnimDetail *detail)
{
	free(detail->rest);
	free(detail->retailRest);
	free(detail->retailFrame);
	free(detail->points);
	free(detail->neighbours);
}

static bool CharacterAnim_PrepareDetail(struct CharacterAnimDetail *detail, const struct ModelHeader *header,
                                        const struct ModelHeader *retail, bool transfers)
{
	*detail = (struct CharacterAnimDetail){.header = header, .retail = retail, .scale = header->scale,
	                                       .count = CharacterAnim_VertexCount(header)};
	detail->rest = malloc(detail->count * sizeof(*detail->rest));
	detail->points = malloc(detail->count * sizeof(*detail->points));
	if (detail->rest == NULL || detail->points == NULL) { return false; }
	const u32 *deltas;
	const struct ModelFrame *rest = CharacterAnim_RestFrame(header, &deltas);
	CharacterAnim_Decode(rest, deltas, detail->count, &detail->scale, detail->rest);
	if (!transfers) { return true; }
	detail->retailCount = CharacterAnim_VertexCount(retail);
	detail->retailRest = malloc(detail->retailCount * sizeof(*detail->retailRest));
	detail->retailFrame = malloc(detail->retailCount * sizeof(*detail->retailFrame));
	detail->neighbours = malloc(detail->count * sizeof(*detail->neighbours));
	if (detail->retailRest == NULL || detail->retailFrame == NULL || detail->neighbours == NULL) { return false; }
	rest = CharacterAnim_RestFrame(retail, &deltas);
	CharacterAnim_Decode(rest, deltas, detail->retailCount, &retail->scale, detail->retailRest);
	for (int i = 0; i < detail->count; i++)
	{
		CharacterAnim_FindNeighbours(&detail->rest[i], detail->retailRest, detail->retailCount, &detail->neighbours[i]);
	}
	return true;
}

// Fills detail->points with one frame of an animation from its resolved source.
static void CharacterAnim_Generate(struct CharacterAnimDetail *detail, enum CharacterAnimSource source, const struct ModelAnim *anim, int frame)
{
	if (source == CHARACTER_ANIM_CUSTOM)
	{
		CharacterAnim_Decode(CharacterAnim_Frame(anim, frame), anim->ptrDeltaArray, detail->count, &detail->scale, detail->points);
		return;
	}
	memcpy(detail->points, detail->rest, detail->count * sizeof(*detail->points));
	if (source != CHARACTER_ANIM_FALLBACK) { return; }
	CharacterAnim_Decode(CharacterAnim_Frame(anim, frame), anim->ptrDeltaArray, detail->retailCount, &detail->retail->scale, detail->retailFrame);
	for (int i = 0; i < detail->count; i++)
	{
		const struct CharacterAnimNeighbours *neighbours = &detail->neighbours[i];
		for (int a = 0; a < CHARACTER_ANIM_AXES; a++)
		{
			float moved = 0.0f;
			for (int k = 0; k < CHARACTER_ANIM_NEIGHBOURS; k++)
			{
				int vertex = neighbours->vertex[k];
				moved += neighbours->weight[k] * (float)(detail->retailFrame[vertex].axis[a] - detail->retailRest[vertex].axis[a]);
			}
			detail->points[i].axis[a] += (int)lroundf(moved);
		}
	}
}

// Widens each axis's scale only as much as the largest frame needs.
static SVec3 CharacterAnim_FitScale(struct CharacterAnimDetail *detail, const enum CharacterAnimSource *sources)
{
	int span[CHARACTER_ANIM_AXES] = {0};
	for (int animation = 0; animation < NATIVE_CHARACTER_ANIMATIONS; animation++)
	{
		const struct ModelAnim *anim = CharacterAnim_Source(detail->header, detail->retail, sources[animation], animation);
		for (int frame = 0; frame < CharacterAnim_SourceFrames(anim); frame++)
		{
			CharacterAnim_Generate(detail, sources[animation], anim, frame);
			for (int a = 0; a < CHARACTER_ANIM_AXES; a++)
			{
				int low = INT_MAX, high = INT_MIN;
				for (int i = 0; i < detail->count; i++)
				{
					int value = detail->points[i].axis[a];
					if (value < low) { low = value; }
					if (value > high) { high = value; }
				}
				if (high - low > span[a]) { span[a] = high - low; }
			}
		}
	}
	int scale[CHARACTER_ANIM_AXES];
	for (int a = 0; a < CHARACTER_ANIM_AXES; a++)
	{
		int needed = (span[a] + CHARACTER_ANIM_VERTEX_SPAN - 1) / CHARACTER_ANIM_VERTEX_SPAN;
		int current = CharacterAnim_ScaleAxis(&detail->scale, a);
		scale[a] = needed > current ? needed : current;
	}
	return (SVec3){(s16)scale[0], (s16)scale[1], (s16)scale[2]};
}

static u8 *CharacterAnim_BuildDetail(struct ModelHeader *header, const struct ModelHeader *retail, const unsigned char *choices, u8 *out)
{
	enum CharacterAnimSource sources[NATIVE_CHARACTER_ANIMATIONS];
	bool transfers = false;
	for (int animation = 0; animation < NATIVE_CHARACTER_ANIMATIONS; animation++)
	{
		sources[animation] = CharacterAnim_Resolve(header, retail, animation, choices[animation]);
		transfers = transfers || sources[animation] == CHARACTER_ANIM_FALLBACK;
	}
	struct CharacterAnimDetail detail;
	if (!CharacterAnim_PrepareDetail(&detail, header, retail, transfers))
	{
		CharacterAnim_FreeDetail(&detail);
		return NULL;
	}
	const u32 *deltas;
	const struct ModelFrame *template = CharacterAnim_RestFrame(header, &deltas);
	SVec3 scale = CharacterAnim_FitScale(&detail, sources);
	int frameBytes = CharacterAnim_FrameBytes(detail.count);
	struct ModelAnim **table = (struct ModelAnim **)out;
	out += NATIVE_CHARACTER_ANIMATIONS * sizeof(*table);
	for (int animation = 0; animation < NATIVE_CHARACTER_ANIMATIONS; animation++)
	{
		const struct ModelAnim *source = CharacterAnim_Source(header, retail, sources[animation], animation);
		struct ModelAnim *anim = (struct ModelAnim *)out;
		memset(anim, 0, sizeof(*anim));
		if (source != NULL) { memcpy(anim->name, source->name, sizeof(anim->name)); }
		anim->numFrames = source != NULL ? source->numFrames : CHARACTER_ANIM_OFF_FRAMES;
		anim->frameSize = (s16)frameBytes;
		for (int frame = 0; frame < CharacterAnim_SourceFrames(source); frame++)
		{
			CharacterAnim_Generate(&detail, sources[animation], source, frame);
			CharacterAnim_Encode(detail.points, detail.count, &scale, template, CharacterAnim_Frame(anim, frame));
		}
		table[animation] = anim;
		out += sizeof(*anim) + CharacterAnim_SourceFrames(source) * frameBytes;
	}
	CharacterAnim_FreeDetail(&detail);
	// Custom frames were decoded with the old scale, so it changes last.
	header->scale = scale;
	header->numAnimations = NATIVE_CHARACTER_ANIMATIONS;
	header->ptrAnimations = table;
	return out;
}

// destination holds LOAD_CharacterAnimationBytes; false when a detail could not be built.
bool LOAD_BuildCharacterAnimations(struct Model *model, const struct Model *retail, const unsigned char *choices, void *destination)
{
	u8 *out = destination;
	for (int i = 0; out != NULL && i < model->numHeaders; i++)
	{
		struct ModelHeader *header = &model->headers[i];
		const struct ModelHeader *retailHeader = CharacterAnim_RetailHeader(retail, i);
		if (CharacterAnim_Rebuilds(header, retailHeader, choices)) { out = CharacterAnim_BuildDetail(header, retailHeader, choices, out); }
	}
	return out != NULL;
}

// Whether any choice needs the retail base's model.
bool LOAD_CharacterAnimationsUseFallback(const unsigned char *choices)
{
	for (int animation = 0; animation < NATIVE_CHARACTER_ANIMATIONS; animation++)
	{
		if (choices[animation] == NATIVE_CHARACTER_ANIMATION_FALLBACK) { return true; }
	}
	return false;
}

#endif
