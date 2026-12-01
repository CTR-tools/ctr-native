#include "PSX_SDK_CdBiosInternal.h"

static inline void psxCdNopReset(void)
{
	// NOTE(aalhendi): Materialize each zero argument separately after CdlNop
	// so li $a0 fills the shell-open guard branch and move $a3, $zero fills jal.
	register s32 c CTR_PSX_REGISTER("$4") = CdlNop;
	register u8 *p CTR_PSX_REGISTER("$5");
	register u8 *r CTR_PSX_REGISTER("$6");

	CTR_PSX_KEEP_VALUE(c);
	p = NULL;
	CTR_PSX_KEEP_VALUE(p);
	r = NULL;
	CTR_PSX_KEEP_VALUE(r);
	CD_cw(c, p, r, 0);
}

int CdControl(u8 com, u8 *param, u8 *result)
{
	// NOTE(aalhendi): Pin the saved retry-loop state in $s0-$s7 matching retail
	// libcd sys.c so the prologue saves interleave with invariant setup.
	register u8 *p CTR_PSX_REGISTER("$17") = param;
	register u8 *res CTR_PSX_REGISTER("$18") = result;
	register u8 rawCom CTR_PSX_REGISTER("$20") = com;
	register s32 retry CTR_PSX_REGISTER("$16");
	register u32 c CTR_PSX_REGISTER("$19");
	register const s32 *tbl CTR_PSX_REGISTER("$3");
	register CdlCB saved CTR_PSX_REGISTER("$21");
	register u32 cOff CTR_PSX_REGISTER("$2");
	register const s32 *needsLoc CTR_PSX_REGISTER("$22");
	register s32 ret CTR_PSX_REGISTER("$23");
	s32 neg1;

	retry = 3;
	c = rawCom;
	tbl = psxCdCmdNeedsLoc;
	saved = CD_cbsync;
	cOff = c << 2;
	needsLoc = (const s32 *)(const void *)((const u8 *)tbl + cOff);
	ret = 0;
	neg1 = -1;
	CTR_PSX_KEEP_VALUE(neg1);
	do
	{
		CD_cbsync = NULL;
		{
			// NOTE(aalhendi): Keep CdlNop in $t0 across the comparison matching retail.
			register u32 c1 CTR_PSX_REGISTER("$8") = CdlNop;

			CTR_PSX_KEEP_VALUE(c1);
			if (c != c1 && (*(const u8 *)&CD_status & CdlStatShellOpen) != 0u)
			{
				psxCdNopReset();
			}
		}
		if (p != NULL && *needsLoc != 0)
		{
			if (CD_cw(CdlSetloc, p, res, 0) != 0)
			{
				goto retry_next;
			}
		}
		CD_cbsync = saved;
		if (CD_cw(rawCom, p, res, 0) == 0)
		{
			goto done;
		}
	retry_next:
		retry--;
	} while (retry != neg1);
	CD_cbsync = saved;
	ret = -1;
done:
	return ret + 1;
}

