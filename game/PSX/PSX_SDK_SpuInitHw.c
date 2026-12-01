#include "PSX_SDK_SpuInternal.h"

typedef u16 PsxSpuIoHalf CTR_MAY_ALIAS;

extern int printf(const char *fmt, ...);

s32 _spu_init(s32 cold)
{
	s32 i;
	u32 count;
	u16 *rq;
	// NOTE(aalhendi): Materialize the zero return value in $v0 ahead of the
	// trailing SPU state stores matching retail libspu.
	register s32 ret CTR_PSX_REGISTER("$2");

	*psxSpuDmaDpcr |= 0x000b0000u;
	psxSpuRevVoiceHw = 0;
	psxSpuKeyOnHw = 0;
	psxSpuTsa = 0;
	psxSpuRegs[192] = 0;
	psxSpuRegs[193] = 0;
	psxSpuRegs[213] = 0;
	psxSpuWaitReady();
	psxSpuRegs[192] = 0;
	psxSpuRegs[193] = 0;
	count = 0;
	while ((psxSpuRegs[215] & 0x7ffu) != 0)
	{
		if (++count > 3840)
		{
			printf("SPU:T/O [%s]\n", "wait (reset)");
			break;
		}
	}
	psxSpuMemMode = 2;
	psxSpuMemModePlus = 3;
	psxSpuMemModeUnit = 8;
	psxSpuMemModeUnitM = 7;
	psxSpuRegs[214] = 4;
	psxSpuRegs[194] = 0;
	psxSpuRegs[195] = 0;
	psxSpuRegs[198] = 0xffffu;
	psxSpuRegs[199] = 0xffffu;
	psxSpuRegs[204] = 0;
	psxSpuRegs[205] = 0;
	// NOTE(aalhendi): Keep the zero loop index ordered before materializing
	// psxSpuRqTable and observe i inside the loop so GCC emits the forward
	// slti/addiu loop matching retail libspu.
	i = 0;
	rq = psxSpuRqTable;
	CTR_PSX_ORDER_VALUES(rq, i);
	for (; i < 10; i++, rq++)
	{
		*rq = 0;
		CTR_PSX_OBSERVE_VALUE(i);
	}
	if (cold == 0)
	{
		volatile u16 *v;

		psxSpuTsa = 0x200;
		psxSpuRegs[200] = 0;
		psxSpuRegs[201] = 0;
		psxSpuRegs[202] = 0;
		psxSpuRegs[203] = 0;
		psxSpuRegs[216] = 0;
		psxSpuRegs[217] = 0;
		psxSpuRegs[218] = 0;
		psxSpuRegs[219] = 0;
		psxSpuWriteByIO(psxSpuInitSilence, 16);
		v = psxSpuRegs;
		for (i = 0; i < 24; i++, v += 8)
		{
			v[0] = 0;
			v[1] = 0;
			v[2] = 0x3fff;
			v[3] = 0x200;
			v[4] = 0;
			v[5] = 0;
			// NOTE(aalhendi): Keep addiu a0,a0,1 scheduled after the 6 voice
			// halfword stores matching retail libspu.
			CTR_PSX_OBSERVE_VALUE(i);
		}
		psxSpuRegs[196] = 0xffffu;
		psxSpuRegs[197] = 0xffu;
		psxSpuWaitReady();
		psxSpuWaitReady();
		psxSpuWaitReady();
		psxSpuWaitReady();
		psxSpuRegs[198] = 0xffffu;
		psxSpuRegs[199] = 0xffu;
		psxSpuWaitReady();
		psxSpuWaitReady();
		psxSpuWaitReady();
		psxSpuWaitReady();
	}
	ret = 0;
	CTR_PSX_KEEP_VALUE(ret);
	psxSpuInited = 1;
	psxSpuRegs[213] = 0xc000u;
	// NOTE(aalhendi): Keep the SPUCNT write ahead of the zero stores and keep
	// those stores ahead of the epilogue loads matching retail libspu.
	CTR_PSX_MEMORY_BARRIER();
	psxSpuEnvHw = 0;
	psxSpuIsTransferHw = 0;
	CTR_PSX_MEMORY_BARRIER();
	return ret;
}

void psxSpuWriteByIO(u8 *addr, u32 size)
{
	u16 status = psxSpuRegs[215] & 0x7ffu;
	u32 rem = size;
	const PsxSpuIoHalf *ptr = (const PsxSpuIoHalf *)(const void *)addr;

	psxSpuRegs[211] = psxSpuTsa;
	psxSpuWaitReady();
	while (rem != 0)
	{
		s32 chunk = (rem <= 64) ? (s32)rem : 64;
		s32 i;
		u32 count;
		// NOTE(aalhendi): Pin the SPUCNT read in $a0 and observe it after the
		// mask/OR so GCC emits lhu a0,426(v1); andi v0,a0,0xffcf matching retail.
		register u16 ctrl CTR_PSX_REGISTER("$4");

		for (i = 0; i < chunk; i += 2)
		{
			psxSpuRegs[212] = *ptr++;
		}
		ctrl = psxSpuRegs[213];
		psxSpuRegs[213] = (ctrl & (u16)~0x30) | 0x10;
		CTR_PSX_OBSERVE_VALUE(ctrl);
		psxSpuWaitReady();
		count = 0;
		while ((psxSpuRegs[215] & 0x400u) != 0)
		{
			if (++count > 3840)
			{
				printf("SPU:T/O [%s]\n", "wait (wrdy H -> L)");
				break;
			}
		}
		// NOTE(aalhendi): Keep rem -= chunk after the wrdy loop so GCC places
		// subu s1,s1,s0 in the psxSpuWaitReady() delay slot rather than printf.
		CTR_PSX_OBSERVE_VALUE(rem);
		rem -= (u32)chunk;
		psxSpuWaitReady();
		psxSpuWaitReady();
	}
	{
		// NOTE(aalhendi): Keep psxSpuRegs in $v0 and SPUCNT in $a0 so GCC
		// schedules andi a1,s3,0xffff into the lhu load-delay slot matching retail.
		register volatile u16 *regs CTR_PSX_REGISTER("$2") = psxSpuRegs;
		register u16 ctrl CTR_PSX_REGISTER("$4") = regs[213];
		u32 mask;
		u32 count;

		CTR_PSX_KEEP_VALUE(ctrl);
		mask = status;
		CTR_PSX_ORDER_VALUES(mask, ctrl);
		regs[213] = ctrl & (u16)~0x30;
		CTR_PSX_OBSERVE_VALUE(ctrl);
		count = 0;
		if ((regs[215] & 0x7ffu) != mask)
		{
			// NOTE(aalhendi): Prevent folding count = 0 + 1 into li v1,1 and
			// reload psxSpuRegs on each poll iteration matching retail libspu.
			CTR_PSX_KEEP_VALUE(count);
			count++;
			do
			{
				if (count > 3840)
				{
					printf("SPU:T/O [%s]\n", "wait (dmaf clear/W)");
					break;
				}
				CTR_PSX_MEMORY_BARRIER();
				count++;
			} while ((psxSpuRegs[215] & 0x7ffu) != mask);
		}
	}
}
