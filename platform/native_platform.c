#include <platform.h>
#include <ctr_math.h>
#include <platform/native_bench.h>

#include <macros.h>

#include "platform/native_audio.h"
#include "platform/native_glad.h"
#include "platform/native_gpu.h"
#include "platform/native_input.h"
#include "platform/config/native_config.h"
#include "platform/native_log.h"
#include "platform/native_perf.h"
#include "platform/native_tick_trace.h"
#include "platform/native_renderer.h"
#include "platform/graphics/native_render_scale.h"
#include "platform/graphics/native_frame_clock.h"
#include "platform/native_replay_scheduler.h"
#include "platform/native_savestate.h"

#include <SDL3/SDL.h>
#include <platform/native_folder_dialog.h>
#include <platform/custom-content/native_content_import.h>
#include <platform/custom-tracks/native_track_preview.h>
#include <SDL3/SDL_main.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

SDL_Window *g_window = NULL;
static bool s_refreshDirty = true;
static bool s_visualVsync, s_requestedVsync;
static enum NativePresentationMode s_visualMode;
static void Native_RefreshPresentation(void);

uint32_t Platform_RandomSeed(void)
{
	const Uint64 ticks = SDL_GetTicksNS();
	return (uint32_t)(ticks ^ (ticks >> 32));
}

int NativeTextEdit_BeginForGame(const char *initial, size_t maxBytes)
{
	return NativeTextEdit_Begin(g_window, initial, maxBytes);
}
int g_dbg_polygonSelected = 0;

static char s_folderDialogPath[1024];
static SDL_AtomicInt s_folderDialogResult;

static void SDLCALL NativeFolderDialog_Callback(void *userdata, const char *const *files, int filter)
{
	(void)userdata;
	(void)filter;
	int result = NATIVE_FOLDER_DIALOG_ERROR;
	if (files != NULL)
	{
		if (files[0] == NULL)
		{
			result = NATIVE_FOLDER_DIALOG_CANCELLED;
		}
		else if (strlen(files[0]) < sizeof(s_folderDialogPath))
		{
			strcpy(s_folderDialogPath, files[0]);
			result = NATIVE_FOLDER_DIALOG_SELECTED;
		}
	}
	SDL_SetAtomicInt(&s_folderDialogResult, result);
}

static int NativeFileDialog_Begin(void)
{
	if (g_window == NULL)
	{
		return 0;
	}
	s_folderDialogPath[0] = '\0';
	SDL_SetAtomicInt(&s_folderDialogResult, NATIVE_FOLDER_DIALOG_PENDING);
	return 1;
}

int NativeFolderDialog_Open(void)
{
	if (!NativeFileDialog_Begin())
	{
		return 0;
	}
	SDL_ShowOpenFolderDialog(NativeFolderDialog_Callback, NULL, g_window, NULL, false);
	return 1;
}

enum NativeFolderDialogResult NativeFolderDialog_Result(void)
{
	return (enum NativeFolderDialogResult)SDL_GetAtomicInt(&s_folderDialogResult);
}

/* One file at a time, with a single filter. */
static int NativeFileDialog_Open(const SDL_DialogFileFilter *filter)
{
	if (!NativeFileDialog_Begin())
	{
		return 0;
	}
	SDL_ShowOpenFileDialog(NativeFolderDialog_Callback, NULL, g_window, filter, 1, NULL, false);
	return 1;
}

int NativeFileDialog_OpenPatch(void)
{
	/* SDL reads the filter after this returns. */
	static const SDL_DialogFileFilter filter = {"Xdelta patch", "xdelta"};
	return NativeFileDialog_Open(&filter);
}

int NativeFileDialog_OpenImage(void)
{
	static const SDL_DialogFileFilter filter = {"Image", "png;jpg;jpeg;bmp"};
	return NativeFileDialog_Open(&filter);
}

int NativeFileDialog_OpenAdventureRules(void)
{
	static const SDL_DialogFileFilter filter = {"Custom adventure", "toml"};
	return NativeFileDialog_Open(&filter);
}

const char *NativeFolderDialog_Path(void)
{
	return s_folderDialogPath;
}

