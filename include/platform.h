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
bool Platform_CanDrawSample(void);
int Platform_BeginScene(void);
void Platform_EndScene(void);
void Platform_EndFrame(void);
void Platform_PresentVRAMDisplay(void);
void Platform_PinVRAMDisplayFrames(int frameCount);
void Platform_PinVRAMDisplayRect4x3(int x, int y, int w, int h, int frameCount);
int Platform_GetVBlankCount(void);
// A seed that differs between runs; the game's own generator starts from the same state every launch.
uint32_t Platform_RandomSeed(void);
// Emits VBlanks without waiting, for a run that nobody watches.
void Platform_RequestUnpacedVBlanks(void);
// Monotonic host time, for bounding work done within one frame.
uint32_t Platform_GetTicksMS(void);
// Drops the VBlanks that are due, instead of running them at once.
void Platform_RebaseVBlanks(void);
void Platform_WaitUntilVBlank(int targetVBlank);
struct GameTracker;
typedef bool (*PlatformDrawSample)(struct GameTracker *game, int phase);
void Platform_WaitForFlip(struct GameTracker *game, int remaining, PlatformDrawSample draw);
void Platform_PollHostEvents(void);
int Platform_PollInput(void);

int NikoGetEnterKey(void);

#endif
