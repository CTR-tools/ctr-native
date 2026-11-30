#include "PSX_SDK_CdReadInternal.h"

void psxCdReadSyncCb(u8 intr, u8 *result)
{
	// NOTE(aalhendi): Keep the savedSyncCb pointer across CdSyncCallback and
	// step back to the struct base matching retail libcd's -40 / 36(s0) store.
	struct PsxCdReadState *st;
	CdlCB *savedSync = &CD_readState.savedSyncCb;

	(void)intr;
	(void)result;
	CTR_PSX_KEEP_VALUE(savedSync);
	CdSyncCallback(*savedSync);
	st = (struct PsxCdReadState *)(void *)((u8 *)savedSync - 40);
	CTR_PSX_KEEP_VALUE(st);
	st->active = 0;
}

void psxCdReadReadyCb(u8 intr, u8 *result)
{
	union
	{
		CdlLOC loc;
		u32 words[3];
	} header;
	// NOTE(aalhendi): Anchor CD_readState in $v1 and evaluate the byte mask
	// and CdlDataReady compare ahead of prologue saves matching retail libcd.
	register struct PsxCdReadState *st CTR_PSX_REGISTER("$3") = &CD_readState;
	register u32 i CTR_PSX_REGISTER("$4") = intr;
	register u32 readyVal CTR_PSX_REGISTER("$2") = CdlDataReady;

	CTR_PSX_KEEP_VALUE(st);
	CTR_PSX_ORDER_VALUES(st, i);
	CTR_PSX_ORDER_VALUES(i, readyVal);
	st->lastResult = result;
	if (i == readyVal)
	{
		if (st->leftSectors > 0)
		{
			// NOTE(aalhendi): Keep sectorWords in $v1 and materialize 512 in
			// $v0 after the load matching retail libcd's branch schedule.
			register s32 sw CTR_PSX_REGISTER("$3");
			s32 w512;

			CTR_PSX_MEMORY_BARRIER();
			sw = st->sectorWords;
			CTR_PSX_KEEP_VALUE(sw);
			w512 = 512;
			if (sw == w512)
			{
				u8 *posBase;

				if ((CD_dataMode & 1) != 0)
				{
					CdDataCallback(NULL);
					CdGetSector2(header.words, 3);
					CdDataSync(0);
					CdDataCallback(psxCdReadDataCb);
				}
				else
				{
					CdGetSector(header.words, 3);
				}
				{
					// NOTE(aalhendi): Load the sectorPos field address after
					// CdPosToInt returns, then step back 32 bytes into $v1 for
					// the error store matching retail libcd's base adjustment.
					s32 gotPos = CdPosToInt(&header.loc);

					posBase = (u8 *)&CD_readState + 32;
					CTR_PSX_ORDER_VALUES(gotPos, posBase);
					CTR_PSX_KEEP_VALUE(posBase);
					if (gotPos != *(volatile s32 *)(void *)posBase)
					{
						register struct PsxCdReadState *errSt CTR_PSX_REGISTER("$3");

						psxCdPrintf("CdRead: sector error\n");
						errSt = (struct PsxCdReadState *)(void *)(posBase - 32);
						CTR_PSX_KEEP_VALUE(errSt);
						errSt->leftSectors = -1;
					}
				}
			}
			if ((CD_dataMode & 1) != 0)
			{
				CdGetSector2(CD_readState.curBuf, CD_readState.sectorWords);
			}
			else
			{
				// NOTE(aalhendi): Anchor the curBuf field address in $s0 across
				// CdGetSector and step back 8 bytes to CD_readState matching
				// retail libcd's pointer advance sequence.
				u8 *curBase = (u8 *)&CD_readState + 8;
				struct PsxCdReadState *advSt;

				CTR_PSX_KEEP_VALUE(curBase);
				CdGetSector(*(u32 *volatile *)(void *)curBase, *(s32 *)(void *)(curBase + 8));
				advSt = (struct PsxCdReadState *)(void *)(curBase - 8);
				CTR_PSX_KEEP_VALUE(advSt);
				advSt->curBuf = *(u32 *volatile *)(void *)curBase + *(s32 *)(void *)(curBase + 8);
				advSt->leftSectors--;
				advSt->sectorPos++;
			}
		}
	}
	else
	{
		st->leftSectors = -1;
	}
	{
		// NOTE(aalhendi): Load CD_readState into $s0 after VSync(-1) returns
		// matching retail libcd's post-read timeout and completion check.
		s32 tick = VSync(-1);
		struct PsxCdReadState *tailSt = &CD_readState;

		CTR_PSX_ORDER_VALUES(tick, tailSt);
		CTR_PSX_KEEP_VALUE(tailSt);
		tailSt->lastTick = tick;
		if (tailSt->leftSectors < 0)
		{
			CD_read_retry(1);
		}
		if (VSync(-1) > tailSt->startTick + 1200)
		{
			tailSt->leftSectors = -1;
		}
		if (tailSt->leftSectors == 0 || VSync(-1) > tailSt->startTick + 1200)
		{
			CdReadyCallback(tailSt->savedReadyCb);
			if ((CD_dataMode & 1) != 0)
			{
				CdDataCallback(tailSt->savedDataCb);
			}
			CdSyncCallback(psxCdReadSyncCb);
			CdControlF(CdlPause, NULL);
			tailSt->active = 1;
			if (CD_readCb != NULL)
			{
				CD_readCb(tailSt->leftSectors == 0 ? CdlComplete : CdlDiskError, result);
			}
		}
	}
}

