#pragma once

#include <common.h>
#include <platform/graphics/native_screen_draw.h>

static inline void ScreenPanel_Write(void *destination, const Point *points, const u32 *colors)
{
	if (g_config.renderer == RENDERER_NATIVE)
	{
		struct NativeScreenPanel *panel = destination;
		memcpy(panel->rgb, colors, sizeof(panel->rgb));
		panel->code = NATIVE_SCREEN_PANEL;
		memcpy(panel->points, points, sizeof(panel->points));
		memcpy(panel->colors, colors + 1, sizeof(panel->colors));
		CTR_GPU_WriteTagWord(panel, NativeCommand_Header(NATIVE_SCREEN_PANEL_WORDS));
		return;
	}
	POLY_G4 *p = destination;
	u8 *rgb[] = {&p->r0, &p->r1, &p->r2, &p->r3};
	VERTTYPE *xy[] = {&p->x0, &p->x1, &p->x2, &p->x3};
	for (int i = 0; i < 4; i++)
	{
		CtrGpu_WriteColorCode(rgb[i], colors[i]);
		CtrGpu_StorePackedXY(xy[i], CTR_PackS16Pair(points[i].x, points[i].y));
	}
	setPolyG4(p);
}

static inline void ScreenPanel_Triangle(void *destination, const Point *points, const u32 *colors, u8 code)
{
	if (g_config.renderer != RENDERER_NATIVE)
	{
		POLY_G3 *p = destination;
		setPolyG3(p);
		u8 *rgb[] = {&p->r0, &p->r1, &p->r2};
		VERTTYPE *xy[] = {&p->x0, &p->x1, &p->x2};
		for (int i = 0; i < 3; i++)
		{
			memcpy(rgb[i], &colors[i], 3);
			CtrGpu_StorePackedXY(xy[i], CTR_PackS16Pair(points[i].x, points[i].y));
		}
		return;
	}
	struct NativeScreenTriangle *triangle = destination;
	memcpy(triangle->rgb, colors, sizeof(triangle->rgb));
	triangle->code = code;
	memcpy(triangle->points, points, sizeof(triangle->points));
	memcpy(triangle->colors, colors + 1, sizeof(triangle->colors));
	CTR_GPU_WriteTagWord(triangle, NativeCommand_Header(NATIVE_SCREEN_TRIANGLE_WORDS));
}

static inline void ScreenPanel_Bar(void *destination, Point a, Point b, u32 rgb)
{
	if (g_config.renderer == RENDERER_NATIVE)
	{
		struct NativeScreenBox *box = destination;
		memcpy(box->rgb, &rgb, sizeof(box->rgb));
		box->code = NATIVE_SCREEN_SOLID;
		box->from = a;
		box->to = b;
		box->blend = 0;
		CTR_GPU_WriteTagWord(box, NativeCommand_Header(NATIVE_SCREEN_BOX_WORDS));
		return;
	}
	POLY_F4 *p = destination;
	CtrGpu_WriteColorCode(&p->r0, rgb);
	setPolyF4(p);
	p->x0 = p->x2 = a.x;
	p->x1 = p->x3 = b.x;
	p->y0 = p->y1 = a.y;
	p->y2 = p->y3 = b.y;
}
