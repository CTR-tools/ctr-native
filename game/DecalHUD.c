#include "RenderBucket/ScreenElements.h"
#include <common.h>
#include <widescreen.h>
#include "DecalGlobal.h"
#include "RenderBucket/ScreenImage.h"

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

static void DecalHUD_EmitImage(struct Icon *icon, struct PrimMem *memory, u32 *ot, const Point *points,
                               const Color *colors, u8 transparency, enum ScreenPart kind)
{
	void *start = memory->cursor;
	const u32 uv0 = CTR_ReadU32LE(&icon->texLayout.u0);
	const u16 page = ScreenImage_Page(icon, transparency);
	const u32 uv1 = CTR_ReadU16LE(&icon->texLayout.u1) | ((u32)page << 16);
	if (g_config.renderer == RENDERER_NATIVE)
	{
		struct NativeScreenImage *image = ScreenImage_Init(start, icon, points, page, transparency != 0,
		                                                    colors ? NATIVE_SCREEN_TINTED : NATIVE_SCREEN_IMAGE);
		if (colors)
		{
			struct NativeScreenTinted *tinted = start;
			memcpy(tinted->colors, colors, sizeof(tinted->colors));
			memory->cursor = tinted + 1;
		}
		else
		{
			memory->cursor = image + 1;
		}
		CTR_GPU_WriteTagWord(start, NativeCommand_Header(colors ? NATIVE_SCREEN_TINTED_WORDS : NATIVE_SCREEN_IMAGE_WORDS));
	}
	else if (colors)
	{
		POLY_GT4 *p = start;
		u8 *rgb[] = {&p->r0, &p->r1, &p->r2, &p->r3};
		VERTTYPE *xy[] = {&p->x0, &p->x1, &p->x2, &p->x3};
		for (int i = 0; i < 4; i++)
		{
			CtrGpu_WriteColorCode(rgb[i], ColorCode_GetPacked(&colors[i]));
			CtrGpu_WritePackedXY(xy[i], CTR_PackS16Pair(points[i].x, points[i].y));
		}
		p->code = transparency ? 0x3e : 0x3c;
		CtrGpu_WritePackedUVWord(&p->u0, uv0);
		CtrGpu_WritePackedUVWord(&p->u1, uv1);
		CtrGpu_WritePackedUV(&p->u2, CTR_ReadU16LE(&icon->texLayout.u2));
		CtrGpu_WritePackedUV(&p->u3, CTR_ReadU16LE(&icon->texLayout.u3));
		setlen(p, 12);
		memory->cursor = p + 1;
	}
	else
	{
		POLY_FT4 *p = start;
		setPolyFT4(p);
		p->code = transparency ? 0x2f : 0x2d;
		CtrGpu_WritePackedUVWord(&p->u0, uv0);
		CtrGpu_WritePackedUVWord(&p->u1, uv1);
		CtrGpu_WritePackedUV(&p->u2, CTR_ReadU16LE(&icon->texLayout.u2));
		CtrGpu_WritePackedUV(&p->u3, CTR_ReadU16LE(&icon->texLayout.u3));
		VERTTYPE *xy[] = {&p->x0, &p->x1, &p->x2, &p->x3};
		for (int i = 0; i < 4; i++)
		{
			CtrGpu_WritePackedXY(xy[i], CTR_PackS16Pair(points[i].x, points[i].y));
		}
		memory->cursor = p + 1;
	}
	AddPrim(ot, start);
	ScreenElement(memory, start, icon, kind, 0);
}

static Point DecalHUD_Point(u32 packed)
{
	return (Point){(s16)packed, (s16)(packed >> 16)};
}

