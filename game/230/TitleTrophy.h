#pragma once

#include <common.h>

// Title meshes share both depth ranges. A redraw must never link a sampled
// trophy into the confirmed owner's ordering table.
static inline bool TitleTrophy_Link(struct Instance *trophy, struct Instance *owner,
                                    struct Instance *(*sample)(struct Instance *))
{
	if (sample)
	{
		trophy = sample(trophy);
		owner = sample(owner);
	}
	if (!trophy || !owner)
	{
		return !trophy;
	}
	const struct InstDrawPerPlayer *source = INST_GETIDPP(owner);
	if (source->instFlags & PUSHBUFFER_EXISTS)
	{
		return !sample;
	}
	struct InstDrawPerPlayer *dest = INST_GETIDPP(trophy);
	dest->instFlags &= source->instFlags | ~DRAW_SUCCESSFUL;
	dest->otRangeNormal = source->otRangeNormal;
	dest->otRangeSecondary = source->otRangeSecondary;
	dest->depthOffset[0] = source->depthOffset[0];
	dest->depthOffset[1] = source->depthOffset[1];
	return true;
}