void psxCdReadDataCb(void)
{
	// NOTE(aalhendi): Anchor CD_readState in $s0 matching retail libcd's
	// base-relative offsets across the DMA completion handler.
	struct PsxCdReadState *st = &CD_readState;

	CTR_PSX_KEEP_VALUE(st);
	st->curBuf += st->sectorWords;
	st->leftSectors--;
	st->sectorPos++;
	if (st->leftSectors == 0)
	{
		CdReadyCallback(st->savedReadyCb);
		if ((CD_dataMode & 1) != 0)
		{
			CdDataCallback(st->savedDataCb);
		}
		CdSyncCallback(psxCdReadSyncCb);
		CdControlF(CdlPause, NULL);
		st->active = 1;
		if (CD_readCb != NULL)
		{
			CD_readCb(CdlComplete, st->lastResult);
		}
	}
}

s32 CD_read_retry(s32 mode)
{
	// NOTE(aalhendi): Pin mode in $s2 and zero $a0 ahead of the remaining
	// prologue saves matching retail libcd's entry sequence.
	register s32 mArg CTR_PSX_REGISTER("$18") = mode;
	register CdlCB nullCb CTR_PSX_REGISTER("$4") = NULL;
	u8 param[4];

	CTR_PSX_KEEP_VALUE(mArg);
	CTR_PSX_ORDER_VALUES(mArg, nullCb);
	CdSyncCallback(nullCb);
	CdReadyCallback(NULL);
	if ((CD_dataMode & 1) != 0)
	{
		CdDataCallback(NULL);
	}
	if ((CdStatus() & 0x10) != 0)
	{
		s32 tick;
		// NOTE(aalhendi): Anchor CD_readState in $v1 after VSync(-1) so the
		// early-return path reloads leftSectors via 20($v1) matching retail.
		register struct PsxCdReadState *st CTR_PSX_REGISTER("$3");

		if ((VSync(-1) & 0x3f) == 0)
		{
			psxCdPrintf("CdRead: Shell open...\n");
		}
		CdControlF(CdlNop, NULL);
		tick = VSync(-1);
		st = &CD_readState;
		CTR_PSX_ORDER_VALUES(tick, st);
		CTR_PSX_KEEP_VALUE(st);
		st->startTick = tick;
		st->leftSectors = -1;
		return st->leftSectors;
	}
	if (mArg != 0)
	{
		// NOTE(aalhendi): Prevent CSE from aliasing the third NULL arg to $a1
		// matching retail's move $a1, $zero / move $a2, $zero.
		register u32 cmd CTR_PSX_REGISTER("$4");
		register u8 *nullParam CTR_PSX_REGISTER("$5");

		psxCdPrintf("CdRead: retry...\n");
		cmd = CdlPause;
		nullParam = NULL;
		CTR_PSX_ORDER_VALUES(cmd, nullParam);
		CTR_PSX_FORGET_VALUE(nullParam);
		CdControl(cmd, nullParam, NULL);
		if (CdControl(CdlSetloc, (u8 *)CdLastPos(), NULL) == 0)
		{
			goto fail;
		}
	}
	psxCdFlush();
	{
		// NOTE(aalhendi): Pin the mode field pointer in $s1 and mode byte in
		// $s0 and commit param[0] before calling CdMode() matching retail.
		register volatile s32 *modePtr CTR_PSX_REGISTER("$17") = &CD_readState.mode;
		register s32 mRaw CTR_PSX_REGISTER("$16");
		u8 m;

		CTR_PSX_KEEP_VALUE(modePtr);
		mRaw = *modePtr;
		param[0] = (u8)mRaw;
		CTR_PSX_MEMORY_BARRIER();
		m = (u8)mRaw;
		if (m != CdMode() || mArg != 0)
		{
			if (CdControl(CdlSetmode, param, NULL) == 0)
			{
			fail:
			{
				// NOTE(aalhendi): Anchor CD_readState in $v0 on the shared
				// error exit so the volatile reload uses 20($v0) rather than
				// sharing the normal path's $s0 reload.
				register struct PsxCdReadState *errSt CTR_PSX_REGISTER("$2") = &CD_readState;

				CTR_PSX_KEEP_VALUE(errSt);
				errSt->leftSectors = -1;
				return errSt->leftSectors;
			}
			}
		}
	}
	{
		// NOTE(aalhendi): Order readyCb ($a0) ahead of CD_readState ($s0)
		// matching retail libcd's callback hookup and read restart sequence.
		s32 pos = CdPosToInt(CdLastPos());
		register CdlCB readyCb CTR_PSX_REGISTER("$4") = psxCdReadReadyCb;
		register struct PsxCdReadState *st CTR_PSX_REGISTER("$16") = &CD_readState;

		CTR_PSX_ORDER_VALUES(pos, readyCb);
		CTR_PSX_ORDER_VALUES(readyCb, st);
		CTR_PSX_KEEP_VALUE(st);
		st->sectorPos = pos;
		CdReadyCallback(readyCb);
		if ((CD_dataMode & 1) != 0)
		{
			CdDataCallback(psxCdReadDataCb);
		}
		st->curBuf = st->buf;
		CdControlF(CdlReadN, NULL);
		st->leftSectors = st->sectors;
		st->lastTick = VSync(-1);
		return st->leftSectors;
	}
}
