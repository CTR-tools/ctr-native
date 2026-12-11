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

// Outline of the model's detail (a racer model holds the one its level picked) in its
// straight pose, rear to front; false when it has none. Measured once per model.
bool LOAD_GetModelFootprint(const struct Model *model, struct ModelFootprint *out);
// Forgets the measured outlines; models are reloaded, maybe at the same addresses.
void LOAD_ResetModelFootprints(void);

#endif
