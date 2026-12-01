#include "PSX_SDK_SpuInternal.h"

int SpuSetReverbModeParam(SpuReverbAttr *attr)
{
	struct PsxSpuReverbRegs param;
	// NOTE(aalhendi): Match retail PsyQ libspu register allocation across all
	// nine callee-saved registers so clearWa spills to 88(sp), revOn lands in
	// s7, and fbChanged lands in s8 without manual $30 pinning.
	register u32 mask CTR_PSX_REGISTER("$19");
	register s32 all CTR_PSX_REGISTER("$21");
	register s32 modeChanged CTR_PSX_REGISTER("$20");
	register s32 delayChanged CTR_PSX_REGISTER("$22");
	s32 fbChanged;
	s32 clearWa = 0;
	s32 revOn;

	// NOTE(aalhendi): Retail GCC 2.6.3 zeroes each boolean flag directly from
	// $zero rather than CSE-copying from an earlier zeroed register.
	CTR_PSX_ZERO_VALUE(revOn);
	CTR_PSX_ZERO_VALUE(modeChanged);
	CTR_PSX_ZERO_VALUE(delayChanged);
	CTR_PSX_ZERO_VALUE(fbChanged);
	mask = attr->mask;
	all = (mask == 0);
	param.mask = 0;

	if (all || (mask & SPU_REV_MODE) != 0)
	{
		// NOTE(aalhendi): Keep mode in s0 and the start-address table base in
		// s1 so the table pointer loads in the _SpuIsInAllocateArea_ delay slot.
		register s32 mode CTR_PSX_REGISTER("$16") = attr->mode;
		register u32 *startAddr CTR_PSX_REGISTER("$17");

		if ((mode & SPU_REV_MODE_CLEAR_WA) != 0)
		{
			mode &= ~SPU_REV_MODE_CLEAR_WA;
			clearWa = 1;
		}
		if ((u32)mode >= SPU_REV_MODE_MAX)
		{
			return -1;
		}
		startAddr = psxSpuRevStartAddr;
		if (_SpuIsInAllocateArea_(psxSpuRevStartAddr[mode]) != 0)
		{
			return -1;
		}
		modeChanged = 1;
		{
			u8 *dst = (u8 *)&param;
			s32 n = (s32)sizeof(param) - 1;
			s32 end;
			const u8 *src;
			// NOTE(aalhendi): Retail reloads psxSpuRevAttr.mode through v1
			// immediately after storing it and schedules li a3,-1 into the load
			// delay slot before indexing startAddr and psxSpuRevParam.
			register u32 modePage CTR_PSX_REGISTER("$3");
			s32 curMode;
			u32 revOffset;

			psxSpuRevAttr.mode = mode;
			CTR_PSX_MEMORY_BARRIER();
			CTR_PSX_LOAD_SYMBOL_PAGE(modePage, "psxSpuRevAttr");
			CTR_PSX_LOAD_WORD_FROM_PAGE(curMode, modePage, "psxSpuRevAttr", psxSpuRevAttr.mode);
			end = -1;
			CTR_PSX_DEPEND_VALUE(end, curMode);
			revOffset = startAddr[curMode];
			src = (const u8 *)&psxSpuRevParam[curMode];
			psxSpuRevOffsetAddr = revOffset;
			do
			{
				*dst++ = *src++;
			} while (--n != end);
		}
		switch (psxSpuRevAttr.mode)
		{
		case SPU_REV_MODE_ECHO:
			psxSpuRevAttr.feedback = 127;
			psxSpuRevAttr.delay = 127;
			break;
		case SPU_REV_MODE_DELAY:
			psxSpuRevAttr.feedback = 0;
			psxSpuRevAttr.delay = 127;
			break;
		default:
			psxSpuRevAttr.feedback = 0;
			psxSpuRevAttr.delay = 0;
			break;
		}
	}

	if (all || (mask & SPU_REV_DELAYTIME) != 0)
	{
		// NOTE(aalhendi): Load psxSpuRevAttr.mode directly via v1 and keep the
		// two bounds checks split so GCC emits retail's slti 9 / slti 7 pair
		// without collapsing into an unsigned range check or reusing a base ptr.
		register u32 modePage CTR_PSX_REGISTER("$3");
		s32 curMode;

		CTR_PSX_LOAD_SYMBOL_PAGE(modePage, "psxSpuRevAttr");
		CTR_PSX_LOAD_WORD_FROM_PAGE(curMode, modePage, "psxSpuRevAttr", psxSpuRevAttr.mode);
		if (curMode <= SPU_REV_MODE_DELAY)
		{
			if (curMode >= SPU_REV_MODE_ECHO)
			{
				s32 delay;
				s32 d13;
				s32 d12;

				delayChanged = 1;
				if (!modeChanged)
				{
					u8 *dst = (u8 *)&param;
					s32 n = (s32)sizeof(param) - 1;
					const u8 *src = (const u8 *)&psxSpuRevParam[psxSpuRevAttr.mode];

					do
					{
						*dst++ = *src++;
					} while (--n != -1);
					param.mask = 0x0c011c00u;
				}
				delay = attr->delay;
				psxSpuRevAttr.delay = delay;
				d13 = (delay << 13) / 127;
				d12 = (delay << 12) / 127;
				param.reg[10] = (u16)(d13 - param.reg[0]);
				param.reg[11] = (u16)(d12 - param.reg[1]);
				param.reg[12] = (u16)(param.reg[13] + d12);
				param.reg[16] = (u16)(param.reg[17] + d12);
				param.reg[26] = (u16)(param.reg[28] + d12);
				param.reg[27] = (u16)(param.reg[29] + d12);
			}
		}
	}

	if (all || (mask & SPU_REV_FEEDBACK) != 0)
	{
		// NOTE(aalhendi): Keep the feedback mode load in v1 with separate
		// bounds tests to match retail's branch layout and copy-loop reload.
		register u32 modePage CTR_PSX_REGISTER("$3");
		s32 curMode;

		CTR_PSX_LOAD_SYMBOL_PAGE(modePage, "psxSpuRevAttr");
		CTR_PSX_LOAD_WORD_FROM_PAGE(curMode, modePage, "psxSpuRevAttr", psxSpuRevAttr.mode);
		if (curMode <= SPU_REV_MODE_DELAY)
		{
			if (curMode >= SPU_REV_MODE_ECHO)
			{
				s32 fb;

				fbChanged = 1;
				if (!modeChanged)
				{
					if (!delayChanged)
					{
						u8 *dst = (u8 *)&param;
						s32 n = (s32)sizeof(param) - 1;
						const u8 *src = (const u8 *)&psxSpuRevParam[psxSpuRevAttr.mode];

						do
						{
							*dst++ = *src++;
						} while (--n != -1);
						param.mask = 0x80u;
					}
					else
					{
						param.mask |= 0x80u;
					}
				}
				fb = attr->feedback;
				psxSpuRevAttr.feedback = fb;
				param.reg[7] = (u16)((fb * 33024) / 127);
			}
		}
	}

	if (modeChanged)
	{
		revOn = (psxSpuSdkRegs[213] >> 7) & 1;
		if (revOn != 0)
		{
			psxSpuSdkRegs[213] &= 0xff7fu;
		}
	}
	if (!modeChanged)
	{
		if (all || (mask & SPU_REV_DEPTHL) != 0)
		{
			psxSpuSdkRegs[194] = (u16)attr->depth.left;
			psxSpuRevAttr.depth.left = attr->depth.left;
		}
		if (all || (mask & SPU_REV_DEPTHR) != 0)
		{
			psxSpuSdkRegs[195] = (u16)attr->depth.right;
			psxSpuRevAttr.depth.right = attr->depth.right;
		}
	}
	else
	{
		psxSpuSdkRegs[194] = 0;
		psxSpuSdkRegs[195] = 0;
		psxSpuRevAttr.depth.left = 0;
		psxSpuRevAttr.depth.right = 0;
	}

	// NOTE(aalhendi): Keep mask live past SPU_REV_DEPTHR so GCC masks into v0
	// instead of clobbering s3 in place.
	CTR_PSX_OBSERVE_VALUE(mask);
	if (modeChanged || delayChanged || fbChanged)
	{
		_spu_setReverbAttr(&param);
	}
	if (clearWa != 0)
	{
		SpuClearReverbWorkArea(psxSpuRevAttr.mode);
	}
	if (modeChanged)
	{
		_spu_FsetRXX(209, psxSpuRevOffsetAddr, 0);
		if (revOn != 0)
		{
			psxSpuSdkRegs[213] |= 0x80u;
		}
	}
	return 0;
}
