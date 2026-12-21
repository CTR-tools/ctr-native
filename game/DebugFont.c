#include "RenderBucket/ScreenImage.h"
#include <common.h>
#include <widescreen.h>

enum DebugFontConstants
{
	DEBUG_FONT_ICON_INDEX = 0x42,
	DEBUG_FONT_DIGIT_TILE_SIZE = 7,
	DEBUG_FONT_DIGIT_ZERO_ATLAS_OFFSET = 5,
	DEBUG_FONT_PRIM_WORD_COUNT = 9,
};


void DebugFont_Init(struct GameTracker *gGT)
{
	struct Icon *debugFontIcon = gGT->ptrIcons[DEBUG_FONT_ICON_INDEX];
	u32 u;
	u32 v;
	u16 clut;
	u16 tpage;

	if (debugFontIcon == 0)
	{
		return;
	}

	u = debugFontIcon->texLayout.u0;
	clut = debugFontIcon->texLayout.clut;
	sdata->debugFont.u = u;
	v = debugFontIcon->texLayout.v0;
	tpage = debugFontIcon->texLayout.tpage;
	sdata->debugFont.clut = clut;
	sdata->debugFont.tpage = tpage;
	sdata->debugFont.v = v;
}


void DebugFont_DrawNumbers(int index, int screenPosX, int screenPosY)
{
	POLY_FT4 *p;
	u32 *ot;
	u32 topU;
	u32 bottomU;
	u32 topV;
	u32 bottomV;
	struct GameTracker *gGT = sdata->gGT;

	p = (POLY_FT4 *)gGT->backBuffer->primMem.cursor;
	ot = (u32 *)gGT->pushBuffer_UI.ptrOT;
	gGT->backBuffer->primMem.cursor = p + 1;

	// Each character is 7x7 pixels,
	// '0' is 6th character on 2nd row
	topU = sdata->debugFont.u + (index + DEBUG_FONT_DIGIT_ZERO_ATLAS_OFFSET) * DEBUG_FONT_DIGIT_TILE_SIZE;
	bottomU = topU + DEBUG_FONT_DIGIT_TILE_SIZE;
	topV = sdata->debugFont.v + DEBUG_FONT_DIGIT_TILE_SIZE;
	bottomV = topV + DEBUG_FONT_DIGIT_TILE_SIZE;

	if (g_config.renderer == RENDERER_NATIVE)
	{
		struct NativeScreenFlat *flat = (void *)p;
		const int inset = Widescreen_CenteredEdgeShift(DEBUG_FONT_DIGIT_TILE_SIZE);
		ScreenImage_Rect(flat, (Point){screenPosX + inset, screenPosY},
		                 (Point){screenPosX + DEBUG_FONT_DIGIT_TILE_SIZE - inset, screenPosY + DEBUG_FONT_DIGIT_TILE_SIZE},
		                 sdata->debugFont.tpage, true, 0, topU, topV, bottomU, bottomV);
		flat->image.clut = sdata->debugFont.clut;
		AddPrim(ot, flat);
		return;
	}
	CtrGpu_WriteColorCode(&p->r0, 0x2e000000);
	CtrGpu_WriteScreenXY(&p->x0, CTR_PackS16Pair(screenPosX, screenPosY));
	CtrGpu_WriteScreenXY(&p->x3, CTR_PackS16Pair(screenPosX + DEBUG_FONT_DIGIT_TILE_SIZE, screenPosY + DEBUG_FONT_DIGIT_TILE_SIZE));
	CtrGpu_WriteScreenXY(&p->x1, CTR_PackS16Pair(screenPosX + DEBUG_FONT_DIGIT_TILE_SIZE, screenPosY));
	CtrGpu_WriteScreenXY(&p->x2, CTR_PackS16Pair(screenPosX, screenPosY + DEBUG_FONT_DIGIT_TILE_SIZE));
	Widescreen_CompressFT4(p);

	CtrGpu_WritePackedUVWord(&p->u0, topU | (topV << 8));
	CtrGpu_WritePackedUVWord(&p->u1, bottomU | (topV << 8));
	CtrGpu_WritePackedUVWord(&p->u2, topU | (bottomV << 8));
	CtrGpu_WritePackedUVWord(&p->u3, bottomU | (bottomV << 8));

	p->clut = sdata->debugFont.clut;
	p->tpage = sdata->debugFont.tpage;

	p->tag = CtrGpu_PackOTTag(*ot, DEBUG_FONT_PRIM_WORD_COUNT << 0x18);
	*ot = CtrGpu_PrimToOTLink24(p);
}
