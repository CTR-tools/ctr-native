#include "RenderBucket/ScreenElements.h"
#include <common.h>
#include <widescreen.h>
#include "DecalGlobal.h"

enum
{
	DECAL_HUD_GPU_CODE_SEMI_TRANS = 0x02000000u,
	DECAL_HUD_GPU_CODE_POLY_GT4 = 0x3c000000u,
	DECAL_HUD_GPU_TAG_LENGTH_POLY_GT4 = 0x0c000000u,
	DECAL_HUD_TPAGE_TRANSPARENCY_MASK = 0xff9fffffu,
};


static void DecalHUD_IconTextureCommand(u32 texture, int width, int height, struct PrimMem *primMem, u32 *ot)
{
	DR_PSYX_TEX *command = primMem->cursor;
	SetPsyXTexture(command, texture, width, height);
	AddPrim(ot, command);
	primMem->cursor = command + 1;
}

int DecalHUD_BeginIcon(struct Icon *icon, struct PrimMem *primMem, u32 *ot, size_t primitiveBytes, u32 *texture)
{
	if (icon == NULL) { return 0; }
	*texture = DecalGlobal_GetIconTexture(icon);
	if (*texture == 0) { return 1; }
	size_t needed = primitiveBytes + 2 * sizeof(DR_PSYX_TEX);
	if ((uintptr_t)primMem->cursor > (uintptr_t)primMem->guardEnd ||
	    (uintptr_t)primMem->guardEnd - (uintptr_t)primMem->cursor < needed) { return 0; }
	// OT prepends packets: bind, draw, then reset when the chain is rendered.
	DecalHUD_IconTextureCommand(0, 0, 0, primMem, ot);
	return 1;
}

void DecalHUD_EndIcon(struct Icon *icon, u32 texture, struct PrimMem *primMem, u32 *ot)
{
	if (texture != 0)
	{
		DecalHUD_IconTextureCommand(texture, icon->texLayout.u1 - icon->texLayout.u0 + 1,
		                            icon->texLayout.v2 - icon->texLayout.v0 + 1, primMem, ot);
	}
}

void DecalHUD_DrawPolyFT4(struct Icon *icon, s32 posX, s32 posY, struct PrimMem *primMem, u32 *ot, u8 transparency, s16 scale)
{
	// NOTE(aalhendi): Keep the packed UV snapshots in their retail registers across blending.
	u32 uvTopRight;
	register u32 uvBottomLeft CTR_PSX_REGISTER("$10");
	register u32 uvTopLeft CTR_PSX_REGISTER("$6");
	s32 width, height;

	POLY_FT4 *p;

	u32 texture;
	if (!DecalHUD_BeginIcon(icon, primMem, ot, sizeof(POLY_FT4), &texture)) { return; }
	uvTopRight = CTR_ReadU32LE(&icon->texLayout.u1);
	uvTopLeft = CTR_ReadU32LE(&icon->texLayout.u0);
	width = (s32)(((uvTopRight & 0xff) - (uvTopLeft & 0xff)) * scale) >> 12;
	height = (s32)((icon->texLayout.v2 - ((s32)uvTopLeft >> 8 & 0xff)) * scale) >> 12;
	// NOTE(aalhendi): Retail leaves X unmasked, so its upper bits can spill into packed Y.
	posY = (u32)posY << 16;
	uvBottomLeft = CTR_ReadU32LE(&icon->texLayout.u2);
	p = (POLY_FT4 *)primMem->cursor;
	if (transparency)
	{
		p->code = 0x2f;

		CtrGpu_WritePackedUVWord(&p->u1, (uvTopRight & DECAL_HUD_TPAGE_TRANSPARENCY_MASK) | (((u32)transparency - 1) << 21));
	}
	else
	{
		p->code = 0x2d;

		CtrGpu_WritePackedUVWord(&p->u1, uvTopRight);
		// NOTE(aalhendi): Keep the opaque UV store in this branch instead of merging both paths.
		CTR_PSX_OBSERVE_VALUE(uvTopRight);
	}

	CtrGpu_WritePackedUVWord(&p->u0, uvTopLeft);
	CtrGpu_WritePackedUV(&p->u2, uvBottomLeft);
	CtrGpu_WritePackedUV(&p->u3, CTR_ReadU16LE(&icon->texLayout.u3));
	CtrGpu_WriteScreenXY(&p->x0, posX | posY);
	CtrGpu_WriteScreenXY(&p->x1, ((u32)posX + width) | posY);
	CtrGpu_WriteScreenXY(&p->x2, posX | (posY + ((u32)height << 16)));
	CtrGpu_WriteScreenXY(&p->x3, ((u32)posX + width) | (posY + ((u32)height << 16)));

        Widescreen_CompressFT4(p);
	p->tag = *ot | 0x09000000;
	*ot = CtrGpu_PrimToOTLink24(p);
	ScreenElement(primMem, p, icon, SCREEN_ICON, 0);
	primMem->cursor = p + 1;
	DecalHUD_EndIcon(icon, texture, primMem, ot);
}


