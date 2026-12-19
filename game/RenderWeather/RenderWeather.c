#include "../RenderLevel/ProjectedEffects.h"
#include "WeatherFrame.h"
#include <platform/native_pgxp.h>

#define RENDER_WEATHER_WRAP_MASK 0x07fe07ffu

struct RenderWeatherScratch
{
	u32 colorTop;
	u32 colorBottom;
	u32 packedCenterXY;
	u32 centerZ;
};

CTR_STATIC_ASSERT(sizeof(struct RenderWeatherScratch) == 0x10);
CTR_STATIC_ASSERT(offsetof(struct RenderWeatherScratch, colorTop) == 0x00);
CTR_STATIC_ASSERT(offsetof(struct RenderWeatherScratch, colorBottom) == 0x04);
CTR_STATIC_ASSERT(offsetof(struct RenderWeatherScratch, packedCenterXY) == 0x08);
CTR_STATIC_ASSERT(offsetof(struct RenderWeatherScratch, centerZ) == 0x0C);

CTR_STATIC_ASSERT(sizeof(LINE_G2) == 0x14);
CTR_STATIC_ASSERT(offsetof(LINE_G2, tag) == 0x00);
CTR_STATIC_ASSERT(offsetof(LINE_G2, r0) == 0x04);
CTR_STATIC_ASSERT(offsetof(LINE_G2, x0) == 0x08);
CTR_STATIC_ASSERT(offsetof(LINE_G2, r1) == 0x0C);
CTR_STATIC_ASSERT(offsetof(LINE_G2, x1) == 0x10);

static u32 RenderWeather_ReadWord(const void *base, int offset)
{
	return CTR_ReadU32LE((const u8 *)base + offset);
}

static struct TrigPair RenderWeather_TrigAngleSinCos(int angle)
{
	u32 packed = RenderWeather_ReadWord(&data.trigApprox[ANG_MODULO_HALF_PI(angle)], 0);
	struct TrigPair pair;

	// NOTE(aalhendi): PSX-backfeed blocker: retail calls
	// TRIG_AngleSinCos_r16r17r18 with angle in s0 and returns sine/cosine in
	// s1/s2. Native C uses an explicit helper; restore the register ABI before
	// PSX backfeed.
	if (IS_ANG_FIRST_OR_THIRD_QUADRANT(angle))
	{
		pair.sin = (s16)packed;
		pair.cos = (s16)(packed >> 16);

		if (IS_ANG_THIRD_OR_FOURTH_QUADRANT(angle))
		{
			pair.sin = -pair.sin;
			pair.cos = -pair.cos;
		}
	}
	else
	{
		pair.sin = (s16)(packed >> 16);
		pair.cos = (s16)packed;

		if (IS_ANG_THIRD_OR_FOURTH_QUADRANT(angle))
		{
			pair.sin = -pair.sin;
		}
		else
		{
			pair.cos = -pair.cos;
		}
	}

	return pair;
}

static u32 RenderWeather_NextRngByte(u32 *state0, u32 *state1)
{
	u32 state1Shifted = *state1 >> 8;
	u32 mixed = *state0 + state1Shifted;

	*state0 = (*state0 >> 8) | (*state1 << 24);
	mixed += *state0 >> 8;
	mixed <<= 24;
	*state1 = state1Shifted | mixed;

	return mixed;
}

static void RenderWeather_NextRng(u32 *state0, u32 *state1, u32 *xy, u32 *z)
{
	u32 xSeed = RenderWeather_NextRngByte(state0, state1);
	u32 ySeed = RenderWeather_NextRngByte(state0, state1);
	u32 zSeed = RenderWeather_NextRngByte(state0, state1);

	*xy = (u32)(((s32)xSeed >> 21) & 0xffff) | (u32)((s32)ySeed >> 5);
	*z = zSeed >> 21;
}

static int RenderWeather_IsVisible(u32 gteFlag, u32 sxy0, u32 sxy1, u32 screenBounds)
{
	u32 overlap;
	u32 bounds;

	if ((s32)(gteFlag << 14) < 0)
	{
		return 0;
	}

	overlap = sxy0 & sxy1;
	bounds = ~((sxy0 - screenBounds) | (sxy1 - screenBounds)) | overlap;
	if ((s32)bounds < 0)
	{
		return 0;
	}

	return (s32)(bounds << 16) >= 0;
}

