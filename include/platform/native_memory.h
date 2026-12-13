#ifndef PLATFORM_NATIVE_MEMORY_H
#define PLATFORM_NATIVE_MEMORY_H

#include <macros.h>

void Platform_ConfigureMempackArena(void);
void Platform_RepairResidentPointers(s32 activeMempackIndex);
void *Platform_GetMempackBacking(void);
int Platform_GetMempackBackingSize(void);
// Primitive storage outside the allocator's range, for tracks denser than MEMPACK can hold.
void *Platform_GetPrimArena(int index, int *size);

// Level-lifetime storage, outside MEMPACK, for models the level and its packs do not bring.
// Allocation returns NULL when the request does not fit; reset releases everything.
void *Platform_ModelArenaAlloc(int size);
void Platform_ResetModelArena(void);
void *Platform_GetModelArenaBacking(void);
int Platform_GetModelArenaBackingSize(void);
// The leading part of the backing that holds the allocator state and live allocations.
int Platform_GetModelArenaUsedSize(void);

#endif
