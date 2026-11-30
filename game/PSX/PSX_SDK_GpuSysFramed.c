#include "PSX_SDK_GpuInternal.h"

s32 psxGpuClearImage(RECT16 *rect, u32 color)
{
	rect->w = (rect->w < 0) ? 0 : (rect->w > psxGpuEnv.vramW - 1 ? psxGpuEnv.vramW - 1 : rect->w);
	rect->h = (rect->h < 0) ? 0 : (rect->h > psxGpuEnv.vramH - 1 ? psxGpuEnv.vramH - 1 : rect->h);
	if ((rect->x & 0x3f) != 0 || (rect->w & 0x3f) != 0)
	{
		psxGpuClearBuf1[0] = ((u32)psxGpuClearBuf2 & 0xffffffu) | 0x08000000u;
		psxGpuClearBuf1[1] = 0xe3000000u;
		psxGpuClearBuf1[2] = 0xe4ffffffu;
		psxGpuClearBuf1[3] = 0xe5000000u;
		psxGpuClearBuf1[4] = 0xe6000000u;
		psxGpuClearBuf1[5] = (0xe1000000u | (*psxGpuStatReg & 0x7ffu)) | ((color >> 31) << 10);
		psxGpuClearBuf1[6] = (color & 0xffffffu) | 0x60000000u;
		psxGpuClearBuf1[7] = *(const PsxGpuWord *)(const void *)&rect->x;
		psxGpuClearBuf1[8] = *(const PsxGpuWord *)(const void *)&rect->w;
		psxGpuClearBuf2[0] = 0x03ffffffu;
		psxGpuClearBuf2[1] = psxGpuGetInfo(3) | 0xe3000000u;
		psxGpuClearBuf2[2] = psxGpuGetInfo(4) | 0xe4000000u;
		psxGpuClearBuf2[3] = psxGpuGetInfo(5) | 0xe5000000u;
	}
	else
	{
		psxGpuClearBuf1[0] = 0x05ffffffu;
		psxGpuClearBuf1[1] = 0xe6000000u;
		psxGpuClearBuf1[2] = (0xe1000000u | (*psxGpuStatReg & 0x7ffu)) | ((color >> 31) << 10);
		psxGpuClearBuf1[3] = (color & 0xffffffu) | 0x02000000u;
		psxGpuClearBuf1[4] = *(const PsxGpuWord *)(const void *)&rect->x;
		psxGpuClearBuf1[5] = *(const PsxGpuWord *)(const void *)&rect->w;
	}
	psxGpuStartDmaList(psxGpuClearBuf1);
	{
		// NOTE(aalhendi): Keep the zero return value materialized in $v0 ahead
		// of the framed epilogue register restores matching retail libgpu.
		register s32 rv CTR_PSX_REGISTER("$2") = 0;

		CTR_PSX_MEMORY_BARRIER();
		return rv;
	}
}