static void DecalHUD_IconQuad(struct Icon *icon, s32 x, s32 y, struct PrimMem *memory, u32 *ot, const Color *colors,
                              u8 transparency, s16 scale, int rotation, enum ScreenPart kind)
{
	u32 texture;
	if (!DecalHUD_BeginIcon(icon, memory, ot, colors ? sizeof(POLY_GT4) : sizeof(POLY_FT4), &texture))
	{
		return;
	}
	const int sourceWidth = icon->texLayout.u1 - icon->texLayout.u0;
	const int width = (sourceWidth * scale) >> 12;
	const int height = ((icon->texLayout.v2 - icon->texLayout.v0) * scale) >> 12;
	// Preserve the original carry into Y on negative or overflowing X.
	const u32 left = colors ? (u16)x : (u32)x;
	const u32 right = left + ((rotation & 1) ? height : width);
	const u32 top = (u32)y << 16;
	const u32 bottom = top + ((u32)((rotation & 1) ? width : height) << 16);
	Point corners[] = {DecalHUD_Point(left | top), DecalHUD_Point(right | top),
	                   DecalHUD_Point(left | bottom), DecalHUD_Point(right | bottom)};
	if (colors)
	{
		Widescreen_CompressEdges(&corners[0].x, &corners[1].x, sourceWidth, scale);
	}
	else
	{
		const int shift = Widescreen_CenteredEdgeShift(corners[1].x - corners[0].x);
		corners[0].x += shift;
		corners[1].x -= shift;
	}
	corners[2].x = corners[0].x;
	corners[3].x = corners[1].x;
	Point points[4];
	ScreenImage_Rotate(points, corners, rotation);
	DecalHUD_EmitImage(icon, memory, ot, points, colors, transparency, kind);
	DecalHUD_EndIcon(icon, texture, memory, ot);
}

void DecalHUD_DrawPolyFT4(struct Icon *icon, s32 posX, s32 posY, struct PrimMem *primMem, u32 *ot, u8 transparency, s16 scale)
{
	DecalHUD_IconQuad(icon, posX, posY, primMem, ot, NULL, transparency, scale, 0, SCREEN_ICON);
}

void DecalHUD_DrawWeapon(struct Icon *icon, s32 posX, s32 posY, struct PrimMem *primMem, u32 *ot, u8 transparency, s16 scale, s16 rot)
{
	DecalHUD_IconQuad(icon, posX, posY, primMem, ot, NULL, transparency, scale, rot, SCREEN_WEAPON);
}

void DecalHUD_DrawPolyGT4(struct Icon *icon, s32 posX, s32 posY, struct PrimMem *primMem, u32 *ot, Color color0, Color color1, Color color2, Color color3,
                          u8 transparency, s16 scale)
{
	DecalHUD_IconQuad(icon, posX, posY, primMem, ot, (Color[]){color0, color1, color2, color3}, transparency, scale, 0, SCREEN_SHADED_ICON);
}

void DecalHUD_Arrow2D(struct Icon *icon, s32 posX, s32 posY, struct PrimMem *primMem, u32 *ot, Color color0, Color color1, Color color2, Color color3,
                      u8 transparency, s16 scale, u16 rot)
{
	if (!icon)
	{
		return;
	}
	const int width = ((icon->texLayout.u1 - icon->texLayout.u0) * scale) >> 12;
	const int height = ((icon->texLayout.v2 - icon->texLayout.v0) * scale) >> 12;
	s32 halfWidth, halfHeight;
	s32 cosine;
	register s32 sine CTR_PSX_REGISTER("$8");
	s32 sideX;
	s32 sideY;
	s32 leftCos, leftSin, rightCos, topCos, topSin;
	register s32 rightSin CTR_PSX_REGISTER("$24");
	s32 lowerLeftCos, lowerLeftSin, lowerRightCos, lowerRightSin, bottomCos, bottomSin;
	u32 xy0, xy1, xy2, xy3;
	posX &= 0xffff;
	const struct TrigTable *table = data.trigApprox;
	halfHeight = height >> 1;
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
		{
			cosine = -cosine;
		}
		else
		{
			sine = -sine;
		}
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
	Point points[] = {DecalHUD_Point(xy0), DecalHUD_Point(xy1), DecalHUD_Point(xy2), DecalHUD_Point(xy3)};
	for (int i = 0; i < 4; i++)
	{
		points[i].x = (s16)posX + Widescreen_ScaleWidth(points[i].x - (s16)posX);
	}
	DecalHUD_EmitImage(icon, primMem, ot, points, (Color[]){color0, color1, color2, color3}, transparency, SCREEN_ARROW);
}