void DecalHUD_DrawWeapon(struct Icon *icon, s32 posX, s32 posY, struct PrimMem *primMem, u32 *ot, u8 transparency, s16 scale, s16 rot)
{
	u32 uvTopRight;
	register u32 uvBottomLeft CTR_PSX_REGISTER("$11");
	u32 uvTopLeft;
	s32 width, height;
	u32 right, bottom, topLeft, topRight, bottomLeft, bottomRight;

	POLY_FT4 *p;

	u32 texture;
	if (!DecalHUD_BeginIcon(icon, primMem, ot, sizeof(POLY_FT4), &texture)) { return; }
	uvTopRight = CTR_ReadU32LE(&icon->texLayout.u1);
	uvTopLeft = CTR_ReadU32LE(&icon->texLayout.u0);
	width = (s32)(((uvTopRight & 0xff) - (uvTopLeft & 0xff)) * scale) >> 12;
	height = (s32)((icon->texLayout.v2 - ((s32)uvTopLeft >> 8 & 0xff)) * scale) >> 12;

	posY = (u32)posY << 16;
	uvBottomLeft = CTR_ReadU32LE(&icon->texLayout.u2);
	p = (POLY_FT4 *)primMem->cursor;
	if (transparency)
	{
		p->code = 0x2f;

		CtrGpu_WritePackedUVWord(&p->u1, (uvTopRight & DECAL_HUD_TPAGE_TRANSPARENCY_MASK) | (((u32)transparency - 1) << 21));
	}
	else
	{
		p->code = 0x2d;

		CtrGpu_WritePackedUVWord(&p->u1, uvTopRight);
		CTR_PSX_OBSERVE_VALUE(uvTopRight);
	}

	CtrGpu_WritePackedUVWord(&p->u0, uvTopLeft);
	CtrGpu_WritePackedUV(&p->u2, uvBottomLeft);
	CtrGpu_WritePackedUV(&p->u3, CTR_ReadU16LE(&icon->texLayout.u3));

	// Rotate the corner assignment in quarter turns, swapping width and height for odd turns.
	if (rot & 1)
	{
		right = (u32)posX + height;
		bottom = posY + ((u32)width << 16);
		topLeft = posX | posY;
		topRight = right | posY;
		bottomLeft = posX | bottom;
		bottomRight = right | bottom;
		if (rot == 1)
		{
			CtrGpu_WriteScreenXY(&p->x1, topLeft);
			CtrGpu_WriteScreenXY(&p->x3, topRight);
			CtrGpu_WriteScreenXY(&p->x0, bottomLeft);
			CtrGpu_WriteScreenXY(&p->x2, bottomRight);
		}
		else
		{
			CtrGpu_WriteScreenXY(&p->x2, topLeft);
			CtrGpu_WriteScreenXY(&p->x0, topRight);
			CtrGpu_WriteScreenXY(&p->x3, bottomLeft);
			CtrGpu_WriteScreenXY(&p->x1, bottomRight);
		}
	}
	else
	{
		right = (u32)posX + width;
		bottom = posY + ((u32)height << 16);
		topLeft = posX | posY;
		topRight = right | posY;
		bottomLeft = posX | bottom;
		bottomRight = right | bottom;
		if (rot == 0)
		{
			CtrGpu_WriteScreenXY(&p->x0, topLeft);
			CtrGpu_WriteScreenXY(&p->x1, topRight);
			CtrGpu_WriteScreenXY(&p->x2, bottomLeft);
			CtrGpu_WriteScreenXY(&p->x3, bottomRight);
		}
		else
		{
			CtrGpu_WriteScreenXY(&p->x3, topLeft);
			CtrGpu_WriteScreenXY(&p->x2, topRight);
			CtrGpu_WriteScreenXY(&p->x1, bottomLeft);
			CtrGpu_WriteScreenXY(&p->x0, bottomRight);
		}
	}
        int len;

        if (rot == 0)
        {
          Widescreen_CompressFT4(p);
        }
        else if (rot == 1)
        {
          len = Widescreen_CenteredEdgeShift(p->x2 - p->x0);
          p->x0 += len;
          p->x1 += len;
          p->x2 -= len;
          p->x3 -= len;
        }
        else if (rot == 2)
        {
          len = Widescreen_CenteredEdgeShift(p->x2 - p->x3);
          p->x3 += len;
          p->x1 += len;
          p->x2 -= len;
          p->x0 -= len;
        }
        else
        {
          len = Widescreen_CenteredEdgeShift(p->x0 - p->x2);
          p->x2 += len;
          p->x3 += len;
          p->x0 -= len;
          p->x1 -= len;
        }
	p->tag = *ot | 0x09000000;
	*ot = CtrGpu_PrimToOTLink24(p);
	ScreenElement(primMem, p, icon, SCREEN_WEAPON, 0);
	primMem->cursor = p + 1;
	DecalHUD_EndIcon(icon, texture, primMem, ot);
}


