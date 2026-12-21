#include <platform/native_renderer.h>
#include <platform/native_gpu.h>
#include <platform/native_log.h>
#include <platform/native_perf.h>
#include <platform/config/native_config.h>
#include <platform.h>

enum NativeSceneSource
{
	NATIVE_SCENE_VRAM,
	NATIVE_SCENE_VRAM_4X3,
	NATIVE_SCENE_MAIN,
};

// The rectangle and source are valid until the underlying target is reused.
struct NativeSceneView
{
	enum NativeSceneSource source;
	int x, y, w, h;
};

static bool s_platformBeginScene;
static int s_pinnedVramDisplayFrames;
static struct NativeSceneView s_pinnedView;

void Platform_PinVRAMDisplayFrames(int frameCount)
{
	if (frameCount > s_pinnedVramDisplayFrames)
	{
		s_pinnedVramDisplayFrames = frameCount;
		s_pinnedView.source = NATIVE_SCENE_VRAM;
	}
}

void Platform_PinVRAMDisplayRect4x3(int x, int y, int w, int h, int frameCount)
{
	if (frameCount > 0 && w > 0 && h > 0)
	{
		s_pinnedView = (struct NativeSceneView){NATIVE_SCENE_VRAM_4X3, x, y, w, h};
		s_pinnedVramDisplayFrames = frameCount;
	}
}

bool Platform_CanDrawSample(void)
{
	return !s_platformBeginScene && !s_pinnedVramDisplayFrames;
}

int Platform_BeginScene(void)
{
	if (s_platformBeginScene)
	{
		return 0;
	}

	NativePerf_BeginScope(NATIVE_PERF_BUCKET_PLATFORM_BEGIN_SCENE);
	// Retail VSync/draw-sync still paces gameplay; this option synchronizes
	// presentation to the host display independently.
	NativeRenderer_UpdateSwapIntervalState(g_config.vsync ? 1 : 0);

	NativeRenderer_BeginScene();

	if (activeDrawEnv.isbg)
	{
		const RECT16 clipenv = activeDrawEnv.clip;
		const u8 r = activeDrawEnv.r0;
		const u8 g = activeDrawEnv.g0;
		const u8 b = activeDrawEnv.b0;

		NativeRenderer_Clear(clipenv.x, clipenv.y, clipenv.w, clipenv.h, r, g, b);
	}

	s_platformBeginScene = true;

	Platform_LogFlush();

	NativePerf_EndScope(NATIVE_PERF_BUCKET_PLATFORM_BEGIN_SCENE);
	return 1;
}

static struct NativeSceneView NativeScene_Complete(void)
{
	s_platformBeginScene = false;
	NativeRenderer_EndScene();
	NativeRenderer_CaptureFrameIfRequested();

	const RECT16 rect = activeDispEnv.disp;
	struct NativeSceneView view = {NATIVE_SCENE_VRAM, rect.x, rect.y, rect.w, rect.h};
	if (s_pinnedVramDisplayFrames > 0)
	{
		// Boot and scrapbook images already live in VRAM.
		s_pinnedVramDisplayFrames--;
		return s_pinnedView.source == NATIVE_SCENE_VRAM_4X3 ? s_pinnedView : view;
	}

	// Scaled modes also need one PSX-sized copy for next-tick feedback.
	NativeRenderer_StoreFrameBuffer(view.x, view.y, view.w, view.h);
	if (NativeRenderer_UsesDirectPresent())
	{
		view.source = NATIVE_SCENE_MAIN;
	}
	return view;
}

static void NativeScene_Draw(const struct NativeSceneView *view)
{
	if (view->source == NATIVE_SCENE_VRAM_4X3)
	{
		NativeRenderer_PresentVRAMRect4x3(view->x, view->y, view->w, view->h);
	}
	else if (view->source != NATIVE_SCENE_MAIN || !NativeRenderer_TryPresentMainRenderTarget())
	{
		NativeRenderer_PresentVRAMRect(view->x, view->y, view->w, view->h);
	}
}

static void NativeScene_Finish(bool present)
{
	if (!s_platformBeginScene)
	{
		return;
	}

	NativePerf_BeginScope(NATIVE_PERF_BUCKET_PLATFORM_END_SCENE);
	present = present || s_pinnedVramDisplayFrames > 0;
	if (present)
	{
		const struct NativeSceneView view = NativeScene_Complete();
		NativeScene_Draw(&view);
	}
	else
	{
		// Keep the last complete screen available for feedback and captures.
		s_platformBeginScene = false;
		NativeRenderer_EndScene();
	}
	NativeRenderer_EndGpuFrame();
	if (present)
	{
		NativeRenderer_SwapWindow(0);
	}
	NativePerf_EndScope(NATIVE_PERF_BUCKET_PLATFORM_END_SCENE);
}

void Platform_EndScene(void)
{
	NativeScene_Finish(true);
}
