#ifndef CTR_NATIVE_PROJECTION_STATS_H
#define CTR_NATIVE_PROJECTION_STATS_H

#include <math.h>
#include <platform/native_renderer_types.h>

struct NativeProjectionStats
{
	unsigned measured, affine, invalid, exact, overThreshold;
	double totalXY, maxXY, maxDepth;
};

static inline void NativeProjectionStats_Add(struct NativeProjectionStats *stats, const GrVertex *reference, const float *point)
{
	if (!(reference->w > 0))
	{
		stats->affine++;
		return;
	}
	if (!isfinite(point[0]) || !isfinite(point[1]) || !isfinite(point[2]) || point[2] <= 0)
	{
		stats->invalid++;
		return;
	}
	const double xy = fmax(fabs((double)point[0] - reference->x), fabs((double)point[1] - reference->y));
	const double depth = fabs((double)point[2] - reference->w);
	stats->measured++;
	stats->exact += xy == 0 && depth == 0;
	stats->overThreshold += xy > 1.0 / 256.0;
	stats->totalXY += xy;
	stats->maxXY = fmax(stats->maxXY, xy);
	stats->maxDepth = fmax(stats->maxDepth, depth);
}

#endif