extern int g_cfg_bilinearFiltering;
extern int g_dbg_emulatorPaused;
extern int g_dbg_texturelessMode;
extern int g_dbg_wireframeMode;
extern int g_windowHeight;
extern int g_windowWidth;

#define HOST_ALT_LEFT  (1 << 0)
#define HOST_ALT_RIGHT (1 << 1)
global_variable int s_hostAltKeyState = 0;
global_variable int s_platformInitialized = 0;
#define NATIVE_FPS_REPORT_FRAME_WINDOW 2000
global_variable int s_fpsFrameCount = 0;
global_variable u64 s_fpsLastCounter = 0;

internal void Platform_CalcFPS(void)
{
#if defined(CTR_INTERNAL)
	const u64 freq = SDL_GetPerformanceFrequency();
	const u64 now = SDL_GetPerformanceCounter();

	if (freq == 0)
	{
		return;
	}

	if (s_fpsLastCounter == 0)
	{
		s_fpsLastCounter = now;
		s_fpsFrameCount = 0;
		return;
	}

	s_fpsFrameCount++;
	if (s_fpsFrameCount < NATIVE_FPS_REPORT_FRAME_WINDOW)
	{
		return;
	}

	if (now > s_fpsLastCounter)
	{
		const f64 elapsedSeconds = (f64)(now - s_fpsLastCounter) / (f64)freq;
		const f64 fps = (f64)s_fpsFrameCount / elapsedSeconds;

		Platform_Log(NATIVE_LOG_PREFIX "FPS: %.2f (last %d frames)\n", fps, s_fpsFrameCount);
	}

	s_fpsFrameCount = 0;
	s_fpsLastCounter = now;
#endif
}

internal void Platform_GetWindowName(const char *appName, char *buffer, size_t bufferSize)
{
#ifdef CTR_INTERNAL
	snprintf(buffer, bufferSize, "%s | Internal", appName);
#else
	snprintf(buffer, bufferSize, "%s", appName);
#endif
}

internal void Platform_HandleWindowResize(int width, int height)
{
	g_windowWidth = width;
	g_windowHeight = height;
	NativeRenderer_ResetDevice();
}

internal void Platform_UpdateCursorVisibility(void)
{
	if (g_window == NULL)
	{
		return;
	}

	if ((SDL_GetWindowFlags(g_window) & SDL_WINDOW_FULLSCREEN) != 0)
	{
		SDL_HideCursor();
	}
	else
	{
		SDL_ShowCursor();
	}
}

internal void Platform_HandleFullscreenToggle(void)
{
	bool fullscreen = (SDL_GetWindowFlags(g_window) & SDL_WINDOW_FULLSCREEN) != 0;

	g_config.fullscreen = !fullscreen;
	SDL_SetWindowFullscreen(g_window, g_config.fullscreen);
	SDL_GetWindowSize(g_window, &g_windowWidth, &g_windowHeight);
	Platform_UpdateCursorVisibility();
	NativeRenderer_ResetDevice();
	NativeConfig_Save();
}

internal void Platform_UpdateHostAltKeyState(const s32 key, const s8 down)
{
	s32 altKeyBit = 0;

	if (key == SDL_SCANCODE_LALT)
	{
		altKeyBit = HOST_ALT_LEFT;
	}
	else if (key == SDL_SCANCODE_RALT)
	{
		altKeyBit = HOST_ALT_RIGHT;
	}

	if (altKeyBit == 0)
	{
		return;
	}

	if (down != 0)
	{
		s_hostAltKeyState |= altKeyBit;
	}
	else
	{
		s_hostAltKeyState &= ~altKeyBit;
	}
}

#if defined(CTR_INTERNAL)
internal void Platform_TakeScreenshot(void)
{
	u8 *pixels = (u8 *)malloc(g_windowWidth * g_windowHeight * 4);

	glReadPixels(0, 0, g_windowWidth, g_windowHeight, GL_BGRA, GL_UNSIGNED_BYTE, pixels);

	SDL_Surface *surface = SDL_CreateSurfaceFrom(g_windowWidth, g_windowHeight, SDL_PIXELFORMAT_BGRA8888, pixels, g_windowWidth * 4);

	SDL_SaveBMP(surface, "SCREENSHOT.BMP");
	SDL_DestroySurface(surface);

	free(pixels);
}
#endif

