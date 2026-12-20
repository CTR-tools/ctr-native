/*
 * Derived from REDRIVER2/PsyCross MIT source:
 * externals/PsyCross/src/render/PsyX_render.cpp
 * See THIRD_PARTY_NOTICES.md for copyright and license details.
 */

#include <macros.h>
#include "graphics/native_fxaa.h"
#include "platform/native_renderer_types.h"
#include <SDL3/SDL.h>

#include "platform/native_gpu.h"
#include <platform/native_bench.h>
#include <platform/graphics/native_level_faces.h>
#include <platform/graphics/native_model_stream.h>
#include "platform/native_glad.h"
#include "platform/native_log.h"
#include "platform/native_perf.h"
#include "platform/native_renderer.h"
#include "platform/custom-tracks/native_track_map.h"
#include "platform/custom-characters/native_character_library.h"
#include "platform/graphics/native_render_scale.h"
#include <platform/graphics/native_vram_mirror.h>
#include "platform/config/native_config.h"

#include <assert.h>
#include <string.h>

#ifdef _WIN32
#include "platform/native_win32.h"

__declspec(dllexport) DWORD NvOptimusEnablement = 0x00000001;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;

#endif // def WIN32

#define VRAM_FORMAT          GL_RG
// NOTE(penta3): VRAM holds packed 16-bit PSX pixels as two bytes (R=low,
// G=high), uploaded as GL_RG + GL_UNSIGNED_BYTE. RG8 is the faithful storage:
// 2 bytes/texel = real PS1's 1MB VRAM, vs RG32F's 8 bytes/texel (4MB). With
// NEAREST sampling RG8 returns byte/255 exactly, identical to what the shader
// got from RG32F, so CLUT/texture-page reconstruction is unchanged.
#define VRAM_INTERNAL_FORMAT GL_RG8

extern SDL_Window *g_window;

#define NATIVE_RENDERER_LOG(fmt, ...)   Platform_Log("[CTR Renderer] " fmt, __VA_ARGS__)
#define NATIVE_RENDERER_ERROR(fmt, ...) Platform_LogError("[CTR Renderer] [%s] - " fmt, __func__, __VA_ARGS__)

#define MAX_NUM_VERTEX_BUFFERS          (2)
#define PSX_SCREEN_ASPECT               (240.0f / 320.0f) // PSX screen is mapped always to this aspect

enum
{
	NATIVE_RENDERER_STP_BIT = 0x8000,
	// Alpha of host texels without STP; full alpha marks STP texels (gte_shader_32_rgba).
	NATIVE_RENDERER_RGBA_OPAQUE_ALPHA = 254,
};

#if defined(CTR_INTERNAL)
#ifndef GL_TIME_ELAPSED
#define GL_TIME_ELAPSED 0x88BF
#endif
#define NATIVE_GPU_TIMER_QUERY_COUNT 8

// Timestamp counter queries are independent of the enclosing TIME_ELAPSED query.
enum { NATIVE_GPU_MARKS = 64, NATIVE_GL_TIMESTAMP = 0x8E28 };
static void (APIENTRY *gpuTimestamp)(GLuint, GLenum);
static void (APIENTRY *gpuQuery64)(GLuint, GLenum, u64 *);

struct NativeGpuTimerQuery
{
	GLuint id;
	u32 frameIndex;
	u32 tick;
	b32 pending;
	GLuint marks[NATIVE_GPU_MARKS];
	u64 cpu[NATIVE_GPU_MARKS];
	enum NativeGpuPhase phase[NATIVE_GPU_MARKS];
	int count;
	struct NativeGpuPhases result;
};

global_variable struct NativeGpuTimerQuery s_gpuTimerQueries[NATIVE_GPU_TIMER_QUERY_COUNT];
global_variable u32 s_gpuTimerFrameIndex;
global_variable s32 s_gpuTimerNextQuery;
global_variable b32 s_gpuTimerSupported;
global_variable b32 s_gpuTimerActive;
static struct NativeGpuTimerQuery *activePhases;

static void NativeRenderer_MarkPhase(enum NativeGpuPhase elapsed)
{
	struct NativeGpuTimerQuery *q = activePhases;
	if (!q)
	{
		return;
	}
	if (q->count == NATIVE_GPU_MARKS)
	{
		q->result.valid = false;
		activePhases = NULL;
		return;
	}
	int i = q->count++;
	q->cpu[i] = SDL_GetPerformanceCounter();
	q->phase[i] = elapsed;
	gpuTimestamp(q->marks[i], NATIVE_GL_TIMESTAMP);
}

// Only called once the last timestamp is available, or during shutdown.
static void NativeRenderer_ReadPhases(struct NativeGpuTimerQuery *q)
{
	if (!q->result.valid)
	{
		return;
	}
	const double ms = 1000.0 / SDL_GetPerformanceFrequency();
	u64 previous;
	gpuQuery64(q->marks[0], GL_QUERY_RESULT, &previous);
	for (int i = 1; i < q->count; i++)
	{
		u64 now;
		gpuQuery64(q->marks[i], GL_QUERY_RESULT, &now);
		if (now < previous)
		{
			q->result.valid = false;
			return;
		}
		enum NativeGpuPhase phase = q->phase[i];
		q->result.gpuMs[phase] += (now - previous) / 1000000.0;
		q->result.cpuMs[phase] += (q->cpu[i] - q->cpu[i - 1]) * ms;
		previous = now;
	}
}
#endif

global_variable bool s_dualSourceBlend;
global_variable BlendMode s_configuredBlend = BM_NONE;
global_variable BlendMode s_previousBlendMode = BM_NONE;
global_variable int s_previousDepthMode = 0;
global_variable int s_previousStencilMode = 0;
global_variable int s_previousScissorState = 0;
global_variable int s_previousOffscreenState = 0;
global_variable RECT16 s_previousOffscreen = {0, 0, 0, 0};

global_variable ShaderID s_previousShader = (ShaderID)-1;

global_variable TextureID s_rgLutTexture = (TextureID)-1;
global_variable TextureID s_trackMapTexture = (TextureID)-1;
global_variable TextureID s_trackPreviewTexture;
global_variable TextureID *s_characterIconTextures;
global_variable size_t s_characterIconTextureCount;
// NOTE(penta3): Single persistent VRAM texture, matching real PS1's single
// 1MB VRAM. PS1 page-flips two windows *inside* one VRAM; it never keeps two
// full copies. The old double buffer existed only to orphan the texture on the
// per-frame full re-upload, which no longer happens (we upload dirty rects).
#define NATIVE_VRAM_DIRTY_RECT_CAP 128
#define NATIVE_VRAM_TILE_SIZE      8
#define NATIVE_VRAM_TILE_COLS      (VRAM_WIDTH / NATIVE_VRAM_TILE_SIZE)
#define NATIVE_VRAM_TILE_ROWS      (VRAM_HEIGHT / NATIVE_VRAM_TILE_SIZE)
#define NATIVE_VRAM_TILE_COUNT     (NATIVE_VRAM_TILE_COLS * NATIVE_VRAM_TILE_ROWS)
#define NATIVE_VRAM_TILE_WORDS     (NATIVE_VRAM_TILE_COUNT / 32)

// NOTE(aalhendi): Native splits PS1 VRAM between a CPU mirror and one packed
// GPU texture. CPU writes are uploaded before GPU reads; GPU-newer tiles are
// resolved into the CPU mirror only when game code reads those VRAM regions.
struct NativeVramState
{
	TextureID texture;
	u16 cpuPixels[VRAM_WIDTH * VRAM_HEIGHT];
	RECT16 cpuDirtyRects[NATIVE_VRAM_DIRTY_RECT_CAP];
	u32 gpuNewerTiles[NATIVE_VRAM_TILE_WORDS];
	s32 cpuDirtyRectCount;
};

static struct NativeVramState s_canonicalVram;
static struct NativeVramState *s_sampleVram;
static struct NativeVramMirror s_sampleMirror;
static RECT16 sampleGpuWrites;
static struct NativeVramState *s_activeVram = &s_canonicalVram;
#define s_vram (*s_activeVram)

struct NativeRenderTarget
{
	TextureID texture;
	GLuint framebuffer;
	GLuint stencilBuffer;
	s32 width;
	s32 height;
};

global_variable struct NativeRenderTarget s_mainRenderTarget;
global_variable struct NativeRenderTarget s_worldEffectTarget;
static struct NativeRenderTarget s_sampleTarget;
static GLuint s_sampleFramebuffer;
global_variable GLuint s_timeStopShader;
global_variable GLuint s_fxaaShader;
global_variable struct NativeRenderTarget s_offscreenRenderTarget;

global_variable TextureID s_whiteTexture = (TextureID)-1;
global_variable TextureID s_lastBoundTexture = (TextureID)-1;

TextureID NativeRenderer_GetVRAMTexture(void)
{
	return s_vram.texture;
}

TextureID NativeRenderer_GetWhiteTexture(void)
{
	return s_whiteTexture;
}

int g_windowWidth = 0;
int g_windowHeight = 0;

global_variable int s_presentAspectW = 4;
global_variable int s_presentAspectH = 3;
global_variable SDL_Rect s_presentViewport = {0, 0, 0, 0};

int g_dbg_wireframeMode = 0;
int g_dbg_texturelessMode = 0;

int g_cfg_bilinearFiltering = 0;

// NOTE(aalhendi): Pack native RGBA render targets into the persistent RG8 VRAM
// texture on the GPU instead of a GPU-to-CPU-to-GPU round trip.
global_variable GLuint s_packShader = 0;
global_variable GLint s_packFlipYLoc = -1;
global_variable GLuint s_presentVramShader = 0;
global_variable GLint s_presentVramSourceRectLoc = -1;
global_variable GLuint s_vramQuadVAO = 0;
global_variable GLuint s_vramQuadVBO = 0;

internal int NativeRenderer_InitialiseGLContext(char *windowName, int fullscreen);
internal int NativeRenderer_InitialiseGLExt(void);
internal void NativeRenderer_DestroyTexture(TextureID texture);
internal void NativeRenderer_SetScissorState(int enable);
internal void NativeRenderer_EnableDepth(int enable);
internal void NativeRenderer_SetViewPort(int x, int y, int width, int height);
internal void NativeRenderer_SetPresentationAspect(int width, int height);
internal void NativeRenderer_UpdatePresentationViewport(void);
internal void NativeRenderer_ClearPresentationBars(void);
internal void NativeRenderer_SetWireframe(int enable);
internal void NativeRenderer_InitRenderTarget(struct NativeRenderTarget *target);
internal void NativeRenderer_DestroyRenderTarget(struct NativeRenderTarget *target);
internal void NativeRenderer_EnsureRenderTarget(struct NativeRenderTarget *target, int width, int height);
internal void NativeRenderer_BindMainRenderTarget(void);
internal void NativeRenderer_PrepareMainRenderTarget(void);
internal void NativeRenderer_MainTargetLogicalDims(int *width, int *height);
internal int NativeRenderer_ActiveScaleMode(void);
internal void NativeRenderer_DrawVRAMRegion(int x, int y, int width, int height);
internal void NativeRenderer_LoadRenderTargetFromVRAM(struct NativeRenderTarget *target, int x, int y, int sourceWidth, int sourceHeight);
#if defined(CTR_INTERNAL)
internal void NativeRenderer_ResolveGpuMeasurements(b32 waitForResults);
#endif

global_variable GLuint s_glVertexArray[2];
global_variable GLuint s_glVertexBuffer[2];
static GLuint modelElements[2];
static bool indexedBatch;
global_variable int s_curVertexBuffer = 0;
global_variable int s_boundVertexBuffer = -1;

global_variable GLuint s_glVramFramebuffer;


global_variable bool s_hiddenWindow;

void NativeRenderer_RequestHiddenWindow(void)
{
	s_hiddenWindow = true;
}

internal int NativeRenderer_InitialiseGLContext(char *windowName, int fullscreen)
{
	SDL_WindowFlags windowFlags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE;

	if (fullscreen)
	{
		windowFlags |= SDL_WINDOW_FULLSCREEN;
	}

	if (s_hiddenWindow)
	{
		windowFlags = SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN;
	}

	g_window = SDL_CreateWindow(windowName, g_windowWidth, g_windowHeight, windowFlags);

	if (g_window == NULL)
	{
		NATIVE_RENDERER_ERROR("%s\n", "Failed to initialise SDL window!");
		return 0;
	}

	int major_version = 3;
	int minor_version = 3;
	int profile = SDL_GL_CONTEXT_PROFILE_CORE;

	// find best OpenGL version
	do
	{
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, major_version);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, minor_version);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, profile);

		if (SDL_GL_CreateContext(g_window))
		{
			break;
		}

		minor_version--;

	} while (minor_version >= 0);

	if (minor_version == -1)
	{
		NATIVE_RENDERER_ERROR("%s\n", "Failed to initialise - OpenGL 3.x is not supported. Please update video drivers.");
		return 0;
	}

	return 1;
}

internal int NativeRenderer_InitialiseGLExt(void)
{
	GLenum err = gladLoadGL();

	if (err == 0)
	{
		return 0;
	}

	const char *rend = (const char *)glGetString(GL_RENDERER);
	const char *vendor = (const char *)glGetString(GL_VENDOR);
	NATIVE_RENDERER_LOG("*Video adapter: %s by %s\n", rend, vendor);

	const char *versionStr = (const char *)glGetString(GL_VERSION);
	NATIVE_RENDERER_LOG("*OpenGL version: %s\n", versionStr);

	const char *glslVersionStr = (const char *)glGetString(GL_SHADING_LANGUAGE_VERSION);
	NATIVE_RENDERER_LOG("*GLSL version: %s\n", glslVersionStr);

	return 1;
}

int NativeRenderer_InitialiseRender(char *windowName, int width, int height, int fullscreen)
{
	g_windowWidth = width;
	g_windowHeight = height;
	NativeRenderer_SetPresentationAspect(width, height);

	// Due to debugging in fullscreen
	SDL_SetHint(SDL_HINT_WINDOW_ALLOW_TOPMOST, "0");
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

	SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 1);

	if (!NativeRenderer_InitialiseGLContext(windowName, fullscreen))
	{
		NATIVE_RENDERER_ERROR("%s\n", "Failed to Initialise GL Context!");
		return 0;
	}

	if (!NativeRenderer_InitialiseGLExt())
	{
		NATIVE_RENDERER_ERROR("%s\n", "Failed to Intialise GL extensions");
		return 0;
	}

	return 1;
}

internal void NativeFilter_Shutdown(void);

#include "graphics/native_level_mesh.c"
#include "graphics/native_level_projection.c"

enum { MODEL_TRANSFORM_UNIT = LEVEL_INDEX_UNIT + 1 };
#include "graphics/native_level_commands.c"
static GLuint modelBuffer, modelTexture;

static void NativeRenderer_UploadModels(void)
{
	if (!nativeModelUploadPending)
	{
		return;
	}
	const size_t bytes = sizeof(struct NativeModelTransform);
	const size_t confirmed = nativeModels[0].transformCount;
	const size_t samples = nativeModels[1].transformCount;
	if (!modelBuffer)
	{
		glGenBuffers(1, &modelBuffer);
		glGenTextures(1, &modelTexture);
	}
	const u64 detailStart = NativePerf_DetailStart();
	glBindBuffer(GL_COPY_WRITE_BUFFER, modelBuffer);
	glBufferData(GL_COPY_WRITE_BUFFER, (confirmed + samples) * bytes, NULL, GL_STREAM_DRAW);
	if (confirmed)
	{
		glBufferSubData(GL_COPY_WRITE_BUFFER, 0, confirmed * bytes, nativeModels[0].transforms);
	}
	if (samples)
	{
		glBufferSubData(GL_COPY_WRITE_BUFFER, confirmed * bytes, samples * bytes, nativeModels[1].transforms);
	}
	glBindBuffer(GL_COPY_WRITE_BUFFER, 0);
	glActiveTexture(GL_TEXTURE0 + MODEL_TRANSFORM_UNIT);
	glBindTexture(GL_TEXTURE_BUFFER, modelTexture);
	glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, modelBuffer);
	glActiveTexture(GL_TEXTURE0);
	NativePerf_DetailEnd(NATIVE_DETAIL_GL_MODELS, detailStart);
	nativeModelUploadPending = false;
}

void NativeRenderer_Shutdown(void)
{
	NativeCommands_Shutdown();
	NativeProjection_Shutdown();
	glDeleteTextures(1, &modelTexture);
	glDeleteBuffers(1, &modelBuffer);
	modelTexture = modelBuffer = 0;
	NativeRenderer_ReleaseLevelMesh();
	glDeleteVertexArrays(2, s_glVertexArray);
	glDeleteBuffers(2, s_glVertexBuffer);
	glDeleteBuffers(2, modelElements);

	if (s_sampleVram)
	{
		NativeRenderer_DestroyRenderTarget(&s_sampleTarget);
		NativeRenderer_DestroyTexture(s_sampleVram->texture);
		glDeleteFramebuffers(1, &s_sampleFramebuffer);
		free(s_sampleVram);
		s_sampleVram = NULL;
	}
	NativeRenderer_DestroyRenderTarget(&s_mainRenderTarget);
	NativeRenderer_DestroyRenderTarget(&s_worldEffectTarget);
	glDeleteProgram(s_timeStopShader);
	NativeRenderer_DestroyRenderTarget(&s_offscreenRenderTarget);
	glDeleteProgram(s_fxaaShader);
	glDeleteFramebuffers(1, &s_glVramFramebuffer);

	NativeFilter_Shutdown();
	NativeRenderer_DestroyTexture(s_vram.texture);

	NativeRenderer_DestroyTexture(s_whiteTexture);
	NativeRenderer_DestroyTexture(s_rgLutTexture);
	NativeRenderer_DestroyTexture(s_trackMapTexture);
	NativeRenderer_DestroyTexture(s_trackPreviewTexture);
	s_trackPreviewTexture = 0;
	NativeRenderer_ClearCharacterIcons();
	glDeleteProgram(s_packShader);
	glDeleteProgram(s_presentVramShader);
	glDeleteVertexArrays(1, &s_vramQuadVAO);
	glDeleteBuffers(1, &s_vramQuadVBO);
}

#if defined(CTR_INTERNAL)
internal void NativeRenderer_ResolveGpuMeasurements(b32 waitForResults)
{
	for (s32 i = 0; i < NATIVE_GPU_TIMER_QUERY_COUNT; i++)
	{
		struct NativeGpuTimerQuery *query = &s_gpuTimerQueries[i];
		if (!query->pending)
		{
			continue;
		}

		GLint available = 0;
		if (!waitForResults)
		{
			glGetQueryObjectiv(query->id, GL_QUERY_RESULT_AVAILABLE, &available);
			if (available && query->count)
			{
				glGetQueryObjectiv(query->marks[query->count - 1], GL_QUERY_RESULT_AVAILABLE, &available);
			}
			if (!available)
			{
				query->result.polls++;
				continue;
			}
		}

		GLuint elapsedNanoseconds;
		glGetQueryObjectuiv(query->id, GL_QUERY_RESULT, &elapsedNanoseconds);
		NativeRenderer_ReadPhases(query);
		NativePerf_RecordGpuFrame(query->frameIndex, (f64)elapsedNanoseconds / 1000000.0, query->tick, &query->result);
		query->pending = false;
	}
}
#endif

