#include <common.h>
#include "RenderBucket/ScreenImage.h"
#include <platform/config/native_config.h>

enum ElimBGPauseState
{
	ELIM_BG_PAUSE_STATE_NONE = 0,
	ELIM_BG_PAUSE_STATE_CAPTURE = 1,
	ELIM_BG_PAUSE_STATE_DRAW = 2,
	ELIM_BG_PAUSE_STATE_RESTORE = 3,
	ELIM_BG_PAUSE_STATE_LIVE = 4,
};

enum ElimBGVramSlot
{
	ELIM_BG_SLOT_TEXTURE_DB0 = 0,
	ELIM_BG_SLOT_TEXTURE_DB1 = 1,
	ELIM_BG_SLOT_RAW_STRIP_DB0 = 2,
	ELIM_BG_SLOT_RAW_STRIP_DB1 = 3,
	ELIM_BG_SLOT_PACKED_STRIP_DB0 = 4,
	ELIM_BG_SLOT_PACKED_STRIP_DB1 = 5,
};

enum ElimBGConstants
{
	ELIM_BG_TEXTURE_LEFT_X = 0x200,
	ELIM_BG_TEXTURE_RIGHT_X = 0x240,
	ELIM_BG_TEXTURE_BACKUP_W = 0x40,
	ELIM_BG_TEXTURE_BACKUP_H = 0x100,
	ELIM_BG_PRIMMEM_PAUSE_BYTES = 0xc800,
	ELIM_BG_RAW_STRIP_OFFSET = 0x800,
	ELIM_BG_TEXTURE_BACKUP_OFFSET = 0x4800,
	ELIM_BG_SCREEN_W = 0x200,
	ELIM_BG_SCREEN_H = 0xd8,
	ELIM_BG_SWAPCHAIN_Y_STRIDE = 0x128,
	ELIM_BG_STRIP_H = 8,
	ELIM_BG_CAPTURE_VRAM_X = 0x200,
	ELIM_BG_CAPTURE_VRAM_W = 0x80,
	ELIM_BG_FINAL_STRIP_Y = 0xff,
	ELIM_BG_FINAL_STRIP_W = 0x10,
	ELIM_BG_CHUNK_SOURCE_PIXELS = 0x1000,
	ELIM_BG_TILE_W = 0x80,
	ELIM_BG_TILE_H = 0x10,
	ELIM_BG_TILE_COLOR = 0x80,
	ELIM_BG_TILE_CLUT = 0x3fe0,
	ELIM_BG_U_LIMIT = 0x100,
	ELIM_BG_BACKGROUND_OT = 4,
};


static void ElimBG_SaveScreenshot_Chunk(u16 *packedStrip, u16 *rawStrip, int rawPixelCount)
{
	u16 packedPixel;
	register u16 *rawCursor CTR_PSX_REGISTER("$7") = rawStrip;
	register u16 *rawGroupLast CTR_PSX_REGISTER("$5");

	if (rawPixelCount == 0)
	{
		return;
	}

	rawGroupLast = rawStrip + 3;

	// NOTE(aalhendi): Retail stores each partial packed word; both callers pass a multiple of four pixels.
	do
	{
		packedPixel = (u16)((rawCursor[0] & 0x3e0) >> 6);
		*(volatile u16 *)packedStrip = packedPixel;
		packedPixel |= rawGroupLast[-2] >> 2 & 0xf0;
		*(volatile u16 *)packedStrip = packedPixel;
		packedPixel |= (u16)(((u32)rawGroupLast[-1] << 2) & 0xf00);
		*(volatile u16 *)packedStrip = packedPixel;
		packedPixel |= (u16)(((u32)*rawGroupLast << 6) & 0xf000);
		*(volatile u16 *)packedStrip = packedPixel;
		rawCursor += 4;
		rawPixelCount -= 4;
		rawGroupLast += 4;
		packedStrip++;
	} while (rawPixelCount != 0);
}


static RECT ElimBG_TexturePage(s16 x)
{
	return (RECT){x, 0, ELIM_BG_TEXTURE_BACKUP_W, ELIM_BG_TEXTURE_BACKUP_H};
}

