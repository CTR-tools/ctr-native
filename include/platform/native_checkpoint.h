#ifndef PLATFORM_NATIVE_CHECKPOINT_H
#define PLATFORM_NATIVE_CHECKPOINT_H

#include <macros.h>

// The largest capture; a buffer this big always fits one.
int NativeCheckpoint_GetSize(void);
// Returns the bytes written, which only cover the live part of the character arena;
// zero on failure.
int NativeCheckpoint_Capture(void *dst, int dstSize);
int NativeCheckpoint_Restore(const void *src, int srcSize);
#if defined(CTR_INTERNAL)
void NativeCheckpoint_OnMempackArenaReset(void);
void NativeCheckpoint_RegisterPointerSlot(void *slot);
void NativeCheckpoint_ForgetPointerSlots(const void *start, u32 size);
#endif

#endif
