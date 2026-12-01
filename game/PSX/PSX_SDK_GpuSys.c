#include "PSX_SDK_GpuInternal.h"

void SetDrawEnv(DR_ENV *dr_env, DRAWENV *env)
{
	// NOTE(aalhendi): Pin env in $s0 and the DR_ENV word pointer in $s1 and
	// establish $s0 ahead of $s1 so sched2 emits the retail sw $s0 / sw $s1
	// prologue save order.
	register DRAWENV *e CTR_PSX_REGISTER("$16") = env;
	register PsxGpuWord *code CTR_PSX_REGISTER("$17") = (PsxGpuWord *)(void *)dr_env;
	s32 n;
	RECT16 clip;

	CTR_PSX_KEEP_VALUE(e);
	CTR_PSX_ORDER_VALUES(e, code);
	CTR_PSX_KEEP_VALUE(code);
	code[1] = psxGpuGetClipStart(e->clip.x, e->clip.y);
	code[2] = psxGpuGetClipEnd(e->clip.w + e->clip.x - 1, e->clip.y + e->clip.h - 1);
	code[3] = psxGpuGetOffset(e->ofs[0], e->ofs[1]);
	code[4] = psxGpuGetMode(e->dfe, e->dtd, e->tpage);
	code[5] = psxGpuGetTexWin(&e->tw);
	code[6] = 0xe6000000u;
	n = 7;
	if (e->isbg != 0)
	{
		clip.x = e->clip.x;
		clip.y = e->clip.y;
		clip.w = e->clip.w;
		clip.h = e->clip.h;
		clip.w = (clip.w < 0) ? 0 : (clip.w > psxGpuEnv.vramW - 1 ? psxGpuEnv.vramW - 1 : clip.w);
		clip.h = (clip.h < 0) ? 0 : (clip.h > psxGpuEnv.vramH - 1 ? psxGpuEnv.vramH - 1 : clip.h);
		clip.x -= e->ofs[0];
		clip.y -= e->ofs[1];
		code[n++] = (0x60000000u | ((u32)e->b0 << 16)) | ((u32)e->g0 << 8) | (u32)e->r0;
		code[n++] = *(const PsxGpuWord *)(const void *)&clip.x;
		code[n++] = *(const PsxGpuWord *)(const void *)&clip.w;
	}
	((u8 *)code)[3] = (u8)(n - 1);
}

void psxGpuBuildDrawEnv(DR_ENV *dr_env, DRAWENV *env)
{
	// NOTE(aalhendi): Pin env in $s0 and the DR_ENV word pointer in $s1 and
	// establish $s0 ahead of $s1 so sched2 emits the retail sw $s0 / sw $s1
	// prologue save order.
	register DRAWENV *e CTR_PSX_REGISTER("$16") = env;
	register PsxGpuWord *code CTR_PSX_REGISTER("$17") = (PsxGpuWord *)(void *)dr_env;
	s32 n;
	RECT16 clip;

	CTR_PSX_KEEP_VALUE(e);
	CTR_PSX_ORDER_VALUES(e, code);
	CTR_PSX_KEEP_VALUE(code);
	code[1] = psxGpuGetClipStart(e->clip.x, e->clip.y);
	code[2] = psxGpuGetClipEnd(e->clip.w + e->clip.x - 1, e->clip.y + e->clip.h - 1);
	code[3] = psxGpuGetOffset(e->ofs[0], e->ofs[1]);
	code[4] = psxGpuGetMode(e->dfe, e->dtd, e->tpage);
	code[5] = psxGpuGetTexWin(&e->tw);
	code[6] = 0xe6000000u;
	n = 7;
	if (e->isbg != 0)
	{
		clip.x = e->clip.x;
		clip.y = e->clip.y;
		clip.w = e->clip.w;
		clip.h = e->clip.h;
		clip.w = (clip.w < 0) ? 0 : (clip.w > psxGpuEnv.vramW - 1 ? psxGpuEnv.vramW - 1 : clip.w);
		clip.h = (clip.h < 0) ? 0 : (clip.h > psxGpuEnv.vramH - 1 ? psxGpuEnv.vramH - 1 : clip.h);
		if ((clip.x & 0x3f) != 0 || (clip.w & 0x3f) != 0)
		{
			clip.x -= e->ofs[0];
			clip.y -= e->ofs[1];
			code[n++] = (0x60000000u | ((u32)e->b0 << 16)) | ((u32)e->g0 << 8) | (u32)e->r0;
			code[n++] = *(const PsxGpuWord *)(const void *)&clip.x;
			code[n++] = *(const PsxGpuWord *)(const void *)&clip.w;
		}
		else
		{
			code[n++] = (0x02000000u | ((u32)e->b0 << 16)) | ((u32)e->g0 << 8) | (u32)e->r0;
			code[n++] = *(const PsxGpuWord *)(const void *)&clip.x;
			code[n++] = *(const PsxGpuWord *)(const void *)&clip.w;
		}
	}
	((u8 *)code)[3] = (u8)(n - 1);
}