internal void Platform_HandleKey(int key, char down)
{
	if (down == 0)
	{
		SubmitName_UseKeyboard(0);
	}
	else
	{
		SubmitName_UseKeyboard(key);
	}

#ifdef CTR_INTERNAL
	if (!down)
	{
		switch (key)
		{
		case SDL_SCANCODE_F1:
			g_dbg_wireframeMode ^= 1;
			Platform_LogWarn(NATIVE_LOG_PREFIX "wireframe mode: %d\n", g_dbg_wireframeMode);
			break;

		case SDL_SCANCODE_F2:
			g_dbg_texturelessMode ^= 1;
			Platform_LogWarn(NATIVE_LOG_PREFIX "textureless mode: %d\n", g_dbg_texturelessMode);
			break;
		case SDL_SCANCODE_UP:
		case SDL_SCANCODE_DOWN:
			if (g_dbg_emulatorPaused)
			{
				g_dbg_polygonSelected += (key == SDL_SCANCODE_UP) ? 3 : -3;
			}
			break;
		case SDL_SCANCODE_F9:
			if (NativeReplayScheduler_RequestStart() != 0)
			{
				break;
			}
			break;
		case SDL_SCANCODE_F10:
			NativeReplayScheduler_RequestStop();
			break;
		case SDL_SCANCODE_F7:
			Platform_LogWarn(NATIVE_LOG_PREFIX "saving VRAM.TGA\n");
			NativeRenderer_SaveVRAM("VRAM.TGA", 0, 0, VRAM_WIDTH, VRAM_HEIGHT, 1);
			break;
		case SDL_SCANCODE_F12:
			Platform_LogWarn(NATIVE_LOG_PREFIX "Saving screenshot...\n");
			Platform_TakeScreenshot();
			break;
		case SDL_SCANCODE_F3:
			// Debug toggle for the same option the menu edits; the per-frame
			// sync in Platform_BeginFrame pushes it into the renderer.
			g_config.textureFiltering = !g_config.textureFiltering;
			Platform_LogWarn(NATIVE_LOG_PREFIX "filtering mode: %d\n", g_config.textureFiltering ? 1 : 0);
			break;
		case SDL_SCANCODE_F5:
			NativeSaveState_RequestSave();
			break;
		case SDL_SCANCODE_F8:
			NativeSaveState_RequestLoad();
			break;
		}
	}
#endif
}

void Platform_Init(const char *title, int width, int height)
{
	char windowName[128];

	Platform_LogInit(title);
	Platform_GetWindowName(title, windowName, sizeof(windowName));

	Platform_Log(NATIVE_LOG_PREFIX "Initialising platform\n");

	if (SDL_Init(SDL_INIT_VIDEO) == 0)
	{
		Platform_LogError(NATIVE_LOG_PREFIX "Failed to initialise SDL\n");
		Platform_LogShutdown();
		return;
	}

	s_platformInitialized = 1;

	if (!NativeRenderer_InitialiseRender(windowName, width, height, g_config.fullscreen))
	{
		Platform_LogError(NATIVE_LOG_PREFIX "Failed to initialise window\n");
		Platform_Shutdown();
		return;
	}

	if (!NativeRenderer_InitialisePSX())
	{
		Platform_LogError(NATIVE_LOG_PREFIX "Failed to initialise PSX renderer state\n");
		Platform_Shutdown();
		return;
	}

	atexit(Platform_Shutdown);
	Platform_UpdateCursorVisibility();
	Platform_InputInit();
}

void Platform_Shutdown(void)
{
	if (s_platformInitialized == 0)
	{
		return;
	}

	s_platformInitialized = 0;
	// A preview helper must not outlive the game, or hold the review folder open.
	NativeTrackPreview_CancelCapture();
#if defined(CTR_INTERNAL)
	NativeRenderer_FinishGpuMeasurements();
	NativePerf_Shutdown();
	NativeTickTrace_Close();
	NativeContentImport_Shutdown();
	NativeReplayScheduler_Shutdown();
#endif
	Platform_InputShutdown();
	NativeAudio_Shutdown();
	NativeRenderer_Shutdown();

	if (g_window != NULL)
	{
		SDL_DestroyWindow(g_window);
		g_window = NULL;
	}

	SDL_Quit();

	Platform_LogShutdown();
}

