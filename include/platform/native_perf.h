#ifndef NATIVE_PERF_H
#define NATIVE_PERF_H

#include <macros.h>

enum NativePerfBucket
{
	NATIVE_PERF_BUCKET_GAME_LOGIC,
	NATIVE_PERF_BUCKET_RENDER_FRAME,
	NATIVE_PERF_BUCKET_MAINFRAME_SETUP,
	NATIVE_PERF_BUCKET_MAINFRAME_EFFECTS,
	NATIVE_PERF_BUCKET_MAINFRAME_HUD,
	NATIVE_PERF_BUCKET_MAINFRAME_QUEUE_INSTANCES,
	NATIVE_PERF_BUCKET_MAINFRAME_EXECUTE_INSTANCES,
	NATIVE_PERF_BUCKET_MAINFRAME_LEVEL_GEOMETRY,
	NATIVE_PERF_BUCKET_SAMPLE_LEVEL_GEOMETRY,
	NATIVE_PERF_BUCKET_LEVEL_VISIBILITY,
	NATIVE_PERF_BUCKET_LEVEL_DRAW_1P,
	NATIVE_PERF_BUCKET_SECTOR_WAIT,
	NATIVE_PERF_BUCKET_MAINFRAME_POST_LEVEL,
	NATIVE_PERF_BUCKET_MAINFRAME_REFRESHCARD,
	NATIVE_PERF_BUCKET_MAINFRAME_CLEAR_SCREEN,
	NATIVE_PERF_BUCKET_MAINFRAME_UI,
	NATIVE_PERF_BUCKET_MAINFRAME_RENDER_VSYNC,
	NATIVE_PERF_BUCKET_PLATFORM_END_FRAME,
	NATIVE_PERF_BUCKET_PLATFORM_END_SCENE,
	NATIVE_PERF_BUCKET_RENDER_SUBMIT,
	NATIVE_PERF_BUCKET_PLATFORM_BEGIN_SCENE,
	NATIVE_PERF_BUCKET_DRAW_OTAG,
	NATIVE_PERF_BUCKET_DRAW_OTAG_PARSE,
	NATIVE_PERF_BUCKET_DRAW_ALL_SPLITS,
	NATIVE_PERF_BUCKET_VERTEX_FORMATS,
	NATIVE_PERF_BUCKET_ANISOTROPY,
	NATIVE_PERF_BUCKET_SUBMIT_SPLITS,
	NATIVE_PERF_BUCKET_RENDERER_BEGIN_SCENE,
	NATIVE_PERF_BUCKET_RENDERER_UPDATE_VRAM,
	NATIVE_PERF_BUCKET_RENDERER_VERTEX_UPLOAD,
	NATIVE_PERF_BUCKET_RENDERER_DRAW_TRIANGLES,
	NATIVE_PERF_BUCKET_FRAMEBUFFER_STORE,
	NATIVE_PERF_BUCKET_FRAMEBUFFER_READBACK,
	NATIVE_PERF_BUCKET_SWAP_WINDOW,
	NATIVE_PERF_BUCKET_VSYNC_WAIT,
	NATIVE_PERF_BUCKET_AUDIO_VBLANK,
	NATIVE_PERF_BUCKET_COUNT
};

enum NativePerfDetail
{
	NATIVE_DETAIL_INSTANCE_PREPARE,
	NATIVE_DETAIL_INSTANCE_SETUP,
	NATIVE_DETAIL_INSTANCE_NATIVE,
	NATIVE_DETAIL_INSTANCE_NORMAL,
	NATIVE_DETAIL_INSTANCE_SPECIAL,
	NATIVE_DETAIL_INSTANCE_KART,
	NATIVE_DETAIL_INSTANCE_OTHER,
	NATIVE_DETAIL_INSTANCE_SAMPLE,
	NATIVE_DETAIL_GL_DRAW,
	NATIVE_DETAIL_GL_VERTICES,
	NATIVE_DETAIL_GL_INDICES,
	NATIVE_DETAIL_GL_MODELS,
	NATIVE_DETAIL_GL_MIP,
	NATIVE_DETAIL_GL_TEXTURE,
	NATIVE_DETAIL_GL_PROGRAM,
	NATIVE_DETAIL_GL_UNIFORM,
	NATIVE_DETAIL_GL_BLEND,
	NATIVE_DETAIL_GL_VRAM,
	NATIVE_DETAIL_GL_READBACK,
	NATIVE_DETAIL_GL_PRESENT_BLIT,
	NATIVE_DETAIL_GL_QUERY_POLL,
	NATIVE_DETAIL_GL_BARS,
	NATIVE_DETAIL_GL_TARGET,
	NATIVE_DETAIL_GL_SEED,
	NATIVE_DETAIL_MODEL_INDEX,
	NATIVE_DETAIL_COUNT
};