s32 psxGpuLoadImage(RECT16 *rect, u32 *p)
{
	// NOTE(aalhendi): Pin the rectangle pointer ($s1), source pointer ($s2),
	// word count ($a0), block count ($s4), and remainder ($s0), and order $s1
	// ahead of $s2 so sched2 matches retail's prologue save sequence.
	register RECT16 *r CTR_PSX_REGISTER("$17");
	register u32 *src CTR_PSX_REGISTER("$18");
	register s32 n CTR_PSX_REGISTER("$4");
	register s32 b CTR_PSX_REGISTER("$20");
	register s32 rem CTR_PSX_REGISTER("$16");
	s32 mode;

	r = rect;
	src = p;
	CTR_PSX_KEEP_VALUE(r);
	CTR_PSX_ORDER_VALUES(r, src);
	CTR_PSX_KEEP_VALUE(src);
	psxGpuResetTimeout();
	// NOTE(aalhendi): Keep mode initialized after the timeout reset so GCC
	// places move $s5, $zero in the width clamp branch delay slot.
	CTR_PSX_MEMORY_BARRIER();
	mode = 0;
	r->w = (r->w < 0) ? 0 : (r->w > psxGpuEnv.vramW ? psxGpuEnv.vramW : r->w);
	{
		s16 h = (r->h < 0) ? 0 : (r->h > psxGpuEnv.vramH ? psxGpuEnv.vramH : r->h);
		s32 prod = r->w * h;
		// NOTE(aalhendi): Pin prod + 1 in $v1 and commit r->h before the word
		// count check so sra $s0, $v1, 5 fills the bgtz delay slot.
		register s32 prod1 CTR_PSX_REGISTER("$3");

		r->h = h;
		CTR_PSX_MEMORY_BARRIER();
		prod1 = prod + 1;
		n = prod1 / 2;
		rem = n >> 4;
	}
	if (n <= 0)
	{
		return -1;
	}
	{
		// NOTE(aalhendi): Keep the block-count copy and initial GPU_STAT ready
		// mask opaque to CSE so the timeout retry loop reloads 0x04000000 into
		// $s3 matching retail libgpu.
		register s32 tmp CTR_PSX_REGISTER("$3") = rem;
		register s32 sh CTR_PSX_REGISTER("$2");
		register u32 stat CTR_PSX_REGISTER("$2");
		register u32 ready0 CTR_PSX_REGISTER("$3");

		CTR_PSX_KEEP_VALUE(tmp);
		sh = tmp << 4;
		rem = n - sh;
		stat = *(volatile u32 *)psxGpuStatReg;
		b = tmp;
		CTR_PSX_ORDER_VALUES(stat, b);
		ready0 = 0x04000000u;
		CTR_PSX_KEEP_VALUE(ready0);
		if ((stat & ready0) == 0)
		{
			register u32 ready1 CTR_PSX_REGISTER("$19") = 0x04000000u;

			CTR_PSX_KEEP_VALUE(ready1);
			do
			{
				if (psxGpuCheckTimeout() != 0)
				{
					return -1;
				}
			} while ((*(volatile u32 *)psxGpuStatReg & ready1) == 0);
		}
	}
	{
		// NOTE(aalhendi): Keep the CPU-to-VRAM command opcode in $a0 and keep
		// the mode branch ordered after loading psxGpuDataReg matching retail.
		register u32 cmd CTR_PSX_REGISTER("$4") = 0xa0000000u;
		volatile u32 *dataPtr;

		CTR_PSX_KEEP_VALUE(cmd);
		*psxGpuStatReg = 0x04000000u;
		*psxGpuDataReg = 0x01000000u;
		dataPtr = psxGpuDataReg;
		CTR_PSX_ORDER_VALUES(dataPtr, mode);
		if (mode != 0)
		{
			cmd = 0xb0000000u;
		}
		*dataPtr = cmd;
	}
	// NOTE(aalhendi): Order the remainder pre-decrement with the rect size
	// write and keep the loop sentinels opaque to CSE matching retail.
	*psxGpuDataReg = *(const PsxGpuWord *)(const void *)&r->x;
	CTR_PSX_MEMORY_BARRIER();
	rem--;
	*psxGpuDataReg = *(const PsxGpuWord *)(const void *)&r->w;
	CTR_PSX_MEMORY_BARRIER();
	{
		register s32 end0 CTR_PSX_REGISTER("$2") = -1;
		register s32 end1 CTR_PSX_REGISTER("$4");

		CTR_PSX_KEEP_VALUE(end0);
		if (rem != end0)
		{
			end1 = -1;
			CTR_PSX_KEEP_VALUE(end1);
			do
			{
				*psxGpuDataReg = *src++;
			} while (--rem != end1);
		}
	}
	if (b != 0)
	{
		// NOTE(aalhendi): Split the GPU_STAT and DMA CHCR high constants and
		// preserve $s4 across the BCR shift matching retail's DMA kick.
		register u32 cmdHi CTR_PSX_REGISTER("$3") = 0x04000000u;
		volatile u32 *madr;
		register u32 chcrHi CTR_PSX_REGISTER("$4");

		CTR_PSX_KEEP_VALUE(cmdHi);
		*psxGpuStatReg = cmdHi | 2u;
		CTR_PSX_MEMORY_BARRIER();
		madr = psxGpuDmaMadr;
		chcrHi = 0x01000000u;
		*madr = (u32)src;
		CTR_PSX_KEEP_VALUE(chcrHi);
		*psxGpuDmaBcr = (b << 16) | 16;
		CTR_PSX_KEEP_VALUE(b);
		*psxGpuDmaChcr = chcrHi | 0x201u;
	}
	return 0;
}

