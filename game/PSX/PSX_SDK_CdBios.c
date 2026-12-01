#include "PSX_SDK_CdBiosInternal.h"

// NOTE(aalhendi): Place the shared timeout strings in a dedicated rodata
// section so the linker orders them ahead of PSX_SDK_CdBiosIntr.c's strings
// and 8-byte-aligned switch jump table matching retail libcd bios.c.
const char psxCdTimeoutPrefix[16] CTR_PSX_MATCH_SECTION(".rodata.cd_timeout") = "CD timeout: ";
const char psxCdTimeoutFmt[28] CTR_PSX_MATCH_SECTION(".rodata.cd_timeout") = "%s:(%s) Sync=%s, Ready=%s\n";

static inline void psxCdCopyResultA3(const u8 *src, u8 *dst)
{
	if (dst != NULL)
	{
		s32 i = 7;
		// NOTE(aalhendi): Pin the -1 countdown sentinel in $a3 so GCC keeps it
		// inside the copy loop instead of hoisting it into a saved register.
		register s32 end CTR_PSX_REGISTER("$7") = -1;

		CTR_PSX_KEEP_VALUE(end);
		do
		{
			*dst++ = *src++;
		} while (--i != end);
	}
}

static inline void psxCdCopyResultA1(const u8 *src, u8 *dst)
{
	if (dst != NULL)
	{
		s32 i = 7;
		// NOTE(aalhendi): Pin the -1 countdown sentinel in $a1 matching CD_cw.
		register s32 end CTR_PSX_REGISTER("$5") = -1;

		CTR_PSX_KEEP_VALUE(end);
		do
		{
			*dst++ = *src++;
		} while (--i != end);
	}
}

// NOTE(aalhendi): Retail CD_sync, CD_ReadyController, and CD_cw inline the
// same alarm check; keep the counter reload/store split across a barrier and
// preserve the exact printf argument evaluation and return-value merge order.
#define PSX_CD_CHECK_ALARM(comStr, intStr, st)                                         \
	do                                                                                 \
	{                                                                                  \
		register s32 _cdTimeout CTR_PSX_REGISTER("$2");                                \
		if (VSync(-1) > psxCdAlarmVSync)                                               \
		{                                                                              \
			goto _cd_alarm_fired;                                                      \
		}                                                                              \
		{                                                                              \
			register s32 _c0 CTR_PSX_REGISTER("$2") = psxCdAlarmCount;                 \
			register s32 _c1 CTR_PSX_REGISTER("$3") = _c0;                             \
			CTR_PSX_KEEP_VALUE(_c1);                                                   \
			CTR_PSX_MEMORY_BARRIER();                                                  \
			psxCdAlarmCount = _c0 + 1;                                                 \
			if (_c1 <= 0x3c0000)                                                       \
			{                                                                          \
				goto _cd_alarm_ok;                                                     \
			}                                                                          \
		}                                                                              \
	_cd_alarm_fired:                                                                   \
		puts(psxCdTimeoutPrefix);                                                      \
		{                                                                              \
			register u32 _s0 CTR_PSX_REGISTER("$4") = (st)[0];                         \
			register u32 _s1 CTR_PSX_REGISTER("$2");                                   \
			register const char *_tag CTR_PSX_REGISTER("$5");                          \
			const char *const *_rdyPtr;                                                \
			register u32 _s0Off CTR_PSX_REGISTER("$4");                                \
			register const char *_rdy CTR_PSX_REGISTER("$3");                          \
			register u32 _comIdx CTR_PSX_REGISTER("$2");                               \
			const char *const *_syncPtr;                                               \
			const char *const *_comPtr;                                                \
			CTR_PSX_KEEP_VALUE(_s0);                                                   \
			_s1 = (st)[1];                                                             \
			_tag = psxCdAlarmTag;                                                      \
			CTR_PSX_ORDER_VALUES(_s0, _s1);                                            \
			CTR_PSX_ORDER_VALUES(_s1, _tag);                                           \
			_rdyPtr = (const char *const *)((_s1 << 2) + (unsigned long)(intStr));     \
			CTR_PSX_KEEP_VALUE(_rdyPtr);                                               \
			_s0Off = _s0 << 2;                                                         \
			CTR_PSX_ORDER_VALUES(_rdyPtr, _s0Off);                                     \
			_rdy = *_rdyPtr;                                                           \
			CTR_PSX_ORDER_VALUES(_s0Off, _rdy);                                        \
			_comIdx = CD_com;                                                          \
			CTR_PSX_ORDER_VALUES(_rdy, _comIdx);                                       \
			_syncPtr = (const char *const *)(_s0Off + (unsigned long)(intStr));        \
			CTR_PSX_ORDER_VALUES(_comIdx, _syncPtr);                                   \
			_comPtr = (const char *const *)((_comIdx << 2) + (unsigned long)(comStr)); \
			CTR_PSX_ORDER_VALUES(_syncPtr, _comPtr);                                   \
			printf(psxCdTimeoutFmt, _tag, *_comPtr, *_syncPtr, _rdy);                  \
		}                                                                              \
		CD_ResetController();                                                          \
		_cdTimeout = -1;                                                               \
		goto _cd_alarm_done;                                                           \
	_cd_alarm_ok:                                                                      \
		CTR_PSX_MEMORY_BARRIER();                                                      \
		_cdTimeout = 0;                                                                \
	_cd_alarm_done:                                                                    \
		if (_cdTimeout != 0)                                                           \
		{                                                                              \
			return -1;                                                                 \
		}                                                                              \
	} while (0)

