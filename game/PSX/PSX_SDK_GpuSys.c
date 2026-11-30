#include "PSX_SDK_GpuInternal.h"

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

u32 psxGpuGetStatus(void)
{
	return *psxGpuStatReg;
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