static int s_requestedSwapInterval = -1;
static int s_appliedSwapInterval;

int NativeRenderer_UpdateSwapIntervalState(int swapInterval)
{
	if (swapInterval != s_requestedSwapInterval)
	{
		s_requestedSwapInterval = swapInterval;
		const bool accepted = SDL_GL_SetSwapInterval(swapInterval);
		int actual = 0;
		s_appliedSwapInterval = SDL_GL_GetSwapInterval(&actual) ? actual : (accepted ? swapInterval : 0);
	}
	return s_appliedSwapInterval;
}

static void NativeRenderer_PrepareScene(void)
{
	s_lastBoundTexture = 0;

	NativeRenderer_UpdatePresentationViewport();
	const u64 barsStart = NativePerf_DetailStart();
	NativeRenderer_ClearPresentationBars();
	NativePerf_DetailEnd(NATIVE_DETAIL_GL_BARS, barsStart);
	const u64 targetStart = NativePerf_DetailStart();
	NativeRenderer_PrepareMainRenderTarget();
	NativePerf_DetailEnd(NATIVE_DETAIL_GL_TARGET, targetStart);

	NativeRenderer_UpdateVRAM();
	const u64 seedStart = NativePerf_DetailStart();
	if (!activeDrawEnv.isbg)
	{
		// The VRAM seed samples the PSX-sized display rect regardless of the
		// (possibly scaled) main target raster; see native_render_scale.h.
		int logicalW;
		int logicalH;
		NativeRenderer_MainTargetLogicalDims(&logicalW, &logicalH);
		NativeRenderer_LoadRenderTargetFromVRAM(&s_mainRenderTarget, activeDispEnv.disp.x, activeDispEnv.disp.y,
		                                        logicalW, logicalH);
	}
	else
	{
		glClear(GL_STENCIL_BUFFER_BIT);
	}
	NativePerf_DetailEnd(NATIVE_DETAIL_GL_SEED, seedStart);
	NativeRenderer_SetViewPort(0, 0, s_mainRenderTarget.width, s_mainRenderTarget.height);

	if (g_dbg_wireframeMode)
	{
		NativeRenderer_SetWireframe(1);

		glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);
	}
}

void NativeRenderer_BeginScene(void)
{
#if defined(CTR_INTERNAL)
	const u64 pollStart = NativePerf_DetailStart();
	NativeRenderer_ResolveGpuMeasurements(false);
	NativePerf_DetailEnd(NATIVE_DETAIL_GL_QUERY_POLL, pollStart);
	const u32 gpuFrameIndex = s_gpuTimerFrameIndex++;
	if (s_gpuTimerSupported && NativePerf_IsEnabled())
	{
		struct NativeGpuTimerQuery *query = &s_gpuTimerQueries[s_gpuTimerNextQuery];
		if (!query->pending)
		{
			query->frameIndex = gpuFrameIndex;
			query->tick = NativePerf_CurrentFrameIndex();
			query->pending = true;
			// Performance flags are parsed after the GL context is initialized.
			if (NativePerf_GpuPhasesEnabled() && gpuTimestamp && gpuQuery64 && !query->marks[0])
			{
				glGenQueries(NATIVE_GPU_MARKS, query->marks);
			}
			query->count = 0;
			query->result = (struct NativeGpuPhases){.valid = query->marks[0] != 0};
			glBeginQuery(GL_TIME_ELAPSED, query->id);
			if (query->result.valid)
			{
				activePhases = query;
				NativeRenderer_MarkPhase(NATIVE_PHASE_PREPARE);
			}
			s_gpuTimerActive = true;
			s_gpuTimerNextQuery = (s_gpuTimerNextQuery + 1) % NATIVE_GPU_TIMER_QUERY_COUNT;
		}
	}
#endif

	NativePerf_BeginScope(NATIVE_PERF_BUCKET_RENDERER_BEGIN_SCENE);
	NativeRenderer_PrepareScene();
	NativeRenderer_MarkPhase(NATIVE_PHASE_PREPARE);
	NativePerf_EndScope(NATIVE_PERF_BUCKET_RENDERER_BEGIN_SCENE);
}

void NativeRenderer_EndGpuFrame(void)
{
#if defined(CTR_INTERNAL)
	if (s_gpuTimerActive)
	{
		NativeRenderer_MarkPhase(NATIVE_PHASE_PRESENT);
		activePhases = NULL;
		glEndQuery(GL_TIME_ELAPSED);
		s_gpuTimerActive = false;
	}
#endif
}

void NativeRenderer_FinishGpuMeasurements(void)
{
#if defined(CTR_INTERNAL)
	NativeRenderer_EndGpuFrame();
	if (!s_gpuTimerSupported)
	{
		return;
	}

	NativeRenderer_ResolveGpuMeasurements(true);
	for (s32 i = 0; i < NATIVE_GPU_TIMER_QUERY_COUNT; i++)
	{
		glDeleteQueries(1, &s_gpuTimerQueries[i].id);
		if (s_gpuTimerQueries[i].marks[0])
		{
			glDeleteQueries(NATIVE_GPU_MARKS, s_gpuTimerQueries[i].marks);
		}
	}
	SDL_memset(s_gpuTimerQueries, 0, sizeof(s_gpuTimerQueries));
	s_gpuTimerSupported = false;
#endif
}

void NativeRenderer_EndScene(void)
{
	if (s_previousOffscreenState)
	{
		NativeRenderer_SetOffscreenState(&s_previousOffscreen, 0);
	}

	if (g_dbg_wireframeMode)
	{
		NativeRenderer_SetWireframe(0);
	}

	glBindVertexArray(0);
}

//----------------------------------------------------------------------------------------

global_variable u8 rgLUT[LUT_WIDTH * LUT_HEIGHT * sizeof(u32)];

internal int NativeRenderer_IntAbs(int value)
{
	return value < 0 ? -value : value;
}

internal int NativeRenderer_GCD(int a, int b)
{
	a = NativeRenderer_IntAbs(a);
	b = NativeRenderer_IntAbs(b);

	while (b != 0)
	{
		int t = a % b;
		a = b;
		b = t;
	}

	return a;
}

internal void NativeRenderer_SetPresentationAspect(int width, int height)
{
	const int divisor = NativeRenderer_GCD(width, height);

	if ((width <= 0) || (height <= 0) || (divisor <= 0))
	{
		return;
	}

	s_presentAspectW = width / divisor;
	s_presentAspectH = height / divisor;
}

internal void NativeRenderer_UpdatePresentationViewport(void)
{
	int viewportW;
	int viewportH;
	int effAspectW = s_presentAspectW;
	int effAspectH = s_presentAspectH;

	switch (g_config.aspectRatio)
	{
		case 1: effAspectW = 16; effAspectH = 9;  break;
		case 2: effAspectW = 16; effAspectH = 10; break;
		case 3: effAspectW = 64; effAspectH = 27; break;
		default: break; // 4:3 — keep defaults from SetPresentationAspect
	}

	if ((g_windowWidth <= 0) || (g_windowHeight <= 0) || (effAspectW <= 0) || (effAspectH <= 0))
	{
		s_presentViewport.x = 0;
		s_presentViewport.y = 0;
		s_presentViewport.w = g_windowWidth;
		s_presentViewport.h = g_windowHeight;
		return;
	}

	viewportW = g_windowWidth;
	viewportH = (viewportW * effAspectH) / effAspectW;

	if (viewportH > g_windowHeight)
	{
		viewportH = g_windowHeight;
		viewportW = (viewportH * effAspectW) / effAspectH;
	}

	if (viewportW < 1)
	{
		viewportW = 1;
	}
	if (viewportH < 1)
	{
		viewportH = 1;
	}

	s_presentViewport.w = viewportW;
	s_presentViewport.h = viewportH;
	s_presentViewport.x = (g_windowWidth - viewportW) / 2;
	s_presentViewport.y = (g_windowHeight - viewportH) / 2;
}

internal void NativeRenderer_InitRenderTarget(struct NativeRenderTarget *target)
{
	target->texture = (TextureID)-1;
	glGenTextures(1, &target->texture);
	glBindTexture(GL_TEXTURE_2D, target->texture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glBindTexture(GL_TEXTURE_2D, 0);

	glGenRenderbuffers(1, &target->stencilBuffer);
	glBindRenderbuffer(GL_RENDERBUFFER, target->stencilBuffer);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_STENCIL_INDEX8, 1, 1);
	glBindRenderbuffer(GL_RENDERBUFFER, 0);

	glGenFramebuffers(1, &target->framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, target->framebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target->texture, 0);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_RENDERBUFFER, target->stencilBuffer);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
	{
		NATIVE_RENDERER_ERROR("%s\n", "failed to create RGBA/stencil render target");
	}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

internal void NativeRenderer_DestroyRenderTarget(struct NativeRenderTarget *target)
{
	glDeleteFramebuffers(1, &target->framebuffer);
	glDeleteRenderbuffers(1, &target->stencilBuffer);
	NativeRenderer_DestroyTexture(target->texture);
	SDL_memset(target, 0, sizeof(*target));
	target->texture = (TextureID)-1;
}

internal void NativeRenderer_EnsureRenderTarget(struct NativeRenderTarget *target, int width, int height)
{
	if (width < 1)
	{
		width = 1;
	}
	if (height < 1)
	{
		height = 1;
	}

	if ((target->width == width) && (target->height == height))
	{
		return;
	}

	glBindTexture(GL_TEXTURE_2D, target->texture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glBindTexture(GL_TEXTURE_2D, 0);

	glBindRenderbuffer(GL_RENDERBUFFER, target->stencilBuffer);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_STENCIL_INDEX8, width, height);
	glBindRenderbuffer(GL_RENDERBUFFER, 0);

	target->width = width;
	target->height = height;
	s_lastBoundTexture = (TextureID)-1;
}

internal void NativeRenderer_MainTargetLogicalDims(int *width, int *height)
{
	*width = activeDispEnv.disp.w;
	*height = activeDispEnv.disp.h;
	if ((*width <= 0) || (*height <= 0))
	{
		*width = activeDrawEnv.clip.w;
		*height = activeDrawEnv.clip.h;
	}
}

// The player's render-scale mode, snapped onto the supported ladder. Reading
// g_config directly keeps menu edits live: the next PrepareMainRenderTarget
// resizes the target and the next EndScene picks the matching present path.
internal int NativeRenderer_ActiveScaleMode(void)
{
	return NativeRenderScale_ClampMode(g_config.renderScale);
}

int NativeRenderer_UsesDirectPresent(void)
{
	return NativeRenderScale_ModeUsesDirectPresent(NativeRenderer_ActiveScaleMode());
}

// Size (or resize) the main target for the current frame, then bind it. Sizing
// happens ONLY here, once per frame at BeginScene: EnsureRenderTarget respecifies
// the texture with undefined contents, so a mid-frame resize would hand the
// direct present a wiped frame. Mid-frame callers use the bind-only function
// below. (Independent-review finding on the proof commit; also what makes a
// menu edit or window resize apply cleanly on the next frame boundary.)
internal void NativeRenderer_PrepareMainRenderTarget(void)
{
	int width;
	int height;
	const int mode = NativeRenderer_ActiveScaleMode();
	NativeRenderer_MainTargetLogicalDims(&width, &height);

	NativeRenderer_EnsureRenderTarget(&s_mainRenderTarget,
	                                  NativeRenderScale_TargetDimForMode(width, mode, s_presentViewport.w),
	                                  NativeRenderScale_TargetDimForMode(height, mode, s_presentViewport.h));
	glBindFramebuffer(GL_FRAMEBUFFER, s_mainRenderTarget.framebuffer);
}

internal void NativeRenderer_BindMainRenderTarget(void)
{
	glBindFramebuffer(GL_FRAMEBUFFER, s_mainRenderTarget.framebuffer);
}

static void NativeRenderer_DrawScreenQuad(void)
{
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_RENDERER_DRAW_TRIANGLES);
	glDrawArrays(GL_TRIANGLES, 0, 6);
	NativePerf_EndScope(NATIVE_PERF_BUCKET_RENDERER_DRAW_TRIANGLES);
}

internal void NativeRenderer_DrawVRAMRegion(int x, int y, int width, int height)
{
	glUseProgram(s_presentVramShader);
	glUniform4f(s_presentVramSourceRectLoc, (float)x, (float)y, (float)width, (float)height);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, s_vram.texture);
	glBindVertexArray(s_vramQuadVAO);
	NativeRenderer_DrawScreenQuad();
}

internal void NativeRenderer_LoadRenderTargetFromVRAM(struct NativeRenderTarget *target, int x, int y, int sourceWidth, int sourceHeight)
{
	const ShaderID previousShader = s_previousShader;
	const TextureID previousTexture = s_lastBoundTexture;
	const BlendMode previousBlendMode = s_previousBlendMode;
	const int previousScissorState = s_previousScissorState;

	NativeRenderer_UpdateVRAM();
	glBindFramebuffer(GL_FRAMEBUFFER, target->framebuffer);
	glDisable(GL_BLEND);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_STENCIL_TEST);
	glViewport(0, 0, target->width, target->height);
	// Source and destination dimensions are deliberately distinct: the VRAM
	// source rect is PSX-sized while the destination viewport is the target's
	// raster, which may be scaled for the main target. Clamp like
	// EnsureRenderTarget does so a degenerate display env keeps the shipped
	// 1x1 seed instead of a zero-sized source rect.
	if (sourceWidth < 1)
	{
		sourceWidth = 1;
	}
	if (sourceHeight < 1)
	{
		sourceHeight = 1;
	}
	NativeRenderer_DrawVRAMRegion(x, y, sourceWidth, sourceHeight);
	glClear(GL_STENCIL_BUFFER_BIT);
	glEnable(GL_STENCIL_TEST);

	if (s_boundVertexBuffer >= 0)
	{
		glBindVertexArray(commandBound ? commandArray : s_glVertexArray[s_boundVertexBuffer]);
	}
	else
	{
		glBindVertexArray(0);
	}
	glUseProgram(previousShader == (ShaderID)-1 ? 0 : previousShader);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, previousTexture == (TextureID)-1 ? 0 : previousTexture);
	s_previousShader = previousShader;
	s_lastBoundTexture = previousTexture;
	s_previousBlendMode = BM_NONE;
	s_previousScissorState = 0;
	NativeRenderer_SetBlendMode(previousBlendMode);
	NativeRenderer_SetScissorState(previousScissorState);
}

internal void NativeRenderer_ClearHostRect(int x, int y, int width, int height)
{
	if ((width <= 0) || (height <= 0))
	{
		return;
	}

	glScissor(x, y, width, height);
	glClear(GL_COLOR_BUFFER_BIT);
}

internal void NativeRenderer_ClearPresentationBars(void)
{
	if ((g_windowWidth <= 0) || (g_windowHeight <= 0))
	{
		return;
	}

	if ((s_presentViewport.x == 0) && (s_presentViewport.y == 0) && (s_presentViewport.w == g_windowWidth) && (s_presentViewport.h == g_windowHeight))
	{
		return;
	}

	GLint previousScissorBox[4];
	GLfloat previousClearColor[4];
	const GLboolean previousScissorEnabled = glIsEnabled(GL_SCISSOR_TEST);
	const int viewportRight = s_presentViewport.x + s_presentViewport.w;
	const int viewportTop = s_presentViewport.y + s_presentViewport.h;

	glGetIntegerv(GL_SCISSOR_BOX, previousScissorBox);
	glGetFloatv(GL_COLOR_CLEAR_VALUE, previousClearColor);

	glEnable(GL_SCISSOR_TEST);
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

	NativeRenderer_ClearHostRect(0, 0, s_presentViewport.x, g_windowHeight);
	NativeRenderer_ClearHostRect(viewportRight, 0, g_windowWidth - viewportRight, g_windowHeight);
	NativeRenderer_ClearHostRect(s_presentViewport.x, 0, s_presentViewport.w, s_presentViewport.y);
	NativeRenderer_ClearHostRect(s_presentViewport.x, viewportTop, s_presentViewport.w, g_windowHeight - viewportTop);

	if (previousScissorEnabled)
	{
		glEnable(GL_SCISSOR_TEST);
		glScissor(previousScissorBox[0], previousScissorBox[1], previousScissorBox[2], previousScissorBox[3]);
	}
	else
	{
		glDisable(GL_SCISSOR_TEST);
	}

	glClearColor(previousClearColor[0], previousClearColor[1], previousClearColor[2], previousClearColor[3]);
	s_previousScissorState = previousScissorEnabled ? 1 : 0;
}

void NativeRenderer_ResetDevice(void)
{
	s_requestedSwapInterval = -1;
	NativeRenderer_UpdatePresentationViewport();
	NativeRenderer_UpdateSwapIntervalState(g_config.vsync ? 1 : 0);
}

typedef struct
{
	// shader itself
	ShaderID shader;

	GLint projectionLoc;
	GLint bilinearFilterLoc;
	GLint texelSizeLoc;
	GLint texLoc;
	GLint lutLoc;
	GLint psxSemiTransPassLoc;
	GLint psxDrawMaskSetLoc;
	GLint psxTextureOutputStpLoc;
	GLint disableDitherLoc;
	GLint viewToneLoc;
	GLint viewPaletteLoc;
} GTEShader;

internal int NativeRenderer_Shader_CheckShaderStatus(GLuint shader);
internal int NativeRenderer_Shader_CheckProgramStatus(GLuint program);
internal ShaderID NativeRenderer_Shader_Compile(const char *source, bool isPsxShader);
internal void NativeRenderer_GenerateCommonTextures(void);
internal void NativeRenderer_CompilePSXShader(GTEShader *sh, const char *source);
internal void NativeRenderer_InitialisePSXShaders(void);
internal void NativeRenderer_InitRG8LUT(void);
internal void NativeRenderer_Ortho2D(float left, float right, float bottom, float top, float znear, float zfar);
internal void NativeRenderer_SetShader(const ShaderID shader);
internal void NativeRenderer_InvalidateUniformCache(void);
internal void NativeRenderer_SyncGpuVRAMToCPU(int x, int y, int w, int h);
internal void NativeRenderer_ResolveVRAMRead(int x, int y, int w, int h);
internal void NativeRenderer_GpuPackTextureToVRAM(TextureID sourceTexture, int x, int y, int w, int h, b32 flipY);

global_variable GTEShader s_gteShaderPsx;
global_variable u32 s_clutStpEpoch;
global_variable GTEShader s_gteShader32Rgba;

