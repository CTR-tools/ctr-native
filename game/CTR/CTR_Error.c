#include <common.h>
#include <platform/native_gpu.h>

void CTR_ErrorScreen(u8 r, u8 g, u8 b)
{
	for (int i = 0; i < 2; i++)
	{
		DrawSync(0);
		VSync(0);
		DISPLAY_Swap();
		NativeGpu_ClearPage(GAME_TRACKER->frontBuffer->drawEnv.clip, r, g, b);
	}
	DrawSync(0);
	VSync(0);
	DISPLAY_Swap();
}
