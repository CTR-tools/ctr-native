#ifndef CTR_SCRATCHPAD_H
#define CTR_SCRATCHPAD_H

#include <macros.h>

#define CTR_SCRATCHPAD_ADDR 0x1f800000u
#define CTR_SCRATCHPAD_SIZE 0x400u

// NOTE(aalhendi): Use these helpers when porting retail scratchpad temporaries.
// On PS1 this is hardware scratchpad RAM at 0x1f800000. On ctr-native, use the
// runtime base set by Platform_InitScratchpad; retail absolute addresses are
// translated back to offsets from the native buffer.
#if defined(CTR_NATIVE)
extern u8 *gCTRNativeScratchpadBase;
#define CTR_SCRATCHPAD_BASE                 (gCTRNativeScratchpadBase)
#else
#define CTR_SCRATCHPAD_BASE                 ((u8 *)CTR_SCRATCHPAD_ADDR)
#endif

#define CTR_SCRATCHPAD_PTR(type, offset) ((type *)(void *)(CTR_SCRATCHPAD_BASE + (offset)))

#endif
