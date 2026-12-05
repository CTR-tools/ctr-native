#ifndef CTR_TRACK_MAP_VIEW_H
#define CTR_TRACK_MAP_VIEW_H

#include <common.h>
#include <platform/custom-tracks/native_track_minimap.h>

/* A custom track's minimap in the shared host texture, drawn like a retail one. */
struct TrackMapImage
{
	struct NativeTrackMap map;
	struct Icon icons[2];
	u32 texture;
	/* Which upload the texture held when this image was written to it. */
	u32 upload;
};

bool TrackMapImage_Upload(struct TrackMapImage *image);
/* False once another image has taken the texture. */
bool TrackMapImage_IsCurrent(const struct TrackMapImage *image);
/* Surround the map's polygons: BeginDraw, draw image->icons, EndDraw. */
bool TrackMapImage_BeginDraw(int polygons);
void TrackMapImage_EndDraw(const struct TrackMapImage *image);

/* Prepares the chosen generated map of the level being loaded, if any. */
void UI_CustomMap_Load(int levelID);
/* The prepared image, or NULL when the level draws its own map. */
const struct TrackMapImage *UI_CustomMap_Image(void);
/* The metadata the HUD projects with: the generated one, else the level's. */
struct UIMapSpawnMetadata *UI_Map_Metadata(void);
/* The HUD projection over a generated image in the bottom right corner. */
void UI_CustomMap_Project(const struct NativeTrackMinimap *generated, struct UIMapSpawnMetadata *metadata);
/* Screen offset of a world position from the map's origin. */
void UI_Map_WorldOffset(const struct UIMap *map, int worldX, int worldY, int *addX, int *addY);

#endif
