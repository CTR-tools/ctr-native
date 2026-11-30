#include "PSX_SDK_SpuInternal.h"

u32 _SpuSetAnyVoice(s32 onOffArg, u32 voiceBitArg, s32 regLo, s32 regHi)
{
	// NOTE(aalhendi): Pin mode, voice mask, register base, and current mask
	// into $t1/$t0/$a0/$t2 matching retail libspu's leaf register allocation.
	register s32 onOff CTR_PSX_REGISTER("$9") = onOffArg;
	register u32 voiceBit CTR_PSX_REGISTER("$8");
	register volatile u16 *regs CTR_PSX_REGISTER("$4");
	register u32 cur CTR_PSX_REGISTER("$10");

	CTR_PSX_KEEP_VALUE(onOff);
	{
		// NOTE(aalhendi): Keep the masked shadow-mode flag ahead of selecting
		// the register base so GCC emits the retail bnez/lw sequence.
		u32 flag = psxSpuEnv & 1u;

		CTR_PSX_KEEP_VALUE(flag);
		if (flag != 0)
		{
			regs = psxSpuShadowRegs;
		}
		else
		{
			regs = psxSpuRegs;
		}
	}
	voiceBit = voiceBitArg;
	// NOTE(aalhendi): Observe voiceBit ahead of reading regs so GCC places
	// move $t0,$a1 into the shadow-flag bnez delay slot.
	CTR_PSX_OBSERVE_VALUE(voiceBit);
	{
		// NOTE(aalhendi): Pin the high/low register reads in $v1/$v0 and keep
		// regLo/regHi live so GCC does not hoist their << 1 shifts out of switch.
		register u32 hi CTR_PSX_REGISTER("$3") = regs[regHi];
		register u32 lo CTR_PSX_REGISTER("$2");

		CTR_PSX_KEEP_VALUE(hi);
		lo = regs[regLo];
		CTR_PSX_KEEP_VALUE(lo);
		CTR_PSX_KEEP_VALUE(regLo);
		CTR_PSX_KEEP_VALUE(regHi);
		hi = (hi & 0xffu) << 16;
		cur = lo | hi;
	}
	switch (onOff)
	{
	case 1:
		if (psxSpuEnv & 1u)
		{
			// NOTE(aalhendi): Keep the shadow base in $a1 and low pointer in
			// $v1 so GCC emits the shared shadow-table addressing sequence.
			register volatile u16 *dst CTR_PSX_REGISTER("$5") = psxSpuShadowRegs;
			register volatile u16 *pLo CTR_PSX_REGISTER("$3") = &dst[regLo];

			CTR_PSX_OBSERVE_VALUE(dst);
			*pLo |= (u16)voiceBit;
			dst[regHi] |= (u16)((voiceBit >> 16) & 0xffu);
			psxSpuRQMask |= (1u << ((regLo - 198) >> 1));
		}
		else
		{
			volatile u16 *dst = psxSpuRegs;

			dst[regLo] |= (u16)voiceBit;
			dst[regHi] |= (u16)((voiceBit >> 16) & 0xffu);
		}
		{
			// NOTE(aalhendi): Pin the 24-bit voice mask in $v0 so GCC preserves
			// voiceBit in $t0 instead of overwriting it before the merge.
			register u32 mask CTR_PSX_REGISTER("$2") = voiceBit & 0xffffffu;

			cur |= mask;
		}
		break;
	case 0:
		if (psxSpuEnv & 1u)
		{
			// NOTE(aalhendi): Pin invLo in $a0 so pLo stays in $v1 and matches
			// the retail bit-clear register allocation.
			register volatile u16 *dst CTR_PSX_REGISTER("$5") = psxSpuShadowRegs;
			register volatile u16 *pLo CTR_PSX_REGISTER("$3") = &dst[regLo];
			register u32 invLo CTR_PSX_REGISTER("$4");

			CTR_PSX_OBSERVE_VALUE(dst);
			invLo = ~voiceBit;
			*pLo &= (u16)invLo;
			dst[regHi] &= (u16) ~((voiceBit >> 16) & 0xffu);
			psxSpuRQMask |= (1u << ((regLo - 198) >> 1));
		}
		else
		{
			volatile u16 *dst = psxSpuRegs;

			dst[regLo] &= (u16)~voiceBit;
			dst[regHi] &= (u16) ~((voiceBit >> 16) & 0xffu);
		}
		{
			// NOTE(aalhendi): Pin the 24-bit voice mask in $v0 so GCC computes
			// ~mask in $v0 without clobbering voiceBit in $t0.
			register u32 mask CTR_PSX_REGISTER("$2") = voiceBit & 0xffffffu;

			cur &= ~mask;
		}
		break;
	case 8:
		if (psxSpuEnv & 1u)
		{
			// NOTE(aalhendi): Keep the high offset in $v1 and order pLo ahead
			// of adding dst so sll v0,a2,1 / addu v0,v0,a0 precedes addu v1,v1,a0.
			register volatile u16 *dst CTR_PSX_REGISTER("$4") = psxSpuShadowRegs;
			volatile u16 *pLo;
			register volatile u16 *pHi CTR_PSX_REGISTER("$3");
			register u32 offHi CTR_PSX_REGISTER("$3") = (u32)regHi << 1;

			CTR_PSX_OBSERVE_VALUE(dst);
			pLo = &dst[regLo];
			CTR_PSX_ORDER_VALUES(offHi, pLo);
			pHi = (volatile u16 *)((volatile char *)dst + offHi);
			*pLo = (u16)voiceBit;
			*pHi = (u16)((voiceBit >> 16) & 0xffu);
			psxSpuRQMask |= (1u << ((regLo - 198) >> 1));
		}
		else
		{
			volatile u16 *dst = psxSpuRegs;

			dst[regLo] = (u16)voiceBit;
			dst[regHi] = (u16)((voiceBit >> 16) & 0xffu);
		}
		{
			// NOTE(aalhendi): Pin the 24-bit mask constant in $v0 matching the
			// retail case-8 jump delay slot and final mask sequence.
			register u32 mask CTR_PSX_REGISTER("$2") = 0xffffffu;

			cur = voiceBit & mask;
		}
		break;
	}
	return cur & 0xffffffu;
}
