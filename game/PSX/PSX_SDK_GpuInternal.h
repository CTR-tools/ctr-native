#ifndef CTR_PSX_SDK_GPU_INTERNAL_H
#define CTR_PSX_SDK_GPU_INTERNAL_H

#include <ctr_compiler.h>
#include <macros.h>
#include <psx/libetc.h>
#include <psx/libgte.h>
#include <psx/libgpu.h>

// NOTE(aalhendi): Retail libgpu dispatches operations through these resident
// tables and environment state at 0x8008ad78..0x8008ae40; these declarations
// name existing storage only.
struct PsxGpuJumpTable
{
	void *fn0;
	void *fn1;
	s32 (*addque)(void *fn, void *arg1, s32 size, void *arg3);
	void *fn3;
	void (*cwc)(u32 cmd);
	void *fn5;
	void *otc;
	void *store;
	void *load;
	void *fn9;
	void *fn10;
	void (*clearOTagR)(u32 *ot, s32 n);
	void *fn12;
	s32 (*reset)(s32 mode);
	void *fn14;
	s32 (*sync)(s32 mode);
};

struct PsxGpuU16Rect
{
	volatile u16 x;
	volatile u16 y;
	volatile u16 w;
	volatile u16 h;
};

union PsxGpuDispEnvStorage
{
	DISPENV env;
	struct
	{
		struct PsxGpuU16Rect disp;
		struct PsxGpuU16Rect screen;
		u32 flagsWord;
	} raw;
};

struct PsxGpuEnv
{
	u8 version;
	u8 isque;
	u8 debug;
	u8 reverse;
	s16 vramW;
	s16 vramH;
	u32 drawSyncPending;
	void (*drawSyncCb)(void);
	DRAWENV drawEnv;
	union PsxGpuDispEnvStorage dispEnv;
};

struct PsxGpuMovePrim
{
	u32 tag;
	u32 code;
	u32 src;
	u32 dst;
	u32 wh;
};

struct PsxGpuHRange
{
	u16 min;
	u16 max;
};

struct PsxGpuQueEntry
{
	void (*fn)(void *arg1, s32 arg2);
	void *arg1;
	s32 arg2;
	u32 data[21];
};

extern struct PsxGpuJumpTable psxGpuJtbTable;
extern struct PsxGpuJumpTable *psxGpuJtb;
extern s32 (*psxGpuPrintf)(const char *fmt, ...);
extern struct PsxGpuEnv psxGpuEnv;
extern s32 psxGpuVramW[];
extern s32 psxGpuVramH[];
extern struct PsxGpuMovePrim psxGpuMovePrim;
extern u32 psxGpuOtTail;
extern u32 psxGpuOtHead;
extern struct PsxGpuHRange psxGpuHRange[2][5];
extern u8 psxGpuDotClock[5];

extern volatile u32 *psxGpuDataReg;
// NOTE(aalhendi): Keep psxGpuStatReg non-volatile so psxGpuWriteBuf places its
// DMA-off store in the zero-count branch delay slot; polling and back-to-back
// command sites qualify reads/writes via (volatile u32 *).
extern u32 *psxGpuStatReg;
extern volatile u32 *psxGpuDmaMadr;
extern volatile u32 *psxGpuDmaBcr;
extern volatile u32 *psxGpuDmaChcr;
extern volatile u32 *psxGpuDpcr;
extern volatile s32 psxGpuQueHead;
extern volatile s32 psxGpuQueTail;
extern u32 psxGpuSavedMaskDint;
extern u32 psxGpuSavedMask;
extern s32 psxGpuTimeoutLimit;
extern s32 psxGpuTimeoutCount;
extern u8 psxGpuParamBuf[];
extern struct PsxGpuQueEntry psxGpuQue[64];

extern void *memcpy(void *dst, const void *src, u32 n);
extern int printf(const char *fmt, ...);
extern void GPU_cw(u32 cmd);
extern s32 psxGpuResetCore(s32 mode);
extern void psxGpuFillBytes(void *dst, s32 val, s32 n);
extern void psxGpuCheckRect(const char *name, RECT16 *rect);
extern void psxGpuBuildDrawEnv(DR_ENV *drEnv, DRAWENV *env);
extern int GetVideoMode(void);
extern u32 SetIntrMask(u32 mask);
extern void *DMACallback(s32 dma, void *func);
extern s32 psxGpuAddQue(void *fn, void *arg1, s32 size, void *arg3);
extern s32 psxGpuDmaIntr(void);
extern void psxGpuResetTimeout(void);
extern s32 psxGpuCheckTimeout(void);
extern s32 psxGpuDetectVersion(s32 flags);

#endif