u32 psxGpuGetMode(s32 dfe, s32 dtd, u16 tpage)
{
	// NOTE(aalhendi): Pin the command high word in $v1 and low flags in $v0
	// matching retail libgpu's branchless merge.
	register u32 hi CTR_PSX_REGISTER("$3") = dtd ? 0xe1000200u : 0xe1000000u;
	register u32 lo CTR_PSX_REGISTER("$2") = tpage & 0x9ffu;

	if (dfe)
	{
		lo |= 0x400u;
	}
	return hi | lo;
}

u32 psxGpuGetClipStart(s16 x, s16 y)
{
	x = (x < 0) ? 0 : (x > psxGpuEnv.vramW - 1 ? psxGpuEnv.vramW - 1 : x);
	y = (y < 0) ? 0 : (y > psxGpuEnv.vramH - 1 ? psxGpuEnv.vramH - 1 : y);
	return 0xe3000000u | (((u32)y & 0x3ffu) << 10) | ((u32)x & 0x3ffu);
}

u32 psxGpuGetClipEnd(s16 x, s16 y)
{
	x = (x < 0) ? 0 : (x > psxGpuEnv.vramW - 1 ? psxGpuEnv.vramW - 1 : x);
	y = (y < 0) ? 0 : (y > psxGpuEnv.vramH - 1 ? psxGpuEnv.vramH - 1 : y);
	return 0xe4000000u | (((u32)y & 0x3ffu) << 10) | ((u32)x & 0x3ffu);
}

u32 psxGpuGetOffset(s16 x, s16 y)
{
	return 0xe5000000u | (((u32)y & 0x7ffu) << 11) | ((u32)x & 0x7ffu);
}

u32 psxGpuGetTexWin(RECT16 *tw)
{
	// NOTE(aalhendi): Retail libgpu stages the four 32-bit texture-window
	// fields in a 16-byte stack frame while computing the GPU 0xe2 command word
	// and uses signed right shifts after masking -w/-h to 8 bits.
	u32 win[4];
	volatile u32 *wp = win;
	register u32 xv CTR_PSX_REGISTER("$5");
	register s32 wv CTR_PSX_REGISTER("$6");
	register u32 yv CTR_PSX_REGISTER("$2");
	register s32 hv CTR_PSX_REGISTER("$3");
	u32 ret;

	if (tw == NULL)
	{
		ret = 0;
		goto done;
	}
	xv = (u32)(u8)tw->x >> 3;
	wp[0] = xv;
	CTR_PSX_MEMORY_BARRIER();
	wv = (-(s32)tw->w) & 0xff;
	CTR_PSX_KEEP_VALUE(wv);
	wv >>= 3;
	wp[2] = (u32)wv;
	CTR_PSX_MEMORY_BARRIER();
	yv = (u32)(u8)tw->y;
	CTR_PSX_ORDER_VALUES(yv, xv);
	xv <<= 10;
	yv >>= 3;
	wp[1] = yv;
	CTR_PSX_MEMORY_BARRIER();
	yv <<= 15;
	hv = tw->h;
	CTR_PSX_KEEP_VALUE(hv);
	{
		// NOTE(aalhendi): Stage 0xe2000000 in $a0 after loading tw->h so the
		// shift/or schedule matches retail libgpu.
		register u32 cmd CTR_PSX_REGISTER("$4") = 0xe2000000u;

		CTR_PSX_ORDER_VALUES(hv, cmd);
		xv |= cmd;
	}
	yv |= xv;
	CTR_PSX_ORDER_VALUES(yv, hv);
	hv = (-hv) & 0xff;
	CTR_PSX_KEEP_VALUE(hv);
	hv >>= 3;
	ret = yv | ((u32)hv << 5) | (u32)wv;
	wp[3] = (u32)hv;
done:
	CTR_PSX_KEEP_VALUE(ret);
	return ret;
}

u32 psxGpuGetStatus(void)
{
	return *psxGpuStatReg;
}

