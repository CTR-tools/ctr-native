static void RenderBucket_DrawFunc_Split(struct RenderBucketDrawContext *ctx)
{
	u32 *pCmd = (u32 *)ctx->idpp->ptrCommandList;

	// NOTE(aalhendi): Split strips use the shared water-clipping family.
	pCmd++;

	while (*pCmd != 0xffffffff)
	{
		u32 command = *pCmd++;
		u16 flags = (command >> 24) & 0xff;
		u16 stackIndex = (command >> 16) & 0xff;
		int startsNewStrip;
		int useRtps;
		int reuseFirstVertex;
		u32 drawCommand;
		int color;
		struct RenderBucketUncompressResult decoded;

		if ((command >> 16) == 0)
		{
			RenderBucket_ApplyColorOnlyCommand(ctx, command);
			continue;
		}

		decoded = RenderBucket_DispatchUncompressAnimationFrame(ctx, command, stackIndex);
		color = decoded.color;
		if ((flags & 4) == 0)
		{
			ctx->vertexIndex++;
		}

		ctx->tempCoords[0] = ctx->tempCoords[1];
		ctx->tempCoords[1] = ctx->tempCoords[2];
		ctx->tempCoords[2] = ctx->tempCoords[3];
		ctx->tempCoords[3] = ctx->stack[stackIndex];
		ctx->tempPacked[0] = ctx->tempPacked[1];
		ctx->tempPacked[1] = ctx->tempPacked[2];
		ctx->tempPacked[2] = ctx->tempPacked[3];
		ctx->tempPacked[3] = decoded.packed;
		ctx->tempSplit[0] = ctx->tempSplit[1];
		ctx->tempSplit[1] = ctx->tempSplit[2];
		ctx->tempSplit[2] = ctx->tempSplit[3];
		RenderBucket_InitWaterSplitVertex(ctx, 3, ctx->tempPacked[3].xy, ctx->tempPacked[3].z, color);

		ctx->tempColor[0] = ctx->tempColor[1];
		ctx->tempColor[1] = ctx->tempColor[2];
		ctx->tempColor[2] = ctx->tempColor[3];
		ctx->tempColor[3] = color;

		startsNewStrip = (flags & 0x80) != 0;
		if ((startsNewStrip != 0) || (ctx->stripLength == 0))
		{
			ctx->primCommand = command;
			CTR_WriteU32LE((u8 *)RenderBucket_Scratch() + 0x10c, command);
		}

		if (startsNewStrip != 0)
		{
			ctx->stripLength = 0;
		}

		useRtps = ctx->stripLength > 2;
		reuseFirstVertex = (useRtps != 0) && ((flags & 0x40) != 0);

		if (reuseFirstVertex != 0)
		{
			ctx->tempCoords[1] = ctx->tempCoords[0];
			ctx->tempPacked[1] = ctx->tempPacked[0];
			ctx->tempSplit[1] = ctx->tempSplit[0];
			ctx->tempColor[1] = ctx->tempColor[0];
		}

		{
			u8 *raw = (u8 *)RenderBucket_Scratch();
			int offset = ctx->stripLength < 2 ? 0x90 + ctx->stripLength * 0x18 : 0xc0;
			u16 distance = (u16)((s16)CTR_ReadU32LE(raw + 0x44) - (s16)(decoded.packed.xy >> 16));
			if (useRtps != 0)
			{
				if (reuseFirstVertex == 0)
				{
					CTR_WriteU32LE(raw + 0x90, CTR_ReadU32LE(raw + 0xa8));
					CTR_WriteU32LE(raw + 0x94, CTR_ReadU32LE(raw + 0xac));
					memcpy(raw + 0x9e, raw + 0xb6, 2);
				}
				CTR_WriteU32LE(raw + 0xa8, CTR_ReadU32LE(raw + 0xc0));
				CTR_WriteU32LE(raw + 0xac, CTR_ReadU32LE(raw + 0xc4));
				memcpy(raw + 0xb6, raw + 0xce, 2);
			}
			CTR_WriteU32LE(raw + offset, decoded.packed.xy);
			CTR_WriteU32LE(raw + offset + 4, decoded.packed.z);
			memcpy(raw + offset + 14, &distance, sizeof(distance));
		}

		if (ctx->stripLength < 2)
		{
			ctx->stripLength++;
			continue;
		}

		drawCommand = (ctx->stripLength == 2) ? ctx->primCommand : command;

		{
			struct TextureLayout *tex;
			int depthMac0;
			int isValidTexture;
			int shouldDraw;

			shouldDraw = RenderBucket_ProjectNormalTriangle(ctx, drawCommand, useRtps, reuseFirstVertex, &depthMac0);
			if (shouldDraw != 0)
				RenderBucket_StoreSplitProjectedRegs(ctx);
			if (shouldDraw == 0)
			{
				ctx->stripLength++;
				continue;
			}

			tex = RenderBucket_GetCommandTexture(ctx, drawCommand, &isValidTexture);
			if (isValidTexture == 0)
			{
				ctx->stripLength++;
				continue;
			}

			CTR_WriteU32LE((u8 *)RenderBucket_Scratch() + 0x50, (u32)tex);
			if (RenderBucket_DrawWaterSplitClipped(ctx, drawCommand, tex, depthMac0) < 0)
			{
				return;
			}
		}

		ctx->stripLength++;
	}
}
