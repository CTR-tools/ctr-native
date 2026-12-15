#include <common.h>

char s_NO_EFFECT[0xc] = "NO_EFFECT";
char s_SLOWDOWN[0xc] = "SLOWDOWN";
char s_slowdirt[0xc] = "slowdirt";
char s_slowgrass[0xc] = "slowgrass";
char s_oceanasphalt[0x10] = "oceanasphalt";
char s_steamasphalt[0x10] = "steamasphalt";
char s_riverasphalt[0x10] = "riverasphalt";
char s_sideslip[0xc] = "sideslip";
char s_fastwater[0xc] = "fastwater";
char s_hardpack[0xc] = "hardpack";
char s_icy_road[0xc] = "icy road";

struct Scrub MetaDataScrub[7] = {
    // SOLID
    {s_SOILD, 0x3, 0xD00, 700},

    // RUBBER
    {s_RUBBER, 0x1, 0xD00, 0},

    // SANDBAG
    {s_SANDBAG, 0x3, 0xD00, 0x100},

    // SLOWDOWN
    {s_SLOWDOWN, 0xC, 0xF00, 0},

    // NO EFFECT
    {s_NO_EFFECT, 0xC, 0x3E800, 0},

    // ROAD
    {s_ROAD, 0xD, 0x3E800, 0},

    // NO SCRUB
    {s_NOSCRUB, 0x3, 0x3E800, 700},
};
struct Terrain MetaDataTerrain[0x15] = {
    // asphalt
    [TERRAIN_ASPHALT] = {s_asphalt, 64, 256, 256, 256, 256, 0, 0, 256, 256, 256, {0, 0, 0, 0}, 17, -1, {{0xffff, 0x0040, 0x0100, 0x0100}}, 0x0100, 0},

    // dirt
    [TERRAIN_DIRT] = {s_dirt,
	                  0,
	                  140,
	                  180,
	                  256,
	                  256,
	                  &emSet_DirtLR[0],
	                  &emSet_DirtLR[0],
	                  256,
	                  256,
	                  256,
	                  {4, 5, 4, 64},
	                  18,
	                  24,
	                  {{0xffff, 0x0000, 0x008c, 0x00b4}},
	                  0x0100,
	                  0},

    // grass
    [TERRAIN_GRASS] = {s_grass,
	                   0,
	                   140,
	                   180,
	                   256,
	                   256,
	                   &emSet_GrassL[0],
	                   &emSet_GrassR[0],
	                   256,
	                   256,
	                   256,
	                   {4, 4, 4, 56},
	                   18,
	                   24,
	                   {{0xffff, 0x0000, 0x008c, 0x00b4}},
	                   0x0100,
	                   0},

    // wood
    [TERRAIN_WOOD] = {s_wood, 33, 256, 256, 256, 256, 0, 0, 256, 256, 256, {0, 0, 4, 64}, 17, 21, {{0xffff, 0x0021, 0x0100, 0x0100}}, 0x0100, 0},

    // water
    [TERRAIN_WATER] = {s_water, 0, 180, 200, 256, 256, 0, 0, 256, 256, 256, {4, 3, 4, 56}, -1, 25, {{0xffff, 0x0000, 0x00b4, 0x00c8}}, 0x0100, 0},

    // stone
    [TERRAIN_STONE] = {s_stone, 64, 256, 256, 256, 256, 0, 0, 256, 256, 256, {0, 0, 0, 0}, 17, -1, {{0xffff, 0x0040, 0x0100, 0x0100}}, 0x0100, 0},

    // ice
    [TERRAIN_ICE] = {s_ice, 28, 256, 100, 0, 0, 0, 0, 32, 128, 32, {0, 0, 0, 0}, -1, 22, {{0xffff, 0x001c, 0x0100, 0x0064}}, 0x0020, 0},

    // track
    [TERRAIN_TRACK] = {s_track, 33, 140, 180, 256, 256, 0, 0, 256, 256, 256, {0, 0, 4, 64}, 17, 21, {{0xffff, 0x0021, 0x008c, 0x00b4}}, 0x0100, 0},

    // icy road
    [TERRAIN_ICY_ROAD] = {s_icy_road, 64, 256, 256, 256, 256, 0, 0, 128, 256, 256, {0, 0, 0, 0}, 19, -1, {{0xffff, 0x0040, 0x0100, 0x0100}}, 0x0080, 0},

    // snow
    [TERRAIN_SNOW] = {s_snow,
	                  0,
	                  140,
	                  180,
	                  256,
	                  256,
	                  &emSet_SnowLR[0],
	                  &emSet_SnowLR[0],
	                  128,
	                  256,
	                  256,
	                  {0, 0, 4, 56},
	                  19,
	                  23,
	                  {{0xffff, 0x0000, 0x008c, 0x00b4}},
	                  0x0080,
	                  0},