s32 psxGpuOtc(u32 *ot, s32 n)
{
	*psxGpuDpcr |= 0x08000000u;
	*psxGpuOtcChcr = 0;
	*psxGpuOtcMadr = (u32)&ot[n - 1];
	{
		// NOTE(aalhendi): Split the OTC CHCR high constant in $v1 so lui
		// schedules into the BCR store matching retail libgpu.
		register u32 chcrHi CTR_PSX_REGISTER("$3") = 0x11000000u;

		*psxGpuOtcBcr = (u32)n;
		CTR_PSX_KEEP_VALUE(chcrHi);
		*psxGpuOtcChcr = chcrHi | 2u;
	}
	psxGpuResetTimeout();
	{
		// NOTE(aalhendi): Keep the initial busy mask opaque to CSE and isolate
		// the retry loop's $s1 mask load behind a barrier so reorg fills the
		// early-exit beqz delay slot with move $v0, $s0 matching retail.
		register u32 stat CTR_PSX_REGISTER("$2") = *psxGpuOtcChcr;
		register u32 busy0 CTR_PSX_REGISTER("$3");

		CTR_PSX_KEEP_VALUE(stat);
		busy0 = 0x01000000u;
		CTR_PSX_KEEP_VALUE(busy0);
		if ((stat & busy0) == 0)
		{
			return n;
		}
		{
			register u32 busy1 CTR_PSX_REGISTER("$17");

			CTR_PSX_MEMORY_BARRIER();
			busy1 = 0x01000000u;
			CTR_PSX_KEEP_VALUE(busy1);
			do
			{
				if (psxGpuCheckTimeout() != 0)
				{
					return -1;
				}
			} while ((*psxGpuOtcChcr & busy1) != 0);
		}
	}
	return n;
}

void psxGpuSetParam(u32 v)
{
	*psxGpuStatReg = v;
	psxGpuParamBuf[v >> 24] = (u8)v;
}

u32 psxGpuGetParam(u32 idx)
{
	return psxGpuParamBuf[idx];
}

s32 psxGpuWriteBuf(u32 *p, s32 n)
{
	// NOTE(aalhendi): Pin the decremented word counter in $a2 matching
	// retail libgpu's loop register assignment.
	register s32 c CTR_PSX_REGISTER("$6") = n - 1;

	*psxGpuStatReg = 0x04000000u;
	if (n != 0)
	{
		do
		{
			*psxGpuDataReg = *p++;
		} while (--c != -1);
	}
	return 0;
}

void psxGpuStartDmaList(void *ot)
{
	*psxGpuStatReg = 0x04000002u;
	*psxGpuDmaMadr = (u32)ot;
	*psxGpuDmaBcr = 0;
	*psxGpuDmaChcr = 0x01000401u;
}

u32 psxGpuGetInfo(u32 idx)
{
	*psxGpuStatReg = 0x10000000u | idx;
	return *psxGpuDataReg & 0xffffffu;
}

s32 psxGpuAddQue(void (*fn)(void *, s32), void *arg1, s32 size, s32 arg3)
{
	struct PsxGpuEnv *env;

	psxGpuResetTimeout();
	while (((psxGpuQueHead + 1) & 0x3f) == psxGpuQueTail)
	{
		if (psxGpuCheckTimeout() != 0)
		{
			return -1;
		}
		psxGpuDmaIntr();
	}
	psxGpuSavedMaskQue = SetIntrMask(0);
	// NOTE(aalhendi): Anchor the base pointer to psxGpuEnv so isque,
	// drawSyncPending, and drawSyncCb share one base register matching retail.
	env = &psxGpuEnv;
	CTR_PSX_KEEP_VALUE(env);
	env->drawSyncPending = 1;
	if (env->isque == 0 || (psxGpuQueHead == psxGpuQueTail && (*psxGpuDmaChcr & 0x01000000u) == 0 && env->drawSyncCb == NULL))
	{
		while ((*(volatile u32 *)psxGpuStatReg & 0x04000000u) == 0)
		{
		}
		fn(arg1, arg3);
		SetIntrMask(psxGpuSavedMaskQue);
		return 0;
	}
	DMACallback(2, (void *)psxGpuDmaIntr);
	{
		// NOTE(aalhendi): Pin the word index ($a2), source pointer ($a3), and
		// queue data base ($t0), and write the queued payload words through a
		// volatile pointer so reorg fills the backedge jump delay slot with
		// move $v0, $s1 matching retail libgpu.
		register s32 i CTR_PSX_REGISTER("$6") = 0;

		if (size != 0)
		{
			register u32 *src CTR_PSX_REGISTER("$7");
			register u32 *base CTR_PSX_REGISTER("$8") = psxGpuQue[0].data;

			CTR_PSX_KEEP_VALUE(base);
			src = (u32 *)arg1;
			CTR_PSX_ORDER_VALUES(base, src);
			while (i < size / 4)
			{
				*(volatile u32 *)(void *)((u8 *)base + (u32)psxGpuQueHead * 96u + (u32)i * 4u) = *src++;
				i++;
			}
			psxGpuQue[psxGpuQueHead].arg1 = psxGpuQue[psxGpuQueHead].data;
		}
		else
		{
			psxGpuQue[psxGpuQueHead].arg1 = arg1;
		}
	}
	// NOTE(aalhendi): Keep the queue slot writes and head advance ordered
	// separately so GCC does not interleave psxGpuQueHead reloads across them.
	psxGpuQue[psxGpuQueHead].arg2 = arg3;
	CTR_PSX_MEMORY_BARRIER();
	psxGpuQue[psxGpuQueHead].fn = fn;
	CTR_PSX_MEMORY_BARRIER();
	psxGpuQueHead = (psxGpuQueHead + 1) & 0x3f;
	SetIntrMask(psxGpuSavedMaskQue);
	psxGpuDmaIntr();
	return (psxGpuQueHead - psxGpuQueTail) & 0x3f;
}

