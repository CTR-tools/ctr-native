#ifndef NATIVE_BENCH_H
#define NATIVE_BENCH_H

#include <stdbool.h>
#include <platform/config/native_config.h>

struct NativeTrackRegistry;

// Unattended benchmark for internal measurements: `--bench-level <levelID|identity>
// [--bench-frames <n>]` starts the title's demo race (AI driver, camera following
// it) on that level as soon as the title menu is up, and exits when the demo ends.
// Combine it with --perf to record a repeatable lap without anyone at the pad.
void NativeBench_ConfigureFromArgs(int argc, char **argv);
void NativeBench_StartTiming(void);
bool NativeBench_ResolveLevel(const struct NativeTrackRegistry *registry);
bool NativeBench_FullDetail(void);
bool NativeBench_LevelMesh(void);
bool NativeBench_LevelProjection(void);
bool NativeBench_LevelRaster(void);

// Only isolated mesh and projection probes omit the playable raster path.
static inline bool NativeBench_AllowLevelRaster(void)
{
	return !NativeBench_LevelMesh() || NativeBench_LevelRaster();
}
bool NativeBench_Active(void);
bool NativeBench_Grid16(void);
bool NativeBench_ParallelSectors(void);
bool NativeBench_SunsetGrid(void);
// --bench-unpaced removes wall-clock waits and keeps loading steps repeatable.
bool NativeBench_Unpaced(void);
int NativeBench_Redraws(void);
// --play-{60,auto,unlocked} and --bench-present-{60,auto,unlocked}.
enum NativePresentationMode NativePresentation_Mode(void);
bool NativePresentation_Enabled(void);
int NativeBench_LevelID(void);
int NativeBench_RaceFrames(void);
void NativeBench_Finish(void);

#endif
