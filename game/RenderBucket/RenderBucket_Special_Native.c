static void RenderBucket_DrawFunc_Special(struct RenderBucketDrawContext *ctx)
{
	u32 *pCmd = (u32 *)ctx->idpp->ptrCommandList;

	// Native uses the explicit RenderBucketDrawContext mirrored FIFO ABI.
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

		// NOTE(aalhendi): The retail strip-start command survives decoder calls
		// at scratch+0x10c, including restarts after a continuation.
		if ((flags & 0x80) != 0 || ctx->stripLength == 0)
		{
			*CTR_SCRATCHPAD_PTR(u32, 0x10c) = command;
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

		drawCommand = (ctx->stripLength == 2) ? ctx->primCommand : command;

		{
			struct TextureLayout *tex;
			int isValidTexture;

			tex = RenderBucket_GetCommandTexture(ctx, drawCommand, &isValidTexture);
			if (isValidTexture == 0)
			{
				ctx->stripLength++;
				continue;
			}

			struct RenderBucketProjectedRegs originalRegs;
			struct RenderBucketExecuteScratch *scratch = RenderBucket_Scratch();
			u8 *cullFlagsBytes = (u8 *)scratch + offsetof(struct RenderBucketExecuteScratch, instFlags);
			u32 pass;
			u32 lane;

			// NOTE(aalhendi): Original/mirrored FIFOs are also observable scratch
			// state. Keep the existing GTE helpers and retain the retail stores.
			if (useRtps != 0)
			{
				RenderBucket_LoadPrimRTPS(ctx, reuseFirstVertex);
			}
			else
			{
				RenderBucket_LoadPrimRTPT(ctx);
			}
			RenderBucket_StoreProjectedRegs(&originalRegs);
			for (lane = 0; lane < 3; lane++)
			{
				*CTR_SCRATCHPAD_PTR(u32, 0x90 + lane * 0x18) = MFC2(12 + lane);
				*CTR_SCRATCHPAD_PTR(u32, 0x94 + lane * 0x18) = MFC2(17 + lane);
			}
			if (useRtps != 0)
			{
				RenderBucket_LoadSpecialMirroredRTPS(ctx, reuseFirstVertex);
			}
			else
			{
				RenderBucket_LoadSpecialMirroredRTPT(ctx);
			}
			scratch->texturePtr32 = (u32)tex;
			CTR_WriteU16LE(cullFlagsBytes, CTR_ReadU16LE(cullFlagsBytes) ^ 0x8000);

			for (pass = 0; pass < 2; pass++)
			{
				u32 gteFlag = CFC2(31);
				int accepts = (s32)(gteFlag << 13) >= 0;
				int depthMac0;

				if (accepts != 0 && (s32)(drawCommand << 3) < 0)
				{
					int opZ;
					u32 cullXor = (u32)(s32)CTR_ReadS16LE(cullFlagsBytes) ^ (drawCommand << 2);
					gte_nclip();
					gte_stopz(&opZ);
					accepts = opZ != 0 && (s32)((u32)opZ ^ cullXor) > 0;
				}
				if (accepts != 0)
				{
					u32 screen = CTR_PackS16Pair(ctx->pb->rect.w, ctx->pb->rect.h);
					u32 xy0 = MFC2(12);
					u32 xy1 = MFC2(13);
					u32 xy2 = MFC2(14);
					u32 reject = (xy0 & xy1 & xy2) | ~((xy0 - screen) | (xy1 - screen) | (xy2 - screen));

					gte_avsz3();
					gte_stopz(&depthMac0);
					// NOTE(aalhendi): The second screen branch stores MAC0 in its delay slot,
					// even when its low-half rejection skips the writer.
					if ((s32)reject >= 0)
					{
						scratch->depthMac0 = (u32)depthMac0;
					}
					accepts = (s32)reject >= 0 && (s32)(reject << 16) >= 0;
					if (accepts != 0)
					{
						int result;
						if (pass == 0)
						{
							for (lane = 0; lane < 3; lane++)
							{
								*CTR_SCRATCHPAD_PTR(u32, 0x98 + lane * 0x18) = (u32)ctx->tempColor[lane + 1];
							}
							result = RenderBucket_DrawSpecialMirroredPass(ctx, drawCommand, tex, depthMac0);
						}
						else
						{
							result = RenderBucket_DispatchDrawInstPrimAtRange(ctx, drawCommand, tex, ctx->idpp->otRangeNormal, depthMac0);
						}
						if (result < 0)
						{
							return;
						}
					}
				}
				if (pass == 0)
				{
					RenderBucket_StoreProjectedRegs(&ctx->specialMirrorRegs);
					for (lane = 0; lane < 3; lane++)
					{
						*CTR_SCRATCHPAD_PTR(u32, 0xa0 + lane * 0x18) = MFC2(12 + lane);
						*CTR_SCRATCHPAD_PTR(u32, 0xa4 + lane * 0x18) = MFC2(17 + lane);
					}
					RenderBucket_LoadProjectedRegs(&originalRegs);
					CTR_WriteU16LE(cullFlagsBytes, CTR_ReadU16LE(cullFlagsBytes) ^ 0x8000);
					// NOTE(aalhendi): Reloading FIFO data retains the mirrored pass's control
					// flag. The next iteration reads CFC2(31) again, as retail.
				}
			}
		}

		ctx->stripLength++;
	}
}