GLint u_projectionLoc;
GLint u_bilinearFilterLoc;
GLint u_texelSizeLoc;
GLint u_psxSemiTransPassLoc;
GLint u_psxDrawMaskSetLoc;
GLint u_psxTextureOutputStpLoc;
GLint u_disableDitherLoc;
GLint u_viewToneLoc;
GLint u_viewPaletteLoc;

#define GPU_SAMPLE_TEXTURE_4BIT_FUNC                                             \
	"	// returns 16 bit colour\n"                                                \
	"	vec2 samplePSX(vec2 tc) {\n"                                               \
	"		vec2 uv = (tc * vec2(0.25, 1.0) + v_page_clut.xy) * c_VRAMTexel;\n"       \
	"		vec2 comp = VRAM(uv);\n"                                                  \
	"		int index = int(fract(tc.x / 4.0 + 0.0001) * 4.0);\n"                     \
	"		float v = _idx2(comp, index / 2) * (255.0 / 16.0);\n"                     \
	"		float f = floor(v + 0.001);\n"                                            \
	"		vec2 c = vec2((v - f) * 16.0, f);\n"                                      \
	"		vec2 clut_pos = v_page_clut.zw;\n"                                        \
	"		clut_pos.x += mix(c[0], c[1], mod(float(index), 2.0)) * c_VRAMTexel.x;\n" \
	"		return VRAM(clut_pos);\n"                                                 \
	"	}\n"

#define GPU_SAMPLE_TEXTURE_8BIT_FUNC                                      \
	"	// returns 16 bit colour\n"                                         \
	"	vec2 samplePSX(vec2 tc) {\n"                                        \
	"		vec2 uv = (tc * vec2(0.5, 1.0) + v_page_clut.xy) * c_VRAMTexel;\n" \
	"		vec2 comp = VRAM(uv);\n"                                           \
	"		vec2 clut_pos = v_page_clut.zw;\n"                                 \
	"		int index = int(mod(tc.x, 2.0));\n"                                \
	"		clut_pos.x += _idx2(comp, index) * 255.0 * c_VRAMTexel.x;\n"       \
	"		return VRAM(clut_pos);\n"                                          \
	"	}\n"

#define GPU_SAMPLE_TEXTURE_16BIT_FUNC                    \
	"	vec2 samplePSX(vec2 tc) {\n"                       \
	"		vec2 uv = (tc + v_page_clut.xy) * c_VRAMTexel;\n" \
	"		return VRAM(uv);\n"                               \
	"	}\n"

#define GPU_FETCH_VRAM_FUNC                                        \
	"	const vec2 c_VRAMTexel = vec2(1.0 / 1024.0, 1.0 / 1024.0);\n" \
	"	uniform sampler2D s_texture;\n"                              \
	"	vec2 VRAM(vec2 uv) { return texture2D(s_texture, uv).rg; }\n"

#define GPU_STP_PASS_FUNC                                                                     \
	"	float texelVisible(vec2 rg) { return float(rg.x + rg.y > 0.0); }\n"                     \
	"	float stpWeight(vec2 rg) { return step(0.5, rg.y); }\n"                                 \
	"	bool discardForSemiTransPass(float visible, float stpVisible, float nonStpVisible) {\n" \
	"		if(visible < 0.5) { return true; }\n"                                                  \
	"		if(psxSemiTransPass == 1 && nonStpVisible < 0.5) { return true; }\n"                   \
	"		if(psxSemiTransPass == 2 && stpVisible < 0.5) { return true; }\n"                      \
	"		if(psxSemiTransPass == 3 && v_mixedStp != 0 && max(stpVisible, nonStpVisible) < 0.5) { return true; }\n" \
	"		return false;\n"                                                                       \
	"	}\n"

#define GPU_DITHERING                                             \
	"	uniform int viewTone;\n"                                     \
	"	uniform vec3 viewPalette[16];\n"                             \
	"	vec4 tone(vec4 color) {\n"                                   \
	"		if (viewTone == 0) return color;\n"                        \
	"		int level = int(clamp(color.g, 0.0, 1.0) * 31.0) / 2;\n"   \
	"		return vec4(viewPalette[level], color.a);\n"               \
	"	}\n"                                                         \
	"	uniform int disableDither;\n"                                \
	"	const mat4 c_dither = mat4(\n"                              \
	"		-4.0,  +0.0,  -3.0,  +1.0,\n"                              \
	"		+2.0,  -2.0,  +3.0,  -1.0,\n"                              \
	"		-3.0,  +1.0,  -4.0,  +0.0,\n"                              \
	"		+3.0,  -1.0,  +2.0,  -2.0) / 255.0;\n"                     \
	"	vec4 dither(vec4 color) {\n"                                \
	"		if (disableDither != 0) return color;\n"                   \
	"		ivec2 dc = ivec2(mod(floor(v_ditherCoord), 4.0));\n"       \
	"		color.xyz += vec3(c_dither[dc.x][dc.y] * v_texcoord.w);\n" \
	"		return color;\n"                                           \
	"	}\n"

// All indexed formats in one program: the vertex's format picks the lookup, so a
// run of polygons does not have to be split wherever the format changes.
#define GPU_SAMPLE_TEXTURE_ALLBIT_FUNC                \
	"	#define samplePSX samplePSX4\n"                  \
	GPU_SAMPLE_TEXTURE_4BIT_FUNC                         \
	"	#undef samplePSX\n"                               \
	"	#define samplePSX samplePSX8\n"                  \
	GPU_SAMPLE_TEXTURE_8BIT_FUNC                         \
	"	#undef samplePSX\n"                               \
	"	#define samplePSX samplePSX16\n"                 \
	GPU_SAMPLE_TEXTURE_16BIT_FUNC                        \
	"	#undef samplePSX\n"                               \
	"	vec2 samplePSX(vec2 tc) {\n"                      \
	"		if (v_format < 0.5) return samplePSX4(tc);\n"   \
	"		if (v_format < 1.5) return samplePSX8(tc);\n"   \
	"		return samplePSX16(tc);\n"                      \
	"	}\n"

#define GPU_ARRAY_FUNC "	float _idx2(vec2 array, int idx) { return array[idx]; }\n"

#define GPU_FRAGMENT_SAMPLE_SHADER(bit)                                                                                                               \
	GPU_FETCH_VRAM_FUNC                                                                                                                               \
	GPU_ARRAY_FUNC                                                                                                                                    \
	GPU_SAMPLE_TEXTURE_##bit##BIT_FUNC                                                                                                                \
	    "	uniform sampler2D s_rgLut;\n"                                                                                                               \
	    "	uniform int bilinearFilter;\n"                                                                                                              \
	    "	uniform int psxSemiTransPass;\n"                                                                                                            \
	    "	uniform int psxDrawMaskSet;\n"                                                                                                              \
	    "	uniform int psxTextureOutputStp;\n"                                                                                                         \
	    "	float sampledStp = 0.0;\n"                                                                                                                  \
	    "	float sampledVisible = 0.0;\n"                                                                                                              \
	    "	float sampledNonStp = 0.0;\n"                                                                                                               \
	    "	const vec2 c_LUTTexel = vec2(1.0 / 256.0, 1.0 / 256.0);\n"                                                                                  \
	    "	vec4 lut(vec2 rg) { return texture2D(s_rgLut, rg - c_LUTTexel * 0.0001); }\n" GPU_STP_PASS_FUNC "	vec4 bilinearTextureSample(vec2 P) {\n" \
	    "		vec2 frac = fract(P);\n"                                                                                                                   \
	    "		vec2 pixel = floor(P);\n"                                                                                                                  \
	    "		vec2 C11 = samplePSX(pixel);\n"                                                                                                            \
	    "		vec2 C21 = samplePSX(pixel + vec2(1.0, 0.0));\n"                                                                                           \
	    "		vec2 C12 = samplePSX(pixel + vec2(0.0, 1.0));\n"                                                                                           \
	    "		vec2 C22 = samplePSX(pixel + vec2(1.0, 1.0));\n"                                                                                           \
	    "		float v11 = texelVisible(C11);\n"                                                                                                          \
	    "		float v21 = texelVisible(C21);\n"                                                                                                          \
	    "		float v12 = texelVisible(C12);\n"                                                                                                          \
	    "		float v22 = texelVisible(C22);\n"                                                                                                          \
	    "		float s11 = v11 * stpWeight(C11);\n"                                                                                                       \
	    "		float s21 = v21 * stpWeight(C21);\n"                                                                                                       \
	    "		float s12 = v12 * stpWeight(C12);\n"                                                                                                       \
	    "		float s22 = v22 * stpWeight(C22);\n"                                                                                                       \
	    "		float n11 = v11 - s11;\n"                                                                                                                  \
	    "		float n21 = v21 - s21;\n"                                                                                                                  \
	    "		float n12 = v12 - s12;\n"                                                                                                                  \
	    "		float n22 = v22 - s22;\n"                                                                                                                  \
	    "		float ax1 = mix(v11, v21, frac.x);\n"                                                                                                      \
	    "		float ax2 = mix(v12, v22, frac.x);\n"                                                                                                      \
	    "		float axm = mix(ax1, ax2, frac.y);\n"                                                                                                      \
	    "		float sx1 = mix(s11, s21, frac.x);\n"                                                                                                      \
	    "		float sx2 = mix(s12, s22, frac.x);\n"                                                                                                      \
	    "		float stp = mix(sx1, sx2, frac.y);\n"                                                                                                      \
	    "		float nx1 = mix(n11, n21, frac.x);\n"                                                                                                      \
	    "		float nx2 = mix(n12, n22, frac.x);\n"                                                                                                      \
	    "		float nonStp = mix(nx1, nx2, frac.y);\n"                                                                                                   \
	    "		vec2 rg = mix(mix(C11, C21, frac.x), mix(C12, C22, frac.x), frac.y);\n"                                                                    \
	    "		sampledStp = stp;\n"                                                                                                                       \
	    "		sampledVisible = axm; sampledNonStp = nonStp;\n"                                                                                           \
	    "		vec4 x1 = mix(lut(C11), lut(C21), frac.x);\n"                                                                                              \
	    "		vec4 x2 = mix(lut(C12), lut(C22), frac.x);\n"                                                                                              \
	    "		vec4 t = mix(x1, x2, frac.y);\n"                                                                                                           \
	    "		t.w = 1.0 - t.w;\n"                                                                                                                        \
	    "		return t;\n"                                                                                                                               \
	    "	}\n"                                                                                                                                        \
	    "	uniform sampler2DArray filtered[5];\n"                                                                   \
	    "	vec4 sampleLayer(sampler2DArray atlas, vec2 P, float layer) {\n"                                                                          \
	    "		vec2 size = vec2(textureSize(atlas, 0).xy);\n"                                                                                          \
	    "		vec2 dx = dFdx(P), dy = dFdy(P);\n" \
	    "		if (v_format < -1.5) { dx = vec2(0.0); dy = vec2(0.0); }\n"                                                                                                     \
	    "		vec4 color;\n"                                                                                                                          \
	    "		if (bilinearFilter == 0 && (v_format < -1.5 || max(dot(dx, dx), dot(dy, dy)) <= 1.0)) {\n"                                                                   \
	    "			// Match the packed VRAM path even on drivers that smooth magnification with AF.\n"                                                    \
	    "			ivec2 pixel = ivec2(clamp(floor(P), vec2(0.0), size - 1.0));\n"                                                                        \
	    "			color = texelFetch(atlas, ivec3(pixel, int(layer)), 0);\n"                                                                             \
	    "			sampledStp = texelFetch(atlas, ivec3(pixel, int(layer) + 1), 0).r;\n"                                                                  \
	    "		} else {\n"                                                                                                                             \
	    "			vec2 uv = (P + (bilinearFilter != 0 ? 0.5 : 0.0)) / size;\n"                                                                           \
	    "			color = textureGrad(atlas, vec3(uv, layer), dx / size, dy / size);\n"                                                                  \
	    "			sampledStp = textureGrad(atlas, vec3(uv, layer + 1.0), dx / size, dy / size).r;\n"                                                     \
	    "		}\n"                                                                                                                                    \
	    "		sampledVisible = color.a;\n"                                                                                                            \
	    "		sampledNonStp = max(0.0, sampledVisible - sampledStp);\n"                                                                                \
	    "		return color;\n"                                                                                                                         \
	    "	}\n"                                                                                                                                      \
	    "	vec4 anisotropicTextureSample(vec2 P) {\n"                                                                                                \
	    "		if (v_page_clut.y < 0.5) return sampleLayer(filtered[0], P, v_page_clut.x);\n"                                                           \
	    "		if (v_page_clut.y < 1.5) return sampleLayer(filtered[1], P, v_page_clut.x);\n"                                                           \
	    "		if (v_page_clut.y < 2.5) return sampleLayer(filtered[2], P, v_page_clut.x);\n"                                                           \
	    "		if (v_page_clut.y < 3.5) return sampleLayer(filtered[3], P, v_page_clut.x);\n"                                                           \
	    "		return sampleLayer(filtered[4], P, v_page_clut.x);\n"                                                                                    \
	    "	}\n"                                                                                                                                      \
	    "	vec4 nearestTextureSample(vec2 P) {\n"                                                                                                      \
	    "		vec2 rg = samplePSX(P);\n"                                                                                                                 \
	    "		float visible = texelVisible(rg);\n"                                                                                                       \
	    "		sampledStp = visible * stpWeight(rg);\n"                                                                                                   \
	    "		if(discardForSemiTransPass(visible, sampledStp, visible - sampledStp)) { discard; }\n"                                                     \
	    "		vec4 t = lut(rg);\n"                                                                                                                       \
	    "		t.w = 1.0 - t.w;\n"                                                                                                                        \
	    "		return t;\n"                                                                                                                               \
	    "	}\n"                                                                                                                                        \
	    "	void main() {\n"                                                                                                                            \
	    "		vec4 color;\n"                                                                                                                             \
	    "		if (bilinearFilter > 0 || v_format < 0.0) {\n"                                                                                           \
	    "			color = v_format < 0.0 ? anisotropicTextureSample(v_texcoord.xy) : bilinearTextureSample(v_texcoord.xy);\n"                             \
	    "			if(discardForSemiTransPass(sampledVisible, sampledStp, sampledNonStp)) { discard; }\n"                                                   \
	    "		} else { color = nearestTextureSample(v_texcoord.xy); }\n"                                                                                 \
	    "		fragColor = dither(tone(color * v_color));\n"                                                                                                    \
	    "		fragColor.a = (psxDrawMaskSet != 0 || (psxTextureOutputStp != 0 && sampledStp >= 0.5)) ? 1.0 : 0.0;\n"                                     \
	    "#if __VERSION__ >= 330\n" \
	    "		blendWeight = vec4(v_mixedStp != 0 && sampledStp >= 0.5 && sampledNonStp < 0.5 ? 0.5 : 1.0);\n" \
	    "#endif\n" \
	    "	}\n"

// NOTE: A PGXP polygon carries a real W, which the vertex shader scales into clip
// w. That makes the rasteriser interpolate every default varying in perspective,
// which is right for texture coordinates and wrong for everything else:
//  - v_color is noperspective, so Gouraud shading stays screen-space like the PS1
//    rasteriser rather than brightening or darkening across a polygon.
//  - v_ditherCoord is noperspective too, because the ordered dither pattern is
//    indexed by screen pixel and must not slide with perspective.
//  - v_page_clut is flat: it is a per-polygon constant, so interpolation error
//    could only ever be wrong.
// Only v_texcoord takes the perspective divide. PGXP Off leaves w at 0, the
// multiply is skipped, and every varying interpolates exactly as before.
global_variable const char *gpu_shader_common = "	varying vec4 v_texcoord;\n"
                                                "	noperspective varying vec4 v_color;\n"
                                                "	noperspective varying vec2 v_ditherCoord;\n"
                                                "	flat varying vec4 v_page_clut;\n"
                                                "	flat varying int v_mixedStp;\n"
                                                "	flat varying float v_format;\n";

const char *gte_shader_psx = GPU_FRAGMENT_SAMPLE_SHADER(ALL);
// Host textures mark texels without STP with NATIVE_RENDERER_RGBA_OPAQUE_ALPHA: they stay
// opaque in semi-transparent draws, as on the PS1, while full alpha blends.
const char *gte_shader_32_rgba = "	uniform sampler2D s_texture;\n"
                                 "	uniform int psxDrawMaskSet;\n"
                                 "	uniform int psxSemiTransPass;\n"
                                 "	uniform vec2 texelSize;\n"
                                 "	void main() {\n"
                                 "		vec2 tc = v_texcoord.xy * texelSize + texelSize * 0.5;\n"
                                 "		vec4 color = texture2D(s_texture, tc);\n"
                                 "		if (color.a == 0.0) discard;\n"
                                 "		bool stp = color.a > 254.5 / 255.0;\n"
                                 "		if ((psxSemiTransPass == 1 && stp) || (psxSemiTransPass == 2 && !stp)) discard;\n"
                                 "		fragColor = dither(tone(color * v_color));\n"
                                 "		fragColor.a = float(psxDrawMaskSet);\n"
                                 "	}\n";

// NOTE: a_position.z is the PGXP perspective divisor (0 = affine). Scaling the
// whole clip position by it leaves the screen position unchanged after the
// divide but makes the rasteriser interpolate varyings in perspective, which is
// the perspective-correct texture mapping the option asks for. Affine polygons
// keep w at 0 and multiply by 1, so this is a no-op with PGXP Off.
#define GTE_PERSPECTIVE_CORRECTION                                                                          \
	"	gl_Position = Projection * vec4(screen.xy, 0.0, 1.0);\n" \
	"	gl_Position *= (screen.z > 0.0) ? screen.z : 1.0;\n"

