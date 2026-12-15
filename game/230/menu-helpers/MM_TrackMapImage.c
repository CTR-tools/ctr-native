#ifndef CTR_MM_TRACK_MAP_IMAGE_C
#define CTR_MM_TRACK_MAP_IMAGE_C

#include "../../RenderBucket/ScreenElements.h"
#include <custom-tracks/track_import_view.h>
#include <custom-tracks/track_map_view.h>
#include <platform/custom-tracks/native_track_minimap.h>

// A custom track's minimap as the menus show it.
enum
{
	MM_TRACK_MAP_LAYER_COUNT = 6,
};

static struct TrackMapImage s_trackMapImage;

// The outline, shadow and picture layers of a menu minimap.
static void TrackMapImage_DrawLayers(struct Icon *top, struct Icon *bottom, int x, int y)
{
	struct GameTracker *gGT = sdata_static.gGT;
	uint64_t parent = screenElements.scope;
	for (int i = 0; i < MM_TRACK_MAP_LAYER_COUNT; i++)
	{
		struct TrackSelectMapOffset *offset = &MM_TRACK_DRAW_MAP_OFFSET[i];
		screenElements.scope = ScreenKey(parent, (uintptr_t)offset);
		UI_Map_DrawMap(top, bottom, x + offset->offsetX, y + offset->offsetY,
		               &gGT->backBuffer->primMem, gGT->pushBuffer_UI.ptrOT, offset->type);
	}
	screenElements.scope = parent;
}

static void TrackMapImage_Draw(int centerX, int centerY)
{
	if (!TrackMapImage_BeginDraw(MM_TRACK_MAP_LAYER_COUNT * 2)) { return; }
	const int width = s_trackMapImage.map.width;
	TrackMapImage_DrawLayers(&s_trackMapImage.icons[0], &s_trackMapImage.icons[1],
	                         centerX + (width - Widescreen_FixedEdgeShift(width)) / 2, centerY + s_trackMapImage.map.height / 2);
	TrackMapImage_EndDraw(&s_trackMapImage);
}

static int s_trackMapWindowLoaded;

void MM_TrackMinimap_LoadWindow(const struct NativeTrackMetadata *track)
{
	s_trackMapWindowLoaded = NativeTrackMinimap_Load(track, track->minimap, &s_trackMapImage.map) && TrackMapImage_Upload(&s_trackMapImage);
}

void MM_TrackMinimap_DrawWindow(const RECT *window)
{
	const int centerX = window->x + window->w / 2;
	if (s_trackMapWindowLoaded)
	{
		TrackMapImage_Draw(centerX, window->y + window->h / 2);
	}
	else
	{
		DecalFont_DrawLineOT((char *)LANG_GetString(LNG_EXPANDED_TRACKS_MINIMAP_MISSING), centerX, window->y + window->h / 2, FONT_SMALL,
		                     JUSTIFY_CENTER | WHITE, sdata->gGT->backBuffer->otMem.uiOT);
	}
}

#endif
