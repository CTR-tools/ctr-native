#include <shared/ctr_test.h>
#include <platform/graphics/native_scene.c>

NativeConfig g_config;
DISPENV activeDispEnv;
DRAWENV activeDrawEnv;

static bool direct;
static bool available;
static int captures, stores, draws, ends, gpuEnds, swaps, skipped;
static struct NativeSceneView last;

int NativeRenderer_UpdateSwapIntervalState(int interval) { return interval; }
void NativeRenderer_BeginScene(void) {}
void Platform_LogFlush(void) {}
void NativeRenderer_Clear(int x, int y, int w, int h, u8 r, u8 g, u8 b)
{
	(void)x; (void)y; (void)w; (void)h; (void)r; (void)g; (void)b;
}
void NativeRenderer_EndScene(void) { ends++; }
void NativeRenderer_CaptureFrameIfRequested(void)
{
	captures++;
	CTR_TEST_CHECK_EQ(captures + skipped, ends, "capture runs once after scene completion");
}
void NativeRenderer_StoreFrameBuffer(int x, int y, int w, int h)
{
	CTR_TEST_CHECK(x == 12 && y == 240 && w == 512 && h == 216, "feedback uses the active display area");
	stores++;
}
int NativeRenderer_UsesDirectPresent(void) { return direct; }
bool NativeRenderer_TryPresentMainRenderTarget(void)
{
	if (available)
	{
		last.source = NATIVE_SCENE_MAIN;
		draws++;
	}
	return available;
}
void NativeRenderer_PresentVRAMRect(int x, int y, int w, int h)
{
	last = (struct NativeSceneView){NATIVE_SCENE_VRAM, x, y, w, h};
	draws++;
}
void NativeRenderer_PresentVRAMRect4x3(int x, int y, int w, int h)
{
	last = (struct NativeSceneView){NATIVE_SCENE_VRAM_4X3, x, y, w, h};
	draws++;
}
void NativeRenderer_EndGpuFrame(void) { gpuEnds++; }
void NativeRenderer_SwapWindow(int samplePhase)
{
	CTR_TEST_CHECK_EQ(samplePhase, 0, "confirmed scene has no intermediate phase");
	swaps++;
	CTR_TEST_CHECK_EQ(swaps + skipped, gpuEnds, "the GPU timer closes before the swap");
}

static void Begin(void)
{
	activeDispEnv.disp = (RECT16){12, 240, 512, 216};
	CTR_TEST_CHECK(Platform_BeginScene(), "a new scene opens");
	CTR_TEST_CHECK(!Platform_BeginScene(), "opening the same scene twice is harmless");
}

static void TestRepeatPresentation(void)
{
	CTR_TEST_SECTION("feedback and capture belong to scene completion");
	Begin();
	// Exercise the two private stages independently, before the next target reuse.
	const struct NativeSceneView original = NativeScene_Complete();
	CTR_TEST_CHECK(stores == 1 && captures == 1 && draws == 0, "a skipped presentation still commits feedback");
	activeDispEnv.disp.y = 0;
	direct = true;
	available = true;
	for (int i = 0; i < 3; i++)
	{
		NativeScene_Draw(&original);
	}
	CTR_TEST_CHECK(last.source == NATIVE_SCENE_VRAM && last.y == 240, "the display page and presentation mode are captured together");
	CTR_TEST_CHECK(draws == 3 && stores == 1 && captures == 1, "redraws never repeat the feedback copy or capture");
	Begin();
	const struct NativeSceneView scaled = NativeScene_Complete();
	NativeScene_Draw(&scaled);
	CTR_TEST_CHECK(last.source == NATIVE_SCENE_MAIN && stores == 2, "direct presentation also maintains feedback");
	available = false;
	activeDispEnv.disp.x = 0;
	NativeScene_Draw(&scaled);
	CTR_TEST_CHECK(last.source == NATIVE_SCENE_VRAM && last.x == 12 && last.y == 240, "missing scaled target falls back to the saved VRAM page");
	CTR_TEST_CHECK(stores == 2 && captures == 2, "fallback only draws");
}

static void TestPinnedDisplay(void)
{
	CTR_TEST_SECTION("VRAM-only images are never overwritten by the main target");
	direct = true;
	available = true;
	const int before = stores;
	Platform_PinVRAMDisplayRect4x3(16, 20, 320, 240, 2);
	Platform_PinVRAMDisplayFrames(1);
	CTR_TEST_CHECK(!Platform_CanDrawSample(), "pinned previews reject sampled passes");
	Platform_PinVRAMDisplayRect4x3(0, 0, 0, 1, 4);
	Begin();
	const struct NativeSceneView page = NativeScene_Complete();
	NativeScene_Draw(&page);
	NativeScene_Draw(&page);
	Begin();
	Platform_EndScene();
	CTR_TEST_CHECK(last.source == NATIVE_SCENE_VRAM_4X3 && last.x == 16 && last.y == 20 && last.w == 320 && last.h == 240,
	               "two draws consume only one scrapbook frame");
	CTR_TEST_CHECK_EQ(stores, before, "the scrapbook bypasses feedback");
	Begin();
	Platform_EndScene();
	CTR_TEST_CHECK(Platform_CanDrawSample(), "samples resume after preview frames");
	CTR_TEST_CHECK(last.source == NATIVE_SCENE_MAIN && stores == before + 1, "the pin expires after two completed scenes");
	Platform_PinVRAMDisplayFrames(1);
	Begin();
	Platform_EndScene();
	CTR_TEST_CHECK(last.source == NATIVE_SCENE_VRAM && last.w == 512 && stores == before + 1, "the splash uses the current display without feedback");
}

int main(void)
{
	Platform_EndScene();
	CTR_TEST_CHECK(ends == 0 && swaps == 0, "reset without a scene is harmless");
	TestRepeatPresentation();
	TestPinnedDisplay();
	const int before = ends;
	Platform_EndScene();
	CTR_TEST_CHECK(ends == before && gpuEnds == 3 && swaps == 3, "a second close cannot repeat capture or swap");
	const int priorStores = stores, priorDraws = draws;
	Begin();
	NativeScene_Finish(false);
	skipped++;
	CTR_TEST_CHECK(stores == priorStores && gpuEnds == 4, "catch-up keeps the last feedback and closes GPU bookkeeping");
	CTR_TEST_CHECK(draws == priorDraws && swaps == 3, "overdue scene skips the display pass and swap");
	Platform_PinVRAMDisplayFrames(1);
	Begin();
	NativeScene_Finish(false);
	CTR_TEST_CHECK(swaps == 4, "pinned VRAM frames always reach the screen");
	return CtrTest_Summary();
}