#define GTE_VERTEX_SHADER                                                                                          \
	"	attribute vec4 a_position; // x, y, PGXP w, unused\n"                                                       \
	"	attribute vec2 a_page_clut;\n"                                                                               \
	"	attribute vec4 a_texcoord; // uv, color multiplier, dither\n"                                                \
	"	attribute vec4 a_color;\n"                                                                                   \
	"#ifdef LEVEL_MESH\n" \
	"uniform samplerBuffer levelVertices;\n" \
	"uniform usamplerBuffer levelIndices;\n" \
	"#ifdef LEVEL_PROJECTION\n" \
	"uniform vec4 viewRows[12];\n" \
	"uniform vec3 lens[4];\n" \
	"uniform vec2 levelOffset;\n" \
	"#ifdef LEVEL_RASTER\n" \
	"uniform samplerBuffer modelTransforms;\n" \
	"uniform usamplerBuffer levelCommands;\n" \
	"uniform samplerBuffer levelPoints, levelColors;\n" \
	"attribute vec2 a_levelOffset;\n" \
	"#endif\n" \
	"out vec3 levelPoint;\n" \
	"vec2 unpackShorts(vec4 packedBytes) {\n" \
	"    vec4 b = floor(packedBytes * 255.0 + 0.5);\n" \
	"    vec2 v = b.xz + b.yw * 256.0;\n" \
	"    return v - step(vec2(32768.0), v) * 65536.0;\n" \
	"}\n" \
	"vec3 projectPoint(vec4 p, int view) {\n" \
	"    vec3 eye = vec3(dot(viewRows[3 * view + 0], p), dot(viewRows[3 * view + 1], p), dot(viewRows[3 * view + 2], p));\n" \
	"    return vec3(lens[view].xy + clamp(eye.xy, -32768.0, 32767.0) * (lens[view].z / max(eye.z, 0.00001)), eye.z);\n" \
	"}\n" \
	"#endif\n" \
	"vec4 residentPoint(int slot, out vec4 color) {\n" \
	"    int base = int(texelFetch(levelIndices, slot).r) * 4;\n" \
	"    color = vec4(texelFetch(levelVertices, base + 2).rgb, 1.0);\n" \
	"#ifdef LEVEL_PROJECTION\n" \
	"    return vec4(unpackShorts(texelFetch(levelVertices, base)),\n" \
	"                unpackShorts(texelFetch(levelVertices, base + 1)).x, 1.0);\n" \
	"#else\n" \
	"    return vec4(0.0);\n" \
	"#endif\n" \
	"}\n" \
	"#endif\n" \
	"	attribute vec4 a_extra; // texcoord.xy ofs, unused.xy\n"                                                     \
	"	uniform mat4 Projection;\n"                                                                                  \
	"	const vec2 c_UVFudge = vec2(0.00025, 0.00025);\n"                                                            \
	"	void main() {\n"                                                                                             \
	"    vec3 screen;\n" \
	"    vec2 pageClut;\n" \
	"    float formatCode;\n" \
	"#ifdef LEVEL_RASTER\n" \
	"    if (gl_VertexID >= COMMAND_FIRST) {\n" \
	"        int relative = gl_VertexID - COMMAND_FIRST;\n" \
	"        int corner = relative % 3;\n" \
	"        int id = relative - corner;\n" \
	"        uvec4 first = texelFetch(levelCommands, id / 2);\n" \
	"        uvec4 last = texelFetch(levelCommands, id / 2 + 1);\n" \
	"        bool odd = (id & 1) != 0;\n" \
	"        uvec2 a = odd ? first.zw : first.xy;\n" \
	"        uvec2 b = odd ? last.xy : first.zw;\n" \
	"        uvec2 c = odd ? last.zw : last.xy;\n" \
	"        int slot = int(a.x + ((a.y >> (8 * corner)) & 255u));\n" \
	"        formatCode = float(int(a.y) >> 24);\n" \
	"        pageClut = vec2(b.x & 65535u, b.x >> 16);\n" \
	"        vec2 offset = vec2(ivec2(int(b.y << 16), int(b.y)) >> 16);\n" \
	"        uint uv = corner == 2 ? c.y : c.x >> (16 * corner);\n" \
	"        v_texcoord = vec4(uv & 255u, (uv >> 8) & 255u, 2.0, (c.y >> 16) & 255u);\n" \
	"        vec4 p;\n" \
	"        if ((c.y & 0x01000000u) != 0u) {\n" \
	"            p = vec4(texelFetch(levelPoints, slot).xyz, 1.0);\n" \
	"            v_color = vec4(texelFetch(levelColors, slot * 4 + 3).rgb, 1.0);\n" \
	"        } else {\n" \
	"            p = residentPoint(slot, v_color);\n" \
	"        }\n" \
	"        levelPoint = projectPoint(p, int(c.y >> 25));\n" \
	"        screen = vec3(levelPoint.xy + offset, levelPoint.z);\n" \
	"    } else\n" \
	"#endif\n" \
	"    {\n" \
	"        screen = a_position.xyz;\n" \
	"        pageClut = a_page_clut;\n" \
	"        formatCode = a_extra.z;\n" \
	"        v_texcoord = a_texcoord;\n" \
	"        v_texcoord.xy += a_extra.xy * 0.5;\n" \
	"        v_color = a_color;\n" \
	"#ifdef LEVEL_MESH\n" \
	"#ifdef LEVEL_RASTER\n" \
	"        if (a_color.a > 0.0 && a_color.a < 1.0) {\n" \
	"            int base = ((int(a_color.a * 255.0 + 0.5) - 1) * 256 + (int(a_extra.w) & 255)) * 4;\n" \
	"            vec4 p = vec4(a_position.xyz, 1.0);\n" \
	"            vec3 eye = vec3(dot(texelFetch(modelTransforms, base), p),\n" \
	"                            dot(texelFetch(modelTransforms, base + 1), p),\n" \
	"                            dot(texelFetch(modelTransforms, base + 2), p));\n" \
	"            vec3 camera = texelFetch(modelTransforms, base + 3).xyz;\n" \
	"            screen = vec3(camera.xy + a_levelOffset + clamp(eye.xy, -32768.0, 32767.0) * (camera.z / max(eye.z, 0.00001)), eye.z);\n" \
	"            v_color.a = 1.0;\n" \
	"        } else\n" \
	"#endif\n" \
	"        if (a_color.a == 0.0) {\n" \
	"            ivec3 bytes = ivec3(a_color.rgb * 255.0 + 0.5);\n" \
	"            int slot = bytes.r + bytes.g * 256 + bytes.b * 65536;\n" \
	"            vec4 p = residentPoint(slot, v_color);\n" \
	"#ifdef LEVEL_PROJECTION\n" \
	"            levelPoint = projectPoint(p, 0);\n" \
	"#ifdef LEVEL_RASTER\n" \
	"            if (lens[0].z > 0.0 && a_position.z > 0.0 && levelPoint.z > 0.0)\n" \
	"                screen = vec3(levelPoint.xy + levelOffset, levelPoint.z);\n" \
	"#endif\n" \
	"#endif\n" \
	"        }\n" \
	"#endif\n" \
	"    }\n" \
	"    v_mixedStp = int(formatCode >= STP_FORMAT_OFFSET - 2.0);\n" \
	"    v_format = formatCode - float(v_mixedStp) * STP_FORMAT_OFFSET;\n" \
	"		v_ditherCoord = screen.xy;\n" \
	"		v_color.xyz *= v_texcoord.z;\n"                                                                             \
	"		v_page_clut.x = fract(pageClut.x / 16.0) * 1024.0;\n"                                                   \
	"		v_page_clut.y = floor(pageClut.x / 16.0) * 256.0;\n"                                                    \
	"		v_page_clut.z = fract(pageClut.y / 64.0);\n"                                                            \
	"		v_page_clut.w = floor(pageClut.y / 64.0) / 1024.0;\n"                                                    \
	"		v_page_clut.xy += c_UVFudge;\n"                                                                             \
	"		v_page_clut.zw += c_UVFudge;\n" \
	"		if (v_format < 0.0) v_page_clut.xy = pageClut;\n" GTE_PERSPECTIVE_CORRECTION \
	"	}\n"

internal int NativeRenderer_Shader_CheckShaderStatus(GLuint shader)
{
	char info[1024];
	GLint result;

	glGetShaderiv(shader, GL_COMPILE_STATUS, &result);

	if (result == GL_TRUE)
	{
		return 1;
	}

	glGetShaderInfoLog(shader, sizeof(info), NULL, info);
	if (info[0] && strlen(info) > 8)
	{
		NATIVE_RENDERER_ERROR("%s\n", info);
		assert(0);
	}

	return 0;
}

internal int NativeRenderer_Shader_CheckProgramStatus(GLuint program)
{
	char info[1024];
	GLint result;

	glGetProgramiv(program, GL_LINK_STATUS, &result);

	if (result == GL_TRUE)
	{
		return 1;
	}

	glGetProgramInfoLog(program, sizeof(info), NULL, info);
	if (info[0] && strlen(info) > 8)
	{
		NATIVE_RENDERER_ERROR("%s\n", info);
		assert(0);
	}

	return 0;
}

internal ShaderID NativeRenderer_Shader_Compile(const char *source, bool isPsxShader)
{
	const char *version = s_dualSourceBlend && source == gte_shader_psx ? "#version 330 core\n" : "#version 140\n";
#define GLSL_FLOAT_LITERAL(value) #value ".0"
#define GLSL_FLOAT(value) GLSL_FLOAT_LITERAL(value)
	const char *GLSL_HEADER_VERT = "#define STP_FORMAT_OFFSET " GLSL_FLOAT(NATIVE_STP_FORMAT_OFFSET) "\n"
	                               "	precision lowp  int;\n"
	                               "	precision highp float;\n"
	                               "	#define varying   out\n"
	                               "	#define attribute in\n"
	                               "	#define texture2D texture\n";

#undef GLSL_FLOAT
#undef GLSL_FLOAT_LITERAL
	const char *GLSL_HEADER_FRAG = "	precision lowp  int;\n"
	                               "	precision highp float;\n"
	                               "	#define varying     in\n"
	                               "	#define texture2D   texture\n"
	                               "#if __VERSION__ >= 330\n"
	                               "layout(location=0, index=0) out vec4 fragColor;\n"
	                               "layout(location=0, index=1) out vec4 blendWeight;\n"
	                               "#else\n"
	                               "out vec4 fragColor;\n"
	                               "#endif\n";

	char extra_vs_defines[1024];
	char extra_fs_defines[1024];
	extra_vs_defines[0] = 0;
	extra_fs_defines[0] = 0;

	strcat(extra_vs_defines, "#define VERTEX\n");
	strcat(extra_fs_defines, "#define FRAGMENT\n");
	if (g_cfg_bilinearFiltering)
	{
		strcat(extra_fs_defines, "#define BILINEAR_FILTER\n");
	}

	if (isPsxShader)
	{
		strcat(extra_vs_defines, "#define LEVEL_MESH\n");
		if (NativeBench_LevelProjection() || NativeBench_AllowLevelRaster())
		{
			strcat(extra_vs_defines, "#define LEVEL_PROJECTION\n");
		}
		if (NativeBench_AllowLevelRaster())
		{
			snprintf(extra_vs_defines + strlen(extra_vs_defines), sizeof(extra_vs_defines) - strlen(extra_vs_defines),
			         "#define LEVEL_RASTER\n#define COMMAND_FIRST %d\n", (int)MAX_VERTEX_BUFFER_SIZE);
		}
	}

	const char *vs_list_psx[] = {version, GLSL_HEADER_VERT, extra_vs_defines, gpu_shader_common, GTE_VERTEX_SHADER};
	const char *fs_list_psx[] = {version, GLSL_HEADER_FRAG, extra_fs_defines, gpu_shader_common, GPU_DITHERING, source};
	const char *vs_list_src[] = {
	    version, GLSL_HEADER_VERT,
	    extra_vs_defines,
	    source,
	};
	const char *fs_list_src[] = {version, GLSL_HEADER_FRAG, extra_fs_defines, source};

	const char **vs_list = isPsxShader ? vs_list_psx : vs_list_src;
	const char **fs_list = isPsxShader ? fs_list_psx : fs_list_src;
	const int vs_list_cnt = isPsxShader ? len(vs_list_psx) : len(vs_list_src);
	const int fs_list_cnt = isPsxShader ? len(fs_list_psx) : len(fs_list_src);

	GLuint program = glCreateProgram();

	{
		GLuint vertexShader = glCreateShader(GL_VERTEX_SHADER);
		glShaderSource(vertexShader, vs_list_cnt, vs_list, NULL);
		glCompileShader(vertexShader);

		if (NativeRenderer_Shader_CheckShaderStatus(vertexShader) == 0)
		{
			NATIVE_RENDERER_ERROR("%s\n", "Failed to compile Vertex Shader!");
		}

		glAttachShader(program, vertexShader);
		glDeleteShader(vertexShader);
	}

	{
		GLuint fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
		glShaderSource(fragmentShader, fs_list_cnt, fs_list, NULL);
		glCompileShader(fragmentShader);

		if (NativeRenderer_Shader_CheckShaderStatus(fragmentShader) == 0)
		{
			NATIVE_RENDERER_ERROR("%s\n", "Failed to compile Fragment Shader!");
		}

		glAttachShader(program, fragmentShader);
		glDeleteShader(fragmentShader);
	}

	glBindAttribLocation(program, a_position, "a_position");
	glBindAttribLocation(program, a_texcoord, "a_texcoord");
	glBindAttribLocation(program, a_color, "a_color");
	glBindAttribLocation(program, a_extra, "a_extra");
	if (isPsxShader && NativeBench_AllowLevelRaster())
	{
		glBindAttribLocation(program, a_levelOffset, "a_levelOffset");
	}
	if (isPsxShader && NativeBench_LevelProjection())
	{
		const char *varying = "levelPoint";
		glTransformFeedbackVaryings(program, 1, &varying, GL_INTERLEAVED_ATTRIBS);
	}
	if (isPsxShader)
		glBindAttribLocation(program, a_page_clut, "a_page_clut");

	glLinkProgram(program);
	if (NativeRenderer_Shader_CheckProgramStatus(program) == 0)
	{
		NATIVE_RENDERER_ERROR("%s\n", "Failed to link Shader!");
	}

	GLint textureSampler = 0;
	GLint lutSampler = 1;
	glUseProgram(program);
	glUniform1iv(glGetUniformLocation(program, "s_texture"), 1, &textureSampler);
	glUniform1iv(glGetUniformLocation(program, "s_rgLut"), 1, &lutSampler);
	if (isPsxShader)
	{
		glUniform1i(glGetUniformLocation(program, "modelTransforms"), MODEL_TRANSFORM_UNIT);
		glUniform1i(glGetUniformLocation(program, "levelCommands"), COMMAND_UNIT);
		glUniform1i(glGetUniformLocation(program, "levelPoints"), POINT_UNIT);
		glUniform1i(glGetUniformLocation(program, "levelColors"), COLOR_UNIT);
		glUniform1i(glGetUniformLocation(program, "levelVertices"), LEVEL_VERTEX_UNIT);
		glUniform1i(glGetUniformLocation(program, "levelIndices"), LEVEL_INDEX_UNIT);
	}
	glUseProgram(0);

	return program;
}

//--------------------------------------------------------------------------------------------

internal void NativeRenderer_GenerateCommonTextures(void)
{
	u32 whitePixelData = 0xFFFFFFFF;

	glGenTextures(1, &s_whiteTexture);
	{
		glBindTexture(GL_TEXTURE_2D, s_whiteTexture);

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, &whitePixelData);

		glBindTexture(GL_TEXTURE_2D, 0);
	}

	glGenTextures(1, &s_rgLutTexture);
	{
		// Texture unit 1 is reserved for the immutable PSX color lookup table.
		glActiveTexture(GL_TEXTURE1);
		glBindTexture(GL_TEXTURE_2D, s_rgLutTexture);

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, LUT_WIDTH, LUT_HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, &rgLUT);

		glActiveTexture(GL_TEXTURE0);
	}
	glGenTextures(1, &s_trackMapTexture);
	glBindTexture(GL_TEXTURE_2D, s_trackMapTexture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, NATIVE_TRACK_MAP_TEXTURE_SIZE, NATIVE_TRACK_MAP_TEXTURE_SIZE,
	             0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glBindTexture(GL_TEXTURE_2D, 0);
}

void NativeRenderer_ClearCharacterIcons(void)
{
	for (size_t index = 0; index < s_characterIconTextureCount; index++)
	{
		NativeRenderer_DestroyTexture(s_characterIconTextures[index]);
	}
	SDL_free(s_characterIconTextures);
	s_characterIconTextures = NULL;
	s_characterIconTextureCount = 0;
	s_lastBoundTexture = (TextureID)-1;
}

u32 NativeRenderer_UploadIcon(const u16 *pixels, int width, int height)
{
	if (pixels == NULL || width <= 0 || height <= 0) { return 0; }
	u8 *rgba = SDL_malloc((size_t)width * height * 4);
	if (rgba == NULL) { return 0; }
	TextureID texture = 0;
	glGenTextures(1, &texture);
	// DR_PSYX_TEX stores the host texture handle in 24 bits.
	if (texture == 0 || texture > 0xffffff)
	{
		NativeRenderer_DestroyTexture(texture);
		SDL_free(rgba);
		return 0;
	}
	for (int i = 0; i < width * height; i++)
	{
		u16 pixel = pixels[i];
		rgba[i * 4] = (u8)((pixel & 31) * 255 / 31);
		rgba[i * 4 + 1] = (u8)(((pixel >> 5) & 31) * 255 / 31);
		rgba[i * 4 + 2] = (u8)(((pixel >> 10) & 31) * 255 / 31);
		rgba[i * 4 + 3] = pixel == 0 ? 0 : (pixel & NATIVE_RENDERER_STP_BIT) != 0 ? 255 : NATIVE_RENDERER_RGBA_OPAQUE_ALPHA;
	}
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	SDL_free(rgba);
	s_lastBoundTexture = (TextureID)-1;
	return texture;
}

u32 NativeRenderer_UploadCharacterIcon(const u16 *pixels)
{
	TextureID *textures = SDL_realloc(s_characterIconTextures, (s_characterIconTextureCount + 1) * sizeof(*textures));
	if (textures == NULL) { return 0; }
	s_characterIconTextures = textures;
	u32 texture = NativeRenderer_UploadIcon(pixels, NATIVE_CHARACTER_ICON_WIDTH, NATIVE_CHARACTER_ICON_HEIGHT);
	if (texture != 0)
	{
		s_characterIconTextures[s_characterIconTextureCount++] = texture;
	}
	return texture;
}

global_variable SDL_Surface *s_frameCapture;
global_variable bool s_frameCaptureRequested;

void NativeRenderer_RequestFrameCapture(void)
{
	SDL_DestroySurface(s_frameCapture);
	s_frameCapture = NULL;
	s_frameCaptureRequested = true;
}

void NativeRenderer_CaptureFrameIfRequested(void)
{
	if (!s_frameCaptureRequested)
	{
		return;
	}
	s_frameCaptureRequested = false;
	s_frameCapture = NativeRenderer_ReadFrame(true);
}

