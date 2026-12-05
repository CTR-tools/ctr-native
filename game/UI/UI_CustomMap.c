#include <custom-tracks/track_map_view.h>
#include <platform/custom-tracks/native_track_library.h>
#include <platform/custom-tracks/native_track_minimap.h>
#include <platform/native_renderer.h>

enum
{
	UI_CUSTOM_MAP_TPAGE = 0x100,
	UI_CUSTOM_MAP_BOTTOM = 195,
	/* Where authored maps put their origin relative to the image. */
	UI_CUSTOM_MAP_ORIGIN_X = -4,
	UI_CUSTOM_MAP_ORIGIN_Y = UI_MAP_ICON_Y_OFFSET - 1,
};

static u32 s_trackMapUploads;
static struct TrackMapImage s_raceMapImage;
static struct UIMapSpawnMetadata s_raceMapMetadata;
static bool s_raceMapActive;

bool TrackMapImage_Upload(struct TrackMapImage *image)
{
	image->texture = NativeRenderer_UploadTrackMap(image->map.pixels);
	image->upload = ++s_trackMapUploads;
	memset(image->icons, 0, sizeof(image->icons));
	for (int i = 0; i < 2; i++)
	{
		struct TextureLayout *layout = &image->icons[i].texLayout;
		layout->u1 = layout->u3 = (u8)image->map.width;
		layout->v0 = layout->v1 = i == 0 ? 0 : (u8)image->map.topHeight;
		layout->v2 = layout->v3 = (u8)(i == 0 ? image->map.topHeight : image->map.height);
		layout->tpage = UI_CUSTOM_MAP_TPAGE;
	}
	return image->texture != 0;
}

bool TrackMapImage_IsCurrent(const struct TrackMapImage *image)
{
	return image->upload == s_trackMapUploads;
}

bool TrackMapImage_BeginDraw(int polygons)
{
	struct GameTracker *gGT = sdata->gGT;
	struct PrimMem *memory = &gGT->backBuffer->primMem;
	size_t needed = 2 * sizeof(DR_PSYX_TEX) + polygons * sizeof(POLY_FT4);
	if ((uintptr_t)memory->cursor > (uintptr_t)memory->guardEnd || (uintptr_t)memory->guardEnd - (uintptr_t)memory->cursor < needed)
	{
		return false;
	}
	/* OT insertion prepends: the reset is emitted after the map is drawn. */
	DR_PSYX_TEX *reset = memory->cursor;
	SetPsyXTexture(reset, 0, 0, 0);
	AddPrim(gGT->pushBuffer_UI.ptrOT, reset);
	memory->cursor = reset + 1;
	return true;
}

void TrackMapImage_EndDraw(const struct TrackMapImage *image)
{
	struct GameTracker *gGT = sdata->gGT;
	struct PrimMem *memory = &gGT->backBuffer->primMem;
	DR_PSYX_TEX *bind = memory->cursor;
	SetPsyXTexture(bind, image->texture, NATIVE_TRACK_MAP_TEXTURE_SIZE, NATIVE_TRACK_MAP_TEXTURE_SIZE);
	AddPrim(gGT->pushBuffer_UI.ptrOT, bind);
	memory->cursor = bind + 1;
}

/* Places the HUD projection over the image in the bottom right corner. */
static void UI_CustomMap_Project(const struct NativeTrackMinimap *generated)
{
	struct UIMap *map = &s_raceMapMetadata.map;
	*map = (struct UIMap){.worldEndX = generated->worldEndX,
	                      .worldEndY = generated->worldEndY,
	                      .worldStartX = generated->worldStartX,
	                      .worldStartY = generated->worldStartY,
	                      .iconSizeX = (s16)generated->map.width,
	                      .iconSizeY = (s16)generated->map.topHeight,
	                      .mode = (s16)generated->mode};
	s_raceMapMetadata.topHalfMode = 0;
	int startX, startY, endX, endY;
	UI_Map_WorldOffset(map, map->worldStartX, map->worldStartY, &startX, &startY);
	UI_Map_WorldOffset(map, map->worldEndX, map->worldEndY, &endX, &endY);
	int originX = UI_MAP_RIGHT_EDGE - generated->map.width - (startX < endX ? startX : endX);
	int originY = UI_CUSTOM_MAP_BOTTOM - generated->map.height - (startY < endY ? startY : endY);
	map->iconStartX = (s16)(originX + UI_CUSTOM_MAP_ORIGIN_X);
	map->iconStartY = (s16)(originY + UI_CUSTOM_MAP_ORIGIN_Y);
}

void UI_CustomMap_Load(int levelID)
{
	s_raceMapActive = false;
	const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(NativeTrackLibrary_Current(), levelID);
	if (track == NULL || track->minimap == NATIVE_TRACK_MAP_ORIGINAL)
	{
		return;
	}
	static struct NativeTrackMinimap generated;
	if (!NativeTrackMinimap_LoadGenerated(track, track->minimap, &generated) || generated.worldEndX <= generated.worldStartX ||
	    generated.worldEndY <= generated.worldStartY)
	{
		return;
	}
	s_raceMapImage.map = generated.map;
	UI_CustomMap_Project(&generated);
	s_raceMapActive = TrackMapImage_Upload(&s_raceMapImage);
}

const struct TrackMapImage *UI_CustomMap_Image(void)
{
	return s_raceMapActive ? &s_raceMapImage : NULL;
}

struct UIMapSpawnMetadata *UI_Map_Metadata(void)
{
	if (s_raceMapActive)
	{
		return &s_raceMapMetadata;
	}
	const struct Level *level = sdata->gGT->level1;
	if (level->ptrSpawnType1 == NULL || level->ptrSpawnType1->count == 0)
	{
		return NULL;
	}
	void **pointers = ST1_GETPOINTERS(level->ptrSpawnType1);
	return pointers[ST1_MAP];
}
