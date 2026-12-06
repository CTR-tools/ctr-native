#ifndef PLATFORM_NATIVE_MEMORY_H
#define PLATFORM_NATIVE_MEMORY_H

#include <macros.h>

void Platform_ConfigureMempackArena(void);
void Platform_RepairResidentPointers(s32 activeMempackIndex);
void *Platform_GetMempackBacking(void);
int Platform_GetMempackBackingSize(void);
// Primitive storage outside the allocator's range, for tracks denser than MEMPACK can hold.
void *Platform_GetPrimArena(int index, int *size);

// Race-lifetime storage for custom driver models and their animations, outside MEMPACK.
// Allocation returns NULL when the request does not fit; reset releases everything.
void *Platform_CharacterArenaAlloc(int size);
void Platform_ResetCharacterArena(void);
void *Platform_GetCharacterArenaBacking(void);
int Platform_GetCharacterArenaBackingSize(void);
// The leading part of the backing that holds the allocator state and live allocations.
int Platform_GetCharacterArenaUsedSize(void);

#endif