s32 CD_sync(s32 mode, u8 *result)
{
	// NOTE(aalhendi): Hoist the string tables, controller-state pointers, and
	// CdlComplete constant into retail's saved registers before the wait loop.
	const char *const *comStr;
	register const char *const *intStr CTR_PSX_REGISTER("$20");
	register volatile u8 *st CTR_PSX_REGISTER("$18");
	register volatile u8 *st1 CTR_PSX_REGISTER("$21");
	register u32 cdlComplete CTR_PSX_REGISTER("$19");

	{
		s32 deadline = VSync(-1);

		comStr = psxCdComStr;
		CTR_PSX_KEEP_VALUE(comStr);
		intStr = psxCdIntStr;
		CTR_PSX_ORDER_VALUES(comStr, intStr);
		CTR_PSX_KEEP_VALUE(intStr);
		st = CD_controllerState;
		CTR_PSX_ORDER_VALUES(intStr, st);
		CTR_PSX_KEEP_VALUE(st);
		st1 = st + 1;
		CTR_PSX_KEEP_VALUE(st1);
		cdlComplete = 2;
		CTR_PSX_ORDER_VALUES(st1, cdlComplete);
		CTR_PSX_KEEP_VALUE(cdlComplete);
		psxCdAlarmVSync = deadline + 960;
		psxCdAlarmCount = 0;
		psxCdAlarmTag = "CD_sync";
	}
	// NOTE(aalhendi): Prevent CSE from hoisting &psxCdAlarmCount across the
	// alarm initialization into the poll loop.
	CTR_PSX_MEMORY_BARRIER();
	do
	{
		// NOTE(aalhendi): Keep mode ($s6) and result ($s7) ahead of comStr ($s8)
		// in GCC's register-priority order so all nine saved registers match.
		CTR_PSX_KEEP_VALUE(mode);
		CTR_PSX_KEEP_VALUE(mode);
		CTR_PSX_KEEP_VALUE(result);
		CTR_PSX_KEEP_VALUE(result);
		PSX_CD_CHECK_ALARM(comStr, intStr, st);
		if (CheckCallback() != 0)
		{
			u8 bank = *psxCdReg0 & 3u;
			s32 ev;

			while ((ev = psxCdBiosIntr()) != 0)
			{
				if ((ev & 4) != 0 && CD_cbready != NULL)
				{
					CD_cbready(*st1, psxCdReadyResult);
				}
				if ((ev & 2) != 0 && CD_cbsync != NULL)
				{
					CD_cbsync(*st, psxCdSyncResult);
				}
			}
			*psxCdReg0 = bank;
		}
		{
			// NOTE(aalhendi): Keep the volatile status byte load in $v0 and its
			// zero-extension in $a2, copying result into $a1 for the result copy.
			register u8 cur CTR_PSX_REGISTER("$2") = *st;
			register u32 cur32 CTR_PSX_REGISTER("$6");

			CTR_PSX_KEEP_VALUE(cur);
			cur32 = cur & 0xffu;
			if (cur32 == cdlComplete || cur32 == 5u)
			{
				register u8 *dst CTR_PSX_REGISTER("$5");

				*st = (u8)cdlComplete;
				dst = result;
				CTR_PSX_KEEP_VALUE(dst);
				psxCdCopyResultA3(psxCdSyncResult, dst);
				return (s32)cur32;
			}
		}
	} while (mode == 0);
	return 0;
}

