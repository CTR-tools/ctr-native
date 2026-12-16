static int RenderBucket_ProjectNormalTriangle(struct RenderBucketDrawContext *ctx, u32 command, int useRtps, int reuseFirstVertex, int *depthMac0)
{
	int shouldDraw;

	// NOTE(aalhendi): MAC0 is stored in the low-half screen branch's
	// delay slot, including its reject path. Keep this caller transfer
	// beside the same projection/cull/screen sequence.
	if (useRtps != 0)
		RenderBucket_LoadPrimRTPS(ctx, reuseFirstVertex);
	else
		RenderBucket_LoadPrimRTPT(ctx);
	shouldDraw = (s32)((u32)CFC2(31) << 13) >= 0;
	if (shouldDraw != 0 && (s32)(command << 3) < 0)
	{
		int opZ;
		u32 cullXor = (u32)(s32)(s16)ctx->idpp->instFlags ^ (command << 2);
		gte_nclip();
		opZ = MFC2(24);
		shouldDraw = opZ != 0 && (s32)((u32)opZ ^ cullXor) > 0;
	}
	if (shouldDraw != 0)
	{
		u32 screen = CTR_ReadU32LE((u8 *)RenderBucket_Scratch() + 0x1c);
		u32 x = (u32)MFC2(12), y = (u32)MFC2(13), z = (u32)MFC2(14);
		u32 reject = (x & y & z) | ~((x - screen) | (y - screen) | (z - screen));
		gte_avsz3();
		*depthMac0 = MFC2(24);
		shouldDraw = (s32)reject >= 0;
		if (shouldDraw != 0)
		{
			CTR_WriteU32LE((u8 *)RenderBucket_Scratch() + 0x2c, (u32)*depthMac0);
			shouldDraw = (s32)(reject << 16) >= 0;
		}
	}
	return shouldDraw;
}

void RenderBucket_DrawFunc_Normal(struct RenderBucketDrawContext *ctx)
{
	u32 *pCmd;

	// NOTE(aalhendi): Native uses the explicit context command/FIFO ABI.
	pCmd = (u32 *)ctx->idpp->ptrCommandList;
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
			ctx->tempColor[1] = ctx->tempColor[0];
		}

		if (ctx->stripLength < 2)
		{
			ctx->stripLength++;
			continue;
		}

		// NOTE(aalhendi): Retail stores the restart command at scratchpad
		// `0x10c` and restores it after the initial RTPT, so the first
		// primitive in a strip is keyed by the first command, not the third.
		drawCommand = (ctx->stripLength == 2) ? ctx->primCommand : command;

		{
			struct TextureLayout *tex;
			int depthMac0;
			int isValidTexture;
			int shouldDraw;

			shouldDraw = RenderBucket_ProjectNormalTriangle(ctx, drawCommand, useRtps, reuseFirstVertex, &depthMac0);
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

			if (RenderBucket_DispatchDrawInstPrim(ctx, drawCommand, tex, depthMac0) < 0)
			{
				return;
			}
		}

		ctx->stripLength++;
	}
}

static void RenderBucket_DrawFunc_NormalAlt(struct RenderBucketDrawContext *ctx)
{
	u32 *pCmd = (u32 *)ctx->idpp->ptrCommandList;

	// NOTE(aalhendi): The alternate entry writes the low16 plane and both
	// generated Z words before inspecting the first command.
	{
		u32 plane = ((u32)CFC2(26) << 1) - (u32)CFC2(7);
		u16 low = (u16)plane;
		memcpy((u8 *)RenderBucket_Scratch() + 0x44, &low, sizeof(low));
		CTR_WriteU32LE((u8 *)RenderBucket_Scratch() + 0xdc, plane);
		CTR_WriteU32LE((u8 *)RenderBucket_Scratch() + 0xf4, plane);
	}

	// This is the alternate 0x8006a6b8-0x8006a8e0 entry inside
	// RenderBucket_DrawFunc_Normal; native uses the explicit split-vertex ABI.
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
		RenderBucket_InitSplitVertex(ctx, 3, ctx->tempPacked[3].xy, ctx->tempPacked[3].z, color);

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
			u16 distance = (u16)((s16)ctx->splitPlane - (s32)decoded.packed.z);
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

			// NOTE(aalhendi): The clipping call delay slot saves texture even
			// when no depth candidate reaches a writer.
			CTR_WriteU32LE((u8 *)RenderBucket_Scratch() + 0x50, (u32)tex);
			if (RenderBucket_DrawSplitClipped(ctx, drawCommand, tex, depthMac0) < 0)
			{
				return;
			}
		}

		ctx->stripLength++;
	}
}
