#include <common.h>

int Widescreen_GetFactor(void)
{
	switch (g_config.aspectRatio)
	{
		case 1:  return 750;  // 16:9  → 1000 * (4/3) / (16/9)  = 750
		case 2:  return 833;  // 16:10 → 1000 * (4/3) / (16/10) ≈ 833
		case 3:  return 563;  // 21:9 (64:27) → 1000 * (4/3) / (64/27) ≈ 563
		default: return 1000; // 4:3 (vanilla)
	}
}

int Widescreen_ScaleWidth(int width)
{
	return width * Widescreen_GetFactor() / 1000;
}

int Widescreen_CenteredEdgeShift(int width)
{
	const int factor = Widescreen_GetFactor();

	if (factor == 1000)
		return 0;

	return (width * (1000 - factor)) / 2000;
}

int Widescreen_FixedEdgeShift(int width)
{
	return 2 * Widescreen_CenteredEdgeShift(width);
}

int Widescreen_ScaleXFromAnchor(int x, int anchor)
{
	return x + Widescreen_FixedEdgeShift(anchor - x);
}

void Widescreen_CompressRect(RECT *rect)
{
	const int inset = Widescreen_CenteredEdgeShift(rect->w);
	rect->x += inset;
	rect->w -= 2 * inset;
}

void Widescreen_CompressFT4(POLY_FT4 *p)
{
	int len = Widescreen_CenteredEdgeShift(p->x1 - p->x0);
	p->x0 += len;
	p->x2 += len;
	p->x1 -= len;
	p->x3 -= len;
}

void Widescreen_CompressEdges(s16 *x0, s16 *x1, int unscaledWidth, int scale)
{
	const int factor = Widescreen_GetFactor();
	if (scale <= 0 || scale >= FP(1.0) || factor == 1000)
	{
		const int shift = Widescreen_CenteredEdgeShift(*x1 - *x0);
		*x0 += shift;
		*x1 -= shift;
		return;
	}

	// Round the combined transform once; symmetric edge truncation loses
	// widescreen correction entirely on small glyphs.
	const s64 divisor = (s64)FP(1.0) * 1000;
	const int width = ((s64)unscaledWidth * scale * factor + divisor / 2) / divisor;
	const int left = *x0 + (*x1 - *x0 - width) / 2;
	*x0 = left;
	*x1 = left + width;
}

void Widescreen_CompressNative(PolyFT4 *p)
{
	int w = p->v[1].pos.x - p->v[0].pos.x;
	int len = Widescreen_CenteredEdgeShift(w);
	p->v[0].pos.x += len;
	p->v[2].pos.x += len;
	p->v[1].pos.x -= len;
	p->v[3].pos.x -= len;
}