void RenderWeather(struct PushBuffer *pb, struct PrimMem *primMem, const struct RainFrame *rainBuffer)
{
	u32 *prim = (u32 *)primMem->cursor;
	if (!ProjectedEffects_HasRoom(prim, primMem->guardEnd, sizeof(struct CtrGpuDrawModePacket)))
	{
		return;
	}
	// NOTE(aalhendi): PSX-backfeed blocker: retail saves/restores callee
	// registers in scratchpad 0x00-0x2c. Native C relies on the host ABI; restore
	// the scratchpad register-save prologue/epilogue before PSX backfeed.
	struct RenderWeatherScratch *scratch = CTR_SCRATCHPAD_PTR(struct RenderWeatherScratch, 0x30);
	struct TrigPair trig;
	u32 centerX;
	u32 screenBounds;
	u32 *ot;
	u32 particleCount = rainBuffer->particles;
	u32 cameraXY;
	s32 cameraZ;
	u32 prevCameraXY;
	s32 prevCameraZ;
	u32 cameraDeltaXY;
	u32 cameraCorrectionXY;
	u32 smoothedCameraXY;
	s32 smoothedCameraZ;
	u32 startXY;
	u32 endXY;
	u32 startZ;
	u32 endZ;
	u32 spanXY;
	u32 spanZ;
	u32 fillMode;
	u32 state0;
	u32 state1;
	u32 rngXY;
	u32 rngZ;

	CTC2(0, 5);
	CTC2(0, 6);
	CTC2(0, 7);

	CTC2(RenderWeather_ReadWord(&pb->matrix_ViewProj, 0x00), 0);
	CTC2(RenderWeather_ReadWord(&pb->matrix_ViewProj, 0x04), 1);
	CTC2(RenderWeather_ReadWord(&pb->matrix_ViewProj, 0x08), 2);
	CTC2(RenderWeather_ReadWord(&pb->matrix_ViewProj, 0x0c), 3);
	CTC2(RenderWeather_ReadWord(&pb->matrix_ViewProj, 0x10), 4);
	ProjectedEffects_LoadRotation(pb);

	trig = RenderWeather_TrigAngleSinCos(pb->rot.y);
	centerX = (u32)((trig.sin >> 2) + 0x400);
	scratch->packedCenterXY = 0x04000000u | centerX;
	scratch->centerZ = (u32)((trig.cos >> 2) + 0x400);

	screenBounds = RenderWeather_ReadWord(pb, 0x20);
	ot = &pb->ptrOT[rainBuffer->offsetOT];

	CTC2((u32)(s32)pb->rect.w << 15, 24);
	CTC2((u32)(s32)pb->rect.h << 15, 25);
	CTC2((u32)pb->distanceToScreen_PREV, 26);

	cameraXY = CTR_PackS16Pair(pb->pos.x, pb->pos.y) & RENDER_WEATHER_XY_MASK;
	cameraZ = pb->pos.z;
	prevCameraXY = CTR_PackS16Pair(rainBuffer->previousCamera.x, rainBuffer->previousCamera.y);
	prevCameraZ = rainBuffer->previousCamera.z;

	cameraDeltaXY = cameraXY - prevCameraXY;
	cameraCorrectionXY = ((u32)CTR_MipsSra((s32)cameraDeltaXY, 20) << 17) | ((u32)CTR_MipsSra((s32)(cameraDeltaXY << 16), 19) & 0xffffu);
	smoothedCameraXY = (cameraXY - cameraCorrectionXY) & RENDER_WEATHER_XY_MASK;
	smoothedCameraZ = cameraZ - ((cameraZ - prevCameraZ) >> 3);

	startXY = ((rainBuffer->startXY - smoothedCameraXY) & RENDER_WEATHER_XY_MASK) + centerX;
	startXY &= RENDER_WEATHER_XY_MASK;
	endXY = ((rainBuffer->endXY - cameraXY) & RENDER_WEATHER_XY_MASK) + centerX;
	endXY &= RENDER_WEATHER_XY_MASK;
	startZ = (rainBuffer->startZ - (u32)smoothedCameraZ) + scratch->centerZ;
	endZ = (rainBuffer->endZ - (u32)cameraZ) + scratch->centerZ;
	spanXY = endXY - startXY;
	spanZ = (u32)(endZ - startZ);

	scratch->colorTop = rainBuffer->colorRGBA_top | 0x52000000u;
	scratch->colorBottom = rainBuffer->colorRGBA_bottom;
	fillMode = rainBuffer->fillMode;

	state0 = 0x30125400;
	state1 = 0x493583fe;
	RenderWeather_NextRng(&state0, &state1, &rngXY, &rngZ);

	while (particleCount != 0)
	{
		u32 xy0;
		u32 xy1;
		u32 z0;
		u32 z1;

		particleCount--;

		xy0 = ((rngXY + startXY) & RENDER_WEATHER_WRAP_MASK) - scratch->packedCenterXY;
		xy1 = ((rngXY + endXY) & RENDER_WEATHER_WRAP_MASK) - scratch->packedCenterXY;

		if ((u32)(xy1 - xy0) == spanXY)
		{
			xy0 &= RENDER_WEATHER_XY_MASK;
			xy1 &= RENDER_WEATHER_XY_MASK;

			MTC2(xy0, 0);
			MTC2(xy1, 2);
			MTC2(xy1, 4);

			z0 = ((rngZ + (u32)startZ) & 0x7ff);
			z1 = ((rngZ + (u32)endZ) & 0x7ff);
			if ((u32)(z1 - z0) == spanZ)
			{
				u32 sxy0;
				u32 sxy1;
				u32 gteFlag;

				z0 -= scratch->centerZ;
				z1 -= scratch->centerZ;

				MTC2(z0, 1);
				MTC2(z1, 3);
				MTC2(z1, 5);

				gte_rtpt_b();
				RenderWeather_NextRng(&state0, &state1, &rngXY, &rngZ);

				sxy0 = MFC2(12);
				gteFlag = CFC2(31);
				sxy1 = MFC2(13);

				if (RenderWeather_IsVisible(gteFlag, sxy0, sxy1, screenBounds))
				{
					const size_t bytes = g_config.renderer == RENDERER_NATIVE ? sizeof(struct NativeEffectLine) : sizeof(LINE_G2);
					if (ProjectedEffects_HasRoom(prim, primMem->guardEnd, bytes + sizeof(struct CtrGpuDrawModePacket)))
					{
						ProjectedEffects_Rain(&prim, ot, scratch->colorTop, scratch->colorBottom, sxy0, sxy1);
					}
				}

				continue;
			}
		}

		RenderWeather_NextRng(&state0, &state1, &rngXY, &rngZ);
	}

	struct CtrGpuDrawModePacket *drawMode = (struct CtrGpuDrawModePacket *)prim;
	drawMode->drawMode = fillMode;
	drawMode->terminator = 0;
	CtrGpu_LinkPacket24(ot, &drawMode->tag, drawMode, 0x02000000);
	prim = (u32 *)(drawMode + 1);

	primMem->cursor = prim;
}
