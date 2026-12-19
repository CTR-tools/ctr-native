#include "../RenderBucket/ScreenPanel.h"
#include "../RenderBucket/ScreenElements.h"
#include <common.h>
#include <widescreen.h>

static void UI_Speedometer_ScaleNeedle(Point *needle, int centerX)
{
	for (int i = 0; i < 3; i++)
	{
		needle[i].x = centerX + Widescreen_ScaleWidth(needle[i].x - centerX);
	}
}

void UI_DrawSpeedNeedle(s16 posX, s16 posY, struct Driver *driver)
{
	int minScale = 0;
	int maxScale = CTR_MipsSra(CTR_MipsAddLo(driver->const_AccelSpeed_ClassStat, driver->const_SacredFireSpeed), 8);
	int speed = driver->speedometerNeedleValue;
	int minAngle, maxAngle;
	int accelSpeedInt = FP8_INT(driver->const_AccelSpeed_ClassStat);
	if (driver->const_AccelSpeed_ClassStat < speed)
	{
		maxAngle = ANG(157.5);
		minAngle = ANG(213.75);
		minScale = (accelSpeedInt * 108000) / 64000;
	}
	else
	{
		maxAngle = ANG(213.75);
		minAngle = ANG(305.20);
		maxScale = accelSpeedInt;
	}

	int speedScale = (FP8_INT(speed) * 108000) / 64000;
	maxScale = (maxScale * 108000) / 64000;
	int angle1 = VehCalc_MapToRange(speedScale, minScale, maxScale, minAngle, maxAngle);
	int angle2 = angle1 + ANG(90);

	int cos[2] = {MATH_Cos(angle1), MATH_Cos(angle2)};
	int sin[2] = {MATH_Sin(angle1), MATH_Sin(angle2)};

	PolyG3 *p;
	GetPrimMem(p);
	if (p == nullptr)
	{
		return;
	}

	Point needle[3];
	/* Needle is distorted in the y axis by a factor of 0.625 */
	const int needleHeight = 60;
	const int needleWidth = 6;
	const int needleCenterX = 65;
	const int needleCenterY = 41;

	int yLen = FP_INT(cos[1] * (needleWidth + 2)) * FP8(1.25);
	if (yLen < 0)
	{
		yLen += FP8(2) - 1;
	}
	yLen = CTR_MipsSra(yLen, 9);
	needle[2].x = posX + (FP_INT(sin[1] * needleWidth) + needleCenterX);
	needle[2].y = posY + (yLen + needleCenterY);

	yLen = FP_INT(cos[0] * needleWidth) * FP8(1.25);
	if (yLen < 0)
	{
		yLen += FP8(2) - 1;
	}
	yLen = CTR_MipsSra(yLen, 9);
	needle[1].x = posX - (FP_INT(sin[0] * needleWidth) - needleCenterX);
	needle[1].y = posY - (yLen - needleCenterY);

	yLen = FP_INT(cos[0] * needleHeight) * FP8(1.25);
	if (yLen < 0)
	{
		yLen += FP8(2) - 1;
	}
	yLen = CTR_MipsSra(yLen, 9);
	needle[0].x = posX + (FP_INT(sin[0] * needleHeight) + needleCenterX);
	needle[0].y = posY + (yLen + needleCenterY);

	UI_Speedometer_ScaleNeedle(needle, posX + needleCenterX);
	ScreenPanel_Triangle(p, needle, (u32[]){0x005b5b, 0x012b32, 0x00bbff}, NATIVE_SCREEN_TRIANGLE);
	ScreenElement(&sdata->gGT->backBuffer->primMem, p, driver, SCREEN_NEEDLE, 0);
	AddPrimitive(p, sdata->gGT->pushBuffer_UI.ptrOT);
	GetPrimMem(p);
	if (p == nullptr)
	{
		return;
	}

	yLen = FP_INT(cos[1] * (needleWidth + 2)) * FP8(1.25);
	if (yLen < 0)
	{
		yLen += FP8(2) - 1;
	}
	yLen = CTR_MipsSra(yLen, 9);
	needle[2].x = posX - (FP_INT(sin[1] * needleWidth) - needleCenterX);
	needle[2].y = posY - (yLen - needleCenterY);

	yLen = FP_INT(cos[0] * needleWidth) * FP8(1.25);
	if (yLen < 0)
	{
		yLen += FP8(2) - 1;
	}
	yLen = CTR_MipsSra(yLen, 9);
	needle[1].x = posX - (FP_INT(sin[0] * needleWidth) - needleCenterX);
	needle[1].y = posY - (yLen - needleCenterY);

	yLen = FP_INT(cos[0] * needleHeight) * FP8(1.25);
	if (yLen < 0)
	{
		yLen += FP8(2) - 1;
	}
	yLen = CTR_MipsSra(yLen, 9);
	needle[0].x = posX + (FP_INT(sin[0] * needleHeight) + needleCenterX);
	needle[0].y = posY + (yLen + needleCenterY);

	UI_Speedometer_ScaleNeedle(needle, posX + needleCenterX);
	ScreenPanel_Triangle(p, needle, (u32[]){0xffffff, 0x00699c, 0x00ffff}, NATIVE_SCREEN_TRIANGLE);
	ScreenElement(&sdata->gGT->backBuffer->primMem, p, driver, SCREEN_NEEDLE, 1);
	AddPrimitive(p, sdata->gGT->pushBuffer_UI.ptrOT);
}