    // none
    [TERRAIN_NONE] = {s_none, 0, 256, 256, 0, 256, 0, 0, 256, 256, 256, {0, 0, 0, 0}, -1, -1, {{0xffff, 0x0000, 0x0100, 0x0100}}, 0x0100, 0},

    // hardpack
    [TERRAIN_HARDPACK] = {s_hardpack, 0, 256, 256, 256, 256, 0, 0, 256, 256, 256, {0, 0, 0, 0}, 18, -1, {{0xffff, 0x0000, 0x0100, 0x0100}}, 0x0100, 0},

    // metal
    [TERRAIN_METAL] = {s_metal, 64, 256, 256, 256, 256, 0, 0, 256, 256, 256, {4, 10, 0, 0}, 17, 26, {{0xffff, 0x0040, 0x0100, 0x0100}}, 0x0100, 0},

    // fastwater
    [TERRAIN_FASTWATER] = {s_fastwater, 0, 256, 256, 256, 256, 0, 0, 256, 256, 256, {4, 3, 4, 56}, -1, 25, {{0xffff, 0x0000, 0x0100, 0x0100}}, 0x0100, 0},

    // mud
    [TERRAIN_MUD] = {s_mud, 128, 140, 180, 256, 256, 0, 0, 512, 256, 256, {4, 5, 4, 64}, -1, 27, {{0xffff, 0x0080, 0x008c, 0x00b4}}, 0x0200, 0},

    // sideslip
    [TERRAIN_SIDESLIP] = {s_sideslip, 320, 256, 256, 256, 256, 0, 0, 256, 256, 256, {0, 0, 0, 0}, 17, -1, {{0xffff, 0x0140, 0x0100, 0x0100}}, 0x0100, 0},

    // riverasphalt
    [TERRAIN_RIVERASPHALT] = {s_riverasphalt, 64, 256, 256, 256, 256, 0, 0, 256, 256, 256, {0, 0, 0, 0}, 17, -1, {{0x0088, 0x0040, 0x0100, 0x0100}}, 0x0100, 0},

    // steamasphalt
    [TERRAIN_STEAMASPHALT] = {s_steamasphalt, 64, 256, 256, 256, 256, 0, 0, 256, 256, 256, {0, 0, 0, 0}, 17, -1, {{0x008b, 0x0040, 0x0100, 0x0100}}, 0x0100, 0},

    // oceanasphalt
    [TERRAIN_OCEANASPHALT] = {s_oceanasphalt, 64, 256, 256, 256, 256, 0, 0, 256, 256, 256, {0, 0, 0, 0}, 17, -1, {{0x0087, 0x0040, 0x0100, 0x0100}}, 0x0100, 0},

    // slowgrass
    [TERRAIN_SLOWGRASS] = {s_slowgrass,
	                       0,
	                       100,
	                       180,
	                       256,
	                       256,
	                       &emSet_GrassL[0],
	                       &emSet_GrassR[0],
	                       256,
	                       256,
	                       256,
	                       {4, 4, 4, 56},
	                       18,
	                       24,
	                       {{0xffff, 0x0000, 0x0064, 0x00b4}},
	                       0x0100,
	                       0},

    // slowdirt
    [TERRAIN_SLOWDIRT] = {s_slowdirt,
	                      0,
	                      100,
	                      180,
	                      256,
	                      256,
	                      &emSet_DirtLR[0],
	                      &emSet_DirtLR[0],
	                      256,
	                      256,
	                      256,
	                      {4, 5, 4, 64},
	                      18,
	                      24,
	                      {{0xffff, 0x0000, 0x0064, 0x00b4}},
	                      0x0100,
	                      0},
};


enum
{
	VEH_AFTER_COLL_SCRUB_COUNT = len(MetaDataScrub),
	VEH_AFTER_COLL_TERRAIN_COUNT = len(MetaDataTerrain),
};

CTR_STATIC_ASSERT(VEH_AFTER_COLL_TERRAIN_COUNT == TERRAIN_SLOWDIRT + 1);

struct Scrub *VehAfterColl_GetSurface(u32 scrubId)
{
	if (scrubId >= VEH_AFTER_COLL_SCRUB_COUNT)
	{
		scrubId = 0;
	}

	return &MetaDataScrub[scrubId];
}

struct Terrain *VehAfterColl_GetTerrain(u32 terrainType)
{
	// if terrain is valid, max 20
	if (terrainType >= VEH_AFTER_COLL_TERRAIN_COUNT)
	{
		terrainType = 0;
	}

	return &MetaDataTerrain[terrainType];
}
