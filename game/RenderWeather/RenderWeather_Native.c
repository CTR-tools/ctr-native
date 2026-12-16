
#define RENDER_WEATHER_XY_MASK   0xfffeffffu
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

static struct TrigPair RenderWeather_TrigAngleSinCos(int angle)
{
	struct TrigPair pair;

	TRIG_AngleSinCos_r16r17r18(angle, &pair.sin, &pair.cos);
	return pair;
}

static void RenderWeather_NextRng(u32 *state0, u32 *state1, u32 *xy, u32 *z)
{
	u32 xSeed = CTR_NextEffectRngByte(state0, state1);
	u32 ySeed = CTR_NextEffectRngByte(state0, state1);
	u32 zSeed = CTR_NextEffectRngByte(state0, state1);

	*xy = (u32)(((s32)xSeed >> 21) & 0xffff) | (u32)((s32)ySeed >> 5);
	*z = zSeed >> 21;
}

void RenderWeather(struct PushBuffer *pb, struct PrimMem *primMem, struct RainBuffer *rainBuffer, u8 numPlyr, int gameMode1)
{
	u32 *prim = (u32 *)primMem->cursor;
	u32 *rainWords = (u32 *)(void *)rainBuffer;
	// NOTE(aalhendi): Default scratchpad 0x00..0x2f holds saved MIPS registers.
	// Native C relies on its host ABI and owns only the shared weather fields.
	struct RenderWeatherScratch *scratch = CTR_SCRATCHPAD_PTR(struct RenderWeatherScratch, 0x30);
	struct TrigPair trig;
	u32 centerX;
	u32 screenBounds;
	u32 *ot;
	s32 currentParticles;
	u32 particleCount;
	u32 scrollXY;
	u32 scrollZ;
	u32 velocityXY;
	u32 velocityZ;
	u32 scrollXYEnd;
	u32 scrollZEnd;
	u32 scrollXYStart;
	u32 scrollZStart;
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

	(void)numPlyr;

	CTC2(0, 5);
	CTC2(0, 6);
	CTC2(0, 7);

	CTC2(CTR_ReadU32At(&pb->matrix_ViewProj, 0x00), 0);
	CTC2(CTR_ReadU32At(&pb->matrix_ViewProj, 0x04), 1);
	CTC2(CTR_ReadU32At(&pb->matrix_ViewProj, 0x08), 2);
	CTC2(CTR_ReadU32At(&pb->matrix_ViewProj, 0x0c), 3);
	CTC2(CTR_ReadU32At(&pb->matrix_ViewProj, 0x10), 4);

	trig = RenderWeather_TrigAngleSinCos(pb->rot.y);
	centerX = (u32)((trig.sin >> 2) + 0x400);
	scratch->packedCenterXY = 0x04000000u | centerX;
	scratch->centerZ = (u32)((trig.cos >> 2) + 0x400);

	screenBounds = CTR_ReadU32At(pb, 0x20);
	ot = &pb->ptrOT[rainBuffer->offsetOT];

	CTC2((u32)(s32)pb->rect.w << 15, 24);
	CTC2((u32)(s32)pb->rect.h << 15, 25);
	CTC2((u32)pb->distanceToScreen_PREV, 26);

	currentParticles = rainBuffer->numParticles_curr;
	if (gameMode1 == 0)
	{
		s32 maxParticles = (u16)rainBuffer->numParticles_max;
		s32 vanishRate = (u16)rainBuffer->vanishRate;
		s32 diff = maxParticles - currentParticles;

		if (maxParticles != currentParticles)
		{
			if (diff < 0)
			{
				currentParticles -= vanishRate;
				if (diff + vanishRate > 0)
				{
					currentParticles = maxParticles;
				}
			}
			else
			{
				currentParticles += vanishRate;
				if (diff - vanishRate < 0)
				{
					currentParticles = maxParticles;
				}
			}

			rainBuffer->numParticles_curr = currentParticles;
		}
	}

	particleCount = (u32)currentParticles;

	scrollXY = rainWords[2];
	scrollZ = rainWords[3];
	velocityXY = rainWords[4] & RENDER_WEATHER_XY_MASK;
	velocityZ = rainWords[5];

	scrollXYEnd = (scrollXY + velocityXY) & RENDER_WEATHER_XY_MASK;
	// NOTE(aalhendi): Scroll and endpoint Z use retail ADDU/SUBU wrapping,
	// including inputs whose signed sum exceeds the native s32 range.
	scrollZEnd = scrollZ + velocityZ;
	if (gameMode1 == 0)
	{
		rainWords[2] = scrollXYEnd;
		rainWords[3] = (u32)scrollZEnd;
	}

	scrollXYStart = (scrollXY + ((u32)((s32)velocityXY >> 1) & RENDER_WEATHER_XY_MASK)) & RENDER_WEATHER_XY_MASK;
	scrollZStart = scrollZ + (u32)CTR_MipsSra((s32)velocityZ, 1);

	cameraXY = CTR_ReadU32At(pb, 0x00) & RENDER_WEATHER_XY_MASK;
	cameraZ = pb->pos.z;
	prevCameraXY = rainWords[6];
	prevCameraZ = *(s16 *)(void *)((char *)rainBuffer + 0x1c);
	if (gameMode1 == 0)
	{
		rainWords[6] = cameraXY;
		*(s16 *)(void *)((char *)rainBuffer + 0x1c) = pb->pos.z;
	}

	cameraDeltaXY = cameraXY - prevCameraXY;
	// NOTE(aalhendi): Retail SRA/SLL wraps the packed negative camera delta;
	// shifting a negative C value left is undefined on the native target.
	cameraCorrectionXY = ((u32)CTR_MipsSra((s32)cameraDeltaXY, 20) << 17) | ((u32)CTR_MipsSra((s32)(cameraDeltaXY << 16), 19) & 0xffffu);
	smoothedCameraXY = (cameraXY - cameraCorrectionXY) & RENDER_WEATHER_XY_MASK;
	smoothedCameraZ = cameraZ - ((cameraZ - prevCameraZ) >> 3);

	startXY = ((scrollXYStart - smoothedCameraXY) & RENDER_WEATHER_XY_MASK) + centerX;
	startXY &= RENDER_WEATHER_XY_MASK;
	endXY = ((scrollXYEnd - cameraXY) & RENDER_WEATHER_XY_MASK) + centerX;
	endXY &= RENDER_WEATHER_XY_MASK;
	startZ = (scrollZStart - (u32)smoothedCameraZ) + scratch->centerZ;
	endZ = (scrollZEnd - (u32)cameraZ) + scratch->centerZ;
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

				if (RenderWeather_IsSegmentVisible(gteFlag, sxy0, sxy1, screenBounds))
				{
					LINE_G2 *line = (LINE_G2 *)prim;

					CtrGpu_WriteColorCode(&line->r0, scratch->colorTop);
					CtrGpu_WritePackedXY(&line->x0, sxy0);
					CtrGpu_WriteColorCode(&line->r1, scratch->colorBottom);
					CtrGpu_WritePackedXY(&line->x1, sxy1);
					CtrGpu_LinkPacketFullOTTag(ot, &line->tag, line, 0x04000000);
					prim = (u32 *)(line + 1);
				}

				continue;
			}
		}

		RenderWeather_NextRng(&state0, &state1, &rngXY, &rngZ);
	}

	struct CtrGpuDrawModePacket *drawMode = (struct CtrGpuDrawModePacket *)prim;
	drawMode->drawMode = fillMode;
	drawMode->terminator = 0;
	CtrGpu_LinkPacketFullOTTag(ot, &drawMode->tag, drawMode, 0x02000000);
	prim = (u32 *)(drawMode + 1);

	primMem->cursor = prim;
}