int CdControlF(u8 com, u8 *param)
{
	// NOTE(aalhendi): Pin the saved retry-loop state in $s0-$s7 and let c1
	// take $s8 matching retail libcd sys.c.
	register u8 *p CTR_PSX_REGISTER("$17") = param;
	register u8 rawCom CTR_PSX_REGISTER("$19") = com;
	register s32 retry CTR_PSX_REGISTER("$16");
	u32 c1;
	register u32 c CTR_PSX_REGISTER("$18");
	register const s32 *tbl CTR_PSX_REGISTER("$3");
	register CdlCB saved CTR_PSX_REGISTER("$20");
	register u32 cOff CTR_PSX_REGISTER("$2");
	register const s32 *needsLoc CTR_PSX_REGISTER("$21");
	register s32 ret CTR_PSX_REGISTER("$22");
	register s32 neg1 CTR_PSX_REGISTER("$23");

	retry = 3;
	c1 = CdlNop;
	c = rawCom;
	tbl = psxCdCmdNeedsLoc;
	saved = CD_cbsync;
	cOff = c << 2;
	needsLoc = (const s32 *)(const void *)((const u8 *)tbl + cOff);
	ret = 0;
	neg1 = -1;
	CTR_PSX_KEEP_VALUE(neg1);
	do
	{
		CD_cbsync = NULL;
		CTR_PSX_KEEP_VALUE(c1);
		if (c != c1 && (*(const u8 *)&CD_status & CdlStatShellOpen) != 0u)
		{
			psxCdNopReset();
		}
		if (p != NULL && *needsLoc != 0)
		{
			// NOTE(aalhendi): Materialize CdlSetloc, param, and NULL result in
			// $a0/$a1/$a2 so move $a3, $zero fills jal CD_cw matching retail.
			register s32 c2 CTR_PSX_REGISTER("$4") = CdlSetloc;
			register u8 *p2 CTR_PSX_REGISTER("$5") = p;
			register u8 *r CTR_PSX_REGISTER("$6");

			CTR_PSX_KEEP_VALUE(c2);
			CTR_PSX_KEEP_VALUE(p2);
			r = NULL;
			CTR_PSX_KEEP_VALUE(r);
			if (CD_cw(c2, p2, r, 0) != 0)
			{
				goto retry_next;
			}
		}
		CD_cbsync = saved;
		if (CD_cw(rawCom, p, NULL, 1) == 0)
		{
			goto done;
		}
	retry_next:
		retry--;
	} while (retry != neg1);
	CD_cbsync = saved;
	ret = -1;
done:
	return ret + 1;
}

int CdControlB(u8 com, u8 *param, u8 *result)
{
	// NOTE(aalhendi): Pin the saved retry-loop state in $s0-$s7 and let c1
	// take $s8 matching retail libcd sys.c.
	register u8 *p CTR_PSX_REGISTER("$17") = param;
	register u8 *res CTR_PSX_REGISTER("$18") = result;
	register u8 rawCom CTR_PSX_REGISTER("$20") = com;
	register s32 retry CTR_PSX_REGISTER("$16");
	u32 c1;
	register u32 c CTR_PSX_REGISTER("$19");
	register const s32 *tbl CTR_PSX_REGISTER("$3");
	register CdlCB saved CTR_PSX_REGISTER("$21");
	register u32 cOff CTR_PSX_REGISTER("$2");
	register const s32 *needsLoc CTR_PSX_REGISTER("$22");
	register s32 neg1 CTR_PSX_REGISTER("$23");
	register s32 status CTR_PSX_REGISTER("$2");
	register s32 ret CTR_PSX_REGISTER("$2");

	retry = 3;
	c1 = CdlNop;
	c = rawCom;
	tbl = psxCdCmdNeedsLoc;
	saved = CD_cbsync;
	cOff = c << 2;
	needsLoc = (const s32 *)(const void *)((const u8 *)tbl + cOff);
	neg1 = -1;
	CTR_PSX_KEEP_VALUE(neg1);
	do
	{
		CD_cbsync = NULL;
		CTR_PSX_KEEP_VALUE(c1);
		if (c != c1 && (*(const u8 *)&CD_status & CdlStatShellOpen) != 0u)
		{
			psxCdNopReset();
		}
		if (p != NULL && *needsLoc != 0)
		{
			if (CD_cw(CdlSetloc, p, res, 0) != 0)
			{
				goto retry_next;
			}
		}
		CD_cbsync = saved;
		if (CD_cw(rawCom, p, res, 0) == 0)
		{
			status = 0;
			goto loop_done;
		}
	retry_next:
		retry--;
	} while (retry != neg1);
	CD_cbsync = saved;
	status = -1;
loop_done:
	CTR_PSX_KEEP_VALUE(status);
	{
		// NOTE(aalhendi): Initialize m0 to 0 ahead of the status branch so
		// move $a0, $zero fills the bnez delay slot instead of copying $v0.
		register s32 m0 CTR_PSX_REGISTER("$4") = 0;

		if (status == 0)
		{
			ret = (CD_sync(m0, res) == CdlComplete);
		}
		else
		{
			ret = 0;
		}
	}
	CTR_PSX_KEEP_VALUE(ret);
	return ret;
}