static void ElimBG_SaveScreenshot_Full(struct GameTracker *gGT)
{
	int bufferIndex = 0;
	RECT rect1 = ElimBG_TexturePage(ELIM_BG_TEXTURE_LEFT_X);
	RECT rect2 = ElimBG_TexturePage(ELIM_BG_TEXTURE_RIGHT_X);
	RECT rSrc;
	RECT rDst;
	u32 start1;
	u32 start2;

	// vram copy, then overwrite vram with pause image

	start1 = (u32)gGT->db[0].primMem.end;
	start2 = (u32)gGT->db[1].primMem.end;
	start1 -= ELIM_BG_PRIMMEM_PAUSE_BYTES;
	start2 -= ELIM_BG_PRIMMEM_PAUSE_BYTES;
	gGT->db[0].primMem.end = (void *)start1;
	gGT->db[1].primMem.end = (void *)start2;

	// double-buffered packed 4bpp pause strips
	sdata->PausePtrsVRAM[ELIM_BG_SLOT_PACKED_STRIP_DB0] = (char *)start1;
	sdata->PausePtrsVRAM[ELIM_BG_SLOT_PACKED_STRIP_DB1] = (char *)start2;

	// double-buffered raw screenshot strips from VRAM
	sdata->PausePtrsVRAM[ELIM_BG_SLOT_RAW_STRIP_DB0] = (char *)(start1 + ELIM_BG_RAW_STRIP_OFFSET);
	sdata->PausePtrsVRAM[ELIM_BG_SLOT_RAW_STRIP_DB1] = (char *)(start2 + ELIM_BG_RAW_STRIP_OFFSET);

	// backups of the two VRAM pages overwritten by the pause image
	sdata->PausePtrsVRAM[ELIM_BG_SLOT_TEXTURE_DB0] = (char *)(start1 + ELIM_BG_TEXTURE_BACKUP_OFFSET);
	sdata->PausePtrsVRAM[ELIM_BG_SLOT_TEXTURE_DB1] = (char *)(start2 + ELIM_BG_TEXTURE_BACKUP_OFFSET);

	// copy texture vram into PrimMem
	StoreImage(&rect1, (u32 *)sdata->PausePtrsVRAM[ELIM_BG_SLOT_TEXTURE_DB0]);
	StoreImage(&rect2, (u32 *)sdata->PausePtrsVRAM[ELIM_BG_SLOT_TEXTURE_DB1]);

	// === copy screen into texture vram ===

	rSrc.x = 0;
	rSrc.y = gGT->swapchainIndex * ELIM_BG_SWAPCHAIN_Y_STRIDE;
	rSrc.w = ELIM_BG_SCREEN_W;
	rSrc.h = ELIM_BG_STRIP_H;

	rDst.x = ELIM_BG_CAPTURE_VRAM_X;
	rDst.w = ELIM_BG_CAPTURE_VRAM_W;
	rDst.h = ELIM_BG_STRIP_H;

	// start the first Store
	StoreImage(&rSrc, (u32 *)sdata->PausePtrsVRAM[ELIM_BG_SLOT_RAW_STRIP_DB0]);

	for (rDst.y = 0; rDst.y < (ELIM_BG_SCREEN_H - ELIM_BG_STRIP_H); rDst.y += ELIM_BG_STRIP_H)
	{
		bufferIndex = 1 - bufferIndex;

		// pause until Store is done
		DrawSync(0);

		// start next Store, while processing previous store
		rSrc.y += ELIM_BG_STRIP_H;
		StoreImage((RECT *)&rSrc, (u32 *)sdata->PausePtrsVRAM[ELIM_BG_SLOT_RAW_STRIP_DB0 + bufferIndex]);

		ElimBG_SaveScreenshot_Chunk((u16 *)sdata->PausePtrsVRAM[ELIM_BG_SLOT_PACKED_STRIP_DB0 + (1 - bufferIndex)],
		                            (u16 *)sdata->PausePtrsVRAM[ELIM_BG_SLOT_RAW_STRIP_DB0 + (1 - bufferIndex)], ELIM_BG_CHUNK_SOURCE_PIXELS);

		LoadImage(&rDst, (u32 *)sdata->PausePtrsVRAM[ELIM_BG_SLOT_PACKED_STRIP_DB0 + (1 - bufferIndex)]);
	}

	// wait for last Store
	DrawSync(0);

	ElimBG_SaveScreenshot_Chunk((u16 *)sdata->PausePtrsVRAM[ELIM_BG_SLOT_PACKED_STRIP_DB0 + bufferIndex],
	                            (u16 *)sdata->PausePtrsVRAM[ELIM_BG_SLOT_RAW_STRIP_DB0 + bufferIndex], ELIM_BG_CHUNK_SOURCE_PIXELS);

	LoadImage(&rDst, (u32 *)sdata->PausePtrsVRAM[ELIM_BG_SLOT_PACKED_STRIP_DB0 + bufferIndex]);

	rDst.y = ELIM_BG_FINAL_STRIP_Y;
	rDst.w = ELIM_BG_FINAL_STRIP_W;
	rDst.h = 1;
	LoadImage(&rDst, &data.pauseScreenStrip[0]);
}