SDL_Surface *NativeRenderer_ReadFrame(bool cropPreview)
{
	const int width = s_mainRenderTarget.width;
	const int height = s_mainRenderTarget.height;
	if (width <= 0 || height <= 0 || (cropPreview && (s_presentViewport.w <= 0 || s_presentViewport.h <= 0)))
	{
		return NULL;
	}
	// The target is stretched to the viewport, so crop the share of it that
	// shows as 4:3 once presented.
	int cropWidth = width;
	if (cropPreview && s_presentViewport.w * 3 > s_presentViewport.h * 4)
	{
		cropWidth = (int)((long long)width * 4 * s_presentViewport.h / (3 * (long long)s_presentViewport.w));
	}
	SDL_Surface *frame = SDL_CreateSurface(cropWidth, height, SDL_PIXELFORMAT_RGBA32);
	if (frame == NULL)
	{
		return NULL;
	}
	GLint previousFramebuffer = 0;
	glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previousFramebuffer);
	glBindFramebuffer(GL_READ_FRAMEBUFFER, s_mainRenderTarget.framebuffer);
	glPixelStorei(GL_PACK_ALIGNMENT, 4);
	glPixelStorei(GL_PACK_ROW_LENGTH, frame->pitch / 4);
	glReadPixels((width - cropWidth) / 2, 0, cropWidth, height, GL_RGBA, GL_UNSIGNED_BYTE, frame->pixels);
	glPixelStorei(GL_PACK_ROW_LENGTH, 0);
	glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)previousFramebuffer);
	// GL rows run bottom-up. Dropping alpha discards the PSX STP bits.
	SDL_FlipSurface(frame, SDL_FLIP_VERTICAL);
	SDL_Surface *rgb = SDL_ConvertSurface(frame, SDL_PIXELFORMAT_RGB24);
	SDL_DestroySurface(frame);
	return rgb;
}

SDL_Surface *NativeRenderer_TakeFrameCapture(int width, int height)
{
	SDL_Surface *scaled = s_frameCapture != NULL ? SDL_ScaleSurface(s_frameCapture, width, height, SDL_SCALEMODE_LINEAR) : NULL;
	SDL_DestroySurface(s_frameCapture);
	s_frameCapture = NULL;
	return scaled;
}

unsigned int NativeRenderer_UploadTrackPreview(const unsigned char *rgb, int pitch, int width, int height)
{
	if (rgb == NULL || width <= 0 || height <= 0)
	{
		return 0;
	}
	u8 *rgba = SDL_malloc((size_t)width * height * 4);
	if (rgba == NULL)
	{
		return 0;
	}
	if (!SDL_ConvertPixels(width, height, SDL_PIXELFORMAT_RGB24, rgb, pitch, SDL_PIXELFORMAT_RGBA32, rgba, width * 4))
	{
		SDL_free(rgba);
		return 0;
	}
	if (s_trackPreviewTexture == 0)
	{
		glGenTextures(1, &s_trackPreviewTexture);
	}
	// DR_PSYX_TEX stores the host texture handle in 24 bits.
	if (s_trackPreviewTexture == 0 || s_trackPreviewTexture > 0xffffff)
	{
		SDL_free(rgba);
		return 0;
	}
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, s_trackPreviewTexture);
	// Mipmaps keep the image smooth when the menu box is smaller than the file.
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	glGenerateMipmap(GL_TEXTURE_2D);
	SDL_free(rgba);
	s_lastBoundTexture = (TextureID)-1;
	return s_trackPreviewTexture;
}

u32 NativeRenderer_UploadTrackMap(const u16 *pixels)
{
	if (pixels == NULL || s_trackMapTexture == (TextureID)-1 || s_trackMapTexture > 0xffffff) { return 0; }
	u8 rgba[NATIVE_TRACK_MAP_TEXTURE_SIZE * NATIVE_TRACK_MAP_TEXTURE_SIZE * 4];
	for (int i = 0; i < NATIVE_TRACK_MAP_TEXTURE_SIZE * NATIVE_TRACK_MAP_TEXTURE_SIZE; i++)
	{
		u16 pixel = pixels[i];
		rgba[i * 4] = (u8)((pixel & 31) * 255 / 31);
		rgba[i * 4 + 1] = (u8)(((pixel >> 5) & 31) * 255 / 31);
		rgba[i * 4 + 2] = (u8)(((pixel >> 10) & 31) * 255 / 31);
		rgba[i * 4 + 3] = pixel == 0 ? 0 : 255;
	}
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, s_trackMapTexture);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, NATIVE_TRACK_MAP_TEXTURE_SIZE, NATIVE_TRACK_MAP_TEXTURE_SIZE,
	                GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	s_lastBoundTexture = (TextureID)-1;
	return s_trackMapTexture;
}

internal void NativeRenderer_CompilePSXShader(GTEShader *sh, const char *source)
{
	sh->shader = NativeRenderer_Shader_Compile(source, true);

	sh->bilinearFilterLoc = glGetUniformLocation(sh->shader, "bilinearFilter");
	sh->projectionLoc = glGetUniformLocation(sh->shader, "Projection");
	sh->texelSizeLoc = glGetUniformLocation(sh->shader, "texelSize");
	sh->texLoc = glGetUniformLocation(sh->shader, "s_texture");
	sh->lutLoc = glGetUniformLocation(sh->shader, "s_rgLut");
	sh->psxSemiTransPassLoc = glGetUniformLocation(sh->shader, "psxSemiTransPass");
	sh->psxDrawMaskSetLoc = glGetUniformLocation(sh->shader, "psxDrawMaskSet");
	sh->psxTextureOutputStpLoc = glGetUniformLocation(sh->shader, "psxTextureOutputStp");
	sh->disableDitherLoc = glGetUniformLocation(sh->shader, "disableDither");
	sh->viewToneLoc = glGetUniformLocation(sh->shader, "viewTone");
	sh->viewPaletteLoc = glGetUniformLocation(sh->shader, "viewPalette");
	NativeRenderer_InvalidateUniformCache();
}

internal void NativeRenderer_InitialisePSXShaders(void)
{
	NativeRenderer_CompilePSXShader(&s_gteShaderPsx, gte_shader_psx);
	if (NativeBench_LevelProjection() || NativeBench_AllowLevelRaster())
	{
		NativeProjection_SetProgram(s_gteShaderPsx.shader);
	}
	NativeRenderer_CompilePSXShader(&s_gteShader32Rgba, gte_shader_32_rgba);
}

// NOTE(aalhendi): GPU VRAM pack. Samples an RGBA render texture and writes PS1
// 5:5:5:1 pixels into RG8 VRAM, low byte in R and high byte in G. NEAREST
// sampling and integer channel shifts preserve the packed PS1 pixel value.
global_variable const char *ctr_pack_shader = "#ifdef VERTEX\n"
                                              "attribute vec2 a_position;\n"
                                              "varying vec2 v_uv;\n"
                                              "uniform int flipY;\n"
                                              "void main() {\n"
                                              "	v_uv = a_position * 0.5 + 0.5;\n"
                                              "	if (flipY != 0) { v_uv.y = 1.0 - v_uv.y; }\n"
                                              "	gl_Position = vec4(a_position, 0.0, 1.0);\n"
                                              "}\n"
                                              "#endif\n"
                                              "#ifdef FRAGMENT\n"
                                              "varying vec2 v_uv;\n"
                                              "uniform sampler2D s_src;\n"
                                              "void main() {\n"
                                              "	ivec4 c = ivec4(texture2D(s_src, v_uv) * 255.0 + 0.5);\n"
                                              "	int px16 = (c.r >> 3) | ((c.g >> 3) << 5) | ((c.b >> 3) << 10) | ((c.a >> 7) << 15);\n"
                                              "	fragColor = vec4(float(px16 & 0xFF) / 255.0, float((px16 >> 8) & 0xFF) / 255.0, 0.0, 0.0);\n"
                                              "}\n"
                                              "#endif\n";

// NOTE(aalhendi): Expand packed VRAM without losing bit 15. Internal render
// targets carry that PS1 STP/mask bit in alpha so packing them is lossless.
global_variable const char *ctr_present_vram_shader = "#ifdef VERTEX\n"
                                                      "attribute vec2 a_position;\n"
                                                      "varying vec2 v_uv;\n"
                                                      "uniform vec4 sourceRect;\n"
                                                      "void main() {\n"
                                                      "\tvec2 screenUV = a_position * 0.5 + 0.5;\n"
                                                      "\tvec2 sourcePixel = sourceRect.xy + vec2(screenUV.x, 1.0 - screenUV.y) * sourceRect.zw;\n"
                                                      "\tv_uv = sourcePixel / vec2(1024.0, 1024.0);\n"
                                                      "\tgl_Position = vec4(a_position, 0.0, 1.0);\n"
                                                      "}\n"
                                                      "#endif\n"
                                                      "#ifdef FRAGMENT\n"
                                                      "varying vec2 v_uv;\n"
                                                      "uniform sampler2D s_texture;\n"
                                                      "void main() {\n"
                                                      "\tivec2 packedBytes = ivec2(texture2D(s_texture, v_uv).rg * 255.0 + 0.5);\n"
                                                      "\tint pixel = packedBytes.r | (packedBytes.g << 8);\n"
                                                      "\tivec3 color5 = ivec3(pixel & 31, (pixel >> 5) & 31, (pixel >> 10) & 31);\n"
                                                      "\tivec3 color8 = (color5 << 3) | (color5 >> 2);\n"
                                                      "\tfloat stp = float((pixel >> 15) & 1);\n"
                                                      "\tfragColor = vec4(vec3(color8) / 255.0, stp);\n"
                                                      "}\n"
                                                      "#endif\n";

internal void NativeRenderer_InitVRAMPipelines(void)
{
	local_persist const float quad[12] = {-1.f, -1.f, -1.f, 1.f, 1.f, 1.f, -1.f, -1.f, 1.f, 1.f, 1.f, -1.f};

	s_packShader = NativeRenderer_Shader_Compile(ctr_pack_shader, false);
	glUseProgram(s_packShader);
	const GLint packSrcLoc = glGetUniformLocation(s_packShader, "s_src");
	s_packFlipYLoc = glGetUniformLocation(s_packShader, "flipY");
	glUniform1i(packSrcLoc, 0);
	glUseProgram(0);

	s_presentVramShader = NativeRenderer_Shader_Compile(ctr_present_vram_shader, false);
	s_fxaaShader = NativeRenderer_Shader_Compile(ctr_fxaa_shader, false);
	s_timeStopShader = NativeRenderer_Shader_Compile(
	    "#ifdef VERTEX\n"
	    "attribute vec2 a_position; varying vec2 uv;\n"
	    "void main() { uv = a_position * 0.5 + 0.5; gl_Position = vec4(a_position, 0.0, 1.0); }\n"
	    "#endif\n#ifdef FRAGMENT\n"
	    "varying vec2 uv; uniform sampler2D s_texture;\n"
	    "void main() { vec4 c = texture2D(s_texture, uv);\n"
	    "float l = dot(c.rgb, vec3(0.299, 0.587, 0.114));\n"
	    "vec3 blue = mix(vec3(0.005, 0.015, 0.08), vec3(0.03, 0.20, 1.0), smoothstep(0.0, 0.55, l));\n"
	    "vec3 yellow = mix(vec3(1.0, 0.78, 0.015), vec3(1.0, 1.0, 0.28), smoothstep(0.55, 1.0, l));\n"
	    "vec3 palette = mix(blue, yellow, smoothstep(0.45, 0.60, l));\n"
	    "fragColor = vec4(mix(c.rgb, palette, 0.80) * 0.92, c.a); }\n#endif\n", false);
	s_presentVramSourceRectLoc = glGetUniformLocation(s_presentVramShader, "sourceRect");

	glGenVertexArrays(1, &s_vramQuadVAO);
	glGenBuffers(1, &s_vramQuadVBO);
	glBindVertexArray(s_vramQuadVAO);
	glBindBuffer(GL_ARRAY_BUFFER, s_vramQuadVBO);
	glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
	glEnableVertexAttribArray(a_position);
	glVertexAttribPointer(a_position, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void *)0);
	glBindVertexArray(0);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
}

internal void NativeRenderer_DrawWorldEffect(GLuint shader, TextureID source, GLuint destination)
{
	glBindFramebuffer(GL_FRAMEBUFFER, destination);
	glUseProgram(shader);
	glBindTexture(GL_TEXTURE_2D, source);
	NativeRenderer_DrawScreenQuad();
}

void NativeRenderer_ApplyWorldEffects(bool timeStop, bool fxaa)
{
	if (s_mainRenderTarget.width <= 0 || s_mainRenderTarget.height <= 0)
	{
		return;
	}
	if (s_previousOffscreenState)
	{
		NativeRenderer_SetOffscreenState(&s_previousOffscreen, 0);
	}
	const int width = s_mainRenderTarget.width;
	const int height = s_mainRenderTarget.height;
	NativeRenderer_EnsureRenderTarget(&s_worldEffectTarget, width, height);
	glDisable(GL_STENCIL_TEST);
	NativeRenderer_SetScissorState(0);
	NativeRenderer_EnableDepth(0);
	NativeRenderer_SetBlendMode(BM_NONE);
	NativeRenderer_SetViewPort(0, 0, width, height);
	glActiveTexture(GL_TEXTURE0);
	glBindVertexArray(s_vramQuadVAO);

	// Always finish in the main target, retaining its stencil for the HUD.
	// With both effects active the palette pass supplies FXAA's input directly.
	if (timeStop && fxaa)
	{
		NativeRenderer_DrawWorldEffect(s_timeStopShader, s_mainRenderTarget.texture, s_worldEffectTarget.framebuffer);
	}
	else
	{
		glBindFramebuffer(GL_READ_FRAMEBUFFER, s_mainRenderTarget.framebuffer);
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s_worldEffectTarget.framebuffer);
		glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
	}
	NativeRenderer_DrawWorldEffect(fxaa ? s_fxaaShader : s_timeStopShader, s_worldEffectTarget.texture, s_mainRenderTarget.framebuffer);
	glEnable(GL_STENCIL_TEST);
	s_previousShader = (ShaderID)-1;
	s_lastBoundTexture = (TextureID)-1;
}

internal void NativeRenderer_InitRG8LUT(void)
{
	for (u16 y = 0; y < LUT_HEIGHT; y++)
	{
		u8 *row = rgLUT + y * (LUT_WIDTH * 4);
		for (u16 x = 0; x < LUT_WIDTH; x++)
		{
			const u16 c = (y << 8) | x;
			u8 *pixel = row + x * 4;
			pixel[0] = (u8)((c & 31) << 3);
			pixel[1] = (u8)(((c >> 5) & 31) << 3);
			pixel[2] = (u8)(((c >> 10) & 31) << 3);
			pixel[3] = (u8)(((c >> 15) & 1) << 7);
		}
	}
}

#include "graphics/native_anisotropy.c"

static void NativeRenderer_InitVramTarget(TextureID *texture, GLuint *framebuffer)
{
	glGenTextures(1, texture);
	glBindTexture(GL_TEXTURE_2D, *texture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	// set storage size
	glTexImage2D(GL_TEXTURE_2D, 0, VRAM_INTERNAL_FORMAT, VRAM_WIDTH, VRAM_HEIGHT, 0, VRAM_FORMAT, GL_UNSIGNED_BYTE, NULL);
	glBindTexture(GL_TEXTURE_2D, 0);
	// VRAM framebuffer for offscreen blitting to VRAM
	glGenFramebuffers(1, framebuffer);
	{
		glBindFramebuffer(GL_FRAMEBUFFER, *framebuffer);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, *texture, 0);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
	}
}

int NativeRenderer_InitialisePSX(void)
{
	SDL_memset(s_vram.cpuPixels, 0, sizeof(s_vram.cpuPixels));
	NativeVramMirror_Mark(&s_sampleMirror, 0, VRAM_HEIGHT);
	sampleGpuWrites = (RECT16){0, 0, VRAM_WIDTH, VRAM_HEIGHT};
	s_clutStpEpoch++;
	s_vram.cpuDirtyRects[0].x = 0;
	s_vram.cpuDirtyRects[0].y = 0;
	s_vram.cpuDirtyRects[0].w = VRAM_WIDTH;
	s_vram.cpuDirtyRects[0].h = VRAM_HEIGHT;
	s_vram.cpuDirtyRectCount = 1;
	SDL_memset(s_vram.gpuNewerTiles, 0, sizeof(s_vram.gpuNewerTiles));
	NativeRenderer_InitRG8LUT();
	NativeRenderer_GenerateCommonTextures();
	GLint glMajor = 0;
	GLint glMinor = 0;
	glGetIntegerv(GL_MAJOR_VERSION, &glMajor);
	glGetIntegerv(GL_MINOR_VERSION, &glMinor);
	const bool hasGL33 = glMajor > 3 || (glMajor == 3 && glMinor >= 3);
	s_dualSourceBlend = hasGL33;
	s_previousBlendMode = BM_NONE;
	s_configuredBlend = BM_NONE;
	NativeRenderer_InitialisePSXShaders();
	NativeFilter_Init();
	NativeRenderer_InitVRAMPipelines();

#if defined(CTR_INTERNAL)
	s_gpuTimerSupported = hasGL33 || SDL_GL_ExtensionSupported("GL_ARB_timer_query");
	if (s_gpuTimerSupported)
	{
		gpuTimestamp = (void (APIENTRY *)(GLuint, GLenum))SDL_GL_GetProcAddress("glQueryCounter");
		gpuQuery64 = (void (APIENTRY *)(GLuint, GLenum, u64 *))SDL_GL_GetProcAddress("glGetQueryObjectui64v");
		GLuint queryIds[NATIVE_GPU_TIMER_QUERY_COUNT];
		glGenQueries(NATIVE_GPU_TIMER_QUERY_COUNT, queryIds);
		for (s32 i = 0; i < NATIVE_GPU_TIMER_QUERY_COUNT; i++)
		{
			s_gpuTimerQueries[i].id = queryIds[i];
		}
	}
#endif

	glDepthFunc(GL_LEQUAL);
	glEnable(GL_STENCIL_TEST);
	glBlendColor(0.25f, 0.25f, 0.25f, 0.5f);

	// Main and offscreen draws share one explicit render-target contract. The
	// main target stays at CTR's logical display size; host scaling is deferred
	// to presentation.
	NativeRenderer_InitRenderTarget(&s_mainRenderTarget);
	NativeRenderer_InitRenderTarget(&s_worldEffectTarget);
	glBindTexture(GL_TEXTURE_2D, s_worldEffectTarget.texture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D, 0);
	NativeRenderer_InitRenderTarget(&s_offscreenRenderTarget);

	NativeRenderer_InitVramTarget(&s_vram.texture, &s_glVramFramebuffer);

	// gen vertex buffer and index buffer
	{
		glGenBuffers(MAX_NUM_VERTEX_BUFFERS, s_glVertexBuffer);
		glGenBuffers(MAX_NUM_VERTEX_BUFFERS, modelElements);
		glGenVertexArrays(MAX_NUM_VERTEX_BUFFERS, s_glVertexArray);

		for (int i = 0; i < MAX_NUM_VERTEX_BUFFERS; i++)
		{
			glBindVertexArray(s_glVertexArray[i]);

			glBindBuffer(GL_ARRAY_BUFFER, s_glVertexBuffer[i]);
			glBufferData(GL_ARRAY_BUFFER, sizeof(GrVertex) * MAX_VERTEX_BUFFER_SIZE, NULL, GL_DYNAMIC_DRAW);

			glEnableVertexAttribArray(a_position);
			glEnableVertexAttribArray(a_texcoord);
			glEnableVertexAttribArray(a_color);
			glEnableVertexAttribArray(a_extra);
			glEnableVertexAttribArray(a_page_clut);
			if (NativeBench_AllowLevelRaster())
			{
				glEnableVertexAttribArray(a_levelOffset);
				glVertexAttribPointer(a_levelOffset, 2, GL_SHORT, GL_FALSE, sizeof(GrVertex), &((GrVertex *)NULL)->levelOffset);
			}

			glVertexAttribPointer(a_position, 4, GL_FLOAT, GL_FALSE, sizeof(GrVertex), &((GrVertex *)NULL)->x);
			glVertexAttribPointer(a_page_clut, 2, GL_UNSIGNED_SHORT, GL_FALSE, sizeof(GrVertex), &((GrVertex *)NULL)->page);
			glVertexAttribPointer(a_texcoord, 4, GL_UNSIGNED_BYTE, GL_FALSE, sizeof(GrVertex), &((GrVertex *)NULL)->u);
			glVertexAttribPointer(a_color, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(GrVertex), &((GrVertex *)NULL)->r);
			glVertexAttribPointer(a_extra, 4, GL_BYTE, GL_FALSE, sizeof(GrVertex), &((GrVertex *)NULL)->tcx);
		}

		glBindVertexArray(0);
		glBindBuffer(GL_ARRAY_BUFFER, 0);
	}

	NativeRenderer_ResetDevice();

	return 1;
}

