#pragma once

#include <stdbool.h>

struct GamepadSystem;
struct GameTracker;
struct NativeReplaySchedulerFrameInfo;

bool NativeTickTrace_Open(int argc, char **argv);
void NativeTickTrace_Begin(const struct GamepadSystem *pads);
void NativeTickTrace_End(const struct NativeReplaySchedulerFrameInfo *frame, const struct GameTracker *game, bool ranGameLogic);
void NativeTickTrace_Close(void);
