#include "PSX_SDK_CdBiosInternal.h"

static inline s32 psxCdCwZero(s32 com)
{
	// NOTE(aalhendi): Materialize each zero argument separately after com so
	// li $a0 fills the guard branch and move $a3, $zero fills the jal delay slot.
	s32 c = com;
	u8 *p;
	u8 *r;

	CTR_PSX_KEEP_VALUE(c);
	p = NULL;
	CTR_PSX_KEEP_VALUE(p);
	r = NULL;
	CTR_PSX_KEEP_VALUE(r);
	return CD_cw(c, p, r, 0);
}

s32 CD_init(void)
{
	puts("CD_init:");
	printf("addr=%08x\n", (u32)(const void *)psxCdDebugAddrs);
	CD_com = 0;
	CD_mode = 0;
	CD_cbready = NULL;
	CD_cbsync = NULL;
	CD_status1 = 0;
	CD_status = 0;
	ResetCallback();
	InterruptCallback(2, (void *)CD_InterruptHandler);
	*psxCdReg0 = 1;
	while ((*psxCdReg3 & 7u) != 0u)
	{
		*psxCdReg0 = 1;
		*psxCdReg3 = 7;
		*psxCdReg2 = 7;
	}
	{
		// NOTE(aalhendi): Interleave the initial CdlNop zero arguments with
		// CD_controllerState and register resets matching retail libcd bios.c.
		s32 c1 = CdlNop;
		u8 *p;
		volatile u8 *st;
		u8 *r;
		register volatile u8 *r0 CTR_PSX_REGISTER("$7");

		CTR_PSX_KEEP_VALUE(c1);
		p = NULL;
		CTR_PSX_KEEP_VALUE(p);
		st = CD_controllerState;
		CTR_PSX_KEEP_VALUE(st);
		st[2] = 0;
		{
			u8 z = st[2];

			CTR_PSX_ZERO_VALUE(r);
			st[1] = z;
		}
		r0 = psxCdReg0;
		st[0] = 2;
		*r0 = 0;
		*psxCdReg3 = 0;
		*CD_resetWordReg = 0x1325u;
		CD_cw(c1, p, r, 0);
	}
	if ((CD_status & 0x10u) != 0u)
	{
		psxCdCwZero(CdlNop);
	}
	if (psxCdCwZero(10) != 0)
	{
		return -1;
	}
	if (psxCdCwZero(CdlDemute) != 0)
	{
		return -1;
	}
	{
		// NOTE(aalhendi): Keep mode 0 materialized separately so move $a0, $zero
		// fills the error branch and move $a1, $zero fills jal CD_sync.
		register s32 m CTR_PSX_REGISTER("$4") = 0;

		CTR_PSX_KEEP_VALUE(m);
		if (CD_sync(m, NULL) != CdlComplete)
		{
			return -1;
		}
	}
	return 0;
}

s32 CD_datasync(s32 mode)
{
	// NOTE(aalhendi): Pin mode ($s2) and the four alarm loop invariants
	// (intStr $s0, st $s1, comStr $s3, maxCnt $s4) matching retail libcd bios.c.
	s32 m = mode;
	const char *const *intStr;
	volatile u8 *st;
	register const char *const *comStr CTR_PSX_REGISTER("$19");
	register s32 maxCnt CTR_PSX_REGISTER("$20");

	psxCdAlarmVSync = VSync(-1) + 960;
	maxCnt = 0x003c0000;
	comStr = psxCdComStr;
	st = CD_controllerState;
	intStr = psxCdIntStr;
	CTR_PSX_KEEP_VALUE(maxCnt);
	CTR_PSX_KEEP_VALUE(comStr);
	CTR_PSX_KEEP_VALUE(st);
	CTR_PSX_KEEP_VALUE(intStr);
	psxCdAlarmCount = 0;
	psxCdAlarmTag = "CD_datasync";
	for (;;)
	{
		// NOTE(aalhendi): Keep the alarm timeout result in $v0 and split the
		// counter reload/store across a barrier matching retail libcd bios.c.
		s32 cdTimeout;

		if (VSync(-1) > psxCdAlarmVSync)
		{
			goto alarm_fired;
		}
		{
			s32 c0 = psxCdAlarmCount;
			register s32 c1 CTR_PSX_REGISTER("$3") = c0;

			CTR_PSX_KEEP_VALUE(c1);
			psxCdAlarmCount = c0 + 1;
			if (c1 <= maxCnt)
			{
				goto alarm_ok;
			}
		}
	alarm_fired:
		puts(psxCdTimeoutPrefix);
		{
			// NOTE(aalhendi): Preserve retail printf argument evaluation and
			// table indexing order matching PSX_SDK_CdBios.c.
			register u32 s0 CTR_PSX_REGISTER("$4") = st[0];
			register u32 s1 CTR_PSX_REGISTER("$2");
			register const char *tag CTR_PSX_REGISTER("$5");
			const char *const *rdyPtr;
			u32 s0Off;
			const char *rdy;
			u32 comIdx;
			const char *const *syncPtr;
			const char *const *comPtr;

			s1 = st[1];
			tag = psxCdAlarmTag;
			rdyPtr = (const char *const *)((s1 << 2) + (unsigned long)intStr);
			CTR_PSX_KEEP_VALUE(rdyPtr);
			s0Off = s0 << 2;
			rdy = *rdyPtr;
			CTR_PSX_KEEP_VALUE(rdy);
			comIdx = CD_com;
			CTR_PSX_KEEP_VALUE(comIdx);
			syncPtr = (const char *const *)(s0Off + (unsigned long)intStr);
			comPtr = (const char *const *)((comIdx << 2) + (unsigned long)comStr);
			printf(psxCdTimeoutFmt, tag, *comPtr, *syncPtr, rdy);
		}
		CD_ResetController();
		cdTimeout = -1;
		goto alarm_done;
	alarm_ok:
		cdTimeout = 0;
	alarm_done:
		if (cdTimeout != 0)
		{
			return -1;
		}
		if ((*psxCdDmaChcr & 0x01000000u) == 0u)
		{
			return 0;
		}
		if (m != 0)
		{
			return 1;
		}
	}
}
