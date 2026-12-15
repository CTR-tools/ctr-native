#ifndef NATIVE_BENCH_H
#define NATIVE_BENCH_H

#include <stdbool.h>

// Unattended benchmark for internal measurements: `--bench-level <levelID>
// [--bench-frames <n>]` starts the title's demo race (AI driver, camera following
// it) on that level as soon as the title menu is up, and exits when the demo ends.
// Combine it with --perf to record a repeatable lap without anyone at the pad.
void NativeBench_ConfigureFromArgs(int argc, char **argv);
bool NativeBench_Active(void);
// --bench-unpaced removes wall-clock waits and keeps loading steps repeatable.
bool NativeBench_Unpaced(void);
int NativeBench_Redraws(void);
// --play-{60,auto,unlocked} and --bench-present-{60,auto,unlocked}.
enum NativePresentationMode
{
	NATIVE_PRESENT_ORIGINAL,
	NATIVE_PRESENT_60,
	NATIVE_PRESENT_AUTO,
	NATIVE_PRESENT_UNLOCKED,
};
enum NativePresentationMode NativePresentation_Mode(void);
bool NativePresentation_Enabled(void);
int NativeBench_LevelID(void);
int NativeBench_RaceFrames(void);
void NativeBench_Finish(void);

#endif
