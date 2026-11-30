#include "PSX_SDK_GpuInternal.h"

union PsxGpuFlagsView
{
	u8 bytes[4];
	u32 word;
} CTR_MAY_ALIAS;

#define PSX_GPU_CLAMP(val, lo, hi) ((val) < (lo) ? (lo) : ((val) > (hi) ? (hi) : (val)))

DISPENV *PutDispEnv(DISPENV *env)
{
	// NOTE(aalhendi): Keep modeCmd in $s0 so env and &psxGpuEnv.debug take
	// $s1/$s2 and the final display-mode command moves $s0 into $a0.
	register u32 modeCmd CTR_PSX_REGISTER("$16") = 0x08000000u;

	if (psxGpuEnv.debug >= 2)
	{
		psxGpuPrintf("PutDispEnv(%08x)...\n", env);
	}
	{
		// NOTE(aalhendi): Keep the 0x05000000 GP1 command opcode materialized
		// before ORing X/Y so GCC places the final OR in the jalr delay slot.
		u32 cmd = 0x05000000u;
		u32 y = (u16)env->disp.y;
		u32 x = (u16)env->disp.x;

		CTR_PSX_KEEP_VALUE(cmd);
		psxGpuJtb->cwc(((y & 0x3ffu) << 10) | ((x & 0x3ffu) | cmd));
	}

	{
		const struct PsxGpuU16Rect *prevDisp = &psxGpuEnv.dispEnv.raw.disp;
		const union PsxGpuFlagsView *curFlags = (const union PsxGpuFlagsView *)(const void *)&env->isinter;

		if (psxGpuEnv.dispEnv.raw.flagsWord != curFlags->word || (s16)prevDisp->x != env->disp.x || (s16)prevDisp->y != env->disp.y ||
		    (s16)prevDisp->w != env->disp.w || (s16)prevDisp->h != env->disp.h)
		{
			s32 dispH;
			s32 isSmall;

			env->pad0 = (u8)GetVideoMode();
			if (env->pad0 == 1)
			{
				modeCmd |= 0x08u;
			}
			if (env->isrgb24 != 0)
			{
				modeCmd |= 0x10u;
			}
			if (env->isinter != 0)
			{
				modeCmd |= 0x20u;
			}
			if (psxGpuEnv.reverse != 0)
			{
				modeCmd |= 0x80u;
			}
			if (env->disp.w <= 280)
			{
			}
			else if (env->disp.w <= 352)
			{
				modeCmd |= 0x01u;
			}
			else if (env->disp.w <= 400)
			{
				modeCmd |= 0x40u;
			}
			else if (env->disp.w <= 560)
			{
				modeCmd |= 0x02u;
			}
			else
			{
				modeCmd |= 0x03u;
			}
			// NOTE(aalhendi): Materialize the PAL/NTSC height threshold test as
			// a single boolean so GCC emits the retail bnez + slti delay slot.
			dispH = env->disp.h;
			isSmall = (env->pad0 != 0) ? (dispH < 289) : (dispH < 257);
			CTR_PSX_KEEP_VALUE(isSmall);
			if (!isSmall)
			{
				modeCmd |= 0x24u;
			}
			psxGpuJtb->cwc(modeCmd);
			env->pad0 = 8;
		}
	}

	{
		const struct PsxGpuU16Rect *prevScr = &psxGpuEnv.dispEnv.raw.screen;

		if ((s16)prevScr->x != env->screen.x || (s16)prevScr->y != env->screen.y || (s16)prevScr->w != env->screen.w || (s16)prevScr->h != env->screen.h ||
		    env->pad0 == 8)
		{
			s32 y0;
			// NOTE(aalhendi): Keep y1 in $s2 across the horizontal range cwc()
			// call so the vertical range command reads $s2 into $v1.
			register s32 y1 CTR_PSX_REGISTER("$18");
			s32 hMode;
			s32 x0;
			s32 x1;
			s32 span;

			env->pad0 = (u8)GetVideoMode();
			y0 = env->screen.y + (env->pad0 != 0 ? 19 : 16);
			y1 = y0 + (env->screen.h != 0 ? env->screen.h : 240);
			if (env->disp.w <= 280)
			{
				hMode = 0;
			}
			else if (env->disp.w <= 352)
			{
				hMode = 1;
			}
			else if (env->disp.w <= 400)
			{
				hMode = 2;
			}
			else if (env->disp.w <= 560)
			{
				hMode = 3;
			}
			else
			{
				hMode = 4;
			}

			{
				s32 xOff = env->screen.x * psxGpuDotClock[hMode];
				s32 minX = psxGpuHRange[env->pad0][hMode].min;
				s32 maxX = psxGpuHRange[env->pad0][hMode].max;

				x0 = minX + xOff;
				span = maxX - minX;
				if (env->screen.w != 0)
				{
					span = (span * env->screen.w) >> 8;
				}
				// NOTE(aalhendi): Finalize x1 before the PAL/NTSC branch so
				// GCC keeps addu $v1,$a0,$v0 ahead of reloading env->pad0.
				x1 = x0 + span;
				CTR_PSX_KEEP_VALUE(x1);
			}

			// NOTE(aalhendi): Reload env->pad0 matching retail libgpu rather
			// than reusing the register copy cached from GetVideoMode().
			if (*(volatile u8 *)&env->pad0 != 0)
			{
				x0 = PSX_GPU_CLAMP(x0, 540, 3220);
				x1 = PSX_GPU_CLAMP(x1, x0 + (psxGpuDotClock[hMode] << 2), 3260);
				y0 = PSX_GPU_CLAMP(y0, 19, 303);
				y1 = PSX_GPU_CLAMP(y1, y0 + 2, 305);
			}
			else
			{
				x0 = PSX_GPU_CLAMP(x0, 500, 3250);
				x1 = PSX_GPU_CLAMP(x1, x0 + (psxGpuDotClock[hMode] << 2), 3290);
				y0 = PSX_GPU_CLAMP(y0, 16, 257);
				y1 = PSX_GPU_CLAMP(y1, y0 + 2, 258);
			}
			{
				// NOTE(aalhendi): Materialize hi, lo, and the 0x06000000 GP1
				// opcode in retail order so GCC places the final OR in the
				// jalr delay slot.
				u32 hi = (u32)(x1 & 0xfff) << 12;
				u32 lo = (u32)(x0 & 0xfff);
				u32 cmd;

				CTR_PSX_KEEP_VALUE(hi);
				CTR_PSX_KEEP_VALUE(lo);
				cmd = 0x06000000u;
				CTR_PSX_KEEP_VALUE(cmd);
				psxGpuJtb->cwc(hi | (lo | cmd));
			}
			{
				// NOTE(aalhendi): Pin the shifted vertical end field in $v1
				// and materialize hi, lo, and the 0x07000000 GP1 opcode in
				// retail order before the jalr delay-slot OR.
				register u32 hi CTR_PSX_REGISTER("$3") = (u32)(y1 & 0x3ff) << 10;
				u32 lo = (u32)(y0 & 0x3ff);
				u32 cmd;

				CTR_PSX_KEEP_VALUE(hi);
				CTR_PSX_KEEP_VALUE(lo);
				cmd = 0x07000000u;
				CTR_PSX_KEEP_VALUE(cmd);
				psxGpuJtb->cwc(hi | (lo | cmd));
			}
		}
	}

	memcpy(&psxGpuEnv.dispEnv, env, sizeof(DISPENV));
	return env;
}