void ElimBG_Activate(struct GameTracker *gGT)
{
	sdata->pause_backup_renderFlags = gGT->renderFlags;
	sdata->pause_backup_hudFlags = gGT->hudFlags;
	if (g_config.livePauseBackground)
	{
		sdata->pause_state = ELIM_BG_PAUSE_STATE_LIVE;
	}
	else
	{
		sdata->pause_state = ELIM_BG_PAUSE_STATE_CAPTURE;
	}
	// NOTE(aalhendi): Retail completes the HUD backup store before returning.
	CTR_PSX_MEMORY_BARRIER();
}


static void ElimBG_ToggleInstance(struct Instance *inst, b32 boolGameIsPaused)
{
	u32 flags;
	u32 updatedFlags;
	register u32 pauseMask CTR_PSX_REGISTER("$3");
	register u32 clearedFlags CTR_PSX_REGISTER("$2");

	// if game is being paused
	if (boolGameIsPaused)
	{
		flags = inst->flags;

		if (flags & HIDE_MODEL)
		{
			updatedFlags = flags | INVISIBLE_BEFORE_PAUSE;
		}
		else
		{
			updatedFlags = flags & ~INVISIBLE_BEFORE_PAUSE;
		}

		inst->flags = updatedFlags;
		// NOTE(aalhendi): Retail stores and reloads flags between the two pause stages.
		CTR_PSX_MEMORY_BARRIER();
		inst->flags |= (INVISIBLE_DURING_PAUSE | HIDE_MODEL);

		return;
	}

	if ((inst->flags & (INVISIBLE_BEFORE_PAUSE | INVISIBLE_DURING_PAUSE)) == INVISIBLE_DURING_PAUSE)
	{
		// NOTE(aalhendi): Keep the two clears distinct and in retail's v1/v0 mask order.
		pauseMask = ~INVISIBLE_DURING_PAUSE;
		CTR_PSX_KEEP_VALUE(pauseMask);
		clearedFlags = inst->flags & ~HIDE_MODEL;
		CTR_PSX_KEEP_VALUE(clearedFlags);
		inst->flags = clearedFlags & pauseMask;
	}
}


static void ElimBG_ToggleAllInstances(struct GameTracker *gGT, b32 boolGameIsPaused)
{
	struct Level *lev;
	struct Instance *inst;
	struct InstDef *ptrInstDefs;
	struct InstDef *endInstDef;
	int numInstances;

	lev = gGT->level1;
	numInstances = lev->numInstances;
	ptrInstDefs = lev->ptrInstDefs;
	endInstDef = ptrInstDefs + numInstances;

	// Loop through all instances in level
	for (; ptrInstDefs < endInstDef; ptrInstDefs++)
	{
		struct Instance *levelInst = ptrInstDefs->ptrInstance;

		if (levelInst != 0)
		{
			ElimBG_ToggleInstance(levelInst, boolGameIsPaused);
		}
	}

	// Loop through all instances in Instance Pool
	for (inst = (struct Instance *)LIST_GetFirstItem(&gGT->JitPools.instance.taken); inst != 0; inst = (struct Instance *)LIST_GetNextItem((struct Item *)inst))
	{
		ElimBG_ToggleInstance(inst, boolGameIsPaused);
	}
}


static void ElimBG_RestoreScreenshot(struct GameTracker *game)
{
	RECT left = ElimBG_TexturePage(ELIM_BG_TEXTURE_LEFT_X);
	RECT right = ElimBG_TexturePage(ELIM_BG_TEXTURE_RIGHT_X);
	LoadImage(&left, sdata->PausePtrsVRAM[ELIM_BG_SLOT_TEXTURE_DB0]);
	LoadImage(&right, sdata->PausePtrsVRAM[ELIM_BG_SLOT_TEXTURE_DB1]);
	DrawSync(0);

	for (int i = 0; i < (int)len(game->db); i++)
	{
		struct PrimMem *memory = &game->db[i].primMem;
		memory->end = (u8 *)memory->end + ELIM_BG_PRIMMEM_PAUSE_BYTES;
	}
	ElimBG_ToggleAllInstances(game, false);
}

static void ElimBG_RestoreFlags(struct GameTracker *game)
{
	game->renderFlags = (game->renderFlags & RENDER_FLAG_CHECKERED_FLAG) |
	                    (sdata->pause_backup_renderFlags & RENDER_FLAG_ALL_EXCEPT_CHECKERED_FLAG_MASK);
	game->hudFlags = sdata->pause_backup_hudFlags;
}

