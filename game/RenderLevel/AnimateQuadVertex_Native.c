struct AnimateQuadTrig
{
	s32 sin;
	s32 cos;
};

static struct AnimateQuadTrig AnimateQuad_GetTrig(u32 angle)
{
	struct AnimateQuadTrig trig;
	TRIG_AngleSinCos_r19r17r18(angle, &trig.sin, &trig.cos);
	return trig;
}

void AnimateQuadVertex(s32 timer, struct SCVert *scVert, u32 *visBits)
{
	u32 bits = *visBits;
	struct LevVertex *levVert;
	u32 offsetPosZw, offsetPosXy, originalY, animatedXy, animatedZw, color;
	s32 flags;
	struct AnimateQuadTrig trig;

	*visBits = bits >> 1;
	if ((bits & 1) == 0)
		return;
	levVert = scVert->v;
	offsetPosZw = (u32)scVert->offset_pos_zw;
	flags = (s32)offsetPosZw >> 16;
	trig = AnimateQuad_GetTrig((u32)(flags & 0x3fff) + (u32)timer);
	if (flags < 0)
	{
		offsetPosXy = (u32)scVert->offset_pos_xy;
		originalY = (offsetPosXy >> 16) << 16;
		animatedXy = offsetPosXy + (u32)(trig.sin >> 7);
		animatedZw = offsetPosZw + (u32)(trig.cos >> 7);
		CTR_WriteU32LE(&levVert->pos, animatedXy | originalY);
		levVert->pos.z = (s16)animatedZw;
	}
	if ((flags & 0x4000) != 0)
	{
		MTC2((u32)((trig.sin + 0x1000) >> 2), 8);
		MTC2((u32)scVert->offset_color_rgba, 6);
		gte_dpcs();
		color = MFC2(22);
		CTR_WriteU32LE(&levVert->color_hi[0], color);
		CTR_WriteU32LE(&levVert->color_lo[0], color);
	}
}