s32 psxGpuStoreImage(RECT16 *rect, u32 *p)
{
	// NOTE(aalhendi): Pin the rectangle pointer ($s1), destination pointer
	// ($s2), word count ($a0), block count ($s4), and remainder ($s0) matching
	// retail libgpu's register layout.
	register RECT16 *r CTR_PSX_REGISTER("$17") = rect;
	register u32 *dst CTR_PSX_REGISTER("$18") = p;
	register s32 n CTR_PSX_REGISTER("$4");
	register s32 b CTR_PSX_REGISTER("$20");
	register s32 rem CTR_PSX_REGISTER("$16");

	CTR_PSX_ORDER_VALUES(r, dst);
	psxGpuResetTimeout();
	r->w = (r->w < 0) ? 0 : (r->w > psxGpuEnv.vramW ? psxGpuEnv.vramW : r->w);
	{
		s16 h = (r->h < 0) ? 0 : (r->h > psxGpuEnv.vramH ? psxGpuEnv.vramH : r->h);
		s32 prod = r->w * h;
		// NOTE(aalhendi): Pin prod + 1 in $v1 and commit r->h before the word
		// count check so sra $s0, $v1, 5 fills the bgtz delay slot.
		register s32 prod1 CTR_PSX_REGISTER("$3");

		r->h = h;
		CTR_PSX_MEMORY_BARRIER();
		prod1 = prod + 1;
		n = prod1 / 2;
		rem = n >> 4;
	}
	if (n <= 0)
	{
		return -1;
	}
	{
		// NOTE(aalhendi): Keep the block-count copy and initial GPU_STAT ready
		// mask opaque to CSE so the timeout retry loop reloads 0x04000000 into
		// $s3 matching retail libgpu.
		register s32 tmp CTR_PSX_REGISTER("$3") = rem;
		register s32 sh CTR_PSX_REGISTER("$2");
		register u32 stat CTR_PSX_REGISTER("$2");
		register u32 ready0 CTR_PSX_REGISTER("$3");

		CTR_PSX_KEEP_VALUE(tmp);
		sh = tmp << 4;
		rem = n - sh;
		stat = *(volatile u32 *)psxGpuStatReg;
		b = tmp;
		CTR_PSX_ORDER_VALUES(stat, b);
		ready0 = 0x04000000u;
		CTR_PSX_KEEP_VALUE(ready0);
		if ((stat & ready0) == 0)
		{
			register u32 ready1 CTR_PSX_REGISTER("$19") = 0x04000000u;

			CTR_PSX_KEEP_VALUE(ready1);
			do
			{
				if (psxGpuCheckTimeout() != 0)
				{
					return -1;
				}
			} while ((*(volatile u32 *)psxGpuStatReg & ready1) == 0);
		}
	}
	*psxGpuStatReg = 0x04000000u;
	*psxGpuDataReg = 0x01000000u;
	*psxGpuDataReg = 0xc0000000u;
	*psxGpuDataReg = *(const PsxGpuWord *)(const void *)&r->x;
	*psxGpuDataReg = *(const PsxGpuWord *)(const void *)&r->w;
	{
		// NOTE(aalhendi): Keep the VRAM-ready status value and initial mask
		// opaque to CSE so the retry loop reloads 0x08000000 into $s1.
		register u32 stat CTR_PSX_REGISTER("$2") = *(volatile u32 *)psxGpuStatReg;
		register u32 vram0 CTR_PSX_REGISTER("$3");

		CTR_PSX_KEEP_VALUE(stat);
		vram0 = 0x08000000u;
		CTR_PSX_KEEP_VALUE(vram0);
		if ((stat & vram0) == 0)
		{
			register u32 vram1 CTR_PSX_REGISTER("$17") = 0x08000000u;

			CTR_PSX_KEEP_VALUE(vram1);
			do
			{
				if (psxGpuCheckTimeout() != 0)
				{
					return -1;
				}
			} while ((*(volatile u32 *)psxGpuStatReg & vram1) == 0);
		}
	}
	{
		// NOTE(aalhendi): Materialize both -1 sentinels in $v0/$v1 so reorg
		// fills the empty-remainder branch delay slot with li $v1, -1.
		register s32 end0 CTR_PSX_REGISTER("$2");
		register s32 end1 CTR_PSX_REGISTER("$3");

		rem--;
		end0 = -1;
		CTR_PSX_ORDER_VALUES(rem, end0);
		CTR_PSX_KEEP_VALUE(end0);
		end1 = -1;
		CTR_PSX_ORDER_VALUES(end0, end1);
		CTR_PSX_KEEP_VALUE(end1);
		if (rem != end0)
		{
			do
			{
				*dst++ = *psxGpuDataReg;
			} while (--rem != end1);
		}
	}
	if (b != 0)
	{
		// NOTE(aalhendi): Split the GPU_STAT and DMA CHCR high constants and
		// preserve $s4 across the BCR shift matching retail's DMA kick.
		register u32 cmdHi CTR_PSX_REGISTER("$3") = 0x04000000u;
		volatile u32 *madr;
		register u32 chcrHi CTR_PSX_REGISTER("$4");

		CTR_PSX_KEEP_VALUE(cmdHi);
		*psxGpuStatReg = cmdHi | 3u;
		CTR_PSX_MEMORY_BARRIER();
		madr = psxGpuDmaMadr;
		chcrHi = 0x01000000u;
		*madr = (u32)dst;
		CTR_PSX_KEEP_VALUE(chcrHi);
		*psxGpuDmaBcr = (b << 16) | 16;
		CTR_PSX_KEEP_VALUE(b);
		*psxGpuDmaChcr = chcrHi | 0x200u;
	}
	return 0;
}