// The captured pages remain available for repeated draws until the restore tick.
bool ElimBG_Advance(struct GameTracker *game)
{
	if (sdata->pause_state == ELIM_BG_PAUSE_STATE_LIVE && !g_config.livePauseBackground)
	{
		sdata->pause_state = ELIM_BG_PAUSE_STATE_CAPTURE;
	}
	switch (sdata->pause_state)
	{
	case ELIM_BG_PAUSE_STATE_CAPTURE:
		game->renderFlags = (game->renderFlags & RENDER_FLAG_CHECKERED_FLAG) | RENDER_FLAG_RENDER_BUCKET;
		game->hudFlags &= HUD_FLAG_PAUSE_SCREENSHOT_MASK;
		ElimBG_SaveScreenshot_Full(game);
		ElimBG_ToggleAllInstances(game, true);
		sdata->pause_state = ELIM_BG_PAUSE_STATE_DRAW;
		return true;

	case ELIM_BG_PAUSE_STATE_DRAW:
		if (!g_config.livePauseBackground)
		{
			return true;
		}
		ElimBG_RestoreScreenshot(game);
		ElimBG_RestoreFlags(game);
		sdata->pause_state = ELIM_BG_PAUSE_STATE_LIVE;
		return false;

	case ELIM_BG_PAUSE_STATE_RESTORE:
		ElimBG_RestoreScreenshot(game);
		sdata->pause_state = ELIM_BG_PAUSE_STATE_NONE;
		return false;

	default:
		return false;
	}
}

void ElimBG_DrawScreenshot(struct PrimMem *memory, u32 *uiOT)
{
	POLY_FT4 *tile = memory->cursor;
	for (int x = 0; x < ELIM_BG_SCREEN_W; x += ELIM_BG_TILE_W)
	{
		// Four pixels per VRAM word. The right edge must not wrap to U=0.
		const int textureX = ELIM_BG_TEXTURE_LEFT_X + x / 4;
		const int u = x % ELIM_BG_U_LIMIT;
		const int right = u + ELIM_BG_TILE_W;
		const int uEnd = right < ELIM_BG_U_LIMIT ? right : ELIM_BG_U_LIMIT - 1;
		for (int y = 0; y < ELIM_BG_SCREEN_H; y += ELIM_BG_TILE_H)
		{
			const int bottom = y + ELIM_BG_TILE_H;
			const u16 page = getTPage(TEXPAGE_COLOR_4BIT, TRANS_50, textureX, y);
			if (g_config.renderer == RENDERER_NATIVE)
			{
				struct NativeScreenFlat *flat = (void *)tile;
				ScreenImage_Rect(flat, (Point){x, y}, (Point){x + ELIM_BG_TILE_W, bottom}, page, false,
				                 ELIM_BG_TILE_COLOR * 0x010101u, u, y, uEnd, bottom);
				flat->image.clut = ELIM_BG_TILE_CLUT;
			}
			else
			{
				setPolyFT4(tile);
				setRGB0(tile, ELIM_BG_TILE_COLOR, ELIM_BG_TILE_COLOR, ELIM_BG_TILE_COLOR);
				setXYWH(tile, x, y, ELIM_BG_TILE_W, ELIM_BG_TILE_H);
				setUV4(tile, u, y, uEnd, y, u, bottom, uEnd, bottom);
				tile->tpage = page;
				tile->clut = ELIM_BG_TILE_CLUT;
			}
			AddPrim(&uiOT[ELIM_BG_BACKGROUND_OT], tile);
			tile++;
		}
	}
	memory->cursor = tile;
}

void ElimBG_Deactivate(struct GameTracker *game)
{
	switch (sdata->pause_state)
	{
	case ELIM_BG_PAUSE_STATE_CAPTURE:
		// Cancel before the first capture without releasing unreserved memory.
		ElimBG_RestoreFlags(game);
		sdata->pause_state = ELIM_BG_PAUSE_STATE_NONE;
		break;

	case ELIM_BG_PAUSE_STATE_LIVE:
		game->hudFlags = sdata->pause_backup_hudFlags;
		sdata->pause_state = ELIM_BG_PAUSE_STATE_NONE;
		break;

	case ELIM_BG_PAUSE_STATE_DRAW:
		ElimBG_RestoreFlags(game);
		sdata->pause_state = ELIM_BG_PAUSE_STATE_RESTORE;
		break;
	}
}