const Color DrawSpeedBG_Colors[7] = {
    [0] = {.r = 0x00, .g = 0xb5, .b = 0x00}, [1] = {.r = 0x00, .g = 0xb5, .b = 0x00}, [2] = {.r = 0x00, .g = 0xb5, .b = 0x00},
    [3] = {.r = 0xff, .g = 0xd1, .b = 0x00}, [4] = {.r = 0xdb, .g = 0x00, .b = 0x00}, [5] = {.r = 0xdb, .g = 0x00, .b = 0x00},
    [6] = {.r = 0xdb, .g = 0x00, .b = 0x00},
};

void UI_DrawSpeedBG(void)
{
	Point *vertexes = (Point *)&data.speedometerBG_vertData[0];
	Point *vertexesExtLine = (Point *)&data.speedometerBG_vertData[1];
	int pointCount = sizeof(data.speedometerBG_vertData) / (sizeof(Point) * 2);
	const s16 xOffset = 480;
	const s16 yOffset = 190;

	/* Draw the horizontal lines - they're a bit wider than the speedometer width */
	for (int i = 0; i < pointCount; i += 2)
	{
		Point pt[2];
		pt[0] = MakePoint(Widescreen_ScaleWidth(vertexesExtLine[i].x) + xOffset, vertexesExtLine[i].y + yOffset);
		pt[1] = MakePoint(Widescreen_ScaleWidth(vertexesExtLine[i + 1].x) + xOffset, vertexesExtLine[i + 1].y + yOffset);
		CTR_Box_DrawWirePrims(pt[0].x, pt[0].y, pt[1].x, pt[1].y, 0xff, 0xff, 0xff, sdata->gGT->pushBuffer_UI.ptrOT, &sdata->gGT->backBuffer->primMem);
		CTR_Box_DrawWirePrims(pt[0].x + 1, pt[0].y + 1, pt[1].x + 1, pt[1].y + 1, 0, 0, 0, sdata->gGT->pushBuffer_UI.ptrOT, &sdata->gGT->backBuffer->primMem);
	}

	/* Draw the vertical lines and colors */
	int colorIndex = 0;
	for (int i = 0; i < pointCount - 2; i += 2)
	{
		Point pt[4];
		for (int j = 0; j < 4; j++)
		{
			pt[j] = MakePoint(Widescreen_ScaleWidth(vertexes[i + j].x) + xOffset, vertexes[i + j].y + yOffset);
		}
		CTR_Box_DrawWirePrims(pt[0].x, pt[0].y, pt[2].x, pt[2].y, 0xff, 0xff, 0xff, sdata->gGT->pushBuffer_UI.ptrOT, &sdata->gGT->backBuffer->primMem);
		CTR_Box_DrawWirePrims(pt[1].x, pt[1].y, pt[3].x, pt[3].y, 0xff, 0xff, 0xff, sdata->gGT->pushBuffer_UI.ptrOT, &sdata->gGT->backBuffer->primMem);
		CTR_Box_DrawWirePrims(pt[0].x + 1, pt[0].y + 1, pt[2].x + 1, pt[2].y + 1, 0, 0, 0, sdata->gGT->pushBuffer_UI.ptrOT, &sdata->gGT->backBuffer->primMem);
		CTR_Box_DrawWirePrims(pt[1].x + 1, pt[1].y + 1, pt[3].x + 1, pt[3].y + 1, 0, 0, 0, sdata->gGT->pushBuffer_UI.ptrOT, &sdata->gGT->backBuffer->primMem);

		PolyG4 *p;
		GetPrimMem(p);
		if (p == nullptr)
		{
			return;
		}

		const u32 bottom = ColorCode_GetPacked(&DrawSpeedBG_Colors[colorIndex]);
		const u32 top = ColorCode_GetPacked(&DrawSpeedBG_Colors[colorIndex + 1]);
		++colorIndex;
		ScreenPanel_Write(p, pt, (u32[]){bottom, bottom, top, top});
		ScreenElement(&sdata->gGT->backBuffer->primMem, p, NULL, SCREEN_DIAL, i);
		AddPrimitive(p, sdata->gGT->pushBuffer_UI.ptrOT);
	}

	typedef struct TPage_PolyG3
	{
		TPage t;
		PolyG3 p;
	} TPage_PolyG3;

	/* Draw transparent background */
	s16 p2x = Widescreen_ScaleWidth(vertexes[pointCount - 1].x) + xOffset;
	s16 p2y = vertexes[1].y + yOffset;
	for (int i = 0; i < pointCount - 2; i += 2)
	{
		TPage_PolyG3 *p;
		GetPrimMem(p);
		if (p == nullptr)
		{
			return;
		}

		if (g_config.renderer == RENDERER_NATIVE)
		{
			const Point edge[] = {{Widescreen_ScaleWidth(vertexes[i + 1].x) + xOffset, vertexes[i + 1].y + yOffset},
			                      {Widescreen_ScaleWidth(vertexes[i + 3].x) + xOffset, vertexes[i + 3].y + yOffset}, {p2x, p2y}};
			ScreenPanel_Triangle(p, edge, (u32[]){0, 0, 0}, NATIVE_SCREEN_DIAL);
			ScreenElement(&sdata->gGT->backBuffer->primMem, p, NULL, SCREEN_DIAL_EDGE, i);
			AddPrimitive(p, sdata->gGT->pushBuffer_UI.ptrOT);
			continue;
		}
		p->t.texpage = (Texpage){.bits = {.code = 0xE1, .dither = 1, .y_VRAM_EXP = 1}};
		p->p.tag.self = 0;

		Color color = MakeColor(0, 0, 0);
		const PrimCode primCode = {.kind.poly = {.renderCode = RenderCode_Polygon, .gouraud = 1, .semiTransparency = 1}};

		for (int j = 0; j < 3; j++)
		{
			p->p.v[j].color = color;
		}
		p->p.gPolyCode = primCode;

		p->p.v[0].pos.x = Widescreen_ScaleWidth(vertexes[i + 1].x) + xOffset;
		p->p.v[0].pos.y = vertexes[i + 1].y + yOffset;
		p->p.v[1].pos.x = Widescreen_ScaleWidth(vertexes[i + 3].x) + xOffset;
		p->p.v[1].pos.y = vertexes[i + 3].y + yOffset;
		p->p.v[2].pos.x = p2x;
		p->p.v[2].pos.y = p2y;

		// Keep PsyCross display-area drawing enabled.
		((TPage *)p)->texpage.bits.drawDisplayArea = 1;

		ScreenElement(&sdata->gGT->backBuffer->primMem, p, NULL, SCREEN_DIAL_EDGE, i);
		AddPrimitive(p, sdata->gGT->pushBuffer_UI.ptrOT);
	}
}