void psxGpuResetTimeout(void)
{
	psxGpuTimeoutLimit = VSync(-1) + 240;
	psxGpuTimeoutCount = 0;
	// NOTE(aalhendi): Keep the counter reset store ordered before the framed
	// epilogue restores $ra matching retail libgpu.
	CTR_PSX_MEMORY_BARRIER();
}

s32 psxGpuCheckTimeout(void)
{
	if (VSync(-1) > psxGpuTimeoutLimit || psxGpuTimeoutCount++ > 0xf0000)
	{
		// NOTE(aalhendi): Retail libgpu performs a discarded GPU_STAT read
		// before formatting the timeout diagnostic; keep it volatile so GCC
		// emits the load.
		(void)*(volatile u32 *)psxGpuStatReg;
		printf("GPU timeout:que=%d,stat=%08x,chcr=%08x,madr=%08x\n", (psxGpuQueHead - psxGpuQueTail) & 0x3f, *(volatile u32 *)psxGpuStatReg, *psxGpuDmaChcr,
		       *psxGpuDmaMadr);
		psxGpuSavedMask = SetIntrMask(0);
		psxGpuQueTail = 0;
		psxGpuQueHead = psxGpuQueTail;
		*psxGpuDmaChcr = 0x401u;
		*psxGpuDpcr |= 0x800u;
		*(volatile u32 *)psxGpuStatReg = 0x02000000u;
		*(volatile u32 *)psxGpuStatReg = 0x01000000u;
		SetIntrMask(psxGpuSavedMask);
		return -1;
	}
	return 0;
}