void Platform_BeginFrame(void)
{
	// Keep the renderer's live filtering flag synchronized with the persisted option.
	g_cfg_bilinearFiltering = g_config.textureFiltering ? 1 : 0;

	// Sync g_config.fullscreen with actual window state.
	bool isFullscreen = (SDL_GetWindowFlags(g_window) & SDL_WINDOW_FULLSCREEN) != 0;
	if (g_config.fullscreen != isFullscreen)
	{
		SDL_SetWindowFullscreen(g_window, g_config.fullscreen);
		SDL_GetWindowSize(g_window, &g_windowWidth, &g_windowHeight);
		Platform_UpdateCursorVisibility();
		NativeRenderer_ResetDevice();
		s_refreshDirty = true;
	}
	const enum NativePresentationMode mode = NativePresentation_Mode();
	if (mode != s_visualMode)
	{
		s_visualMode = mode;
		s_refreshDirty = true;
	}
	const bool vsync = NativeRenderer_UpdateSwapIntervalState(g_config.vsync ? 1 : 0) != 0;
	if (mode != NATIVE_PRESENT_ORIGINAL && (s_refreshDirty || s_visualVsync != vsync || s_requestedVsync != g_config.vsync))
	{
		s_visualVsync = vsync;
		s_requestedVsync = g_config.vsync;
		Native_RefreshPresentation();
	}
}

static bool s_skipPresentation;
static void NativeScene_Finish(bool present);

void Platform_EndFrame(void)
{
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_PLATFORM_END_FRAME);
	NativeGpu_SkipScreenRaster(false);
	NativeScene_Finish(!s_skipPresentation);
	s_skipPresentation = false;
	Platform_CalcFPS();
	NativePerf_EndScope(NATIVE_PERF_BUCKET_PLATFORM_END_FRAME);
}

void Platform_PresentVRAMDisplay(void)
{
	Platform_PinVRAMDisplayFrames(1);
	Platform_BeginScene();
	Platform_EndFrame();
}

void Platform_PollHostEvents(void)
{
	SDL_Event event;

	while (SDL_PollEvent(&event))
	{
		if (NativeTextEdit_HandleEvent(&event))
		{
			if (event.type == SDL_EVENT_KEY_UP) { Platform_HandleKey(event.key.scancode, 0); }
			continue;
		}
		switch (event.type)
		{
		case SDL_EVENT_GAMEPAD_ADDED:
			Platform_InputControllerAdded(event.gdevice.which);
			break;
		case SDL_EVENT_GAMEPAD_REMOVED:
			Platform_InputControllerRemoved(event.gdevice.which);
			break;
		case SDL_EVENT_QUIT:
			exit(0);
			break;
		case SDL_EVENT_WINDOW_RESIZED:
			Platform_HandleWindowResize(event.window.data1, event.window.data2);
			break;
		case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
		case SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED:
			s_refreshDirty = true;
			break;
		case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
		case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
			s_refreshDirty = true;
			Platform_UpdateCursorVisibility();
			break;
		case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			exit(0);
			break;
		case SDL_EVENT_KEY_DOWN:
		case SDL_EVENT_KEY_UP:
		{
			int key = event.key.scancode;
			char down = (event.type == SDL_EVENT_KEY_UP) ? 0 : 1;

			Platform_UpdateHostAltKeyState(key, down);

			if (key == SDL_SCANCODE_F11)
			{
				if ((down != 0) && (event.key.repeat == 0))
				{
					Platform_HandleFullscreenToggle();
				}
				break;
			}

			if (key == SDL_SCANCODE_RETURN)
			{
				if ((s_hostAltKeyState != 0) && (down != 0) && (event.key.repeat == 0))
				{
					Platform_HandleFullscreenToggle();
				}
				break;
			}

			if (key == SDL_SCANCODE_RSHIFT)
			{
				key = SDL_SCANCODE_LSHIFT;
			}
			else if (key == SDL_SCANCODE_RCTRL)
			{
				key = SDL_SCANCODE_LCTRL;
			}
			else if (key == SDL_SCANCODE_RALT)
			{
				key = SDL_SCANCODE_LALT;
			}

			if ((key == SDL_SCANCODE_F4 || key == SDL_SCANCODE_F6) && (down == 0))
			{
#ifdef CTR_INTERNAL
				// Assignment is owned by the controls module and editable in the
				// options menu, so these only report what it resolved.
				Platform_InputLogAssignment();
#endif
				break;
			}

			Platform_HandleKey(key, down);
			break;
		}
		}
	}
}

