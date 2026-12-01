#include "PSX_SDK_CdBiosInternal.h"

static inline void psxCdIntrCopyResult(u8 *dst, const u8 *src)
{
	if (dst != NULL)
	{
		s32 i = 7;

		do
		{
			*dst++ = *src++;
		} while (--i != -1);
	}
}

s32 psxCdBiosIntr(void)
{
	// NOTE(aalhendi): Retail keeps intr volatile on the stack so the double-read
	// stability loop and switch re-load it from 16($sp).
	volatile u8 intr;
	u8 res[8];
	s32 n;
	u32 err;

	*psxCdReg0 = 1;
	intr = *psxCdReg3 & 7u;
	if (intr == 0)
	{
		return 0;
	}
	err = 0;
	while (intr != (*psxCdReg3 & 7u))
	{
		intr = *psxCdReg3 & 7u;
	}
	for (n = 0; n < 8; n++)
	{
		if ((*psxCdReg0 & 0x20u) == 0)
		{
			break;
		}
		res[n] = *psxCdReg1;
	}
	{
		s32 i;

		for (i = n; i < 8; i++)
		{
			res[i] = 0;
		}
	}
	*psxCdReg0 = 1;
	*psxCdReg3 = 7;
	*psxCdReg2 = 7;

	if (intr != 3 || psxCdCmdInfo[2][CD_com] != 0)
	{
		if ((CD_status & 0x10u) == 0 && (res[0] & 0x10u) != 0)
		{
			CD_nopen++;
		}
		{
			// NOTE(aalhendi): Qualify the res[0] read as volatile so GCC retains
			// the explicit andi $v0, $v0, 0xff matching retail libcd.
			u32 s0 = *(volatile u8 *)&res[0];
			u32 s1 = res[1];

			CD_status = s0;
			CD_status1 = s1;
			err = s0 & 0x1du;
		}
	}
	if (intr == 5 && CD_debug > 0)
	{
		printf("DiskError: ");
		if (CD_debug > 0)
		{
			printf("com=%s,code=(%02x:%02x)\n", psxCdComStr[CD_com], CD_status, CD_status1);
		}
	}
	switch (intr)
	{
	case 3:
		if (err != 0)
		{
			CD_controllerState[0] = 5;
			psxCdIntrCopyResult(psxCdSyncResult, res);
			return 2;
		}
		if (psxCdCmdInfo[0][CD_com] != 0)
		{
			CD_controllerState[0] = 3;
			psxCdIntrCopyResult(psxCdSyncResult, res);
			return 1;
		}
		CD_controllerState[0] = 2;
		psxCdIntrCopyResult(psxCdSyncResult, res);
		return 2;
	case 2:
		CD_controllerState[0] = (err != 0) ? 5 : 2;
		psxCdIntrCopyResult(psxCdSyncResult, res);
		return 2;
	case 1:
		if (err != 0 && n == 1)
		{
			err = 0;
		}
		{
			// NOTE(aalhendi): Materialize the ready-state byte in $v1 before
			// addressing CD_controllerState so the store uses base+1 matching
			// retail libcd.
			register u8 val CTR_PSX_REGISTER("$3") = (err != 0) ? 5 : 1;
			volatile u8 *st;

			CTR_PSX_KEEP_VALUE(val);
			st = CD_controllerState;
			CTR_PSX_KEEP_VALUE(st);
			st[1] = val;
		}
		psxCdIntrCopyResult(psxCdReadyResult, res);
		*psxCdReg0 = 0;
		*psxCdReg3 = 0;
		return 4;
	case 4:
	{
		// NOTE(aalhendi): Materialize psxCdDataEndResult in $a0 ahead of
		// CD_controllerState so the base+2/base+1 stores match retail order.
		register u8 *dst CTR_PSX_REGISTER("$4") = psxCdDataEndResult;
		volatile u8 *st;

		CTR_PSX_KEEP_VALUE(dst);
		st = CD_controllerState;
		CTR_PSX_ORDER_VALUES(dst, st);
		CTR_PSX_KEEP_VALUE(st);
		st[1] = st[2] = 4;
		psxCdIntrCopyResult(dst, res);
	}
		psxCdIntrCopyResult(psxCdReadyResult, res);
		return 4;
	case 5:
		CD_controllerState[0] = CD_controllerState[1] = 5;
		psxCdIntrCopyResult(psxCdSyncResult, res);
		psxCdIntrCopyResult(psxCdReadyResult, res);
		return 6;
	default:
		puts("CDROM: unknown intr");
		printf("(%d)\n", intr);
		return 0;
	}
}
