#include <ctr_compiler.h>
#include <macros.h>

// NOTE(aalhendi): Retail libetc keeps the 8-slot VSync callback table at
// 0x8008c734 and the VSync counter at 0x8008c754; these declarations name
// existing resident storage only.
extern void (*psxVSyncCallbacks[8])(void);
extern u32 psxVSyncCount;

void _trapIntrVSync(void)
{
	// NOTE(aalhendi): Match retail saved-register homes ($s0=slot cursor,
	// $s1=loop index) under GCC 2.8.1.
	register s32 i CTR_PSX_REGISTER("$17");
	register void (**slot)(void) CTR_PSX_REGISTER("$16");

	psxVSyncCount++;
	i = 0;
	slot = psxVSyncCallbacks;
	for (; i < 8; i++, slot++)
	{
		if (*slot != NULL)
		{
			(*slot)();
		}
	}
}

void *_setIntrVSync(s32 idx, void (*func)(void))
{
	// NOTE(aalhendi): Match retail leaf register homes ($v0=table base,
	// $a0=slot address) and offset-first pointer add order under GCC 2.8.1.
	register void (**base)(void) CTR_PSX_REGISTER("$2") = psxVSyncCallbacks;
	register void (**slot)(void) CTR_PSX_REGISTER("$4");
	void (*old)(void);

	CTR_PSX_KEEP_VALUE(base);
	CTR_PSX_ADD_POINTER_OFFSET_OFFSET_FIRST(slot, base, (u32)idx << 2);
	old = *slot;
	if (func != old)
	{
		*slot = func;
	}
	return (void *)old;
}

void _clearIntrVSyncTable(void (**buf)(void), s32 n)
{
	s32 i;

	for (i = n - 1; i != -1; i--)
	{
		*buf++ = NULL;
	}
}