int Platform_PollInput(void)
{
	Platform_PollHostEvents();
	Platform_InputUpdate();
	return 1;
}

int NikoGetEnterKey(void)
{
	const bool *kb = SDL_GetKeyboardState(NULL);
	return (kb && kb[SDL_SCANCODE_RETURN]) ? 1 : 0;
}

// NOTE(aalhendi): VSyncCallback uses the PSX facade, but native owns the VBlank
// clock that emits the registered callback.
// NOTE(aalhendi): Native paces VBlank from PS1 NTSC video timing instead of
// rounded 60Hz. PSX-SPX lists NTSC as 263 scanlines/frame and about 3413 video
// cycles/scanline. With the NTSC GPU clock used here, this is ~59.817Hz, making
// VSync(2) roughly 29.909 FPS. This affects host wall pacing; game state still
// advances from emitted VBlank counts and retail RCNT1 ticks.
#define NATIVE_VBLANK_GPU_CYCLES 897619ull // 3413 * 263
#define NATIVE_GPU_CLOCK_HZ      53693175ull
#define NATIVE_VSYNC_CATCHUP_MAX 8
// NOTE(aalhendi): SDL_DelayPrecise handles most of the wait; the final window
// spins against SDL's performance counter so pacing follows the VBlank target.
#define NATIVE_VSYNC_SPIN_US     200

static struct NativeFrameClock s_vblankClock;
static struct NativeTickFrames s_tickFrames;
static bool s_unlocked, s_paceQueuedSwap;
static u64 s_sampleBudget;
static bool s_attemptedThisTick;
#if defined(CTR_DIAGNOSTICS)
static unsigned s_samplePresented, s_sampleDropped, s_skippedFlips;
static u64 s_peakSampleSwap;

static void Native_ReportPresentation(void)
{
	printf("[Presentation] intermediate=%u dropped=%u skippedFlips=%u peakSwapMs=%.3f\n", s_samplePresented, s_sampleDropped, s_skippedFlips,
	       1000.0 * s_peakSampleSwap / SDL_GetPerformanceFrequency());
}
#endif
global_variable int s_nativeVBlankCount = 0;
global_variable bool s_unpacedVBlanks = false;

void Platform_RequestUnpacedVBlanks(void)
{
	s_unpacedVBlanks = true;
}

uint32_t Platform_GetTicksMS(void)
{
	return (uint32_t)SDL_GetTicks();
}

void Platform_RebaseVBlanks(void)
{
	s_vblankClock = (struct NativeFrameClock){0};
	s_sampleBudget = 0;
	s_paceQueuedSwap = false;
	s_tickFrames.carry = 0;
	s_skipPresentation = false;
	NativeGpu_SkipScreenRaster(false);
}

internal u64 Native_CounterFromMicroseconds(u64 freq, u64 microseconds)
{
	return (freq * microseconds) / 1000000;
}

static void Native_StartVBlankClock(u64 now)
{
	s_vblankClock = NativeFrameClock_Start(now, SDL_GetPerformanceFrequency(), NATIVE_GPU_CLOCK_HZ, NATIVE_VBLANK_GPU_CYCLES);
	NativeFrameClock_Advance(&s_vblankClock);
}

internal void Native_EnsureVBlankTarget(void)
{
	if (!s_vblankClock.next)
	{
		Native_StartVBlankClock(SDL_GetPerformanceCounter());
	}
}

