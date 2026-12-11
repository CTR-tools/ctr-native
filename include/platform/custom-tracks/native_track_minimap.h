#ifndef CTR_NATIVE_TRACK_MINIMAP_H
#define CTR_NATIVE_TRACK_MINIMAP_H

#include <platform/custom-tracks/native_track_map.h>
#include <platform/custom-tracks/native_track_registry.h>
#include <stdbool.h>

enum NativeTrackMinimapStyle
{
	/* The surfaces that do not slow a kart, around the track's route. */
	NATIVE_TRACK_MINIMAP_DETAILED,
	/* The route alone. */
	NATIVE_TRACK_MINIMAP_SIMPLE,
	NATIVE_TRACK_MINIMAP_STYLES,
};

struct NativeTrackMinimap
{
	struct NativeTrackMap map;
	/* A quarter-turn mode of struct UIMap. */
	int mode;
	/* World X and Z covered by the whole image, before the rotation. */
	short worldStartX, worldStartY, worldEndX, worldEndY;
};

/* The generated images, kept in the track folder. */
#define NATIVE_TRACK_MINIMAP_FILE "minimap.bin"

typedef bool (*NativeTrackMinimapSlowTerrain)(unsigned int terrain);

/* Draws every style from a LEV file's geometry. */
bool NativeTrackMinimap_Generate(struct NativeTrackMinimap maps[NATIVE_TRACK_MINIMAP_STYLES], const void *lev, size_t size,
                                 NativeTrackMinimapSlowTerrain isSlow);
/* One file holds every style with its projection, so they cannot drift apart. */
bool NativeTrackMinimap_Save(const char *path, const struct NativeTrackMinimap maps[NATIVE_TRACK_MINIMAP_STYLES]);
bool NativeTrackMinimap_Read(const char *path, enum NativeTrackMinimapStyle style, struct NativeTrackMinimap *map);

/* Draws every style from the track's files and saves them in its folder. */
bool NativeTrackMinimap_GenerateTrack(const struct NativeTrackMetadata *track, NativeTrackMinimapSlowTerrain isSlow);
/* Gives a newly imported track its images, and shows one if it has no map of its
   own. Returns true when something changed. */
bool NativeTrackMinimap_Prepare(const struct NativeTrackMetadata *track, NativeTrackMinimapSlowTerrain isSlow);
/* A generated choice with its projection. False for the track's own map. */
bool NativeTrackMinimap_LoadGenerated(const struct NativeTrackMetadata *track, enum NativeTrackMapChoice choice,
                                      struct NativeTrackMinimap *map);
/* The image of one choice. False when the track has none. */
bool NativeTrackMinimap_Load(const struct NativeTrackMetadata *track, enum NativeTrackMapChoice choice, struct NativeTrackMap *map);
/* The chosen image, or the track's own when that one is missing. */
bool NativeTrackMinimap_LoadChosen(const struct NativeTrackMetadata *track, struct NativeTrackMap *map);

#endif
