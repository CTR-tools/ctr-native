#include <common.h>

char s_NO_EFFECT[0xc] CTR_PSX_MATCH_SECTION(".rdata.surface_names") = "NO_EFFECT";
char s_SLOWDOWN[0xc] CTR_PSX_MATCH_SECTION(".rdata.surface_names") = "SLOWDOWN";
char s_slowdirt[0xc] CTR_PSX_MATCH_SECTION(".rdata.surface_names") = "slowdirt";
char s_slowgrass[0xc] CTR_PSX_MATCH_SECTION(".rdata.surface_names") = "slowgrass";
char s_oceanasphalt[0x10] CTR_PSX_MATCH_SECTION(".rdata.surface_names") = "oceanasphalt";
char s_steamasphalt[0x10] CTR_PSX_MATCH_SECTION(".rdata.surface_names") = "steamasphalt";
char s_riverasphalt[0x10] CTR_PSX_MATCH_SECTION(".rdata.surface_names") = "riverasphalt";
char s_sideslip[0xc] CTR_PSX_MATCH_SECTION(".rdata.surface_names") = "sideslip";
char s_fastwater[0xc] CTR_PSX_MATCH_SECTION(".rdata.surface_names") = "fastwater";
char s_hardpack[0xc] CTR_PSX_MATCH_SECTION(".rdata.surface_names") = "hardpack";
char s_icy_road[0xc] CTR_PSX_MATCH_SECTION(".rdata.surface_names") = "icy road";

enum
{
	VEH_AFTER_COLL_SCRUB_COUNT = len(data.MetaDataScrub),
	VEH_AFTER_COLL_TERRAIN_COUNT = len(data.MetaDataTerrain),
};

CTR_STATIC_ASSERT(VEH_AFTER_COLL_TERRAIN_COUNT == TERRAIN_SLOWDIRT + 1);

struct Scrub *VehAfterColl_GetSurface(u32 scrubId)
{
	if (scrubId >= VEH_AFTER_COLL_SCRUB_COUNT)
	{
		scrubId = 0;
	}

	return &data.MetaDataScrub[scrubId];
}

struct Terrain *VehAfterColl_GetTerrain(u32 terrainType)
{
	// if terrain is valid, max 20
	if (terrainType >= VEH_AFTER_COLL_TERRAIN_COUNT)
	{
		terrainType = 0;
	}

	return &data.MetaDataTerrain[terrainType];
}