static void Native_WaitUntilCounter(u64 target)
{
	const u64 freq = SDL_GetPerformanceFrequency();
	const u64 spinWindow = Native_CounterFromMicroseconds(freq, NATIVE_VSYNC_SPIN_US);

	NativePerf_BeginScope(NATIVE_PERF_BUCKET_VSYNC_WAIT);
	while (1)
	{
		const u64 now = SDL_GetPerformanceCounter();

		if (now >= target)
		{
			NativePerf_EndScope(NATIVE_PERF_BUCKET_VSYNC_WAIT);
			return;
		}

		u64 remaining = target - now;
		if (remaining <= spinWindow)
		{
			// NOTE(penta3): OS sleeps can wake late. Sleep while safely far from
			// the target (high-res waitable timer), then spin only this
			// final small window so the wait is paced by our
			// clock, not the OS scheduler.
			while (SDL_GetPerformanceCounter() < target)
			{
			}

			NativePerf_EndScope(NATIVE_PERF_BUCKET_VSYNC_WAIT);
			return;
		}

		u64 sleepUs = ((remaining - spinWindow) * 1000000) / freq;
		if (sleepUs > 0)
		{
			// Cross-platform precise sleep: SDL_DelayPrecise uses the best per-OS
			// primitive (Win32 high-res waitable timer, Linux clock_nanosleep) and
			// yields the CPU instead of busy-waiting. Waking slightly late is safe:
			// the vblank schedule is absolute, so no drift accumulates and the loop
			// re-checks against the target.
			SDL_DelayPrecise(sleepUs * 1000ull);
		}
	}
}

internal void Native_EmitVBlank(void)
{
	NativeRCnt_EmitVBlank();

	if (vsync_callback != NULL)
	{
		vsync_callback();
	}

	NativeAudio_StepVBlank();
	s_nativeVBlankCount++;
}

internal int Native_CatchUpDueVBlanks(bool pacedFlip)
{
	int emittedVBlanks = 0;

	if (s_unpacedVBlanks)
	{
		return 0;
	}

	Native_EnsureVBlankTarget();

	// NOTE(aalhendi): Native host stalls can be much longer than retail frame
	// stalls, for example during window dragging or a debugger break. Replay a few
	// late VBlanks normally, but rebase pathological stalls instead of bursting
	// many callbacks into one host frame.
	{
		const u64 now = SDL_GetPerformanceCounter();

		if (now >= s_vblankClock.next)
		{
			const u64 step = s_vblankClock.step;
			const u64 dueApprox = ((now - s_vblankClock.next) / step) + 1;

			if (dueApprox > NATIVE_VSYNC_CATCHUP_MAX)
			{
				Native_StartVBlankClock(now);
				return 0;
			}
		}
	}

	// A paced flip already waits for one absolute deadline per call. Leave
	// any backlog on the clock so simulation runs between pairs of VBlanks.
	if (pacedFlip)
	{
		return 0;
	}

	while (SDL_GetPerformanceCounter() >= s_vblankClock.next)
	{
		const u64 now = SDL_GetPerformanceCounter();

		Native_EmitVBlank();
		emittedVBlanks++;

		if (emittedVBlanks >= NATIVE_VSYNC_CATCHUP_MAX)
		{
			// NOTE(aalhendi): Keep normal late frames faithful, but rebase if the
			// due count grew past the cap while we were replaying.
			Native_StartVBlankClock(now);
			break;
		}

		NativeFrameClock_Advance(&s_vblankClock);
	}

	return emittedVBlanks;
}

internal void Native_WaitAndEmitVBlank(void)
{
	if (s_unpacedVBlanks)
	{
		Native_EmitVBlank();
		return;
	}

	Native_EnsureVBlankTarget();
	Native_WaitUntilCounter(s_vblankClock.next);
	Native_EmitVBlank();
	NativeFrameClock_Advance(&s_vblankClock);
}