s32 psxGpuDmaIntr(void)
{
	if ((*psxGpuDmaChcr & 0x01000000u) != 0)
	{
		return 1;
	}
	psxGpuSavedMaskDint = SetIntrMask(0);
	if (psxGpuQueHead != psxGpuQueTail && (*psxGpuDmaChcr & 0x01000000u) == 0)
	{
		// NOTE(aalhendi): Hoist the GPU-ready and DMA-busy masks into $s1/$s0
		// across the drain loop matching retail libgpu's loop invariants.
		register u32 readyBit CTR_PSX_REGISTER("$17") = 0x04000000u;
		register u32 busyBit CTR_PSX_REGISTER("$16") = 0x01000000u;

		CTR_PSX_KEEP_VALUE(readyBit);
		CTR_PSX_KEEP_VALUE(busyBit);
		do
		{
			if (((psxGpuQueTail + 1) & 0x3f) == psxGpuQueHead && psxGpuEnv.drawSyncCb == NULL)
			{
				DMACallback(2, NULL);
			}
			{
				// NOTE(aalhendi): Pin the GPU_STAT pointer in $v1 and poll mask
				// in $a0 matching retail's inner ready-wait loop.
				register volatile u32 *stat CTR_PSX_REGISTER("$3") = psxGpuStatReg;

				if ((*stat & readyBit) == 0)
				{
					register u32 bit CTR_PSX_REGISTER("$4") = 0x04000000u;

					CTR_PSX_KEEP_VALUE(bit);
					do
					{
					} while ((*stat & bit) == 0);
				}
			}
			{
				// NOTE(aalhendi): Order the three volatile psxGpuQueTail reloads
				// and split the *96 stride into *3 / <<5 so GCC fills the third
				// tail reload's load-delay slot matching retail libgpu.
				register s32 t0 CTR_PSX_REGISTER("$5") = psxGpuQueTail;
				register s32 t1 CTR_PSX_REGISTER("$3") = psxGpuQueTail;
				register u32 off1 CTR_PSX_REGISTER("$2");
				register u32 off0 CTR_PSX_REGISTER("$3");
				void *a1;
				register s32 t2 CTR_PSX_REGISTER("$5");
				s32 a2;

				CTR_PSX_ORDER_VALUES(t0, t1);
				off1 = (u32)t1 * 96u;
				CTR_PSX_ORDER_VALUES(off1, t0);
				off0 = (u32)t0 * 3u;
				a1 = ((struct PsxGpuQueEntry *)(void *)((u8 *)psxGpuQue + off1))->arg1;
				CTR_PSX_ORDER_VALUES(a1, off0);
				t2 = psxGpuQueTail;
				CTR_PSX_ORDER_VALUES(a1, t2);
				off0 <<= 5;
				a2 = psxGpuQue[t2].arg2;
				((struct PsxGpuQueEntry *)(void *)((u8 *)psxGpuQue + off0))->fn(a1, a2);
			}
			psxGpuQueTail = (psxGpuQueTail + 1) & 0x3f;
		} while (psxGpuQueHead != psxGpuQueTail && (*psxGpuDmaChcr & busyBit) == 0);
	}
	SetIntrMask(psxGpuSavedMaskDint);
	if (psxGpuQueHead == psxGpuQueTail && (*psxGpuDmaChcr & 0x01000000u) == 0)
	{
		if (psxGpuEnv.drawSyncPending != 0)
		{
			// NOTE(aalhendi): Pin the sync callback in $a0 and keep the pending
			// flag cleared ahead of jalr $a0 matching retail libgpu.
			register void (*cb)(void) CTR_PSX_REGISTER("$4") = psxGpuEnv.drawSyncCb;

			if (cb != NULL)
			{
				struct PsxGpuEnv *env = &psxGpuEnv;

				CTR_PSX_KEEP_VALUE(env);
				env->drawSyncPending = 0;
				CTR_PSX_MEMORY_BARRIER();
				cb();
			}
		}
	}
	return (psxGpuQueHead - psxGpuQueTail) & 0x3f;
}

