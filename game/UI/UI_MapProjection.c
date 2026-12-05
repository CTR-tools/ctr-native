/* Where world positions fall on a minimap, apart from any drawing. */
#include <custom-tracks/track_map_view.h>
#include <platform/custom-tracks/native_track_minimap.h>

enum UIMapProjectionConstants
{
	UI_MAP_ICON_Y_OFFSET = 0x10,
	UI_MAP_RIGHT_EDGE = 500,
	UI_CUSTOM_MAP_BOTTOM = 195,
	/* Where authored maps put their origin relative to the image. */
	UI_CUSTOM_MAP_ORIGIN_X = -4,
	UI_CUSTOM_MAP_ORIGIN_Y = UI_MAP_ICON_Y_OFFSET - 1,
};

void UI_Map_WorldOffset(const struct UIMap *map, int worldX, int worldY, int *addX, int *addY)
{
	// rendering mode (forward, sideways, etc)
	s16 mode = map->mode;
	int worldRangeX = map->worldEndX - map->worldStartX;
	int worldRangeY = map->worldEndY - map->worldStartY;

	if (mode == UI_MAP_MODE_0_DEGREES)
	{
		// 0 degrees
		*addX = (worldX * map->iconSizeX) / worldRangeX;
		*addY = (worldY * map->iconSizeY * 2) / worldRangeY;
	}

	else if (mode == UI_MAP_MODE_90_DEGREES)
	{
		// 90 degrees
		*addX = -(worldY * map->iconSizeX) / worldRangeY;
		*addY = (worldX * map->iconSizeY * 2) / worldRangeX;
	}

	else if (mode == UI_MAP_MODE_180_DEGREES)
	{
		// 180 degrees
		*addX = -(worldX * map->iconSizeX) / worldRangeX;
		*addY = -(worldY * map->iconSizeY * 2) / worldRangeY;
	}

	else
	{
		// 270 degrees
		*addX = (worldY * map->iconSizeX) / worldRangeY;
		*addY = -(worldX * map->iconSizeY * 2) / worldRangeX;
	}
}

/* Places the HUD projection over the image in the bottom right corner. */
void UI_CustomMap_Project(const struct NativeTrackMinimap *generated, struct UIMapSpawnMetadata *metadata)
{
	struct UIMap *map = &metadata->map;
	*map = (struct UIMap){.worldEndX = generated->worldEndX,
	                      .worldEndY = generated->worldEndY,
	                      .worldStartX = generated->worldStartX,
	                      .worldStartY = generated->worldStartY,
	                      .iconSizeX = (s16)generated->map.width,
	                      .iconSizeY = (s16)generated->map.topHeight,
	                      .mode = (s16)generated->mode};
	metadata->topHalfMode = 0;
	int startX, startY, endX, endY;
	UI_Map_WorldOffset(map, map->worldStartX, map->worldStartY, &startX, &startY);
	UI_Map_WorldOffset(map, map->worldEndX, map->worldEndY, &endX, &endY);
	int originX = UI_MAP_RIGHT_EDGE - generated->map.width - (startX < endX ? startX : endX);
	int originY = UI_CUSTOM_MAP_BOTTOM - generated->map.height - (startY < endY ? startY : endY);
	map->iconStartX = (s16)(originX + UI_CUSTOM_MAP_ORIGIN_X);
	map->iconStartY = (s16)(originY + UI_CUSTOM_MAP_ORIGIN_Y);
}