static void Native_RefreshPresentation(void)
{
	const enum NativePresentationMode mode = s_visualMode;
	s_refreshDirty = false;
	s_paceQueuedSwap = false;
	// If the driver refused VSync, pace the requested display rate in software.
	s_unlocked = mode == NATIVE_PRESENT_UNLOCKED && !s_requestedVsync && !s_visualVsync;
	s_tickFrames = (struct NativeTickFrames){.increment = 2, .divisor = 1};
	if (s_unlocked || (mode == NATIVE_PRESENT_60 && !s_visualVsync))
	{
		return;
	}
	const SDL_DisplayID display = SDL_GetDisplayForWindow(g_window);
	const SDL_DisplayMode *info = display ? SDL_GetCurrentDisplayMode(display) : NULL;
	struct NativeRefreshRate rate = NativeFrameClock_Refresh(info ? info->refresh_rate_numerator : 0,
	                                                       info ? info->refresh_rate_denominator : 0,
	                                                       info ? info->refresh_rate : 0);
#if defined(CTR_DIAGNOSTICS)
	printf("[Presentation] display=%u rate=%u/%u vsync=%d\n", display, rate.numerator, rate.denominator, s_visualVsync);
#endif
	struct NativeTickFrames frames = NativeFrameClock_Rate(rate, NATIVE_GPU_CLOCK_HZ, NATIVE_VBLANK_GPU_CYCLES);
	if (mode != NATIVE_PRESENT_60 || frames.increment < 2 * frames.divisor)
	{
		s_tickFrames = frames;
	}
}

static bool Native_PresentSample(struct GameTracker *game, PlatformDrawSample draw, int phase,
                                 u64 now, u64 target, u64 margin)
{
	s_attemptedThisTick = true;
	if (!draw(game, phase))
	{
#if defined(CTR_DIAGNOSTICS)
		s_sampleDropped++;
#endif
		return false;
	}
	const u64 ready = SDL_GetPerformanceCounter();
	const u64 cost = ready - now;
	s_sampleBudget = NativeFrameClock_SampleBudget(s_sampleBudget, cost, s_vblankClock.step);
	// Leave a submission margin for an asynchronous VSync queue.
	const u64 submit = s_visualVsync && target > margin ? target - margin : target;
	if (!s_unlocked && (!s_visualVsync || s_paceQueuedSwap) && ready < submit)
	{
		Native_WaitUntilCounter(submit);
	}
	const u64 before = SDL_GetPerformanceCounter();
	if (before > s_vblankClock.next + margin)
	{
#if defined(CTR_DIAGNOSTICS)
		s_sampleDropped++;
#endif
		return false;
	}
	NativeRenderer_SwapWindow(phase);
	const u64 completed = SDL_GetPerformanceCounter();
	if (s_visualVsync)
	{
		s_paceQueuedSwap = NativeFrameClock_PaceQueuedSwap(s_paceQueuedSwap, completed, target, margin);
	}
#if defined(CTR_DIAGNOSTICS)
	const u64 swap = completed - before;
	if (swap > s_peakSampleSwap)
	{
		s_peakSampleSwap = swap;
	}
	s_samplePresented++;
#endif
	return true;
}

static void Native_TryPresent(struct GameTracker *game, unsigned remaining, PlatformDrawSample draw)
{
	const u64 freq = SDL_GetPerformanceFrequency();
	enum { FIRST_SAMPLE_US = 4000, SWAP_MARGIN_US = 500 };
	const u64 margin = Native_CounterFromMicroseconds(freq, SWAP_MARGIN_US);
	if (!s_sampleBudget)
	{
		s_sampleBudget = Native_CounterFromMicroseconds(freq, FIRST_SAMPLE_US);
	}

	const u64 step = s_vblankClock.step;
	const u64 start = s_vblankClock.next - (3 - remaining) * step;
	const unsigned count = s_tickFrames.count;
	const bool retry = !s_unlocked && NativeFrameClock_RetryMidpoint(count, remaining, s_attemptedThisTick);
	unsigned slot = remaining == 2 || retry ? 1 : count / 2 + 1;
	const unsigned end = remaining == 2 && count > 1 ? count / 2 + 1 : count;
	int previousPhase = 0;
	while (s_unlocked || slot < end)
	{
		const u64 now = SDL_GetPerformanceCounter();
		if (!NativeFrameClock_CanSample(&s_vblankClock, now, s_sampleBudget + margin))
		{
			break;
		}
		const u64 offset = s_unlocked ? now + s_sampleBudget - start : 2 * step * slot / count;
		const u64 target = start + offset;
		slot++;
		if (!s_unlocked && !retry && now > target + margin)
		{
			continue;
		}
		const int phase = (int)(offset * FP_ONE / (2 * step));
		if (phase <= previousPhase || phase >= FP_ONE || !Native_PresentSample(game, draw, phase, now, target, margin))
		{
			break;
		}
		previousPhase = phase;
	}
}