int CD_ReadyController(int mode, u8 *result)
{
	// NOTE(aalhendi): Hoist the string tables and controller-state pointers
	// into retail's saved registers before the wait loop.
	const char *const *comStr;
	register const char *const *intStr CTR_PSX_REGISTER("$21");
	register volatile u8 *st CTR_PSX_REGISTER("$18");
	register volatile u8 *st1 CTR_PSX_REGISTER("$22");
	register volatile u8 *st2 CTR_PSX_REGISTER("$20");

	{
		s32 deadline = VSync(-1);

		comStr = psxCdComStr;
		CTR_PSX_KEEP_VALUE(comStr);
		intStr = psxCdIntStr;
		CTR_PSX_ORDER_VALUES(comStr, intStr);
		CTR_PSX_KEEP_VALUE(intStr);
		st = CD_controllerState;
		CTR_PSX_ORDER_VALUES(intStr, st);
		CTR_PSX_KEEP_VALUE(st);
		st1 = st + 1;
		CTR_PSX_KEEP_VALUE(st1);
		st2 = st + 2;
		CTR_PSX_ORDER_VALUES(st1, st2);
		CTR_PSX_KEEP_VALUE(st2);
		psxCdAlarmVSync = deadline + 960;
		psxCdAlarmCount = 0;
		psxCdAlarmTag = "CD_ready";
	}
	// NOTE(aalhendi): Prevent CSE from hoisting &psxCdAlarmCount into the loop.
	CTR_PSX_MEMORY_BARRIER();
	do
	{
		// NOTE(aalhendi): Keep result ($s3) and mode ($s7) ahead of comStr ($s8)
		// in GCC's register-priority order so all nine saved registers match.
		CTR_PSX_KEEP_VALUE(result);
		CTR_PSX_KEEP_VALUE(result);
		CTR_PSX_KEEP_VALUE(result);
		CTR_PSX_KEEP_VALUE(mode);
		CTR_PSX_KEEP_VALUE(mode);
		PSX_CD_CHECK_ALARM(comStr, intStr, st);
		if (CheckCallback() != 0)
		{
			// NOTE(aalhendi): Load reg0 into $v0 before masking into $s1 so bank
			// keeps $s1 and result takes $s3 matching retail libcd.
			register u8 raw CTR_PSX_REGISTER("$2") = *psxCdReg0;
			register u8 bank CTR_PSX_REGISTER("$17");
			s32 ev;

			CTR_PSX_KEEP_VALUE(raw);
			bank = raw & 3u;
			while ((ev = psxCdBiosIntr()) != 0)
			{
				if ((ev & 4) != 0 && CD_cbready != NULL)
				{
					CD_cbready(*st1, psxCdReadyResult);
				}
				if ((ev & 2) != 0 && CD_cbsync != NULL)
				{
					CD_cbsync(*st, psxCdSyncResult);
				}
			}
			*psxCdReg0 = bank;
		}
		{
			// NOTE(aalhendi): Keep each volatile status byte load in $v0 and its
			// masked value in $a2 matching retail's data-end and ready checks.
			register u8 cur CTR_PSX_REGISTER("$2") = *st2;
			register u32 cur32 CTR_PSX_REGISTER("$6");

			CTR_PSX_KEEP_VALUE(cur);
			cur32 = cur & 0xffu;
			if (cur32 != 0)
			{
				st[2] = 0;
				{
					// NOTE(aalhendi): Materialize psxCdDataEndResult in $a0
					// ahead of testing result so move $a1, $s3 fills the branch
					// delay slot matching retail libcd.
					register const u8 *src CTR_PSX_REGISTER("$4") = psxCdDataEndResult;

					CTR_PSX_KEEP_VALUE(src);
					if (result != NULL)
					{
						register u8 *dst CTR_PSX_REGISTER("$5") = result;
						s32 i = 7;
						register s32 end CTR_PSX_REGISTER("$7") = -1;

						CTR_PSX_KEEP_VALUE(dst);
						CTR_PSX_KEEP_VALUE(end);
						do
						{
							*dst++ = *src++;
						} while (--i != end);
					}
				}
				return (s32)cur32;
			}
			cur = st2[-1];
			CTR_PSX_KEEP_VALUE(cur);
			cur32 = cur & 0xffu;
			if (cur32 != 0)
			{
				register u8 *dst CTR_PSX_REGISTER("$5");

				st[1] = 0;
				dst = result;
				CTR_PSX_KEEP_VALUE(dst);
				psxCdCopyResultA3(psxCdReadyResult, dst);
				return (s32)cur32;
			}
			// NOTE(aalhendi): Prevent GCC from reusing $a2 as the 0 return value
			// so move $v0, $zero fills the loop-exit branch delay slot.
			CTR_PSX_KEEP_VALUE(cur32);
		}
	} while (mode == 0);
	return 0;
}

