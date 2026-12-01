#include "PSX_SDK_SpuInternal.h"

void SpuSetKey(int on_off, unsigned int voice_bit)
{
	// NOTE(aalhendi): Pin the upper 8 voice bits in $a2 so both SPU_ON and
	// SPU_OFF branches share the retail register allocation.
	register u32 hi CTR_PSX_REGISTER("$6");

	voice_bit &= 0x00ffffffu;
	hi = voice_bit >> 16;
	if (on_off != SPU_OFF)
	{
		if (on_off != SPU_ON)
		{
			goto done;
		}
		if ((psxSpuEnv & 1u) != 0u)
		{
			// NOTE(aalhendi): Pin the deferred request table in $a0 and keep
			// the queue mask/voice updates ordered ahead of clearing opposite
			// key-off bits matching retail libspu.
			register volatile u16 *rq CTR_PSX_REGISTER("$4") = (volatile u16 *)psxSpuRqTable;

			rq[0] = (u16)voice_bit;
			rq[1] = (u16)hi;
			CTR_PSX_MEMORY_BARRIER();
			psxSpuRQMask |= 1u;
			CTR_PSX_MEMORY_BARRIER();
			psxSpuRQVoice |= voice_bit;
			CTR_PSX_MEMORY_BARRIER();
			if ((rq[2] & voice_bit) != 0u)
			{
				rq[2] &= (u16)~voice_bit;
			}
			if ((rq[3] & hi) != 0u)
			{
				// NOTE(aalhendi): Keep ~hi in $v1 so nor/and matches retail libspu.
				register u32 invHi CTR_PSX_REGISTER("$3") = ~hi;

				rq[3] &= (u16)invHi;
			}
			goto done;
		}
		{
			u32 ks = psxSpuKeyStat | voice_bit;
			volatile u16 *rxx = psxSpuSdkRegs;

			rxx[196] = (u16)voice_bit;
			rxx[197] = (u16)hi;
			psxSpuKeyStat = ks;
		}
		goto done;
	}
	if ((psxSpuEnv & 1u) != 0u)
	{
		// NOTE(aalhendi): Pin the deferred request table in $a0 and preserve
		// ~voice_bit in $v1 across the RQVoice mask and rq[0] clear.
		register volatile u16 *rq CTR_PSX_REGISTER("$4") = (volatile u16 *)psxSpuRqTable;

		rq[2] = (u16)voice_bit;
		rq[3] = (u16)hi;
		CTR_PSX_MEMORY_BARRIER();
		psxSpuRQMask |= 1u;
		CTR_PSX_MEMORY_BARRIER();
		{
			register u32 invLo CTR_PSX_REGISTER("$3") = ~voice_bit;

			psxSpuRQVoice &= invLo;
			CTR_PSX_KEEP_VALUE(invLo);
			CTR_PSX_MEMORY_BARRIER();
			if ((rq[0] & voice_bit) != 0u)
			{
				rq[0] &= (u16)invLo;
			}
		}
		if ((rq[1] & hi) != 0u)
		{
			// NOTE(aalhendi): Keep ~hi in $v1 so nor/and matches retail libspu.
			register u32 invHi CTR_PSX_REGISTER("$3") = ~hi;

			rq[1] &= (u16)invHi;
		}
		goto done;
	}
	{
		volatile u16 *rxx = psxSpuSdkRegs;

		rxx[198] = (u16)voice_bit;
		rxx[199] = (u16)hi;
		psxSpuKeyStat &= ~voice_bit;
	}
done:
	// NOTE(aalhendi): Retain the shared jr $ra epilogue across all paths.
	CTR_PSX_MEMORY_BARRIER();
}
