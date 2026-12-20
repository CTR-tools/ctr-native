/*
 * Derived from REDRIVER2/PsyCross MIT source:
 * externals/PsyCross/src/psx/LIBGPU.C
 * See THIRD_PARTY_NOTICES.md for copyright and license details.
 */

#include <psx/libgte.h>
#include <psx/libetc.h>
#include <psx/libgpu.h>

#include <platform/native_renderer.h>
#include <platform/native_gpu.h>
#include <platform/graphics/native_screen_draw.h>
#include <platform/graphics/native_text_vertices.h>
#include <platform/native_perf.h>
#include <platform/native_pgxp.h>
#include <gpu.h>
#include <platform.h>

#include <string.h>

// NOTE(aalhendi): Native libgpu preserves the retail-shaped PsyQ GPU facade
// while keeping the game-facing GPU symbols under ctr-native ownership. The
// primitive parser and GL backend live behind this native platform boundary.

int g_dbg_emulatorPaused = 0;
void (*drawsync_callback)(void) = NULL;

int ClearImage(RECT16 *rect, uint8_t r, uint8_t g, uint8_t b)
{
	NativeRenderer_ClearVRAM(rect->x, rect->y, rect->w, rect->h, r, g, b);
	NativeRenderer_Clear(rect->x, rect->y, rect->w, rect->h, r, g, b);
	return 0;
}

int ClearImage2(RECT16 *rect, uint8_t r, uint8_t g, uint8_t b)
{
	return ClearImage(rect, r, g, b);
}

void NativeGpu_Flush(void)
{
	NativeRenderer_UpdateVRAM();
	if (NativeGpu_HasPendingSplits())
	{
		DrawAllSplits();
	}
	// NOTE(penta3): Real PS1 DrawSync only waits for the GPU; it never copies the
	// framebuffer back into VRAM. We do the same: no per-frame readback here. The
	// on-demand consumers that actually sample the framebuffer pull it when needed
	// (StoreImage/ElimBG pause grab, MoveImage, save-state capture).

	if (drawsync_callback != NULL)
	{
		drawsync_callback();
	}
}

int DrawSync(int mode)
{
	(void)mode;
	NativeGpu_Flush();
	return 0;
}

int LoadImage(RECT16 *rect, void *p)
{
	NativeRenderer_CopyVRAM((unsigned short *)p, 0, 0, rect->w, rect->h, rect->x, rect->y);
	return 0;
}

int LoadImage2(RECT16 *rect, void *p)
{
	LoadImage(rect, p);
	NativeRenderer_UpdateVRAM();
	return 0;
}

int MoveImage(RECT16 *rect, int x, int y)
{
	NativeRenderer_CopyVRAM(NULL, rect->x, rect->y, rect->w, rect->h, x, y);
	return 0;
}

int StoreImage(RECT16 *rect, uint32_t *p)
{
	NativeRenderer_ReadVRAM((unsigned short *)p, rect->x, rect->y, rect->w, rect->h);
	return 0;
}

int StoreImage2(RECT16 *rect, uint32_t *p)
{
	return StoreImage(rect, p);
}

int ResetGraph(int mode)
{
	if (mode == 0)
	{
		g_GPUDisabledState = 0;
		ClearImage(&activeDrawEnv.clip, 0, 0, 0);
		ClearSplits();
		Platform_EndScene();
	}
	else if (mode == 1)
	{
		ClearSplits();
		Platform_EndScene();
	}

	return 0;
}

int SetGraphDebug(int level)
{
	(void)level;
	return 0;
}

uint32_t *ClearOTag(uint32_t *ot, int n)
{
	OT_TAG *ptag_list;

	if (n == 0)
	{
		return NULL;
	}

	ptag_list = (OT_TAG *)ot;

	termPrim(&ptag_list[n - 1]);
	setlen(&ptag_list[n - 1], 0);

	for (int i = n - 2; i >= 0; --i)
	{
		setaddr(&ptag_list[i], &ptag_list[i + 1]);
		setlen(&ptag_list[i], 0);
	}

	return NULL;
}

uint32_t *ClearOTagR(uint32_t *ot, int n)
{
	OT_TAG *ptag_list;

	if (n == 0)
	{
		return NULL;
	}

	ptag_list = (OT_TAG *)ot;

	termPrim(ptag_list);
	setlen(ptag_list, 0);

	for (int i = 1; i < n; ++i)
	{
		setaddr(&ptag_list[i], &ptag_list[i - 1]);
		setlen(&ptag_list[i], 0);
	}

	return NULL;
}

