#pragma once

#include <common.h>

// Distinct corners can project to the same packed XY at different depths.
// Keep the original GTE store address through the winding permutation.
static inline void ProjectedQuad_Write(POLY_FT4 *quad, const void *positions, const u8 order[4])
{
	VERTTYPE *corners[] = {&quad->x0, &quad->x1, &quad->x2, &quad->x3};
	for (unsigned i = 0; i < len(corners); i++)
	{
		const u8 *src = (const u8 *)positions + order[i] * sizeof(u32);
		const u32 xy = CTR_ReadU32LE(src);
		if (NATIVE_PGXP_ACTIVE())
		{
			CtrGpu_CopyPackedXY(corners[i], src, xy);
		}
		else
		{
			CtrGpu_StorePackedXY(corners[i], xy);
		}
	}
}
