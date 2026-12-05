#ifndef CTR_MM_TRACK_MAP_IMAGE_C
#define CTR_MM_TRACK_MAP_IMAGE_C

#include <custom-tracks/track_import_view.h>
#include <platform/custom-tracks/native_track_minimap.h>

// A custom track's minimap, held in its own texture and drawn like a retail one.
enum
{
	MM_TRACK_MAP_LAYER_COUNT = 6,
};

static struct NativeTrackMap s_trackMapImage;
static struct Icon s_trackMapIcons[2];
static u32 s_trackMapImageTexture;

// Uploads s_trackMapImage over whatever the texture held before.
static int TrackMapImage_Upload(void)
{
	s_trackMapImageTexture = NativeRenderer_UploadTrackMap(s_trackMapImage.pixels);
	memset(s_trackMapIcons, 0, sizeof(s_trackMapIcons));
	for (int i = 0; i < 2; i++)
	{
		struct TextureLayout *layout = &s_trackMapIcons[i].texLayout;
		layout->u1 = layout->u3 = (u8)s_trackMapImage.width;
		layout->v0 = layout->v1 = i == 0 ? 0 : (u8)s_trackMapImage.topHeight;
		layout->v2 = layout->v3 = (u8)(i == 0 ? s_trackMapImage.topHeight : s_trackMapImage.height);
		layout->tpage = 0x100;
	}
	return s_trackMapImageTexture != 0;
}

// The outline, shadow and picture layers of a menu minimap.
static void TrackMapImage_DrawLayers(struct Icon *top, struct Icon *bottom, int x, int y)
{
	struct GameTracker *gGT = sdata_static.gGT;
	for (int i = 0; i < MM_TRACK_MAP_LAYER_COUNT; i++)
	{
		struct TrackSelectMapOffset *offset = &MM_TRACK_DRAW_MAP_OFFSET[i];
		UI_Map_DrawMap(top, bottom, x + offset->offsetX, y + offset->offsetY,
		               &gGT->backBuffer->primMem, gGT->pushBuffer_UI.ptrOT, offset->type);
	}
}

static void TrackMapImage_Draw(int centerX, int centerY)
{
	struct GameTracker *gGT = sdata_static.gGT;
	struct PrimMem *memory = &gGT->backBuffer->primMem;
	size_t needed = 2 * sizeof(DR_PSYX_TEX) + MM_TRACK_MAP_LAYER_COUNT * 2 * sizeof(POLY_FT4);
	if ((uintptr_t)memory->cursor > (uintptr_t)memory->guardEnd ||
	    (uintptr_t)memory->guardEnd - (uintptr_t)memory->cursor < needed) { return; }
	/* OT insertion prepends: the reset is emitted after the map is drawn. */
	DR_PSYX_TEX *reset = memory->cursor;
	SetPsyXTexture(reset, 0, 0, 0);
	AddPrim(gGT->pushBuffer_UI.ptrOT, reset);
	memory->cursor = reset + 1;
	TrackMapImage_DrawLayers(&s_trackMapIcons[0], &s_trackMapIcons[1],
	                         centerX + (s_trackMapImage.width - Widescreen_FixedEdgeShift(s_trackMapImage.width)) / 2,
	                         centerY + s_trackMapImage.height / 2);
	DR_PSYX_TEX *bind = memory->cursor;
	SetPsyXTexture(bind, s_trackMapImageTexture, NATIVE_TRACK_MAP_TEXTURE_SIZE, NATIVE_TRACK_MAP_TEXTURE_SIZE);
	AddPrim(gGT->pushBuffer_UI.ptrOT, bind);
	memory->cursor = bind + 1;
}

static int s_trackMapWindowLoaded;

void MM_TrackMinimap_LoadWindow(const struct NativeTrackMetadata *track)
{
	s_trackMapWindowLoaded = NativeTrackMinimap_Load(track, track->minimap, &s_trackMapImage) && TrackMapImage_Upload();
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