static int Native_VSync(int mode, struct GameTracker *game, int remaining, PlatformDrawSample draw)
{
	int emittedVBlanks;

	if (mode < 0)
	{
		return s_nativeVBlankCount;
	}

	int requestedVBlanks = (mode == 0) ? 1 : mode;
	emittedVBlanks = 0;

#if defined(CTR_INTERNAL)
	if (NativeReplayScheduler_ConsumeVSyncPacket(requestedVBlanks, &emittedVBlanks))
	{
		for (s32 i = 0; i < emittedVBlanks; i++)
		{
			Native_WaitAndEmitVBlank();
		}

		return s_nativeVBlankCount;
	}
#endif

	const bool pacedFlip = game && s_tickFrames.divisor && remaining > 0 && remaining <= 2 && !s_unpacedVBlanks &&
	                       !NativeReplayScheduler_IsCapturing() && !NativeReplayScheduler_IsPlayback();
	emittedVBlanks += Native_CatchUpDueVBlanks(pacedFlip);
	// A camera cut removes the sample, but the display budget still advances.
	if (pacedFlip && remaining == 2)
	{
		if (!s_attemptedThisTick && s_sampleBudget > s_vblankClock.step / 4)
		{
			s_sampleBudget = NativeFrameClock_SampleBudget(s_sampleBudget, 0, s_vblankClock.step);
		}
		s_attemptedThisTick = false;
		NativeFrameClock_NextTick(&s_tickFrames);
	}
	if (pacedFlip && draw && !emittedVBlanks)
	{
		Native_TryPresent(game, remaining, draw);
	}

	// HOWL advances once per VBlank while SDL plays continuously. Check
	// after drawing too: the first window swaps can block inside the driver.
	if (pacedFlip && (game->gameMode1 & MAIN_MENU))
	{
		NativeFrameClock_AlignLateFlip(&s_vblankClock, SDL_GetPerformanceCounter());
	}

	for (s32 i = 0; i < requestedVBlanks; i++)
	{
		Native_WaitAndEmitVBlank();
		emittedVBlanks++;
	}

#if defined(CTR_INTERNAL)
	NativeReplayScheduler_RecordVSyncPacket(emittedVBlanks);
#endif

	if (pacedFlip && draw && remaining == 1 && (!s_tickFrames.count || NativeFrameClock_TickDue(s_vblankClock, SDL_GetPerformanceCounter())) &&
	    Platform_CanDrawSample() && !NativeGpu_HasPendingSplits() && !g_dbg_emulatorPaused)
	{
		s_skipPresentation = true;
		NativeGpu_SkipScreenRaster(true);
#if defined(CTR_DIAGNOSTICS)
		s_skippedFlips++;
#endif
	}
	return s_nativeVBlankCount;
}

int VSync(int mode)
{
	return Native_VSync(mode, NULL, 0, NULL);
}

void Platform_WaitForFlip(struct GameTracker *game, int remaining, PlatformDrawSample draw)
{
#if defined(CTR_DIAGNOSTICS)
	static bool reporting;
	if (!reporting)
	{
		atexit(Native_ReportPresentation);
		reporting = true;
	}
#endif
	Native_VSync(0, game, remaining, draw);
}

int Platform_GetVBlankCount(void)
{
	return s_nativeVBlankCount;
}

void Platform_WaitUntilVBlank(int targetVBlank)
{
	int emittedVBlanks = 0;
	int requestedVBlanks = targetVBlank - s_nativeVBlankCount;

	if (requestedVBlanks <= 0)
	{
		return;
	}

#if defined(CTR_INTERNAL)
	if (NativeReplayScheduler_ConsumeVSyncPacket(requestedVBlanks, &emittedVBlanks))
	{
		for (s32 i = 0; i < emittedVBlanks; i++)
		{
			Native_WaitAndEmitVBlank();
		}

		return;
	}
#endif

	emittedVBlanks += Native_CatchUpDueVBlanks(false);

	while (s_nativeVBlankCount < targetVBlank)
	{
		Native_WaitAndEmitVBlank();
		emittedVBlanks++;
	}

#if defined(CTR_INTERNAL)
	NativeReplayScheduler_RecordVSyncPacket(emittedVBlanks);
#endif
}
