#ifndef CTR_MODEL_FOOTPRINT_H
#define CTR_MODEL_FOOTPRINT_H

#include <common.h>

// Strips along the kart, plus one row closing each end.
enum { MODEL_FOOTPRINT_STRIPS = 24, MODEL_FOOTPRINT_MAX_ROWS = MODEL_FOOTPRINT_STRIPS + 2 };

// A model seen from above, as the lateral extent of its vertices at successive
// forward offsets from the kart's origin, in the units of the wheel layout.
struct ModelFootprint
{
	int count;
	s16 left[MODEL_FOOTPRINT_MAX_ROWS];
	s16 right[MODEL_FOOTPRINT_MAX_ROWS];
	s16 forward[MODEL_FOOTPRINT_MAX_ROWS];
};

// Outline of the model's most detailed level in its straight pose, rear to front; false when it has none.
bool LOAD_GetModelFootprint(const struct Model *model, struct ModelFootprint *out);

#endif
