#include <ctr_compiler.h>
#include <macros.h>

// NOTE(aalhendi): Retail libetc keeps the 8-slot VSync callback table at
// 0x8008c734, the VSync counter at 0x8008c754, and the RCnt1/VSync mode
// register pointer at 0x8008c758; these declarations name existing storage.
extern void (*psxVSyncCallbacks[8])(void);
extern u32 psxVSyncCount;
extern volatile u32 *psxVSyncReg;
extern void *InterruptCallback(s32 irq, void *func);
extern void _trapIntrVSync(void);
extern void *_setIntrVSync(s32 idx, void (*func)(void));
extern void _clearIntrVSyncTable(void (**buf)(void), s32 n);

void *startIntrVSync(void)
{
	void *setter;

	*psxVSyncReg = 0x100;
	psxVSyncCount = 0;
	_clearIntrVSyncTable(psxVSyncCallbacks, 8);
	InterruptCallback(0, (void *)_trapIntrVSync);
	setter = (void *)_setIntrVSync;
	// NOTE(aalhendi): Keep the return address materialized before the framed
	// epilogue restores $ra.
	CTR_PSX_KEEP_VALUE(setter);
	return setter;
}
