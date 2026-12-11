#ifndef CTR_LOAD_MODEL_FOOTPRINT_C
#define CTR_LOAD_MODEL_FOOTPRINT_C

// Top-down outline of a racer model, for shadows that follow the actual mesh. It
// reads vertices as the animation rebuild does, so retail and custom models agree.

#include <model_footprint.h>

enum
{
	MODEL_FOOTPRINT_MAX_VERTICES = 8192,
	// Packed vertices times the detail's scale, in 1/1024 of the wheel layout's units.
	MODEL_FOOTPRINT_SCALE_SHIFT = 10,
	MODEL_FOOTPRINT_LATERAL_AXIS = 0,
	MODEL_FOOTPRINT_FORWARD_AXIS = 2,
	// Strips also take in their neighbours, so sparse vertices leave no gaps.
	MODEL_FOOTPRINT_NEIGHBOURS = 1,
	// Models measured per race: the racers' own, with room for a chaos transformation.
	MODEL_FOOTPRINT_CACHE_ENTRIES = 16,
};

struct ModelFootprintStrip
{
	int left;
	int right;
	bool filled;
};

// A measured model, or one found to have no outline.
struct ModelFootprintCacheEntry
{
	const struct Model *model;
	bool found;
	struct ModelFootprint footprint;
};

static struct CharacterAnimPoint s_footprintVertices[MODEL_FOOTPRINT_MAX_VERTICES];
static struct ModelFootprintCacheEntry s_footprintCache[MODEL_FOOTPRINT_CACHE_ENTRIES];
static int s_footprintCacheNext;

static void ModelFootprint_Include(struct ModelFootprintStrip *strip, int x)
{
	strip->left = !strip->filled || x < strip->left ? x : strip->left;
	strip->right = !strip->filled || x > strip->right ? x : strip->right;
	strip->filled = true;
}

// Each strip takes in its neighbours' extents, so one no vertex fell in is covered when they were.
static void ModelFootprint_Smooth(const struct ModelFootprintStrip *raw, struct ModelFootprintStrip *strips)
{
	for (int i = 0; i < MODEL_FOOTPRINT_STRIPS; i++)
	{
		strips[i] = (struct ModelFootprintStrip){0};
		for (int n = i - MODEL_FOOTPRINT_NEIGHBOURS; n <= i + MODEL_FOOTPRINT_NEIGHBOURS; n++)
		{
			if (n < 0 || n >= MODEL_FOOTPRINT_STRIPS || !raw[n].filled) { continue; }
			ModelFootprint_Include(&strips[i], raw[n].left);
			ModelFootprint_Include(&strips[i], raw[n].right);
		}
	}
}

// Fills the strips still empty from the nearest filled ones on each side.
static void ModelFootprint_Interpolate(struct ModelFootprintStrip *strips)
{
	for (int i = 0; i < MODEL_FOOTPRINT_STRIPS; i++)
	{
		if (strips[i].filled) { continue; }
		int before = i - 1;
		while (before >= 0 && !strips[before].filled) { before--; }
		int after = i + 1;
		while (after < MODEL_FOOTPRINT_STRIPS && !strips[after].filled) { after++; }
		if (before < 0 && after >= MODEL_FOOTPRINT_STRIPS) { return; }
		if (before < 0) { strips[i] = strips[after]; }
		else if (after >= MODEL_FOOTPRINT_STRIPS) { strips[i] = strips[before]; }
		else
		{
			strips[i].left = strips[before].left + (strips[after].left - strips[before].left) * (i - before) / (after - before);
			strips[i].right = strips[before].right + (strips[after].right - strips[before].right) * (i - before) / (after - before);
		}
		strips[i].filled = true;
	}
}

static bool ModelFootprint_Measure(const struct Model *model, struct ModelFootprint *out)
{
	if (model == NULL || model->numHeaders <= 0) { return false; }
	const struct ModelHeader *header = &model->headers[0];
	int count = CharacterAnim_VertexCount(header);
	if (count < 2 || count > MODEL_FOOTPRINT_MAX_VERTICES) { return false; }
	const u32 *deltas;
	const struct ModelFrame *rest = CharacterAnim_RestFrame(header, &deltas);
	if (rest == NULL) { return false; }
	CharacterAnim_Decode(rest, deltas, count, &header->scale, s_footprintVertices);
	int minZ = INT_MAX;
	int maxZ = INT_MIN;
	for (int i = 0; i < count; i++)
	{
		int z = s_footprintVertices[i].axis[MODEL_FOOTPRINT_FORWARD_AXIS] >> MODEL_FOOTPRINT_SCALE_SHIFT;
		minZ = z < minZ ? z : minZ;
		maxZ = z > maxZ ? z : maxZ;
	}
	int length = maxZ - minZ + 1;
	if (length < MODEL_FOOTPRINT_STRIPS) { return false; }
	struct ModelFootprintStrip raw[MODEL_FOOTPRINT_STRIPS] = {0};
	struct ModelFootprintStrip strips[MODEL_FOOTPRINT_STRIPS];
	for (int i = 0; i < count; i++)
	{
		int z = s_footprintVertices[i].axis[MODEL_FOOTPRINT_FORWARD_AXIS] >> MODEL_FOOTPRINT_SCALE_SHIFT;
		ModelFootprint_Include(&raw[(z - minZ) * MODEL_FOOTPRINT_STRIPS / length],
		                       s_footprintVertices[i].axis[MODEL_FOOTPRINT_LATERAL_AXIS] >> MODEL_FOOTPRINT_SCALE_SHIFT);
	}
	ModelFootprint_Smooth(raw, strips);
	ModelFootprint_Interpolate(strips);
	// Rows at the strips' centres, closed at both ends by the first and last strip's extent.
	out->count = MODEL_FOOTPRINT_MAX_ROWS;
	for (int row = 0; row < MODEL_FOOTPRINT_MAX_ROWS; row++)
	{
		int strip = row == 0 ? 0 : row > MODEL_FOOTPRINT_STRIPS ? MODEL_FOOTPRINT_STRIPS - 1 : row - 1;
		int z = row == 0 ? minZ : row > MODEL_FOOTPRINT_STRIPS ? maxZ : minZ + (2 * strip + 1) * length / (2 * MODEL_FOOTPRINT_STRIPS);
		out->left[row] = (s16)strips[strip].left;
		out->right[row] = (s16)strips[strip].right;
		out->forward[row] = (s16)z;
	}
	return true;
}

void LOAD_ResetModelFootprints(void)
{
	memset(s_footprintCache, 0, sizeof(s_footprintCache));
	s_footprintCacheNext = 0;
}

bool LOAD_GetModelFootprint(const struct Model *model, struct ModelFootprint *out)
{
	if (model == NULL) { return false; }
	for (int i = 0; i < MODEL_FOOTPRINT_CACHE_ENTRIES; i++)
	{
		if (s_footprintCache[i].model == model)
		{
			*out = s_footprintCache[i].footprint;
			return s_footprintCache[i].found;
		}
	}
	struct ModelFootprintCacheEntry *entry = &s_footprintCache[s_footprintCacheNext];
	s_footprintCacheNext = (s_footprintCacheNext + 1) % MODEL_FOOTPRINT_CACHE_ENTRIES;
	entry->model = model;
	entry->found = ModelFootprint_Measure(model, &entry->footprint);
	*out = entry->footprint;
	return entry->found;
}

#endif
