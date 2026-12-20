#include "../RenderBucket/ScreenElements.h"
#include <common.h>
#include <platform/graphics/native_screen_draw.h>

static struct NativeScreenBox *CTR_Box_Init(void *memory, u8 code, const Color *color, Point from, Point to)
{
	struct NativeScreenBox *box = memory;
	box->code = code;
	memcpy(box->rgb, color, sizeof(box->rgb));
	box->from = from;
	box->to = to;
	CTR_GPU_WriteTagWord(box, NativeCommand_Header(code == NATIVE_SCREEN_LINE ? NATIVE_SCREEN_LINE_WORDS : NATIVE_SCREEN_BOX_WORDS));
	return box;
}

void CTR_Box_DrawWirePrims(s16 x1, s16 y1, s16 x2, s16 y2, s32 r, s32 g, s32 b, u32 *ot, struct PrimMem *primMem)
{
	LINE_F2 *next = primMem->cursor;
	LINE_F2 *p = NULL;
	if (!next)
	{
		return;
	}
	if (next <= (LINE_F2 *)primMem->guardEnd)
	{
		p = next;
		ScreenElement(primMem, p, NULL, SCREEN_LINE, 0);
		primMem->cursor = p + 1;
	}
	if (p)
	{
		if (g_config.renderer == RENDERER_NATIVE)
		{
			const Color color = {.r = r, .g = g, .b = b};
			CTR_Box_Init(p, NATIVE_SCREEN_LINE, &color, (Point){x1, y1}, (Point){x2, y2});
			AddPrim(ot, p);
			return;
		}
		setLineF2(p);
		p->r0 = r;
		p->g0 = g;
		p->b0 = b;
		p->x0 = x1;
		p->y0 = y1;
		p->x1 = x2;
		p->y1 = y2;
		AddPrim(ot, p);
	}
}

static void CTR_Box_Outline(LINE_F3 *p, u32 *ot, const Color *color, const RECT *r, bool lower)
{
	const Point from = {r->x, r->y}, to = {r->x + r->w, r->y + r->h};
	if (g_config.renderer == RENDERER_NATIVE)
	{
		struct NativeScreenBox *box = CTR_Box_Init(p, NATIVE_SCREEN_CORNER, color, from, to);
		box->corner = lower ? (Point){from.x, to.y} : (Point){to.x, from.y};
		AddPrim(ot, box);
		return;
	}
	setLineF3(p);
	p->r0 = color->r;
	p->g0 = color->g;
	p->b0 = color->b;
	p->x0 = from.x;
	p->y0 = from.y;
	p->x1 = lower ? from.x : to.x;
	p->y1 = lower ? to.y : from.y;
	p->x2 = to.x;
	p->y2 = to.y;
	AddPrim(ot, p);
}

void CTR_Box_DrawWireBox(RECT *r, const Color *color, void *ot, struct PrimMem *primMem)
{
	LINE_F3 *next = primMem->cursor;
	LINE_F3 *p = NULL;
	if (next <= (LINE_F3 *)primMem->guardEnd)
	{
		p = next;
		ScreenElement(primMem, p, color, SCREEN_OUTLINE_TOP, 0);
		primMem->cursor = p + 1;
	}
	if (p)
	{
		CTR_Box_Outline(p, ot, color, r, false);
		next = primMem->cursor;
		p = NULL;
		if (next <= (LINE_F3 *)primMem->guardEnd)
		{
			p = next;
			ScreenElement(primMem, p, color, SCREEN_OUTLINE_BOTTOM, 0);
			primMem->cursor = p + 1;
		}
		if (p)
		{
			CTR_Box_Outline(p, ot, color, r, true);
		}
	}
}

