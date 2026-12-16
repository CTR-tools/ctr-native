#ifndef PLATFORM_H
#define PLATFORM_H

struct PlatformMempackArena
{
	void *base;
	void *start;
	void *endOfMemory;
	int size;
	int backingSize;
};

void Platform_Init(const char *title, int width, int height);
void Platform_Shutdown(void);
void Platform_InitScratchpad(void);
const struct PlatformMempackArena *Platform_InitMempackArena(void);
const struct PlatformMempackArena *Platform_GetMempackArena(void);
void Platform_BeginFrame(void);
int Platform_BeginScene(void);
void Platform_EndScene(void);
void Platform_EndFrame(void);
void Platform_PresentVRAMDisplay(void);
void Platform_PinVRAMDisplayFrames(int frameCount);
void Platform_PinVRAMDisplayRect(int x, int y, int w, int h, int frameCount);
int Platform_GetVBlankCount(void);
void Platform_WaitUntilVBlank(int targetVBlank);
void Platform_PollHostEvents(void);
int Platform_PollInput(void);

#if defined(CTR_NATIVE)
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct NativeOverlayVar
{
	void *ptr;
	uint32_t size;
	uint32_t rangeKind;
	uint8_t zeroInit;
};

struct NativeOverlayState
{
	const struct NativeOverlayVar *vars;
	uint32_t count;
	uint8_t *snapshot;
	uint32_t snapshotSize;
	uint8_t initialized;
};

#define NATIVE_OVERLAY_FOURCC(a, b, c, d) \
	(((uint32_t)(uint8_t)(a)) | ((uint32_t)(uint8_t)(b) << 8) | ((uint32_t)(uint8_t)(c) << 16) | ((uint32_t)(uint8_t)(d) << 24))

static inline void NativeOverlay_ResetState(struct NativeOverlayState *state)
{
	uint32_t i;
	uint32_t offset = 0;

	if (state == NULL)
	{
		return;
	}

	if (!state->initialized)
	{
		uint32_t total = 0;

		for (i = 0; i < state->count; i++)
		{
			if (!state->vars[i].zeroInit)
			{
				total += state->vars[i].size;
			}
		}
		if (total > 0)
		{
			state->snapshot = (uint8_t *)malloc(total);
			if (state->snapshot == NULL)
			{
				return;
			}
			state->snapshotSize = total;
			for (i = 0; i < state->count; i++)
			{
				if (!state->vars[i].zeroInit)
				{
					memcpy(state->snapshot + offset, state->vars[i].ptr, state->vars[i].size);
					offset += state->vars[i].size;
				}
			}
		}
		state->initialized = 1;
	}

	offset = 0;
	for (i = 0; i < state->count; i++)
	{
		if (state->vars[i].zeroInit)
		{
			memset(state->vars[i].ptr, 0, state->vars[i].size);
		}
		else if (state->snapshot != NULL)
		{
			memcpy(state->vars[i].ptr, state->snapshot + offset, state->vars[i].size);
			offset += state->vars[i].size;
		}
	}
}

const struct NativeOverlayVar *OVR230_GetMutableVars(uint32_t *outCount);
const struct NativeOverlayVar *OVR231_GetMutableVars(uint32_t *outCount);
const struct NativeOverlayVar *OVR232_GetMutableVars(uint32_t *outCount);
const struct NativeOverlayVar *OVR233_GetMutableVars(uint32_t *outCount);

int NikoGetEnterKey(void);

s32 NativePlatform_PathExists(const char *path);
s32 NativePlatform_FileExists(const char *path);
s32 NativePlatform_DirectoryExists(const char *path);
s32 NativePlatform_MakeDir(const char *path);
s32 NativePlatform_CreateDirs(const char *path);
#endif

#endif