void DecalHUD_DrawPolyGT4(struct Icon *icon, s32 posX, s32 inputY, struct PrimMem *primMem, u32 *ot, Color color0, Color color1, Color color2, Color color3,
                          u8 transparency, s16 scale)
{
	u32 uv0, uv1, uv2;
	u32 posY = inputY;
	s32 width, height;
	POLY_GT4 *p;
	u32 tint, right, bottom, xy0, xy1, xy2, xy3;
	register u32 code CTR_PSX_REGISTER("$3");

	u32 texture;
	if (!DecalHUD_BeginIcon(icon, primMem, ot, sizeof(POLY_GT4), &texture)) { return; }

	uv1 = CTR_ReadU32LE(&icon->texLayout.u1);
	uv0 = CTR_ReadU32LE(&icon->texLayout.u0);
	width = (s32)(((uv1 & 0xff) - (uv0 & 0xff)) * scale) >> 12;
	height = (s32)((icon->texLayout.v2 - ((s32)uv0 >> 8 & 0xff)) * scale) >> 12;
	posX &= 0xffff;
	posY <<= 16;
	uv2 = CTR_ReadU32LE(&icon->texLayout.u2);
	p = (POLY_GT4 *)primMem->cursor;
	if (transparency)
	{
		// NOTE(aalhendi): Retail reuses the blending register for the packet command.
		register u32 page CTR_PSX_REGISTER("$4");
		code = transparency;
		CTR_PSX_OBSERVE_VALUE(code);
		page = uv1 & DECAL_HUD_TPAGE_TRANSPARENCY_MASK;
		page |= (code - 1) << 21;
		tint = ColorCode_GetPacked(&color0);
		code = DECAL_HUD_GPU_CODE_POLY_GT4 | DECAL_HUD_GPU_CODE_SEMI_TRANS;
		CtrGpu_WritePackedUVWord(&p->u1, page);
	}
	else
	{
		tint = ColorCode_GetPacked(&color0);
		code = DECAL_HUD_GPU_CODE_POLY_GT4;
		CtrGpu_WritePackedUVWord(&p->u1, uv1);
		CTR_PSX_OBSERVE_VALUE(uv1);
	}
	CtrGpu_WriteColorCode(&p->r0, ((tint << 8) >> 8) | code);
	CtrGpu_WritePackedUVWord(&p->u0, uv0);
	CtrGpu_WritePackedUV(&p->u2, uv2);
	CtrGpu_WritePackedUV(&p->u3, CTR_ReadU16LE(&icon->texLayout.u3));

	// NOTE(aalhendi): Only the initial X is masked; the scaled right edge can carry into Y.
	right = (u32)posX + width;
	bottom = posY + ((u32)height << 16);
	xy0 = posX | posY;
	xy1 = right | posY;
	xy2 = posX | bottom;
	xy3 = right | bottom;
	CtrGpu_WriteScreenXY(&p->x0, xy0);
	CtrGpu_WriteScreenXY(&p->x1, xy1);
	CtrGpu_WriteScreenXY(&p->x2, xy2);
	CtrGpu_WriteScreenXY(&p->x3, xy3);
	Widescreen_CompressGT4Scaled(p, (uv1 & 0xff) - (uv0 & 0xff), scale);
	CtrGpu_WriteColorCode(&p->r1, ColorCode_GetPacked(&color1));
	CtrGpu_WriteColorCode(&p->r2, ColorCode_GetPacked(&color2));
	CtrGpu_WriteColorCode(&p->r3, ColorCode_GetPacked(&color3));

	p->tag = *ot | DECAL_HUD_GPU_TAG_LENGTH_POLY_GT4;
	*ot = CtrGpu_PrimToOTLink24(p);
	ScreenElement(primMem, p, icon, SCREEN_SHADED_ICON, 0);
	primMem->cursor = p + 1;
	DecalHUD_EndIcon(icon, texture, primMem, ot);
}