// Uniform values live in the program that owns them, so a remembered value only
// stands while that program is the one in use. Splits mostly repeat the same state.
enum UniformSlot
{
	UNIFORM_BILINEAR,
	UNIFORM_DITHER,
	UNIFORM_SEMITRANS_PASS,
	UNIFORM_TEXTURE_OUTPUT_STP,
	UNIFORM_DRAW_MASK_SET,
	UNIFORM_VIEW_TONE,
	UNIFORM_SLOT_COUNT,
};

typedef struct
{
	ShaderID program;
	int value;
} CachedUniform;

enum
{
	ORTHO_ARGUMENT_COUNT = 6,
};

typedef struct
{
	ShaderID program;
	float arguments[ORTHO_ARGUMENT_COUNT];
} CachedOrtho;

global_variable CachedUniform s_uniformCache[UNIFORM_SLOT_COUNT];
global_variable CachedOrtho s_orthoCache;
global_variable int s_polygonModeLine = -1;

internal void NativeRenderer_InvalidateUniformCache(void)
{
	for (int i = 0; i < UNIFORM_SLOT_COUNT; i++)
	{
		s_uniformCache[i].program = (ShaderID)-1;
	}
	s_orthoCache.program = (ShaderID)-1;
	s_polygonModeLine = -1;
}

internal void NativeRenderer_SetUniform1i(enum UniformSlot slot, GLint location, int value)
{
	CachedUniform *cached = &s_uniformCache[slot];

	if (location < 0)
	{
		return;
	}

	const b32 programKnown = s_previousShader != (ShaderID)-1;
	if (programKnown && cached->program == s_previousShader && cached->value == value)
	{
		return;
	}

	const u64 detailStart = NativePerf_DetailStart();
	glUniform1i(location, value);
	NativePerf_DetailEnd(NATIVE_DETAIL_GL_UNIFORM, detailStart);
	cached->program = programKnown ? s_previousShader : (ShaderID)-1;
	cached->value = value;
}

internal void NativeRenderer_Ortho2D(float left, float right, float bottom, float top, float znear, float zfar)
{
	const float arguments[ORTHO_ARGUMENT_COUNT] = {left, right, bottom, top, znear, zfar};

	if (s_previousShader != (ShaderID)-1 && s_orthoCache.program == s_previousShader && memcmp(s_orthoCache.arguments, arguments, sizeof(arguments)) == 0)
	{
		return;
	}
	s_orthoCache.program = s_previousShader;
	memcpy(s_orthoCache.arguments, arguments, sizeof(arguments));

	float a = 2.0f / (right - left);
	float b = 2.0f / (top - bottom);
	float c = 2.0f / (znear - zfar);

	float x = (left + right) / (left - right);
	float y = (bottom + top) / (bottom - top);

	// -1..1
	float z = (znear + zfar) / (znear - zfar);

	float ortho[16] = {a, 0, 0, 0, 0, b, 0, 0, 0, 0, c, 0, x, y, z, 1};

	glUniformMatrix4fv(u_projectionLoc, 1, GL_FALSE, ortho);
}

void NativeRenderer_SetupClipMode(const RECT16 *rect, const DISPENV *displayEnv, int enable)
{
	if ((displayEnv->disp.w <= 0) || (displayEnv->disp.h <= 0))
	{
		NativeRenderer_SetScissorState(0);
		return;
	}

	if ((rect->w <= 0) || (rect->h <= 0))
	{
		// NOTE(aalhendi): Retail draw-area commands define inclusive corners.
		// Collapsed areas clip all pixels; GL scissor rejects negative sizes.
		NativeRenderer_SetScissorState(enable != 0);
		if (enable)
		{
			glScissor(0, 0, 0, 0);
		}
		return;
	}

	// [A] isinterlaced dirty hack for widescreen
	const bool scissorOn = enable && (displayEnv->isinter || (rect->x - displayEnv->disp.x > 0 || rect->y - displayEnv->disp.y > 0 ||
	                                                          rect->w < displayEnv->disp.w || rect->h < displayEnv->disp.h));

	NativeRenderer_SetScissorState(scissorOn);

	if (!scissorOn)
	{
		return;
	}

	const float emuScreenAspect = 1.0f;

	const float psxScreenWInv = 1.0f / (float)displayEnv->disp.w;
	const float psxScreenHInv = 1.0f / (float)displayEnv->disp.h;

	// first map to 0..1
	float clipRectX = (float)(rect->x - displayEnv->disp.x) * psxScreenWInv;
	float clipRectY = (float)(rect->y - displayEnv->disp.y) * psxScreenHInv;
	float clipRectW = (float)(rect->w) * psxScreenWInv;
	float clipRectH = (float)(rect->h) * psxScreenHInv;

	// then map to screen
	{
		clipRectX -= 0.5f;

		clipRectX *= emuScreenAspect;
		clipRectW *= emuScreenAspect;

		clipRectX += 0.5f;
	}

	// Normal game draws target the main framebuffer, whose raster is the PSX
	// display size mapped through the render-scale mode (integer multiple, or
	// the presentation viewport in Native mode). Host-window coordinates are
	// introduced only by the final presentation pass. The scissor box is
	// computed in logical display pixels and then magnified per axis into
	// target pixels against the target raster actually bound this frame; this
	// branch is only reached for on-screen draws, so the offscreen targets
	// keep their PSX-sized spaces untouched.
	const float viewportX = 0.0f;
	const float viewportY = 0.0f;
	const float viewportW = (float)displayEnv->disp.w;
	const float viewportH = (float)displayEnv->disp.h;
	const float flipOffset = viewportY + viewportH - clipRectH * viewportH;
	const float crx = viewportX + clipRectX * viewportW;
	const float cry = clipRectY * viewportH;
	const float crw = clipRectW * viewportW;
	const float crh = clipRectH * viewportH;

	glScissor(NativeRenderScale_ScaleAxisCoord(crx, displayEnv->disp.w, s_mainRenderTarget.width),
	          NativeRenderScale_ScaleAxisCoord(flipOffset - cry, displayEnv->disp.h, s_mainRenderTarget.height),
	          NativeRenderScale_ScaleAxisCoord(crw, displayEnv->disp.w, s_mainRenderTarget.width),
	          NativeRenderScale_ScaleAxisCoord(crh, displayEnv->disp.h, s_mainRenderTarget.height));
}

internal void NativeRenderer_SetShader(const ShaderID shader)
{
	if (s_previousShader != shader)
	{
		const u64 detailStart = NativePerf_DetailStart();
		glUseProgram(shader);
		NativePerf_DetailEnd(NATIVE_DETAIL_GL_PROGRAM, detailStart);

		s_previousShader = shader;
	}
}


void NativeRenderer_SetTexture(TextureID texture, TexFormat texFormat)
{
	switch (texFormat)
	{
	case TF_4_BIT:
	case TF_8_BIT:
	case TF_16_BIT:
		NativeRenderer_SetShader(s_gteShaderPsx.shader);
		if (projectionPending)
		{
			NativeProjection_Apply(&nativeLevelFaces);
		}
		u_bilinearFilterLoc = s_gteShaderPsx.bilinearFilterLoc;
		u_projectionLoc = s_gteShaderPsx.projectionLoc;
		u_texelSizeLoc = -1;
		u_psxSemiTransPassLoc = s_gteShaderPsx.psxSemiTransPassLoc;
		u_psxDrawMaskSetLoc = s_gteShaderPsx.psxDrawMaskSetLoc;
		u_psxTextureOutputStpLoc = s_gteShaderPsx.psxTextureOutputStpLoc;
		u_disableDitherLoc = s_gteShaderPsx.disableDitherLoc;
		u_viewToneLoc = s_gteShaderPsx.viewToneLoc;
		u_viewPaletteLoc = s_gteShaderPsx.viewPaletteLoc;
		break;
	case TF_32_BIT_RGBA:
		NativeRenderer_SetShader(s_gteShader32Rgba.shader);
		u_bilinearFilterLoc = s_gteShader32Rgba.bilinearFilterLoc;
		u_projectionLoc = s_gteShader32Rgba.projectionLoc;
		u_texelSizeLoc = s_gteShader32Rgba.texelSizeLoc;
		u_psxSemiTransPassLoc = s_gteShader32Rgba.psxSemiTransPassLoc;
		u_psxDrawMaskSetLoc = s_gteShader32Rgba.psxDrawMaskSetLoc;
		u_psxTextureOutputStpLoc = s_gteShader32Rgba.psxTextureOutputStpLoc;
		u_disableDitherLoc = s_gteShader32Rgba.disableDitherLoc;
		u_viewToneLoc = s_gteShader32Rgba.viewToneLoc;
		u_viewPaletteLoc = s_gteShader32Rgba.viewPaletteLoc;
		break;
	}

	if (g_dbg_texturelessMode)
	{
		texture = s_whiteTexture;
	}

	// NOTE(penta3): s_texture (unit 0) and s_rgLut (unit 1) sampler bindings are baked
	// into each program at compile time (NativeRenderer_Shader_Compile) and uniform
	// values persist per-program, so re-setting them on every split was redundant GL
	// churn. bilinearFilter stays here because it toggles at runtime (debug key).
	if (u_bilinearFilterLoc >= 0)
	{
		NativeRenderer_SetUniform1i(UNIFORM_BILINEAR, u_bilinearFilterLoc, g_cfg_bilinearFiltering);
	}
	if (u_disableDitherLoc >= 0)
	{
		NativeRenderer_SetUniform1i(UNIFORM_DITHER, u_disableDitherLoc, g_config.dithering ? 0 : 1);
	}

	if (s_lastBoundTexture == texture)
	{
		return;
	}

	glActiveTexture(GL_TEXTURE0);
	const u64 detailStart = NativePerf_DetailStart();
	glBindTexture(GL_TEXTURE_2D, texture);
	NativePerf_DetailEnd(NATIVE_DETAIL_GL_TEXTURE, detailStart);

	s_lastBoundTexture = texture;
}

void NativeRenderer_SetOverrideTextureSize(int width, int height)
{
	if (u_texelSizeLoc == -1)
	{
		return;
	}

	float vec[] = {1.0f / (float)width, 1.0f / (float)height};
	glUniform2fv(u_texelSizeLoc, 1, vec);
}

void NativeRenderer_SetPSXTextureSemiTransPass(int pass)
{
	NativeRenderer_SetUniform1i(UNIFORM_SEMITRANS_PASS, u_psxSemiTransPassLoc, pass);
}

void NativeRenderer_SetPSXTextureOutputSTP(int enabled)
{
	NativeRenderer_SetUniform1i(UNIFORM_TEXTURE_OUTPUT_STP, u_psxTextureOutputStpLoc, enabled);
}

void NativeRenderer_SetPSXDrawMaskSet(int maskSet)
{
	NativeRenderer_SetUniform1i(UNIFORM_DRAW_MASK_SET, u_psxDrawMaskSetLoc, maskSet);
}

internal void NativeRenderer_DestroyTexture(TextureID texture)
{
	if (texture == (TextureID)-1)
	{
		return;
	}

	glDeleteTextures(1, &texture);
}

internal u16 NativeRenderer_PackRGB24ToPSX15(u8 r, u8 g, u8 b)
{
	return (u16)(((r >> 3) & 0x1f) | (((g >> 3) & 0x1f) << 5) | (((b >> 3) & 0x1f) << 10));
}

internal float NativeRenderer_PSXColorComponentFloat(u8 value)
{
	const u8 psx8 = (u8)((value >> 3) << 3);
	return (float)psx8 / 255.0f;
}

internal int NativeRenderer_ClipVRAMRect(RECT16 *out, int x, int y, int w, int h)
{
	if ((w <= 0) || (h <= 0))
	{
		return 0;
	}

	if (x < 0)
	{
		w += x;
		x = 0;
	}
	if (y < 0)
	{
		h += y;
		y = 0;
	}
	if (x + w > VRAM_WIDTH)
	{
		w = VRAM_WIDTH - x;
	}
	if (y + h > VRAM_HEIGHT)
	{
		h = VRAM_HEIGHT - y;
	}
	if ((w <= 0) || (h <= 0))
	{
		return 0;
	}

	out->x = (s16)x;
	out->y = (s16)y;
	out->w = (s16)w;
	out->h = (s16)h;
	return 1;
}

internal int NativeRenderer_DirtyRectContains(const RECT16 *outer, const RECT16 *inner)
{
	const int outerRight = outer->x + outer->w;
	const int outerBottom = outer->y + outer->h;
	const int innerRight = inner->x + inner->w;
	const int innerBottom = inner->y + inner->h;

	return (outer->x <= inner->x) && (outer->y <= inner->y) && (outerRight >= innerRight) && (outerBottom >= innerBottom);
}

internal int NativeRenderer_TryMergeDirtyRect(RECT16 *dst, const RECT16 *src)
{
	const int dstRight = dst->x + dst->w;
	const int dstBottom = dst->y + dst->h;
	const int srcRight = src->x + src->w;
	const int srcBottom = src->y + src->h;

	if ((dst->y == src->y) && (dst->h == src->h) && (src->x <= dstRight) && (dst->x <= srcRight))
	{
		const int x0 = (src->x < dst->x) ? src->x : dst->x;
		const int x1 = (srcRight > dstRight) ? srcRight : dstRight;
		dst->x = (s16)x0;
		dst->w = (s16)(x1 - x0);
		return 1;
	}

	if ((dst->x == src->x) && (dst->w == src->w) && (src->y <= dstBottom) && (dst->y <= srcBottom))
	{
		const int y0 = (src->y < dst->y) ? src->y : dst->y;
		const int y1 = (srcBottom > dstBottom) ? srcBottom : dstBottom;
		dst->y = (s16)y0;
		dst->h = (s16)(y1 - y0);
		return 1;
	}

	return 0;
}

internal void NativeRenderer_AppendCpuDirtyRect(const RECT16 *rect)
{
	for (s32 i = 0; i < s_vram.cpuDirtyRectCount; i++)
	{
		if (NativeRenderer_DirtyRectContains(&s_vram.cpuDirtyRects[i], rect))
		{
			return;
		}

		if (NativeRenderer_DirtyRectContains(rect, &s_vram.cpuDirtyRects[i]))
		{
			s_vram.cpuDirtyRects[i] = *rect;
			return;
		}

		if (NativeRenderer_TryMergeDirtyRect(&s_vram.cpuDirtyRects[i], rect))
		{
			return;
		}
	}

	if (s_vram.cpuDirtyRectCount >= NATIVE_VRAM_DIRTY_RECT_CAP)
	{
		NativeRenderer_UpdateVRAM();
	}

	if (s_vram.cpuDirtyRectCount < NATIVE_VRAM_DIRTY_RECT_CAP)
	{
		s_vram.cpuDirtyRects[s_vram.cpuDirtyRectCount] = *rect;
		s_vram.cpuDirtyRectCount++;
	}
}

// Whether a CLUT has any entry with the STP bit, per CLUT and depth. Every VRAM
// write bumps the epoch, which retires the cached answers.
enum
{
	CLUT_STP_KEY_COUNT = 1 << 17,
	CLUT_STP_X_UNIT = 16,
	CLUT_STP_Y_SHIFT = 6,
	CLUT_STP_X_MASK = 0x3f,
	CLUT_STP_BIT = 0x8000,
	CLUT_STP_ENTRIES_4BIT = 16,
	CLUT_STP_ENTRIES_8BIT = 256,
};

global_variable u32 s_clutStpEpoch = 1;
global_variable u32 s_clutStpStamp[CLUT_STP_KEY_COUNT];
global_variable u8 s_clutStpValue[CLUT_STP_KEY_COUNT];

enum NativeClutBlend NativeRenderer_ClutBlend(u16 clut, bool eightBit)
{
	const u32 key = ((u32)clut << 1) | (eightBit ? 1u : 0u);
	if (s_clutStpStamp[key] == s_clutStpEpoch)
	{
		return s_clutStpValue[key];
	}

	const int x = (clut & CLUT_STP_X_MASK) * CLUT_STP_X_UNIT;
	const int y = (clut >> CLUT_STP_Y_SHIFT) & (VRAM_HEIGHT - 1);
	const int count = eightBit ? CLUT_STP_ENTRIES_8BIT : CLUT_STP_ENTRIES_4BIT;
	// Leave GPU-owned palettes to per-pixel STP testing without a synchronous readback.
	enum NativeClutBlend blend = NATIVE_CLUT_MIXED;

	if (NativeFilter_Readable((RECT16){x, y, count, 1}))
	{
		const u16 *row = s_vram.cpuPixels + (size_t)y * VRAM_WIDTH + x;
		bool opaque = false, blended = false;
		for (int i = 0; i < count && !(opaque && blended); i++)
		{
			// Zero is discarded, while black with STP set is visible.
			blended |= (row[i] & CLUT_STP_BIT) != 0;
			opaque |= row[i] != 0 && !(row[i] & CLUT_STP_BIT);
		}
		if (!blended || !opaque)
		{
			blend = blended ? NATIVE_CLUT_BLENDED : NATIVE_CLUT_OPAQUE;
		}
	}

	s_clutStpStamp[key] = s_clutStpEpoch;
	s_clutStpValue[key] = blend;
	return blend;
}

internal void NativeRenderer_MarkVRAMDirty(int x, int y, int w, int h)
{
	RECT16 rect;
	s_clutStpEpoch++;

	if (!NativeRenderer_ClipVRAMRect(&rect, x, y, w, h))
	{
		return;
	}

	NativeFilter_Invalidate(rect);
	if (s_activeVram == s_sampleVram)
	{
		// A temporary CPU write can be decoded before its packed upload.
		NativeVram_IncludeWrite(&sampleGpuWrites, rect);
	}
	NativeVramMirror_Mark(&s_sampleMirror, rect.y, rect.h);
	NativeRenderer_AppendCpuDirtyRect(&rect);
}