s32 psxGpuResetCore(s32 mode)
{
	psxGpuSavedMask = SetIntrMask(0);
	psxGpuQueTail = 0;
	psxGpuQueHead = psxGpuQueTail;
	switch (mode & 7)
	{
	case 0:
	case 5:
		*psxGpuDmaChcr = 0x401u;
		*psxGpuDpcr |= 0x800u;
		*psxGpuStatReg = 0;
		psxGpuFillBytes(psxGpuParamBuf, 0, 256);
		psxGpuFillBytes(psxGpuQue, 0, 6144);
		break;
	case 1:
	case 3:
		*psxGpuDmaChcr = 0x401u;
		*psxGpuDpcr |= 0x800u;
		*(volatile u32 *)psxGpuStatReg = 0x02000000u;
		*(volatile u32 *)psxGpuStatReg = 0x01000000u;
		break;
	}
	SetIntrMask(psxGpuSavedMask);
	if ((mode & 7) == 0)
	{
		return psxGpuDetectVersion(mode);
	}
	return 0;
}

s32 psxGpuSyncCore(s32 mode)
{
	if (mode == 0)
	{
		psxGpuResetTimeout();
		while (psxGpuQueHead != psxGpuQueTail)
		{
			psxGpuDmaIntr();
			if (psxGpuCheckTimeout() != 0)
			{
				return -1;
			}
		}
		while ((*psxGpuDmaChcr & 0x01000000u) != 0 || (*(volatile u32 *)psxGpuStatReg & 0x04000000u) == 0)
		{
			if (psxGpuCheckTimeout() != 0)
			{
				return -1;
			}
		}
		return 0;
	}
	{
		s32 q = (psxGpuQueHead - psxGpuQueTail) & 0x3f;

		if (q != 0)
		{
			psxGpuDmaIntr();
		}
		if ((*psxGpuDmaChcr & 0x01000000u) == 0)
		{
			// NOTE(aalhendi): Pin the GPU_STAT read and mask result in $v0 so
			// GCC places move v0,s0 in the bnez delay slot matching retail.
			register u32 stat CTR_PSX_REGISTER("$2") = *(volatile u32 *)psxGpuStatReg;

			stat &= 0x04000000u;
			if (stat != 0)
			{
				return q;
			}
		}
		if (q != 0)
		{
			return q;
		}
		return 1;
	}
}

s32 psxGpuDetectVersion(s32 flags)
{
	volatile u32 *data;
	// NOTE(aalhendi): Pin the shared return value in $v0 so all three version
	// branches join at the single jr $ra epilogue matching retail libgpu.
	register s32 ret CTR_PSX_REGISTER("$2");

	*(volatile u32 *)psxGpuStatReg = 0x10000007u;
	data = psxGpuDataReg;
	if ((*data & 0x00ffffffu) != 2u)
	{
		*data = (*(volatile u32 *)psxGpuStatReg & 0x3fffu) | 0xe1001000u;
		(void)*psxGpuDataReg;
		ret = 0;
	}
	else if ((flags & 8) != 0)
	{
		*(volatile u32 *)psxGpuStatReg = 0x09000001u;
		ret = 2;
	}
	else
	{
		ret = 1;
	}
	CTR_PSX_KEEP_VALUE(ret);
	return ret;
}

void psxGpuFillBytes(void *dst, s32 val, s32 n)
{
	if (n != 0)
	{
		u8 *out = (u8 *)dst;
		// NOTE(aalhendi): Pin the decremented counter in $v0 so -1 takes $v1
		// matching retail libgpu's byte-fill loop.
		register s32 c CTR_PSX_REGISTER("$2") = n - 1;

		do
		{
			*out++ = (u8)val;
		} while (--c != -1);
	}
}
