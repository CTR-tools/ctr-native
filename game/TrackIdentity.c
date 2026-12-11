#include <common.h>
#include <track_identity.h>
#include <platform/custom-tracks/native_track_registry.h>

#include <string.h>

// Retail race tracks and battle arenas, by level ID.
static const char *const s_trackIdentityRetailSlugs[] = {
    [DINGO_CANYON] = "dingo-canyon",     [DRAGON_MINES] = "dragon-mines",     [BLIZZARD_BLUFF] = "blizzard-bluff",
    [CRASH_COVE] = "crash-cove",         [TIGER_TEMPLE] = "tiger-temple",     [PAPU_PYRAMID] = "papu-pyramid",
    [ROO_TUBES] = "roo-tubes",           [HOT_AIR_SKYWAY] = "hot-air-skyway", [SEWER_SPEEDWAY] = "sewer-speedway",
    [MYSTERY_CAVES] = "mystery-caves",   [CORTEX_CASTLE] = "cortex-castle",   [N_GIN_LABS] = "n-gin-labs",
    [POLAR_PASS] = "polar-pass",         [OXIDE_STATION] = "oxide-station",   [COCO_PARK] = "coco-park",
    [TINY_ARENA] = "tiny-arena",         [SLIDE_COLISEUM] = "slide-coliseum", [TURBO_TRACK] = "turbo-track",
    [NITRO_COURT] = "nitro-court",       [RAMPAGE_RUINS] = "rampage-ruins",   [PARKING_LOT] = "parking-lot",
    [SKULL_ROCK] = "skull-rock",         [THE_NORTH_BOWL] = "the-north-bowl", [ROCKY_ROAD] = "rocky-road",
    [LAB_BASEMENT] = "lab-basement",
};

enum
{
	TRACK_IDENTITY_RETAIL_COUNT = sizeof(s_trackIdentityRetailSlugs) / sizeof(s_trackIdentityRetailSlugs[0]),
};

// The name after the prefix, or NULL when the identity has another one or nothing after it.
static const char *TrackIdentity_Name(const char *identity, const char *prefix)
{
	size_t length = strlen(prefix);
	return strncmp(identity, prefix, length) == 0 && identity[length] != '\0' ? identity + length : NULL;
}

bool TrackIdentity_Resolve(const char *identity, const struct NativeTrackRegistry *registry, int *levelID)
{
	if (identity == NULL)
	{
		return false;
	}
	const char *name = TrackIdentity_Name(identity, TRACK_IDENTITY_RETAIL_PREFIX);
	for (int level = 0; name != NULL && level < TRACK_IDENTITY_RETAIL_COUNT; level++)
	{
		if (strcmp(name, s_trackIdentityRetailSlugs[level]) == 0)
		{
			if (levelID != NULL)
			{
				*levelID = level;
			}
			return true;
		}
	}
	name = TrackIdentity_Name(identity, TRACK_IDENTITY_CUSTOM_PREFIX);
	return name != NULL && NativeTrackRegistry_Find(registry, name, levelID) != 0;
}

bool TrackIdentity_Of(int levelID, const struct NativeTrackRegistry *registry, const char **prefix, const char **name)
{
	if (levelID >= 0 && levelID < TRACK_IDENTITY_RETAIL_COUNT)
	{
		*prefix = TRACK_IDENTITY_RETAIL_PREFIX;
		*name = s_trackIdentityRetailSlugs[levelID];
		return true;
	}
	const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(registry, levelID);
	if (track == NULL)
	{
		return false;
	}
	*prefix = TRACK_IDENTITY_CUSTOM_PREFIX;
	*name = track->identity;
	return true;
}