internal void NativeRenderer_MarkGpuVRAMNewer(int x, int y, int w, int h)
{
	RECT16 rect;
	s_clutStpEpoch++;

	if (!NativeRenderer_ClipVRAMRect(&rect, x, y, w, h))
	{
		return;
	}

	NativeFilter_Invalidate(rect);
	NativeVram_IncludeWrite(&sampleGpuWrites, rect);
	const int tileX0 = rect.x / NATIVE_VRAM_TILE_SIZE;
	const int tileY0 = rect.y / NATIVE_VRAM_TILE_SIZE;
	const int tileX1 = (rect.x + rect.w - 1) / NATIVE_VRAM_TILE_SIZE;
	const int tileY1 = (rect.y + rect.h - 1) / NATIVE_VRAM_TILE_SIZE;

	for (int tileY = tileY0; tileY <= tileY1; tileY++)
	{
		for (int tileX = tileX0; tileX <= tileX1; tileX++)
		{
			const int tileIndex = tileY * NATIVE_VRAM_TILE_COLS + tileX;
			s_vram.gpuNewerTiles[tileIndex >> 5] |= 1u << (tileIndex & 31);
		}
	}
}

void NativeRenderer_ClearVRAM(int x, int y, int w, int h, u8 r, u8 g, u8 b)
{
	u16 *dst = s_vram.cpuPixels + x + y * VRAM_WIDTH;
	const u16 color = NativeRenderer_PackRGB24ToPSX15(r, g, b);

	if (x + w > VRAM_WIDTH)
	{
		w = VRAM_WIDTH - x;
	}

	if (y + h > VRAM_HEIGHT)
	{
		h = VRAM_HEIGHT - y;
	}

	// clear VRAM region with given color
	for (int i = 0; i < h; i++)
	{
		u16 *tmp = dst;

		for (int j = 0; j < w; j++)
		{
			*tmp++ = color;
		}

		dst += VRAM_WIDTH;
	}

	NativeRenderer_MarkVRAMDirty(x, y, w, h);
}

void NativeRenderer_Clear(int x, int y, int w, int h, u8 r, u8 g, u8 b)
{
	if ((w <= 0) || (h <= 0))
	{
		return;
	}

	int displayX = activeDispEnv.disp.x;
	int displayY = activeDispEnv.disp.y;
	int displayW = activeDispEnv.disp.w;
	int displayH = activeDispEnv.disp.h;

	if ((displayW <= 0) || (displayH <= 0))
	{
		displayX = activeDrawEnv.clip.x;
		displayY = activeDrawEnv.clip.y;
		displayW = activeDrawEnv.clip.w;
		displayH = activeDrawEnv.clip.h;
	}

	if ((displayW <= 0) || (displayH <= 0))
	{
		return;
	}

	const int clearRight = x + w;
	const int clearBottom = y + h;
	const int displayRight = displayX + displayW;
	const int displayBottom = displayY + displayH;

	const int overlapX = x > displayX ? x : displayX;
	const int overlapY = y > displayY ? y : displayY;
	const int overlapRight = clearRight < displayRight ? clearRight : displayRight;
	const int overlapBottom = clearBottom < displayBottom ? clearBottom : displayBottom;

	if ((overlapRight <= overlapX) || (overlapBottom <= overlapY))
	{
		return;
	}

	const int relX = overlapX - displayX;
	const int relBottom = overlapBottom - displayY;
	// Clears of the display region land on the main target, whose raster may be
	// scaled; magnify the logical scissor box per axis to match. When an
	// offscreen target is bound the space stays PSX-sized, exactly as shipped
	// (target dim = logical dim makes the helper the identity), and the helper's
	// zero-guard keeps out-of-scene clears at shipped coordinates before the
	// main target has ever been sized.
	const int clearTargetW = s_previousOffscreenState ? displayW : s_mainRenderTarget.width;
	const int clearTargetH = s_previousOffscreenState ? displayH : s_mainRenderTarget.height;
	const int scissorX = NativeRenderScale_ScaleAxisCoord((float)relX, displayW, clearTargetW);
	const int scissorY = NativeRenderScale_ScaleAxisCoord((float)(displayH - relBottom), displayH, clearTargetH);
	const int scissorW = NativeRenderScale_ScaleAxisCoord((float)(overlapRight - overlapX), displayW, clearTargetW);
	const int scissorH = NativeRenderScale_ScaleAxisCoord((float)(overlapBottom - overlapY), displayH, clearTargetH);

	if ((scissorW <= 0) || (scissorH <= 0))
	{
		return;
	}

	GLint previousScissorBox[4];
	const bool previousScissorEnabled = s_previousScissorState != 0;
	if (previousScissorEnabled)
	{
		glGetIntegerv(GL_SCISSOR_BOX, previousScissorBox);
	}
	NativeRenderer_SetScissorState(1);
	glScissor(scissorX, scissorY, scissorW, scissorH);
	glClearColor(NativeRenderer_PSXColorComponentFloat(r), NativeRenderer_PSXColorComponentFloat(g), NativeRenderer_PSXColorComponentFloat(b), 0.0f);
	glClear(GL_COLOR_BUFFER_BIT);

	if (previousScissorEnabled)
	{
		glScissor(previousScissorBox[0], previousScissorBox[1], previousScissorBox[2], previousScissorBox[3]);
	}
	else
	{
		NativeRenderer_SetScissorState(0);
	}
}

void NativeRenderer_SaveVRAM(const char *outputFileName, int x, int y, int width, int height, int bReadFromFrameBuffer)
{
#define FLIP_Y (VRAM_HEIGHT - i - 1)

	(void)x;
	(void)y;
	(void)bReadFromFrameBuffer;

	NativeRenderer_SyncGpuVRAMToCPU(0, 0, VRAM_WIDTH, VRAM_HEIGHT);

	FILE *fp = fopen(outputFileName, "wb");
	if (fp == NULL)
	{
		return;
	}

	u8 TGAheader[12] = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0};
	u8 header[6];
	header[0] = (width % 256);
	header[1] = (width / 256);
	header[2] = (height % 256);
	header[3] = (height / 256);
	header[4] = 16;
	header[5] = 0;

	fwrite(TGAheader, sizeof(u8), 12, fp);
	fwrite(header, sizeof(u8), 6, fp);

	for (int i = 0; i < VRAM_HEIGHT; i++)
	{
		fwrite(s_vram.cpuPixels + VRAM_WIDTH * FLIP_Y, sizeof(u16), VRAM_WIDTH, fp);
	}

	fclose(fp);

#undef FLIP_Y
}

internal void NativeRenderer_SyncGpuVRAMToCPU(int x, int y, int w, int h)
{
	RECT16 readRect;

	if (!NativeRenderer_ClipVRAMRect(&readRect, x, y, w, h))
	{
		return;
	}

	const int tileX0 = readRect.x / NATIVE_VRAM_TILE_SIZE;
	const int tileY0 = readRect.y / NATIVE_VRAM_TILE_SIZE;
	const int tileX1 = (readRect.x + readRect.w - 1) / NATIVE_VRAM_TILE_SIZE;
	const int tileY1 = (readRect.y + readRect.h - 1) / NATIVE_VRAM_TILE_SIZE;
	b32 needsReadback = false;

	for (int tileY = tileY0; tileY <= tileY1 && !needsReadback; tileY++)
	{
		for (int tileX = tileX0; tileX <= tileX1; tileX++)
		{
			const int tileIndex = tileY * NATIVE_VRAM_TILE_COLS + tileX;
			if ((s_vram.gpuNewerTiles[tileIndex >> 5] & (1u << (tileIndex & 31))) != 0)
			{
				needsReadback = true;
				break;
			}
		}
	}

	if (!needsReadback)
	{
		return;
	}

	readRect.x = (s16)(tileX0 * NATIVE_VRAM_TILE_SIZE);
	readRect.y = (s16)(tileY0 * NATIVE_VRAM_TILE_SIZE);
	readRect.w = (s16)((tileX1 - tileX0 + 1) * NATIVE_VRAM_TILE_SIZE);
	readRect.h = (s16)((tileY1 - tileY0 + 1) * NATIVE_VRAM_TILE_SIZE);

	// CPU writes must reach the persistent texture before a GPU-authored region
	// is read back, preserving PS1 VRAM command order in the split host mirror.
	NativeRenderer_UpdateVRAM();

	NativePerf_BeginScope(NATIVE_PERF_BUCKET_FRAMEBUFFER_READBACK);
	GLint previousReadFramebuffer;
	GLint previousPackRowLength;
	GLint previousPackAlignment;
	glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previousReadFramebuffer);
	glGetIntegerv(GL_PACK_ROW_LENGTH, &previousPackRowLength);
	glGetIntegerv(GL_PACK_ALIGNMENT, &previousPackAlignment);

	glBindFramebuffer(GL_READ_FRAMEBUFFER, s_glVramFramebuffer);
	glPixelStorei(GL_PACK_ROW_LENGTH, VRAM_WIDTH);
	glPixelStorei(GL_PACK_ALIGNMENT, sizeof(u16));
	NativeVramMirror_Mark(&s_sampleMirror, readRect.y, readRect.h);
	const u64 readStart = NativePerf_DetailStart();
	glReadPixels(readRect.x, readRect.y, readRect.w, readRect.h, VRAM_FORMAT, GL_UNSIGNED_BYTE,
	             s_vram.cpuPixels + (size_t)readRect.y * VRAM_WIDTH + readRect.x);
	NativePerf_DetailEnd(NATIVE_DETAIL_GL_READBACK, readStart);

	for (int tileY = tileY0; tileY <= tileY1; tileY++)
	{
		for (int tileX = tileX0; tileX <= tileX1; tileX++)
		{
			const int tileIndex = tileY * NATIVE_VRAM_TILE_COLS + tileX;
			s_vram.gpuNewerTiles[tileIndex >> 5] &= ~(1u << (tileIndex & 31));
		}
	}

	glPixelStorei(GL_PACK_ROW_LENGTH, previousPackRowLength);
	glPixelStorei(GL_PACK_ALIGNMENT, previousPackAlignment);
	glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)previousReadFramebuffer);
	NativePerf_EndScope(NATIVE_PERF_BUCKET_FRAMEBUFFER_READBACK);
}

internal void NativeRenderer_ResolveVRAMRead(int x, int y, int w, int h)
{
	NativeRenderer_SyncGpuVRAMToCPU(x, y, w, h);
}

internal int NativeRenderer_RectEquals(const RECT16 *a, const RECT16 *b)
{
	return a->x == b->x && a->y == b->y && a->w == b->w && a->h == b->h;
}

internal void NativeRenderer_FlushOffscreenToVRAM(void)
{
	if (s_previousOffscreen.w <= 0 || s_previousOffscreen.h <= 0)
	{
		return;
	}

	// NOTE(aalhendi): Native offscreen draws produce RGBA pixels. Pack them into
	// the persistent 5:5:5:1 VRAM texture instead of reading them through the CPU.
	NativeRenderer_GpuPackTextureToVRAM(s_offscreenRenderTarget.texture, s_previousOffscreen.x, s_previousOffscreen.y, s_previousOffscreen.w,
	                                    s_previousOffscreen.h, true);
}

internal void NativeRenderer_SetScissorState(int enable)
{
	if (s_previousScissorState == enable)
	{
		return;
	}

	if (s_previousScissorState)
	{
		glDisable(GL_SCISSOR_TEST);
	}
	else
	{
		glEnable(GL_SCISSOR_TEST);
	}
	s_previousScissorState = enable;
}

void NativeRenderer_SetOffscreenState(const RECT16 *offscreenRect, int enable)
{
	const int sameOffscreenRect = NativeRenderer_RectEquals(&s_previousOffscreen, offscreenRect);
	if (!enable && !s_previousOffscreenState)
	{
		return;
	}

	if (enable && s_previousOffscreenState && sameOffscreenRect)
	{
		return;
	}

	if (enable)
	{
		if (s_previousOffscreenState)
		{
			NativeRenderer_FlushOffscreenToVRAM();
		}

		s_previousOffscreenState = 1;
		// Offscreen feedback targets stay semantically PSX-sized: no scale, and
		// source rect equals the target raster.
		NativeRenderer_EnsureRenderTarget(&s_offscreenRenderTarget, offscreenRect->w, offscreenRect->h);
		s_previousOffscreen = *offscreenRect;
		NativeRenderer_LoadRenderTargetFromVRAM(&s_offscreenRenderTarget, offscreenRect->x, offscreenRect->y, offscreenRect->w, offscreenRect->h);
	}
	else
	{
		s_previousOffscreenState = 0;

		NativeRenderer_FlushOffscreenToVRAM();
		NativeRenderer_BindMainRenderTarget();
		NativeRenderer_SetViewPort(0, 0, s_mainRenderTarget.width, s_mainRenderTarget.height);
	}
}

void NativeRenderer_SetProjection(const RECT16 *drawRect, const DISPENV *displayEnv, int offscreen)
{
	if (offscreen)
	{
		NativeRenderer_Ortho2D(0, drawRect->w, drawRect->h, 0, -1.0f, 1.0f);
		return;
	}

	const int displayW = displayEnv->disp.w > 0 ? displayEnv->disp.w : 1;
	const int displayH = displayEnv->disp.h > 0 ? displayEnv->disp.h : 1;
	NativeRenderer_Ortho2D(0, displayW, displayH, 0, -1.0f, 1.0f);
}

// NOTE(aalhendi): Pack an RGBA render texture straight into the RG8 VRAM texture
// on the GPU, no CPU round trip. Restore or invalidate the render-state caches
// disturbed by this native bridge before the submit run continues.
internal void NativeRenderer_GpuPackTextureToVRAM(TextureID sourceTexture, int x, int y, int w, int h, b32 flipY)
{
	const ShaderID previousShader = s_previousShader;
	const TextureID previousTexture = s_lastBoundTexture;
	const BlendMode previousBlendMode = s_previousBlendMode;
	const int previousScissorState = s_previousScissorState;

	NativeRenderer_UpdateVRAM();

	glBindFramebuffer(GL_FRAMEBUFFER, s_glVramFramebuffer);

	glDisable(GL_BLEND);
	glDisable(GL_SCISSOR_TEST);
	glViewport(x, y, w, h);

	glUseProgram(s_packShader);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, sourceTexture);
	glUniform1i(s_packFlipYLoc, flipY);

	glBindVertexArray(s_vramQuadVAO);
	NativeRenderer_DrawScreenQuad();
	if (s_boundVertexBuffer >= 0)
	{
		glBindVertexArray(commandBound ? commandArray : s_glVertexArray[s_boundVertexBuffer]);
	}
	else
	{
		glBindVertexArray(0);
	}

	if (s_previousOffscreenState)
	{
		glBindFramebuffer(GL_FRAMEBUFFER, s_offscreenRenderTarget.framebuffer);
		glViewport(0, 0, s_offscreenRenderTarget.width, s_offscreenRenderTarget.height);
	}
	else
	{
		NativeRenderer_BindMainRenderTarget();
		glViewport(0, 0, s_mainRenderTarget.width, s_mainRenderTarget.height);
	}

	glUseProgram(previousShader == (ShaderID)-1 ? 0 : previousShader);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, previousTexture == (TextureID)-1 ? 0 : previousTexture);
	s_previousShader = previousShader;
	s_lastBoundTexture = previousTexture;
	s_previousBlendMode = BM_NONE;
	s_previousScissorState = 0;
	NativeRenderer_SetBlendMode(previousBlendMode);
	NativeRenderer_SetScissorState(previousScissorState);
	NativeRenderer_MarkGpuVRAMNewer(x, y, w, h);
}

// NOTE(aalhendi): PS1 draws into VRAM and can texture from that same VRAM. Native
// mirrors that by flushing pending CPU VRAM writes, then packing the presented
// framebuffer into the persistent RG8 VRAM texture. CPU-side VRAM reads pull from
// that packed texture lazily, avoiding the old per-frame GPU->CPU->GPU round trip.
void NativeRenderer_StoreFrameBuffer(int x, int y, int w, int h)
{
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_FRAMEBUFFER_STORE);

	NativeRenderer_GpuPackTextureToVRAM(s_mainRenderTarget.texture, x, y, w, h, true);

	NativePerf_EndScope(NATIVE_PERF_BUCKET_FRAMEBUFFER_STORE);
}

// A same-target blit is defined only for disjoint rectangles. Flush CPU
// writes first because a partially covered tile can have both owners.
internal bool NativeRenderer_BlitVRAM(int x, int y, int w, int h, int dx, int dy)
{
	if (!s_glVramFramebuffer || x < 0 || y < 0 || dx < 0 || dy < 0 || w <= 0 || h <= 0 ||
	    SDL_max(x, dx) > VRAM_WIDTH - w || SDL_max(y, dy) > VRAM_HEIGHT - h)
	{
		return false;
	}
	const RECT16 source = {x, y, w, h};
	if (NativeFilter_Readable(source) || NativeFilter_Overlaps(source, (RECT16){dx, dy, w, h}))
	{
		return false;
	}

	NativeRenderer_UpdateVRAM();
	GLint readTarget, drawTarget;
	glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readTarget);
	glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawTarget);
	const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
	glDisable(GL_SCISSOR_TEST);
	glBindFramebuffer(GL_FRAMEBUFFER, s_glVramFramebuffer);
	glBlitFramebuffer(x, y, x + w, y + h, dx, dy, dx + w, dy + h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
	glBindFramebuffer(GL_READ_FRAMEBUFFER, readTarget);
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, drawTarget);
	if (scissor)
	{
		glEnable(GL_SCISSOR_TEST);
	}
	NativeRenderer_MarkGpuVRAMNewer(dx, dy, w, h);
	return true;
}

void NativeRenderer_CopyVRAM(u16 *src, int x, int y, int w, int h, int dst_x, int dst_y)
{
	int stride = w;

	if (!src)
	{
		if (NativeRenderer_BlitVRAM(x, y, w, h, dst_x, dst_y))
		{
			return;
		}
		NativeRenderer_ResolveVRAMRead(x, y, w, h);
		src = s_vram.cpuPixels;
		stride = VRAM_WIDTH;
	}

	src += x + y * stride;

	u16 *dst = s_vram.cpuPixels + dst_x + dst_y * VRAM_WIDTH;

	for (int i = 0; i < h; i++)
	{
		SDL_memcpy(dst, src, w * sizeof(u16));
		dst += VRAM_WIDTH;
		src += stride;
	}

	NativeRenderer_MarkVRAMDirty(dst_x, dst_y, w, h);
}

