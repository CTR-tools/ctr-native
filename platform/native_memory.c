#include <platform.h>
#include "ctr_scratchpad.h"
#include "render_bucket_scratch.h"
#include "platform/native_memory.h"
#if defined(CTR_INTERNAL)
#include "platform/native_checkpoint.h"
#endif

#include <common.h>
#include <macros.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CTR_NATIVE_MEMPACK_EXTRA_SIZE    0x600000u
#define CTR_NATIVE_MEMPACK_BUFFER_SIZE  (0x200000u + CTR_NATIVE_MEMPACK_EXTRA_SIZE)
#define CTR_NATIVE_MEMPACK_START_OFFSET 0xba9f0u
#define CTR_NATIVE_MEMPACK_SIZE         (CTR_NATIVE_MEMPACK_BUFFER_SIZE - CTR_NATIVE_MEMPACK_START_OFFSET - MEMPACK_PS1_END_GUARD_SIZE)

CTR_STATIC_ASSERT(CTR_NATIVE_MEMPACK_START_OFFSET + CTR_NATIVE_MEMPACK_SIZE + MEMPACK_PS1_END_GUARD_SIZE == CTR_NATIVE_MEMPACK_BUFFER_SIZE);

// The primitive arenas of custom tracks follow the allocator's range in the same
// backing, so checkpoints capture and relocate them with MEMPACK. The two buffers
// and the ordering tables must stay inside the 15 MiB of GPU link tokens.
#define CTR_NATIVE_PRIM_ARENA_SIZE    0x400000u
#define CTR_NATIVE_PRIM_ARENA_COUNT   2u
#define CTR_NATIVE_MEMPACK_BACKING_SIZE (CTR_NATIVE_MEMPACK_BUFFER_SIZE + CTR_NATIVE_PRIM_ARENA_COUNT * CTR_NATIVE_PRIM_ARENA_SIZE)

// Room for a full custom grid and every transformation target at about 1 MiB each,
// the estimated worst case with transferred animations.
#define CTR_NATIVE_MODEL_ARENA_SIZE      0x2000000u
#define CTR_NATIVE_MODEL_ARENA_ALIGNMENT 16u

// The cursor lives beside the bytes so checkpoints restore both together.
struct NativeModelArena
{
	u32 used;
	u32 padding[3];
	u8 bytes[CTR_NATIVE_MODEL_ARENA_SIZE];
};

union NativeScratchpadStorage
{
	u8 bytes[RENDER_BUCKET_SCRATCH_END];
	u32 words[RENDER_BUCKET_SCRATCH_END / sizeof(u32)];
};

CTR_STATIC_ASSERT(sizeof(union NativeScratchpadStorage) >= CTR_SCRATCHPAD_SIZE);

global_variable char s_mempackMemory[CTR_NATIVE_MEMPACK_BACKING_SIZE];
global_variable struct PlatformMempackArena s_mempackArena;
global_variable struct NativeModelArena s_modelArena;
global_variable union NativeScratchpadStorage s_scratchpadMemory;
u8 *gCTRNativeScratchpadBase;

void Platform_InitScratchpad(void)
{
	gCTRNativeScratchpadBase = &s_scratchpadMemory.bytes[0];
	memset(&s_scratchpadMemory, 0, sizeof(s_scratchpadMemory));

}

void *Platform_ModelArenaAlloc(int size)
{
	if (size <= 0 || (u32)size > CTR_NATIVE_MODEL_ARENA_SIZE - s_modelArena.used)
	{
		return NULL;
	}
	void *result = &s_modelArena.bytes[s_modelArena.used];
	u32 aligned = ((u32)size + CTR_NATIVE_MODEL_ARENA_ALIGNMENT - 1) & ~(CTR_NATIVE_MODEL_ARENA_ALIGNMENT - 1);
	s_modelArena.used += aligned;
	return result;
}

void Platform_ResetModelArena(void)
{
#if defined(CTR_INTERNAL)
	// Stale slots would make a checkpoint relocate whatever is loaded there next.
	NativeCheckpoint_ForgetPointerSlots(s_modelArena.bytes, s_modelArena.used);
#endif
	s_modelArena.used = 0;
}

void *Platform_GetModelArenaBacking(void)
{
	return &s_modelArena;
}

int Platform_GetModelArenaBackingSize(void)
{
	return (int)sizeof(s_modelArena);
}

int Platform_GetModelArenaUsedSize(void)
{
	return (int)(offsetof(struct NativeModelArena, bytes) + s_modelArena.used);
}

void Platform_ConfigureMempackArena(void)
{
	s_mempackArena.base = &s_mempackMemory[0];
	s_mempackArena.start = &s_mempackMemory[CTR_NATIVE_MEMPACK_START_OFFSET];
	s_mempackArena.endOfMemory = &s_mempackMemory[CTR_NATIVE_MEMPACK_BUFFER_SIZE];
	s_mempackArena.size = CTR_NATIVE_MEMPACK_SIZE;
	s_mempackArena.backingSize = CTR_NATIVE_MEMPACK_BUFFER_SIZE;
}

const struct PlatformMempackArena *Platform_InitMempackArena(void)
{
	memset(s_mempackMemory, 0, sizeof(s_mempackMemory));
	Platform_ResetModelArena();
	Platform_ConfigureMempackArena();
#if defined(CTR_INTERNAL)
	NativeCheckpoint_OnMempackArenaReset();
#endif

	return &s_mempackArena;
}

const struct PlatformMempackArena *Platform_GetMempackArena(void)
{
	return &s_mempackArena;
}

void *Platform_GetPrimArena(int index, int *size)
{
	if (index < 0 || (u32)index >= CTR_NATIVE_PRIM_ARENA_COUNT)
	{
		*size = 0;
		return NULL;
	}
	*size = (int)CTR_NATIVE_PRIM_ARENA_SIZE;
	return &s_mempackMemory[CTR_NATIVE_MEMPACK_BUFFER_SIZE + (u32)index * CTR_NATIVE_PRIM_ARENA_SIZE];
}

void *Platform_GetMempackBacking(void)
{
	return &s_mempackMemory[0];
}

int Platform_GetMempackBackingSize(void)
{
	return (int)sizeof(s_mempackMemory);
}

void Platform_RepairResidentPointers(s32 activeMempackIndex)
{
	if ((activeMempackIndex < 0) || (activeMempackIndex >= 4))
	{
		activeMempackIndex = 0;
	}

	// NOTE(aalhendi): Native keeps retail-shaped global data, but pointer aliases
	// must target this process's static storage. This also moves GCC's
	// initializer-only memcard helper global out of the live state graph so
	// checkpoints capture the actual memcard buffer.
	sdata = &sdata_static;
	sdata_static.gGT = &sdata_static.gameTracker;
	sdata_static.gGamepads = &sdata_static.gamepadSystem;
	sdata_static.PtrMempack = &sdata_static.mempack[activeMempackIndex];
	sdata_static.ptrToMemcardBuffer1 = &sdata_static.memcardBytes[0];
	sdata_static.ptrToMemcardBuffer2 = &sdata_static.memcardBytes[0];
}
