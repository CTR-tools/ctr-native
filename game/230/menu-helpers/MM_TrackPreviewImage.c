#ifndef CTR_MM_TRACK_PREVIEW_IMAGE_C
#define CTR_MM_TRACK_PREVIEW_IMAGE_C

#include <common.h>
#include <widescreen.h>
#include <custom-tracks/track_import_view.h>
#include "MM_ModelPreview.c"
#include <platform/custom-tracks/native_track_preview.h>

// A custom track's preview borrows the VRAM of the track video box, so track
// select and content management share one size and one way of drawing it.
enum
{
	MM_TRACK_VIDEO_FRAME_SRC_OFFSET_X = 3,
	MM_TRACK_VIDEO_FRAME_SRC_OFFSET_Y = 2,
	MM_TRACK_VIDEO_FRAME_WIDTH = 0xaa,
	MM_TRACK_VIDEO_FRAME_HEIGHT = 0x47,
	MM_TRACK_VIDEO_ICON_INDEX = 0x3f,
	MM_TRACK_PREVIEW_ORIGINAL_ASPECT_FACTOR = 1000,
};

static int TrackPreviewImage_VramOrigin(int *x, int *y)
{
	struct Icon *icon = GAME_TRACKER->ptrIcons[MM_TRACK_VIDEO_ICON_INDEX];
	if (icon == NULL) { return 0; }
	u16 tpage = icon->texLayout.tpage;
	*x = icon->texLayout.u0 + (tpage & 0xf) * 0x40 + MM_TRACK_VIDEO_FRAME_SRC_OFFSET_X;
	*y = icon->texLayout.v0 + (tpage & 0x10) * 0x10 + ((tpage & 0x800) >> 2) + MM_TRACK_VIDEO_FRAME_SRC_OFFSET_Y;
	return 1;
}

static int TrackPreviewImage_Load(const struct NativeTrackMetadata *track, int x, int y)
{
	return NativeTrackPreview_Load(track, x, y, MM_TRACK_VIDEO_FRAME_WIDTH, MM_TRACK_VIDEO_FRAME_HEIGHT,
	                               MM_TRACK_PREVIEW_ORIGINAL_ASPECT_FACTOR);
}

static void TrackPreviewImage_Draw(const RECT *target, int srcX, int srcY, int centerX, bool opaque)
{
	u32 *prim;
	u32 *ot;
	u32 oldTag;
	u32 *nextPrim;
	struct GameTracker *gGT = sdata_static.gGT;
	prim = (u32 *)gGT->backBuffer->primMem.cursor;
	ot = gGT->pushBuffer_UI.ptrOT;
	oldTag = (u32)*ot;
	struct DisplayBlurTile tile[2] = {
	    {
	        .srcX = (s16)srcX,
	        .srcY = (s16)srcY,
	        .srcW = MM_TRACK_VIDEO_FRAME_WIDTH,
	        .srcH = MM_TRACK_VIDEO_FRAME_HEIGHT,
	        .dstX = target->x,
	        .dstY = target->y,
	        .dstW = target->w,
	        .dstH = target->h,
	    },
	};

	// NOTE(aalhendi): Retail copies decoded MDEC output with MoveImage. Native
	// presents menus from queued primitives, so draw the same VRAM rectangle as
	// a 16-bit textured quad instead of relying on a CPU-side VRAM copy.
	*ot = (u32)CtrGpu_PrimToOTLink24(prim);
	nextPrim = DISPLAY_Blur_SubFunc(prim, &tile[0]);
	for (POLY_FT4 *poly = (POLY_FT4 *)prim; poly < (POLY_FT4 *)nextPrim; poly++)
	{
		poly->x0 = centerX + Widescreen_ScaleWidth(poly->x0 - centerX);
		poly->x1 = centerX + Widescreen_ScaleWidth(poly->x1 - centerX);
		poly->x2 = centerX + Widescreen_ScaleWidth(poly->x2 - centerX);
		poly->x3 = centerX + Widescreen_ScaleWidth(poly->x3 - centerX);
		if (opaque)
		{
			poly->code &= (u8)~2;
		}
	}
	((POLY_FT4 *)nextPrim - 1)->tag = CtrGpu_PackOTTag(oldTag, 0x09000000);
	gGT->backBuffer->primMem.cursor = nextPrim;
}

void MM_TrackPreview_DrawWindow(const RECT *window, const struct NativeTrackMetadata *track, int reload)
{
	// The stored image keeps its proportions when scaled to the window height.
	const int height = window->h - 4;
	const int width = height * MM_TRACK_VIDEO_FRAME_WIDTH / MM_TRACK_VIDEO_FRAME_HEIGHT;
	const int centerX = window->x + window->w / 2;
	static int loaded;
	int srcX, srcY;
	bool visible = TrackPreviewImage_VramOrigin(&srcX, &srcY);
	if (visible && reload)
	{
		loaded = TrackPreviewImage_Load(track, srcX, srcY);
	}
	if (visible && loaded)
	{
		RECT target = {(s16)(centerX - width / 2), (s16)(window->y + (window->h - height) / 2), (s16)width, (s16)height};
		TrackPreviewImage_Draw(&target, srcX, srcY, centerX, true);
	}
	else
	{
		DecalFont_DrawLineOT((char *)LANG_GetString(LNG_EXPANDED_NO_PREVIEW), centerX, window->y + window->h / 2, FONT_SMALL,
		                     JUSTIFY_CENTER | WHITE, sdata->gGT->backBuffer->otMem.uiOT);
	}
	// Within one OT slot the first primitive added ends up in front, so the
	// black backing follows everything it must sit behind.
	RECT frame = *window;
	Widescreen_CompressRect(&frame);
	Color color = MM_CHARACTER_SELECT_OUTLINE_COLOR;
	MenuModelPreview_DrawFrame(&frame, &color);
	const Color black = MakeColor(0, 0, 0);
	CTR_Box_DrawSolidBox(&frame, &black, sdata->gGT->backBuffer->otMem.uiOT, &sdata->gGT->backBuffer->primMem);
}

#endif