void SetDispMask(int mask)
{
	g_GPUDisabledState = (mask == 0);
}

DISPENV *GetDispEnv(DISPENV *env)
{
	memcpy(env, &activeDispEnv, sizeof(DISPENV));
	return env;
}

DISPENV *PutDispEnv(DISPENV *env)
{
	memcpy(&activeDispEnv, env, sizeof(DISPENV));
	return 0;
}

DISPENV *SetDefDispEnv(DISPENV *env, int x, int y, int w, int h)
{
	env->disp.x = x;
	env->disp.y = y;
	env->disp.w = w;
	env->disp.h = h;

	env->screen.x = 0;
	env->screen.y = 0;
	env->screen.w = 0;
	env->screen.h = 0;

	env->isrgb24 = 0;
	env->isinter = 0;
	env->pad1 = 0;
	env->pad0 = 0;

	return 0;
}

DRAWENV *PutDrawEnv(DRAWENV *env)
{
	memcpy(&activeDrawEnv, env, sizeof(DRAWENV));
	return 0;
}

DRAWENV *SetDefDrawEnv(DRAWENV *env, int x, int y, int w, int h)
{
	env->clip.x = x;
	env->clip.y = y;
	env->clip.w = w;
	env->clip.h = h;

	env->tw.x = 0;
	env->tw.y = 0;
	env->tw.w = 0;
	env->tw.h = 0;
	env->r0 = 0;
	env->g0 = 0;
	env->b0 = 0;
	env->dtd = 1;

	if (GetVideoMode() == MODE_NTSC)
	{
		env->dfe = h < 289 ? 1 : 0;
	}
	else
	{
		env->dfe = h < 257 ? 1 : 0;
	}

	env->ofs[0] = x;
	env->ofs[1] = y;
	env->tpage = 10;
	env->isbg = 0;

	return env;
}

void SetDrawEnv(DR_ENV *dr_env, DRAWENV *env)
{
	// Upstream CTR-tools/ctr-native 48d4c04a6: preserve PsyQ background clears.
	dr_env->code[0] = ((env->clip.y & 0x3FF) << 10) | (env->clip.x & 0x3FF) | 0xE3000000;
	dr_env->code[1] = (((env->clip.y + env->clip.h - 1) & 0x3FF) << 10) | ((env->clip.x + env->clip.w - 1) & 0x3FF) | 0xE4000000;
	dr_env->code[2] = ((env->ofs[1] & 0x7FF) << 11) | (env->ofs[0] & 0x7FF) | 0xE5000000;
	dr_env->code[3] = ((env->dtd != 0) << 9) | ((env->dfe != 0) << 10) | (env->tpage & 0x1FF) | 0xE1000000;
	dr_env->code[4] = 32 * (((256 - env->tw.h) >> 3) & 0x1F) | (((256 - env->tw.w) >> 3) & 0x1F) | (((env->tw.y >> 3) & 0x1F) << 15) |
	                  (((env->tw.x >> 3) & 0x1F) << 10) | 0xE2000000;
	dr_env->code[5] = 0xE6000000;

	int length = 6;
	if (env->isbg != 0)
	{
		int width = env->clip.w;
		int height = env->clip.h;
		if (width < 0)
		{
			width = 0;
		}
		else if (width >= VRAM_WIDTH)
		{
			width = VRAM_WIDTH - 1;
		}
		if (height < 0)
		{
			height = 0;
		}
		else if (height >= VRAM_HEIGHT)
		{
			height = VRAM_HEIGHT - 1;
		}

		// NOTE(aalhendi): PsyQ queues an opaque TILE after the environment, not
		// an immediate VRAM clear. Subtract offsets to cover the VRAM clip rectangle.
		dr_env->code[6] = 0x60000000u | env->r0 | ((u32)env->g0 << 8) | ((u32)env->b0 << 16);
		dr_env->code[7] = (u32)(u16)(env->clip.x - env->ofs[0]) | ((u32)(u16)(env->clip.y - env->ofs[1]) << 16);
		dr_env->code[8] = (u32)width | ((u32)height << 16);
		length = 9;
	}
	setlen(dr_env, length);
}

