#include "../../RenderBucket/ScreenImage.h"
#include "../../RenderBucket/ScreenElements.h"
#ifndef CTR_MM_TRACK_PREVIEW_IMAGE_C
#define CTR_MM_TRACK_PREVIEW_IMAGE_C

#include <common.h>
#include <widescreen.h>
#include <custom-tracks/track_import_view.h>
#include "MM_ModelPreview.c"
#include <platform/custom-tracks/native_track_preview.h>

// Custom track previews take the size of the track video box, so track select
// and content management share one size and one way of drawing them.
enum
{
	MM_TRACK_VIDEO_FRAME_SRC_OFFSET_X = 3,
	MM_TRACK_VIDEO_FRAME_SRC_OFFSET_Y = 2,
	MM_TRACK_VIDEO_FRAME_WIDTH = 0xaa,
	MM_TRACK_VIDEO_FRAME_HEIGHT = 0x47,
	MM_TRACK_PREVIEW_ORIGINAL_ASPECT_FACTOR = 1000,
	// Texture coordinates are bytes, spread over the whole texture.
	MM_TRACK_PREVIEW_UV_MAX = 255,
	MM_TRACK_PREVIEW_UV_SIZE = 256,
	MM_TRACK_PREVIEW_NEUTRAL_COLOR = 0x80,
	MM_TRACK_PREVIEW_TPAGE = 0x100,
};

static int TrackPreviewImage_Load(const struct NativeTrackMetadata *track, struct NativeTrackPreviewImage *image)
{
	return NativeTrackPreview_Load(track, MM_TRACK_VIDEO_FRAME_WIDTH, MM_TRACK_VIDEO_FRAME_HEIGHT, MM_TRACK_PREVIEW_ORIGINAL_ASPECT_FACTOR,
	                               image);
}

// Draws the loaded image over its black bars, squeezed around centerX in widescreen.
static void TrackPreviewImage_DrawCustom(const RECT *target, const struct NativeTrackPreviewImage *image, int centerX)
{
	struct GameTracker *gGT = sdata_static.gGT;
	struct PrimMem *memory = &gGT->backBuffer->primMem;
	u32 *ot = gGT->pushBuffer_UI.ptrOT;
	size_t needed = 2 * sizeof(DR_PSYX_TEX) + sizeof(POLY_FT4);
	if ((uintptr_t)memory->cursor > (uintptr_t)memory->guardEnd || (uintptr_t)memory->guardEnd - (uintptr_t)memory->cursor < needed) { return; }

	// OT insertion prepends: bind, draw, then reset when the chain is rendered.
	DR_PSYX_TEX *reset = memory->cursor;
	SetPsyXTexture(reset, 0, 0, 0);
	AddPrim(ot, reset);
	memory->cursor = reset + 1;

	int left = target->x + image->x * target->w / MM_TRACK_VIDEO_FRAME_WIDTH;
	int right = left + image->width * target->w / MM_TRACK_VIDEO_FRAME_WIDTH;
	int top = target->y + image->y * target->h / MM_TRACK_VIDEO_FRAME_HEIGHT;
	int bottom = top + image->height * target->h / MM_TRACK_VIDEO_FRAME_HEIGHT;
	left = centerX + Widescreen_ScaleWidth(left - centerX);
	right = centerX + Widescreen_ScaleWidth(right - centerX);
	POLY_FT4 *poly = memory->cursor;
	if (g_config.renderer == RENDERER_NATIVE)
	{
		ScreenImage_Rect((void *)poly, (Point){left, top}, (Point){right, bottom}, MM_TRACK_PREVIEW_TPAGE, false,
		                 MM_TRACK_PREVIEW_NEUTRAL_COLOR * 0x010101u, 0, 0, MM_TRACK_PREVIEW_UV_MAX, MM_TRACK_PREVIEW_UV_MAX);
	}
	else
	{
		setPolyFT4(poly);
		setRGB0(poly, MM_TRACK_PREVIEW_NEUTRAL_COLOR, MM_TRACK_PREVIEW_NEUTRAL_COLOR, MM_TRACK_PREVIEW_NEUTRAL_COLOR);
		setXY4(poly, left, top, right, top, left, bottom, right, bottom);
		setUV4(poly, 0, 0, MM_TRACK_PREVIEW_UV_MAX, 0, 0, MM_TRACK_PREVIEW_UV_MAX, MM_TRACK_PREVIEW_UV_MAX, MM_TRACK_PREVIEW_UV_MAX);
		poly->tpage = MM_TRACK_PREVIEW_TPAGE;
		poly->clut = 0;
	}
	AddPrim(ot, poly);
	ScreenElement(memory, poly, NULL, SCREEN_PREVIEW, image->texture);
	memory->cursor = poly + 1;

	DR_PSYX_TEX *bind = memory->cursor;
	SetPsyXTexture(bind, image->texture, MM_TRACK_PREVIEW_UV_SIZE, MM_TRACK_PREVIEW_UV_SIZE);
	AddPrim(ot, bind);
	memory->cursor = bind + 1;

	RECT bars = *target;
	bars.x = (s16)(centerX + Widescreen_ScaleWidth(target->x - centerX));
	bars.w = (s16)Widescreen_ScaleWidth(target->w);
	const Color black = MakeColor(0, 0, 0);
	CTR_Box_DrawSolidBox(&bars, &black, ot, memory);
}

// The retail track video, decoded into VRAM.
static void TrackPreviewImage_Draw(const RECT *target, int srcX, int srcY, int centerX)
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
		ScreenElement(&gGT->backBuffer->primMem, poly, NULL, SCREEN_PREVIEW, poly - (POLY_FT4 *)prim);
		if (g_config.renderer == RENDERER_NATIVE)
		{
			struct NativeScreenFlat *flat = (void *)poly;
			for (int i = 0; i < 4; i++)
			{
				Point *corner = &flat->image.points[i];
				corner->x = centerX + Widescreen_ScaleWidth(corner->x - centerX);
			}
			continue;
		}
		poly->x0 = centerX + Widescreen_ScaleWidth(poly->x0 - centerX);
		poly->x1 = centerX + Widescreen_ScaleWidth(poly->x1 - centerX);
		poly->x2 = centerX + Widescreen_ScaleWidth(poly->x2 - centerX);
		poly->x3 = centerX + Widescreen_ScaleWidth(poly->x3 - centerX);
	}
	((POLY_FT4 *)nextPrim - 1)->tag = CtrGpu_PackOTTag(oldTag, 0x09000000);
	gGT->backBuffer->primMem.cursor = nextPrim;
}

static struct NativeTrackPreviewImage s_windowPreview;
static int s_windowPreviewLoaded;

void MM_TrackPreview_LoadWindow(const struct NativeTrackMetadata *track)
{
	s_windowPreviewLoaded = TrackPreviewImage_Load(track, &s_windowPreview);
}

void MM_TrackPreview_DrawWindow(const RECT *window)
{
	// The stored image keeps its proportions when scaled to the window height.
	const int height = window->h - 4;
	const int width = height * MM_TRACK_VIDEO_FRAME_WIDTH / MM_TRACK_VIDEO_FRAME_HEIGHT;
	const int centerX = window->x + window->w / 2;
	if (s_windowPreviewLoaded)
	{
		RECT target = {(s16)(centerX - width / 2), (s16)(window->y + (window->h - height) / 2), (s16)width, (s16)height};
		TrackPreviewImage_DrawCustom(&target, &s_windowPreview, centerX);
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
