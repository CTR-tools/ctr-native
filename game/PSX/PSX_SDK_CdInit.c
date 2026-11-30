#include <ctr_compiler.h>
#include <macros.h>

extern void (*psxCdSyncCb)(void);
extern void (*psxCdReadyCb)(void);
extern void (*psxCdDataCb)(void);
extern s32 psxCdInitFlag;

extern int CD_init(void);
extern int LOAD_InitCDvol(void);
extern int printf(const char *fmt, ...);
extern void DeliverEvent(u32 ev, s32 spec);

int psxCdInitStep(void);
void psxCdSyncEventCb(void);
void psxCdReadyEventCb(void);
void psxCdDataEventCb(void);

int CdInit(void)
{
	int i;

	for (i = 4; i != -1; i--)
	{
		// NOTE(aalhendi): Materialize the compare constant 1 after calling
		// psxCdInitStep() and observe i before decrementing so GCC fills the
		// bne delay slot with li v0,1 matching retail libcd.
		s32 res = psxCdInitStep();
		s32 ok = 1;

		CTR_PSX_ORDER_VALUES(ok, res);
		CTR_PSX_KEEP_VALUE(ok);
		if (res == ok)
		{
			psxCdSyncCb = psxCdSyncEventCb;
			psxCdReadyCb = psxCdReadyEventCb;
			psxCdDataCb = psxCdDataEventCb;
			psxCdInitFlag = 0;
			return 1;
		}
		CTR_PSX_OBSERVE_VALUE(i);
	}
	printf("CdInit: Init failed\n");
	return 0;
}

int psxCdInitStep(void)
{
	return (CD_init() == 0) ? (LOAD_InitCDvol() == 0) : 0;
}

void psxCdSyncEventCb(void)
{
	// NOTE(aalhendi): Keep sw ra,16(sp) ahead of loading the 0xf0000003 event
	// class matching retail libcd.
	CTR_PSX_MEMORY_BARRIER();
	DeliverEvent(0xf0000003u, 0x20);
}

void psxCdReadyEventCb(void)
{
	// NOTE(aalhendi): Keep sw ra,16(sp) ahead of loading the 0xf0000003 event
	// class matching retail libcd.
	CTR_PSX_MEMORY_BARRIER();
	DeliverEvent(0xf0000003u, 0x40);
}

void psxCdDataEventCb(void)
{
	// NOTE(aalhendi): Keep sw ra,16(sp) ahead of loading the 0xf0000003 event
	// class matching retail libcd.
	CTR_PSX_MEMORY_BARRIER();
	DeliverEvent(0xf0000003u, 0x40);
}