s32 CD_cw(s32 comArg, u8 *param, u8 *result, s32 noblock)
{
	u8 com = (u8)comArg;

	if (CD_debug >= 2)
	{
		printf("%s...\n", psxCdComStr[com]);
	}
	if (psxCdCmdInfo[3][com] != 0 && param == NULL)
	{
		if (CD_debug > 0)
		{
			printf("%s: no param\n", psxCdComStr[com]);
		}
		return -2;
	}
	{
		// NOTE(aalhendi): Keep both zero arguments materialized separately so
		// move $a0, $zero fills the guard branch and move $a1, $zero fills jal.
		register s32 mode0 CTR_PSX_REGISTER("$4") = 0;
		register u8 *nullRes CTR_PSX_REGISTER("$5");

		CTR_PSX_KEEP_VALUE(mode0);
		nullRes = NULL;
		CTR_PSX_ORDER_VALUES(mode0, nullRes);
		CD_sync(mode0, nullRes);
	}
	// NOTE(aalhendi): Keep param ($s0) ahead of com ($s1) in GCC's register
	// priority order matching retail's prologue save order.
	CTR_PSX_KEEP_VALUE(param);
	CTR_PSX_KEEP_VALUE(param);
	{
		// NOTE(aalhendi): Keep the zero-extended command byte in $v1 across the
		// Setloc/Setmode checks and command-flag table lookups.
		register u32 cval CTR_PSX_REGISTER("$3") = com;

		if (cval == 2u)
		{
			register s32 i CTR_PSX_REGISTER("$4");

			for (i = 0; i < 4; i++)
			{
				((u8 *)&CD_pos)[i] = param[i];
			}
			cval = com;
		}
		if (cval == 14u)
		{
			CD_mode = param[0];
		}
		{
			// NOTE(aalhendi): Pin CD_controllerState ($a1), word offset ($a0),
			// clearsReady ($v1), and paramBase ($v0) so the parameter-count
			// lookup derives paramBase via clearsReady + 256 matching retail.
			register volatile u8 *st CTR_PSX_REGISTER("$5") = CD_controllerState;
			register u32 off CTR_PSX_REGISTER("$4") = cval << 2;
			register s32 *clearsReady CTR_PSX_REGISTER("$3");
			register s32 *paramCount CTR_PSX_REGISTER("$3");

			CTR_PSX_KEEP_VALUE(st);
			st[0] = 0;
			{
				s32 clr = psxCdCmdInfo[1][cval];

				clearsReady = psxCdCmdInfo[1];
				if (clr != 0)
				{
					st[1] = 0;
				}
			}
			*psxCdReg0 = 0;
			CTR_PSX_KEEP_VALUE(clearsReady);
			{
				register s32 *paramBase CTR_PSX_REGISTER("$2") = clearsReady + 64;

				CTR_PSX_KEEP_VALUE(paramBase);
				paramCount = (s32 *)(off + (unsigned long)paramBase);
			}
			CTR_PSX_KEEP_VALUE(paramCount);
			{
				s32 nParams = *paramCount;
				register s32 i CTR_PSX_REGISTER("$4") = 0;

				if (nParams > 0)
				{
					register s32 *pCnt CTR_PSX_REGISTER("$5") = paramCount;

					do
					{
						*psxCdReg2 = param[i];
						i++;
					} while (i < *pCnt);
				}
			}
		}
	}
	CD_com = com;
	*psxCdReg1 = com;
	if (noblock != 0)
	{
		return 0;
	}
	{
		s32 deadline = VSync(-1);

		psxCdAlarmVSync = deadline + 960;
		psxCdAlarmCount = 0;
		psxCdAlarmTag = "CD_cw";
		if (CD_controllerState[0] == 0)
		{
			// NOTE(aalhendi): Hoist the string tables and state pointers into
			// retail's saved registers for the synchronous command wait loop.
			register const char *const *comStr CTR_PSX_REGISTER("$21") = psxCdComStr;
			register const char *const *intStr CTR_PSX_REGISTER("$19") = psxCdIntStr;
			volatile u8 *st = CD_controllerState;
			register volatile u8 *st1 CTR_PSX_REGISTER("$20");

			CTR_PSX_KEEP_VALUE(comStr);
			CTR_PSX_KEEP_VALUE(intStr);
			CTR_PSX_ORDER_VALUES(intStr, st);
			CTR_PSX_KEEP_VALUE(st);
			st1 = st + 1;
			CTR_PSX_KEEP_VALUE(st1);
			CTR_PSX_MEMORY_BARRIER();
			do
			{
				PSX_CD_CHECK_ALARM(comStr, intStr, st);
				if (CheckCallback() != 0)
				{
					// NOTE(aalhendi): Load reg0 into $v0 before masking into $s1
					// so bank keeps $s1 and st takes $s2 matching retail libcd.
					register u8 raw CTR_PSX_REGISTER("$2") = *psxCdReg0;
					register u8 bank CTR_PSX_REGISTER("$17");
					s32 ev;

					CTR_PSX_KEEP_VALUE(raw);
					bank = raw & 3u;
					while ((ev = psxCdBiosIntr()) != 0)
					{
						if ((ev & 4) != 0 && CD_cbready != NULL)
						{
							CD_cbready(*st1, psxCdReadyResult);
						}
						if ((ev & 2) != 0 && CD_cbsync != NULL)
						{
							CD_cbsync(*st, psxCdSyncResult);
						}
					}
					*psxCdReg0 = bank;
				}
			} while (*st == 0);
		}
	}
	{
		// NOTE(aalhendi): Stage result in $a2 matching retail's copy loop.
		register u8 *dst CTR_PSX_REGISTER("$6") = result;

		CTR_PSX_KEEP_VALUE(dst);
		psxCdCopyResultA1(psxCdSyncResult, dst);
	}
	return (CD_controllerState[0] == 5) ? -1 : 0;
}

#undef PSX_CD_CHECK_ALARM