void NativeRenderer_ReadVRAM(u16 *dst, int x, int y, int dst_w, int dst_h)
{
	NativeRenderer_ResolveVRAMRead(x, y, dst_w, dst_h);

	u16 *src = s_vram.cpuPixels + x + VRAM_WIDTH * y;

	for (int i = 0; i < dst_h; i++)
	{
		SDL_memcpy(dst, src, dst_w * sizeof(u16));
		dst += dst_w;
		src += VRAM_WIDTH;
	}
}

int NativeRenderer_GetVRAMStateSize(void)
{
	return (int)sizeof(s_vram.cpuPixels);
}

int NativeRenderer_CaptureVRAMState(void *dst, int dstSize)
{
	if ((dst == NULL) || (dstSize < (int)sizeof(s_vram.cpuPixels)))
	{
		return 0;
	}

	// NOTE(aalhendi): Save-states own the CPU-side PSX VRAM mirror, not GL
	// textures. Pull pending GPU-authored VRAM into the mirror first.
	NativeRenderer_SyncGpuVRAMToCPU(0, 0, VRAM_WIDTH, VRAM_HEIGHT);
	SDL_memcpy(dst, s_vram.cpuPixels, sizeof(s_vram.cpuPixels));
	return 1;
}

int NativeRenderer_RestoreVRAMState(const void *src, int srcSize)
{
	local_persist const RECT16 zeroRect = {0, 0, 0, 0};

	if ((src == NULL) || (srcSize < (int)sizeof(s_vram.cpuPixels)))
	{
		return 0;
	}

	SDL_memcpy(s_vram.cpuPixels, src, sizeof(s_vram.cpuPixels));
	s_clutStpEpoch++;
	// NOTE(aalhendi): Restored VRAM is authoritative PSX state. Host GL caches
	// are rebuildable, so mark all of VRAM dirty and drop stale bindings.
	s_vram.cpuDirtyRectCount = 0;
	SDL_memset(s_vram.gpuNewerTiles, 0, sizeof(s_vram.gpuNewerTiles));
	NativeRenderer_MarkVRAMDirty(0, 0, VRAM_WIDTH, VRAM_HEIGHT);
	s_mainRenderTarget.width = 0;
	s_mainRenderTarget.height = 0;
	s_offscreenRenderTarget.width = 0;
	s_offscreenRenderTarget.height = 0;
	s_previousOffscreen = zeroRect;
	s_previousOffscreenState = 0;
	s_previousShader = (ShaderID)-1;
	s_lastBoundTexture = (TextureID)-1;
	return 1;
}

void NativeRenderer_UpdateVRAM(void)
{
	if (s_vram.cpuDirtyRectCount == 0)
	{
		return;
	}

	NativePerf_BeginScope(NATIVE_PERF_BUCKET_RENDERER_UPDATE_VRAM);

	const s32 rectCount = s_vram.cpuDirtyRectCount;
	s_vram.cpuDirtyRectCount = 0;

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, s_vram.texture);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, VRAM_WIDTH);
	for (s32 i = 0; i < rectCount; i++)
	{
		const RECT16 r = s_vram.cpuDirtyRects[i];
		NativeVram_IncludeWrite(&sampleGpuWrites, r);
		const u64 detailStart = NativePerf_DetailStart();
		glTexSubImage2D(GL_TEXTURE_2D, 0, r.x, r.y, r.w, r.h, VRAM_FORMAT, GL_UNSIGNED_BYTE, s_vram.cpuPixels + (size_t)r.y * VRAM_WIDTH + r.x);
		NativePerf_DetailEnd(NATIVE_DETAIL_GL_VRAM, detailStart);
	}
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	s_lastBoundTexture = (TextureID)-1;

	NativePerf_EndScope(NATIVE_PERF_BUCKET_RENDERER_UPDATE_VRAM);
}

void NativeRenderer_PresentVRAMRect(int displayX, int displayY, int displayW, int displayH)
{
	if (displayW <= 0 || displayH <= 0)
	{
		return;
	}

	NativeRenderer_UpdateVRAM();

	NativeRenderer_SetViewPort(s_presentViewport.x, s_presentViewport.y, s_presentViewport.w, s_presentViewport.h);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	NativeRenderer_SetScissorState(0);
	NativeRenderer_EnableDepth(0);
	NativeRenderer_SetBlendMode(BM_NONE);

	NativeRenderer_DrawVRAMRegion(displayX, displayY, displayW, displayH);
	glBindVertexArray(0);
	s_previousShader = (ShaderID)-1;
	s_lastBoundTexture = (TextureID)-1;
}

void NativeRenderer_PresentVRAMRect4x3(int displayX, int displayY, int displayW, int displayH)
{
	SDL_Rect savedViewport = s_presentViewport;
	if (g_config.aspectRatio != 0)
	{
		int width = s_presentViewport.h * 4 / 3;
		if (width < s_presentViewport.w)
		{
			s_presentViewport.x += (s_presentViewport.w - width) / 2;
			s_presentViewport.w = width;
			glBindFramebuffer(GL_FRAMEBUFFER, 0);
			NativeRenderer_ClearPresentationBars();
		}
	}
	NativeRenderer_PresentVRAMRect(displayX, displayY, displayW, displayH);
	s_presentViewport = savedViewport;
}

bool NativeRenderer_TryPresentMainRenderTarget(void)
{
	if ((s_mainRenderTarget.width <= 0) || (s_mainRenderTarget.height <= 0) || (s_presentViewport.w <= 0) || (s_presentViewport.h <= 0))
	{
		return false;
	}

	// Both the main target and the default framebuffer are bottom-left-origin
	// GL surfaces holding the frame in the same orientation (the projection put
	// the game's top row at NDC +1 in the target), so the blit needs no flip.
	// The presentation bars were already cleared in BeginScene, and scissor
	// must be off or it would clip the blit.
	NativeRenderer_SetScissorState(0);

	// Smooth (linear) by default, sharp (nearest) when the player turned Smooth
	// Scaling off.
	const GLenum filter = g_config.smoothScaling ? GL_LINEAR : GL_NEAREST;
	glBindFramebuffer(GL_READ_FRAMEBUFFER, s_mainRenderTarget.framebuffer);
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
	const u64 blitStart = NativePerf_DetailStart();
	glBlitFramebuffer(0, 0, s_mainRenderTarget.width, s_mainRenderTarget.height,
	                  s_presentViewport.x, s_presentViewport.y,
	                  s_presentViewport.x + s_presentViewport.w, s_presentViewport.y + s_presentViewport.h,
	                  GL_COLOR_BUFFER_BIT, filter);
	NativePerf_DetailEnd(NATIVE_DETAIL_GL_PRESENT_BLIT, blitStart);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	return true;
}

void NativeRenderer_SwapWindow(int samplePhase)
{
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_SWAP_WINDOW);
	bool presented = SDL_GL_SwapWindow(g_window);
	NativePerf_EndScope(NATIVE_PERF_BUCKET_SWAP_WINDOW);
	if (presented)
	{
		NativePerf_CountPresent(samplePhase, s_mainRenderTarget.width, s_mainRenderTarget.height);
	}
}

internal void NativeRenderer_EnableDepth(int enable)
{
	if (s_previousDepthMode == enable)
	{
		return;
	}

	s_previousDepthMode = enable;

	glDisable(GL_DEPTH_TEST);
}

void NativeRenderer_SetStencilMode(int drawPrim)
{
	if (s_previousStencilMode == drawPrim)
	{
		return;
	}

	s_previousStencilMode = drawPrim;

	if (drawPrim)
	{
		glStencilFunc(GL_ALWAYS, 1, 0x10);
		glStencilOp(GL_REPLACE, GL_REPLACE, GL_REPLACE);
	}
	else
	{
		glStencilFunc(GL_NOTEQUAL, 1, 0xFF);
		glStencilOp(GL_REPLACE, GL_KEEP, GL_KEEP);
	}
}

bool NativeRenderer_SupportsStpAverage(void)
{
	return s_dualSourceBlend;
}

internal void NativeRenderer_ConfigureBlend(BlendMode blendMode)
{
	// Our GL 3.1 headers omit the GL 3.3 dual-source destination factor.
	enum { NATIVE_GL_ONE_MINUS_SRC1_ALPHA = 0x88FB };
	switch (blendMode)
	{
	case BM_NONE:
		break;
	case BM_AVERAGE_STP:
		// Source 0 keeps the PS1 mask. Source 1 selects overwrite or average per texel.
		glBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
		glBlendFuncSeparate(GL_SRC1_ALPHA, NATIVE_GL_ONE_MINUS_SRC1_ALPHA, GL_ONE, GL_ZERO);
		break;
	case BM_AVERAGE:
		glBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
		// NOTE(aalhendi): keep RGB blend weight constant so alpha can carry the PS1 mask bit.
		glBlendFuncSeparate(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA, GL_ONE, GL_ZERO);
		break;
	case BM_ADD:
		glBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
		glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ZERO);
		break;
	case BM_SUBTRACT:
		glBlendEquationSeparate(GL_FUNC_REVERSE_SUBTRACT, GL_FUNC_ADD);
		glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ZERO);
		break;
	case BM_ADD_QUATER_SOURCE:
		glBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
		glBlendFuncSeparate(GL_CONSTANT_COLOR, GL_ONE, GL_ONE, GL_ZERO);
		break;
	}
}

void NativeRenderer_SetBlendMode(BlendMode blendMode)
{
	if (s_previousBlendMode == blendMode)
	{
		return;
	}

	const u64 detailStart = NativePerf_DetailStart();
	if (blendMode == BM_NONE)
	{
		glDisable(GL_BLEND);
		NativeRenderer_EnableDepth(1);
	}
	else
	{
		if (s_previousBlendMode == BM_NONE)
		{
			glEnable(GL_BLEND);
		}
		NativeRenderer_EnableDepth(0);
		if (blendMode != s_configuredBlend)
		{
			NativeRenderer_ConfigureBlend(blendMode);
			s_configuredBlend = blendMode;
		}
	}

	s_previousBlendMode = blendMode;
	NativePerf_DetailEnd(NATIVE_DETAIL_GL_BLEND, detailStart);
}

internal void NativeRenderer_SetViewPort(int x, int y, int width, int height)
{
	glViewport(x, y, width, height);
}

internal void NativeRenderer_SetWireframe(int enable)
{
	if (s_polygonModeLine == (enable != 0))
	{
		return;
	}
	s_polygonModeLine = enable != 0;
	glPolygonMode(GL_FRONT_AND_BACK, enable ? GL_LINE : GL_FILL);
}

void NativeRenderer_SetViewWireframe(bool wireframe)
{
	NativeRenderer_SetWireframe(wireframe || g_dbg_wireframeMode);
}

void NativeRenderer_SetViewTone(const u16 *palette)
{
	if (u_viewToneLoc < 0)
	{
		return;
	}
	NativeRenderer_SetUniform1i(UNIFORM_VIEW_TONE, u_viewToneLoc, palette != NULL);
	if (palette == NULL)
	{
		return;
	}
	float colors[NATIVE_VIEW_TONE_COLORS * 3];
	for (int i = 0; i < NATIVE_VIEW_TONE_COLORS; i++)
	{
		// PS1 color words hold five bits per channel, red lowest.
		for (int channel = 0; channel < 3; channel++)
		{
			colors[i * 3 + channel] = ((palette[i] >> (channel * 5)) & 0x1f) / 31.0f;
		}
	}
	glUniform3fv(u_viewPaletteLoc, NATIVE_VIEW_TONE_COLORS, colors);
}

void NativeRenderer_ClearWireframeBackground(void)
{
	// Lines cover little, so the previous frame would otherwise smear through.
	glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
}

void NativeRenderer_UpdateVertexBuffer(const GrVertex *vertices, int num_vertices, const u16 *indices, int elements,
                                       const struct NativeLevelTriangle *commands, int commandCount)
{
	NativeRenderer_MarkPhase(NATIVE_PHASE_FEED);
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_RENDERER_VERTEX_UPLOAD);
	if ((u32)num_vertices >= MAX_VERTEX_BUFFER_SIZE)
	{
		NATIVE_RENDERER_ERROR("%s\n", "MAX_VERTEX_BUFFER_SIZE reached, expect rendering errors");
		num_vertices = MAX_VERTEX_BUFFER_SIZE;
	}

	NativeFilter_EndBatch();
	NativeRenderer_UploadModels();
	NativeCommands_Upload(commands, commandCount);
	commandBound = false;
	const int bufferIndex = s_curVertexBuffer;
	s_curVertexBuffer = (s_curVertexBuffer + 1) & 1;
	s_boundVertexBuffer = bufferIndex;
	glBindVertexArray(s_glVertexArray[bufferIndex]);
	glBindBuffer(GL_ARRAY_BUFFER, s_glVertexBuffer[bufferIndex]);
	const u64 detailStart = NativePerf_DetailStart();
	glBufferSubData(GL_ARRAY_BUFFER, 0, num_vertices * sizeof(GrVertex), vertices);
	NativePerf_DetailEnd(NATIVE_DETAIL_GL_VERTICES, detailStart);
	indexedBatch = elements > 0;
	if (indexedBatch)
	{
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, modelElements[bufferIndex]);
		const u64 indexStart = NativePerf_DetailStart();
		glBufferData(GL_ELEMENT_ARRAY_BUFFER, elements * sizeof(*indices), indices, GL_STREAM_DRAW);
		NativePerf_DetailEnd(NATIVE_DETAIL_GL_INDICES, indexStart);
	}
	NativePerf_EndScope(NATIVE_PERF_BUCKET_RENDERER_VERTEX_UPLOAD);
	NativeProjection_Prepare(s_gteShaderPsx.shader, vertices, num_vertices, &nativeLevelFaces);
	NativeRenderer_MarkPhase(NATIVE_PHASE_UPLOAD);
}

void NativeRenderer_EndSubmission(void)
{
	NativeRenderer_MarkPhase(NATIVE_PHASE_SUBMIT);
}

void NativeRenderer_DrawTriangles(int start_vertex, int triangles, bool level)
{
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_RENDERER_DRAW_TRIANGLES);
	if (commandBound != level)
	{
		glBindVertexArray(level ? commandArray : s_glVertexArray[s_boundVertexBuffer]);
		commandBound = level;
	}
	// The empty VAO has no attribute reads. Its disjoint ID range selects
	// command decoding without a uniform change at each stream boundary.
	if (level)
	{
		start_vertex += MAX_VERTEX_BUFFER_SIZE;
	}
	if (indexedBatch && !level)
	{
		glDrawElements(GL_TRIANGLES, triangles * 3, GL_UNSIGNED_SHORT, (const void *)(uintptr_t)(start_vertex * sizeof(u16)));
	}
	else
	{
		glDrawArrays(GL_TRIANGLES, start_vertex, triangles * 3);
	}
	NativePerf_EndScope(NATIVE_PERF_BUCKET_RENDERER_DRAW_TRIANGLES);
}

void NativeRenderer_PushDebugLabel(const char *label)
{
	if (!GLAD_GL_KHR_debug)
	{
		return;
	}
	glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0x8000, strlen(label), label);
}

void NativeRenderer_PopDebugLabel(void)
{
	if (!GLAD_GL_KHR_debug)
	{
		return;
	}
	glPopDebugGroup();
}


// A sampled pass can encounter feedback, MoveImage and offscreen packets.
// Give it an independent CPU mirror and packed texture as well as a color target.
static void NativeRenderer_SwapSampleTargets(void)
{
	struct NativeRenderTarget target = s_mainRenderTarget;
	s_mainRenderTarget = s_sampleTarget;
	s_sampleTarget = target;
	GLuint framebuffer = s_glVramFramebuffer;
	s_glVramFramebuffer = s_sampleFramebuffer;
	s_sampleFramebuffer = framebuffer;
	s_lastBoundTexture = (TextureID)-1;
}

bool NativeRenderer_BeginSample(void)
{
	if (s_previousOffscreenState || s_activeVram != &s_canonicalVram)
	{
		return false;
	}
	NativeRenderer_UpdateVRAM();
	if (!s_sampleVram)
	{
		s_sampleVram = malloc(sizeof(*s_sampleVram));
		if (!s_sampleVram)
		{
			return false;
		}
		NativeVramMirror_Mark(&s_sampleMirror, 0, VRAM_HEIGHT);
		sampleGpuWrites = (RECT16){0, 0, VRAM_WIDTH, VRAM_HEIGHT};
		NativeRenderer_InitRenderTarget(&s_sampleTarget);
		NativeRenderer_InitVramTarget(&s_sampleVram->texture, &s_sampleFramebuffer);
	}
	NativeVramMirror_Sync(&s_sampleMirror, s_sampleVram->cpuPixels, s_canonicalVram.cpuPixels);
	// UpdateVRAM flushed the canonical CPU writes before the GPU blit.
	s_sampleVram->cpuDirtyRectCount = 0;
	memcpy(s_sampleVram->gpuNewerTiles, s_canonicalVram.gpuNewerTiles, sizeof(s_sampleVram->gpuNewerTiles));
	NativeRenderer_SetScissorState(0);
	if (sampleGpuWrites.w)
	{
		const RECT16 r = sampleGpuWrites;
		glBindFramebuffer(GL_READ_FRAMEBUFFER, s_glVramFramebuffer);
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s_sampleFramebuffer);
		glBlitFramebuffer(r.x, r.y, r.x + r.w, r.y + r.h, r.x, r.y, r.x + r.w, r.y + r.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
		sampleGpuWrites = (RECT16){0};
	}
	// PrepareScene clears the letterbox bars before binding the main target.
	// Leaving the copy bound here would erase those strips of texture VRAM.
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	s_activeVram = s_sampleVram;
	NativeRenderer_SwapSampleTargets();
	NativeRenderer_PrepareScene();
	if (activeDrawEnv.isbg)
	{
		RECT16 clip = activeDrawEnv.clip;
		NativeRenderer_Clear(clip.x, clip.y, clip.w, clip.h, activeDrawEnv.r0, activeDrawEnv.g0, activeDrawEnv.b0);
	}
	return true;
}

void NativeRenderer_EndSample(void)
{
	NativeRenderer_EndScene();
	const RECT16 rect = activeDispEnv.disp;
	if (!NativeRenderer_UsesDirectPresent() || !NativeRenderer_TryPresentMainRenderTarget())
	{
		NativeRenderer_StoreFrameBuffer(rect.x, rect.y, rect.w, rect.h);
		NativeRenderer_PresentVRAMRect(rect.x, rect.y, rect.w, rect.h);
	}
	NativePerf_SaveSampleImage();
	// Cached layers and palette classifications are shared across redraws.
	// Retire any decoded from the temporary contents before restoring the live view.
	if (sampleGpuWrites.w)
	{
		NativeFilter_Invalidate(sampleGpuWrites);
		s_clutStpEpoch++;
	}
	s_activeVram = &s_canonicalVram;
	NativeRenderer_SwapSampleTargets();
}