void SetDrawMove(DR_MOVE *p, RECT16 *rect, int x, int y)
{
	char len = 5;

	if (rect->w == 0 || rect->h == 0)
	{
		len = 0;
	}

	p->code[0] = 0x1000000;
	p->code[1] = 0x80000000;
	p->code[2] = ((u32)(u16)rect->x) | ((u32)(u16)rect->y << 16);
	p->code[3] = ((u32)y << 16) | (u16)x;
	p->code[4] = ((u32)(u16)rect->w) | ((u32)(u16)rect->h << 16);

	setlen(p, len);
}

void SetPsyXTexture(DR_PSYX_TEX *p, u32 texture, int width, int height)
{
	p->code[0] = ((u32)NATIVE_SCREEN_TEXTURE << 24) | (texture & 0xffffff);
	p->code[1] = ((u32)width & 0xfff) | (((u32)height & 0xfff) << 16);
	if (g_config.renderer == RENDERER_NATIVE)
	{
		CTR_GPU_WriteTagWord(p, NativeCommand_Header(NATIVE_SCREEN_TEXTURE_WORDS));
	}
	else
	{
		setlen(p, NATIVE_SCREEN_TEXTURE_WORDS);
	}
}

uint32_t DrawSyncCallback(void (*func)(void))
{
	uint32_t old = (uint32_t)(uintptr_t)drawsync_callback;

	drawsync_callback = func;
	return old;
}

static bool NativeGpu_BeginTransfer(void)
{
	if (g_GPUDisabledState)
	{
		return false;
	}
	if (Platform_BeginScene())
	{
		ClearSplits();
	}
	if (NativeGpu_HasPendingSplits())
	{
		DrawAllSplits();
	}
	return true;
}

void NativeGpu_ClearDisplayPages(void)
{
	if (NativeGpu_BeginTransfer())
	{
		// Keep the last column and extended texture pages intact.
		SetDefDrawEnv(&activeDrawEnv, 0, 0, 1024, 512);
		activeDrawEnv.dfe = 1;
		RECT16 rect = {0, 0, 1023, 512};
		ClearImage(&rect, 0, 0, 0);
	}
}

void NativeGpu_CopyIntroPages(void)
{
	if (NativeGpu_BeginTransfer())
	{
		RECT16 source = {512, 268, 256, 216};
		const int offsets[] = {0, 296};
		for (int x = 0; x < 2; x++)
		{
			for (int y = 0; y < 2; y++)
			{
				MoveImage(&source, x * source.w, offsets[y]);
				NativeGpu_Flush();
			}
		}
	}
}

void NativeGpu_SetFrameEnvironments(const DRAWENV *draw, const DISPENV *display)
{
	activeDrawEnv = *draw;
	activeDispEnv = *display;
}

void NativeGpu_ClearPage(RECT16 rect, u8 r, u8 g, u8 b)
{
	if (g_GPUDisabledState)
	{
		ClearSplits();
		return;
	}
	if (Platform_BeginScene())
	{
		ClearSplits();
	}
	NativeGpu_Flush();
	ClearImage(&rect, r, g, b);
}

static void NativeGpu_Submit(void *legacyRoot)
{
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_DRAW_OTAG);
	do
	{
		if (g_GPUDisabledState)
		{
			ClearSplits();
			NativePerf_EndScope(NATIVE_PERF_BUCKET_DRAW_OTAG);
			return;
		}

		if (Platform_BeginScene())
		{
			ClearSplits();
		}

		if (legacyRoot)
		{
			ParsePrimitivesLinkedList(legacyRoot, 0);
		}
		else
		{
			NativeGpu_DecodeScene();
		}
		DrawAllSplits();
	} while (g_dbg_emulatorPaused);
	// The OT is consumed, so every precise vertex bound to it is now stale.
	if (NATIVE_PGXP_ACTIVE())
	{
		NativePgxp_EndFrame();
	}
	else
	{
		NativeProjection_Reset();
	}
	NativeTextVertices_EndFrame();
	NativePerf_EndScope(NATIVE_PERF_BUCKET_DRAW_OTAG);
}

void NativeGpu_SubmitScene(void)
{
	NativeGpu_Submit(NULL);
}

void DrawOTag(void *p)
{
	if (p)
	{
		NativeGpu_Submit(p);
	}
}

void DrawPrim(void *p)
{
	if (g_GPUDisabledState)
	{
		ClearSplits();
		return;
	}

	if (Platform_BeginScene())
	{
		ClearSplits();
	}

	ParsePrimitivesLinkedList((uint32_t *)p, 1);
}

#include "native_prim.c"