enum NativeGpuPhase
{
	NATIVE_PHASE_PREPARE,
	NATIVE_PHASE_FEED,
	NATIVE_PHASE_UPLOAD,
	NATIVE_PHASE_SUBMIT,
	NATIVE_PHASE_PRESENT,
	NATIVE_PHASE_COUNT
};

struct NativeGpuPhases
{
	double gpuMs[NATIVE_PHASE_COUNT], cpuMs[NATIVE_PHASE_COUNT];
	u32 polls;
	bool valid;
};

struct NativePerfFrameInfo
{
	s32 frameCounter;
	s32 timer;
	s32 levelID;
	s32 gameMode1;
	s32 loadingStage;
	s32 boolDemoMode;
	s32 numPlyrCurrGame;
	s32 elapsedTimeMS;
	s32 vsyncTillFlip;
	s32 vSync_between_drawSync;
	s32 frameTimer_VsyncCallback;
};

#if defined(CTR_INTERNAL)
int NativePerf_ConfigureFromArgs(int argc, char **argv);
int NativePerf_IsEnabled(void);
bool NativePerf_GpuPhasesEnabled(void);
void NativePerf_Shutdown(void);
void NativePerf_SaveSampleImage(void);
void NativePerf_BeginFrame(const struct NativePerfFrameInfo *info);
void NativePerf_EndFrame(const struct NativePerfFrameInfo *info);
u32 NativePerf_CurrentFrameIndex(void);
void NativePerf_RecordGpuFrame(u32 frameIndex, f64 gpuMs, u32 tick, const struct NativeGpuPhases *phases);
// Adds what one batch handed to the renderer to the current frame's row.
void NativePerf_CountBatch(u32 vertices, u32 splits, u32 emptyPasses);
void NativePerf_CountTick(void);
void NativePerf_CountPresent(int phase, int width, int height);
void NativePerf_RecordGrid(u32 spawned, u32 submitted, u32 moving);
// Optional --perf-detail timings on the render thread. A zero token is inactive.
u64 NativePerf_DetailStart(void);
void NativePerf_DetailEnd(enum NativePerfDetail detail, u64 start);
void NativePerf_BeginScope(enum NativePerfBucket bucket);
void NativePerf_EndScope(enum NativePerfBucket bucket);
#else
static inline u64 NativePerf_DetailStart(void) { return 0; }
static inline void NativePerf_DetailEnd(enum NativePerfDetail detail, u64 start)
{
	(void)detail;
	(void)start;
}
static inline void NativePerf_SaveSampleImage(void) {}
static inline int NativePerf_ConfigureFromArgs(int argc, char **argv)
{
	(void)argc;
	(void)argv;
	return 0;
}

static inline void NativePerf_Shutdown(void)
{
}

static inline int NativePerf_IsEnabled(void)
{
	return 0;
}

static inline void NativePerf_CountPresent(int phase, int width, int height)
{
	(void)phase;
	(void)width;
	(void)height;
}

static inline void NativePerf_CountBatch(u32 vertices, u32 splits, u32 emptyPasses)
{
	(void)emptyPasses;
	(void)vertices;
	(void)splits;
}

static inline void NativePerf_BeginFrame(const struct NativePerfFrameInfo *info)
{
	(void)info;
}

static inline void NativePerf_EndFrame(const struct NativePerfFrameInfo *info)
{
	(void)info;
}

static inline void NativePerf_RecordGpuFrame(u32 frameIndex, f64 gpuMs, u32 tick, const struct NativeGpuPhases *phases)
{
	(void)phases;
	(void)tick;
	(void)frameIndex;
	(void)gpuMs;
}

static inline void NativePerf_BeginScope(enum NativePerfBucket bucket)
{
	(void)bucket;
}

static inline void NativePerf_EndScope(enum NativePerfBucket bucket)
{
	(void)bucket;
}
#endif

#endif
