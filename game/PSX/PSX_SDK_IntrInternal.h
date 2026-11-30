#ifndef CTR_PSX_SDK_INTR_INTERNAL_H
#define CTR_PSX_SDK_INTR_INTERNAL_H

#include <ctr_compiler.h>
#include <macros.h>

// NOTE(aalhendi): Retail libetc keeps the interrupt jump table pointer, I_STAT,
// I_MASK, DPCR register pointers, timeout counter, and interrupt environment
// across 0x8008af98..0x8008c034; these declarations name existing storage only.
struct PsxIntrJumpTable
{
	const char *id;
	void *(*setDma)(s32 ch, void (*func)(void));
	void *(*setIntr)(s32 irq, void (*func)(void));
	void *(*start)(void);
	int (*stop)(void);
	void *(*setVsync)(s32 ch, void (*func)(void));
	void *(*restart)(void);
	void *env;
};

struct PsxIntrEnv
{
	u16 active;
	u16 inTrap;
	void (*callbacks[11])(void);
	u16 mask;
	u16 savedMask;
	u32 savedDpcr;
	u32 jmpBuf[12];
	u32 stack[1024];
};

extern struct PsxIntrJumpTable *psxIntrJtb;
extern volatile u16 *psxIntrStatReg;
extern volatile u16 *psxIntrMaskReg;
extern volatile u32 *psxIntrDpcrReg;
extern s32 psxIntrTimeoutCount;
extern struct PsxIntrEnv psxIntrEnv;

extern s32 setjmp(void *buf);
extern void HookEntryInt(void *buf);
extern void ResetEntryInt(void);
extern void ReturnFromException(void);
extern int EnterCriticalSection(void);
extern void ExitCriticalSection(void);
extern void _96_remove(void);
extern void *startIntrVSync(void);
extern void *startIntrDMA(void);
extern void ChangeClearPAD(s32 val);
extern void ChangeClearRCnt(s32 spec, s32 flag);
extern int printf(const char *fmt, ...);

extern int StopCallback(void);
extern int CheckCallback(void);
extern u32 SetIntrMask(u32 mask);
extern struct PsxIntrEnv *startIntr(void);
extern void trapIntr(void);
extern void *setIntr(s32 irqArg, void (*funcArg)(void));
extern struct PsxIntrEnv *stopIntr(void);
extern struct PsxIntrEnv *restartIntr(void);
extern void psxIntrZeroWords(void *dst, s32 count);

#endif
