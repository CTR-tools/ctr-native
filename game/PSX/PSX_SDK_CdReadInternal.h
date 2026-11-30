#ifndef PSX_SDK_CD_READ_INTERNAL_H
#define PSX_SDK_CD_READ_INTERNAL_H

#include <ctr_compiler.h>
#include <macros.h>
#include <psx/libcd.h>
#include <psx/libetc.h>

// NOTE(aalhendi): Retail libcd owns this 56-byte transfer state block at
// 0x8008af00; these declarations name existing storage only.
struct PsxCdReadState
{
	s32 sectors;
	u32 *volatile buf;
	u32 *volatile curBuf;
	volatile s32 mode;
	s32 sectorWords;
	volatile s32 leftSectors;
	volatile s32 lastTick;
	volatile s32 startTick;
	volatile s32 sectorPos;
	volatile s32 active;
	CdlCB savedSyncCb;
	volatile CdlCB savedReadyCb;
	void (*savedDataCb)(void);
	u8 *volatile lastResult;
};

extern struct PsxCdReadState CD_readState;
extern s32 CD_dataMode;
extern CdlCB CD_readCb;

extern void psxCdPrintf(const char *fmt, ...);
extern void psxCdFlush(void);
extern void psxCdReadSyncCb(u8 intr, u8 *result);
extern void psxCdReadReadyCb(u8 intr, u8 *result);
extern void psxCdReadDataCb(void);
extern s32 CD_read_retry(s32 mode);

#endif