void DecalHUD_Arrow2D(struct Icon *icon, s32 posX, s32 posY, struct PrimMem *primMem, u32 *ot, Color color0, Color color1, Color color2, Color color3,
                      u8 transparency, s16 scale, u16 rot)
{
	u32 uv1;
	u32 uv2;
	u32 uv0;
	u32 tint;
	register u32 code CTR_PSX_REGISTER("$3");
	s32 width;
	s32 height;
	s32 halfWidth, halfHeight;
	s32 cosine;
	register s32 sine CTR_PSX_REGISTER("$8");
	s32 sideX;
	s32 sideY;
	s32 leftCos, leftSin, rightCos, topCos, topSin;
	register s32 rightSin CTR_PSX_REGISTER("$24");
	s32 lowerLeftCos, lowerLeftSin, lowerRightCos, lowerRightSin, bottomCos, bottomSin;
	u32 xy0, xy1, xy2, xy3;
	POLY_GT4 *p;
	const struct TrigTable *table;
	if (!icon)
		return;

	uv1 = CTR_ReadU32LE(&icon->texLayout.u1);
	uv0 = CTR_ReadU32LE(&icon->texLayout.u0);
	width = (s32)(((uv1 & 0xff) - (uv0 & 0xff)) * scale) >> 12;
	height = (s32)((icon->texLayout.v2 - ((s32)uv0 >> 8 & 0xff)) * scale) >> 12;
	uv2 = CTR_ReadU32LE(&icon->texLayout.u2);
	p = (POLY_GT4 *)primMem->cursor;
	if (transparency)
	{
		register u32 page CTR_PSX_REGISTER("$4");
		code = transparency;
		CTR_PSX_OBSERVE_VALUE(code);
		page = uv1 & DECAL_HUD_TPAGE_TRANSPARENCY_MASK;
		page |= ((code - 1) << 21);
		tint = ColorCode_GetPacked(&color0);
		code = (DECAL_HUD_GPU_CODE_POLY_GT4 | DECAL_HUD_GPU_CODE_SEMI_TRANS);
		CtrGpu_WritePackedUVWord(&p->u1, page);
	}
	else
	{
		tint = ColorCode_GetPacked(&color0);
		code = DECAL_HUD_GPU_CODE_POLY_GT4;
		CtrGpu_WritePackedUVWord(&p->u1, uv1);
		CTR_PSX_OBSERVE_VALUE(uv1);
	}
	CtrGpu_WriteColorCode(&p->r0, ((tint << 8) >> 8) | code);

	// NOTE(aalhendi): Finish the command/color store before setting up the rotated vertices.
	CTR_PSX_OBSERVE_MEMORY(p->r0);
	posX &= 0xffff;
	table = data.trigApprox;
	CtrGpu_WritePackedUVWord(&p->u0, uv0);
	CtrGpu_WritePackedUV(&p->u2, uv2);
	halfHeight = height >> 1;
	CtrGpu_WritePackedUV(&p->u3, CTR_ReadU16LE(&icon->texLayout.u3));
	sine = CTR_ReadU32LE(&table[rot & 0x3ff]);
	// NOTE(aalhendi): Keep full width alive through the trig lookup, then halve it separately.
	CTR_PSX_OBSERVE_VALUE(width);
	halfWidth = width >> 1;
	// The table stores first-quadrant sine/cosine; other quadrants swap and negate them.
	if (rot & 0x400)
	{
		cosine = (s16)sine;
		sine >>= 16;
		if (!(rot & 0x800))
			cosine = -cosine;
		else
			sine = -sine;
	}
	else
	{
		cosine = sine >> 16;
		sine = (s16)sine;
		if (rot & 0x800)
		{
			cosine = -cosine;
			sine = -sine;
		}
	}
	// NOTE(aalhendi): The far edges include one extra pixel after scaling and halving.
	sideX = -halfWidth;
	leftCos = sideX * cosine;
	sideY = -halfHeight;
	topSin = sideY * sine;
	topCos = sideY * cosine;
	leftSin = sideX * sine;
	sideX = halfWidth + 1;
	rightCos = sideX * cosine;
	rightSin = sideX * sine;
	// NOTE(aalhendi): Retail recomputes horizontal products for the bottom pair of vertices.
	CTR_PSX_KEEP_VALUE_RELAXED(halfWidth);
	sideX = -halfWidth;
	lowerLeftCos = sideX * cosine;
	sideY = halfHeight + 1;
	bottomSin = sideY * sine;
	lowerLeftSin = sideX * sine;
	bottomCos = sideY * cosine;
	sideX = halfWidth + 1;
	lowerRightCos = sideX * cosine;
	lowerRightSin = sideX * sine;
	xy0 = ((posX + (leftCos >> 12) + (topSin >> 12)) & 0xffff) | ((u32)((u32)posY + (topCos >> 12) - (leftSin >> 12)) << 16);
	xy1 = ((posX + (rightCos >> 12) + (topSin >> 12)) & 0xffff) | ((u32)((u32)posY + (topCos >> 12) - (rightSin >> 12)) << 16);
	xy2 = ((posX + (lowerLeftCos >> 12) + (bottomSin >> 12)) & 0xffff) | ((u32)((u32)posY + (bottomCos >> 12) - (lowerLeftSin >> 12)) << 16);
	xy3 = ((posX + (lowerRightCos >> 12) + (bottomSin >> 12)) & 0xffff) | ((u32)((u32)posY + (bottomCos >> 12) - (lowerRightSin >> 12)) << 16);
	CtrGpu_WriteScreenXY(&p->x0, xy0);
	CtrGpu_WriteScreenXY(&p->x1, xy1);
	CtrGpu_WriteScreenXY(&p->x2, xy2);
	CtrGpu_WriteScreenXY(&p->x3, xy3);
	// NOTE(aalhendi): Retain raw products through the XY stores so their shifts use scratch registers.
	p->x0 = (s16)posX + Widescreen_ScaleWidth(p->x0 - (s16)posX);
	p->x1 = (s16)posX + Widescreen_ScaleWidth(p->x1 - (s16)posX);
	p->x2 = (s16)posX + Widescreen_ScaleWidth(p->x2 - (s16)posX);
	p->x3 = (s16)posX + Widescreen_ScaleWidth(p->x3 - (s16)posX);
	CTR_PSX_OBSERVE_VALUE(rightSin);
	{
		register s32 bottomRightSin CTR_PSX_REGISTER("$8") = lowerRightSin;
		CTR_PSX_OBSERVE_VALUE(bottomRightSin);
	}
	CtrGpu_WriteColorCode(&p->r1, ColorCode_GetPacked(&color1));
	CtrGpu_WriteColorCode(&p->r2, ColorCode_GetPacked(&color2));
	CtrGpu_WriteColorCode(&p->r3, ColorCode_GetPacked(&color3));
	p->tag = *ot | DECAL_HUD_GPU_TAG_LENGTH_POLY_GT4;
	*ot = CtrGpu_PrimToOTLink24(p);
	ScreenElement(primMem, p, icon, SCREEN_ARROW, 0);
	primMem->cursor = p + 1;
}