void CTR_Box_DrawClearBox(const RECT *r, const Color *color, s32 transparency, u32 *ot, struct PrimMem *primMem)
{
	typedef struct TPagePolyF4
	{
		DR_TPAGE page;
		POLY_F4 poly;
	} TPagePolyF4;
	TPagePolyF4 *next = primMem->cursor;
	TPagePolyF4 *p = NULL;
	if (next <= (TPagePolyF4 *)primMem->guardEnd)
	{
		p = next;
		ScreenElement(primMem, p, color, SCREEN_CLEAR, 0);
		primMem->cursor = p + 1;
	}
	if (p)
	{
		if (g_config.renderer == RENDERER_NATIVE)
		{
			struct NativeScreenBox *box = CTR_Box_Init(p, NATIVE_SCREEN_CLEAR, color, (Point){r->x, r->y}, (Point){r->x + r->w, r->y + r->h});
			box->blend = transparency;
			AddPrim(ot, box);
			return;
		}
		setlen(p, 7);
		// One packet carries the draw mode, a zero command, and the translucent quad.
		setcode(&p->poly, 0x2a);
		p->page.code[0] = ((u32)transparency << 5) | 0xe1000a00u;
		p->poly.tag = 0;
		p->poly.r0 = color->r;
		p->poly.g0 = color->g;
		p->poly.b0 = color->b;
		p->poly.x0 = r->x;
		p->poly.y0 = r->y;
		p->poly.x1 = r->x + r->w;
		p->poly.y1 = r->y;
		p->poly.x2 = r->x;
		p->poly.y2 = r->y + r->h;
		p->poly.x3 = r->x + r->w;
		p->poly.y3 = r->y + r->h;
		// NOTE(aalhendi): PsyCross requires drawing into the display area to be enabled.
		p->page.code[0] |= 0x400;
		AddPrim(ot, p);
	}
}

void CTR_Box_DrawSolidBox(RECT *r, const Color *color, u32 *ot, struct PrimMem *primMem)
{
	POLY_F4 *next = primMem->cursor;
	POLY_F4 *p = NULL;
	if (next <= (POLY_F4 *)primMem->guardEnd)
	{
		p = next;
		ScreenElement(primMem, p, color, SCREEN_SOLID, 0);
		primMem->cursor = p + 1;
	}
	if (p)
	{
		if (g_config.renderer == RENDERER_NATIVE)
		{
			struct NativeScreenBox *box = CTR_Box_Init(p, NATIVE_SCREEN_SOLID, color, (Point){r->x, r->y}, (Point){r->x + r->w, r->y + r->h});
			box->blend = 0;
			AddPrim(ot, box);
			return;
		}
		// NOTE(aalhendi): Retail packs the solid quad directly, masking each X halfword.
		CtrGpu_WriteColorCode(&p->r0, (ColorCode_GetPacked(color) & 0xffffffu) | 0x28000000u);
		CtrGpu_WriteScreenXY(&p->x0, (u16)r->x | ((u32)r->y << 16));
		CtrGpu_WriteScreenXY(&p->x1, ((r->x + r->w) & 0xffff) | ((u32)r->y << 16));
		CtrGpu_WriteScreenXY(&p->x2, (u16)r->x | ((u32)(r->y + r->h) << 16));
		CtrGpu_WriteScreenXY(&p->x3, ((r->x + r->w) & 0xffff) | ((u32)(r->y + r->h) << 16));
		p->tag = (*ot & 0xffffffu) | 0x05000000u;
		*ot = CtrGpu_PrimToOTLink24(p);
	}
}

// Vertical gradient from `top` to `bottom`.
void CTR_Box_DrawGradientBox(RECT *r, const Color *top, const Color *bottom, u32 *ot, struct PrimMem *primMem)
{
	PolyG4 *p = primMem->cursor;
	if (p > (PolyG4 *)primMem->guardEnd)
	{
		return;
	}
	ScreenElement(primMem, p, top, SCREEN_GRADIENT, 0);
	primMem->cursor = p + 1;
	if (g_config.renderer == RENDERER_NATIVE)
	{
		struct NativeScreenBox *box = CTR_Box_Init(p, NATIVE_SCREEN_GRADIENT, top, (Point){r->x, r->y}, (Point){r->x + r->w, r->y + r->h});
		memcpy(box->bottom, bottom, sizeof(box->bottom));
		AddPrim(ot, box);
		return;
	}
	p->tag.bits.size = (sizeof(*p) - sizeof(p->tag)) / sizeof(u32);

	const PrimCode primCode = {.kind.poly = {.renderCode = RenderCode_Polygon, .gouraud = 1, .quad = 1}};
	const s16 left = r->x;
	const s16 right = r->x + r->w;
	const s16 topY = r->y;
	const s16 bottomY = r->y + r->h;
	const Color *colors[VertexCount_Quad] = {top, top, bottom, bottom};
	const Point positions[VertexCount_Quad] = {{left, topY}, {right, topY}, {left, bottomY}, {right, bottomY}};
	for (int i = 0; i < VertexCount_Quad; i++)
	{
		p->v[i].color = *colors[i];
		p->v[i].color.code = primCode;
		p->v[i].pos = positions[i];
	}

	AddPrimitive(p, ot);
}
