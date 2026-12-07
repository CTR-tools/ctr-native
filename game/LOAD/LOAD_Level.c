#include <common.h>

char s_screen18[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_screen18") = "screen18";
char s_credit20[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_credit20") = "credit20";
char s_credit19[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_credit19") = "credit19";
char s_credit18[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_credit18") = "credit18";
char s_credit17[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_credit17") = "credit17";
char s_credit16[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_credit16") = "credit16";
char s_credit15[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_credit15") = "credit15";
char s_credit14[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_credit14") = "credit14";
char s_credit13[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_credit13") = "credit13";
char s_credit12[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_credit12") = "credit12";
char s_credit11[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_credit11") = "credit11";
char s_credit10[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_credit10") = "credit10";
char s_screen15[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_screen15") = "screen15";
char s_asphalt2[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_asphalt2") = "asphalt2";
char s_asphalt1[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_asphalt1") = "asphalt1";

u8 characterIDs_2P_AIs[LOAD_2P_AI_SET_COUNT][LOAD_2P_AI_SET_RACER_COUNT] CTR_PSX_MATCH_SECTION(".data.characterIDs_2P_AIs") = {
    // polar, ngin, tiny, coco
    {6, 4, 2, 3},

    // crash, polar, coco, dingo
    {0, 6, 3, 5},

    // crash, polar, cortex, tiny
    {0, 6, 1, 2},

    // crash, polar, ngin, pura
    {0, 6, 4, 7},

    // cortex, tiny, coco, dingo
    {1, 2, 3, 5},

    // ngin, pura, coco, dingo
    {4, 7, 3, 5},

    // ngin, pura cortex, coco
    {4, 7, 1, 2},
};
struct MetaDataLEV metaDataLEV[0x41] CTR_PSX_MATCH_SECTION(".data.metaDataLEV") = {
    [DINGO_CANYON] = {.hubID = 2,
	                  .name_Debug = s_proto8,
	                  .name_LNG = 110,
	                  .timeTrial = 110400,
	                  .numTrophiesToOpen = 7,
	                  .ctrTokenGroupID = 3,
	                  .characterID_Boss = -1,
	                  .characterID_Champion = DINGODILE},
    [DRAGON_MINES] = {.hubID = 3,
	                  .name_Debug = s_proto9,
	                  .name_LNG = 111,
	                  .timeTrial = 110400,
	                  .numTrophiesToOpen = 9,
	                  .ctrTokenGroupID = 2,
	                  .characterID_Boss = KOMODO_JOE,
	                  .characterID_Champion = KOMODO_JOE},
    [BLIZZARD_BLUFF] = {.hubID = 3,
	                    .name_Debug = s_desert2,
	                    .name_LNG = 112,
	                    .timeTrial = 106560,
	                    .numTrophiesToOpen = 8,
	                    .ctrTokenGroupID = 0,
	                    .characterID_Boss = -1,
	                    .characterID_Champion = PENTA_PENGUIN},
    [CRASH_COVE] = {.hubID = 1,
	                .name_Debug = s_island1,
	                .name_LNG = 113,
	                .timeTrial = 103680,
	                .numTrophiesToOpen = 0,
	                .ctrTokenGroupID = 0,
	                .characterID_Boss = -1,
	                .characterID_Champion = CRASH_BANDICOOT},
    [TIGER_TEMPLE] = {.hubID = 2,
	                  .name_Debug = s_temple1,
	                  .name_LNG = 114,
	                  .timeTrial = 130560,
	                  .numTrophiesToOpen = 4,
	                  .ctrTokenGroupID = 2,
	                  .characterID_Boss = -1,
	                  .characterID_Champion = PURA},
    [PAPU_PYRAMID] = {.hubID = 2,
	                  .name_Debug = s_temple2,
	                  .name_LNG = 115,
	                  .timeTrial = 127680,
	                  .numTrophiesToOpen = 6,
	                  .ctrTokenGroupID = 0,
	                  .characterID_Boss = PAPU_PAPU,
	                  .characterID_Champion = PAPU_PAPU},
    [ROO_TUBES] = {.hubID = 1,
	               .name_Debug = s_tube1,
	               .name_LNG = 116,
	               .timeTrial = 105600,
	               .numTrophiesToOpen = 0,
	               .ctrTokenGroupID = 1,
	               .characterID_Boss = RIPPER_ROO,
	               .characterID_Champion = RIPPER_ROO},
    [HOT_AIR_SKYWAY] = {.hubID = 4,
	                    .name_Debug = s_blimp1,
	                    .name_LNG = 117,
	                    .timeTrial = 208320,
	                    .numTrophiesToOpen = 14,
	                    .ctrTokenGroupID = 3,
	                    .characterID_Boss = PINSTRIPE,
	                    .characterID_Champion = PINSTRIPE},
    [SEWER_SPEEDWAY] = {.hubID = 1,
	                    .name_Debug = s_sewer1,
	                    .name_LNG = 118,
	                    .timeTrial = 138240,
	                    .numTrophiesToOpen = 3,
	                    .ctrTokenGroupID = 2,
	                    .characterID_Boss = -1,
	                    .characterID_Champion = N_TROPY},
    [MYSTERY_CAVES] = {.hubID = 1,
	                   .name_Debug = s_cave1,
	                   .name_LNG = 119,
	                   .timeTrial = 145920,
	                   .numTrophiesToOpen = 1,
	                   .ctrTokenGroupID = 0,
	                   .characterID_Boss = -1,
	                   .characterID_Champion = FAKE_CRASH},
    [CORTEX_CASTLE] = {.hubID = 4,
	                   .name_Debug = s_castle1,
	                   .name_LNG = 120,
	                   .timeTrial = 157440,
	                   .numTrophiesToOpen = 12,
	                   .ctrTokenGroupID = 1,
	                   .characterID_Boss = -1,
	                   .characterID_Champion = NEO_CORTEX},
    [N_GIN_LABS] = {.hubID = 4,
	                .name_Debug = s_labs1,
	                .name_LNG = 121,
	                .timeTrial = 177600,
	                .numTrophiesToOpen = 12,
	                .ctrTokenGroupID = 2,
	                .characterID_Boss = -1,
	                .characterID_Champion = N_GIN},
    [POLAR_PASS] = {.hubID = 3,
	                .name_Debug = s_ice1,
	                .name_LNG = 122,
	                .timeTrial = 188160,
	                .numTrophiesToOpen = 10,
	                .ctrTokenGroupID = 1,
	                .characterID_Boss = -1,
	                .characterID_Champion = POLAR},
    [OXIDE_STATION] = {.hubID = 4,
	                   .name_Debug = s_space,
	                   .name_LNG = 123,
	                   .timeTrial = 204480,
	                   .numTrophiesToOpen = 15,
	                   .ctrTokenGroupID = 3,
	                   .characterID_Boss = NITROS_OXIDE,
	                   .characterID_Champion = NITROS_OXIDE},
    [COCO_PARK] = {.hubID = 2,
	               .name_Debug = s_asphalt1,
	               .name_LNG = 124,
	               .timeTrial = 103680,
	               .numTrophiesToOpen = 4,
	               .ctrTokenGroupID = 1,
	               .characterID_Boss = -1,
	               .characterID_Champion = COCO_BANDICOOT},
    [TINY_ARENA] = {.hubID = 3,
	                .name_Debug = s_asphalt2,
	                .name_LNG = 125,
	                .timeTrial = 232320,
	                .numTrophiesToOpen = 11,
	                .ctrTokenGroupID = 3,
	                .characterID_Boss = -1,
	                .characterID_Champion = TINY_TIGER},
    [SLIDE_COLISEUM] = {.hubID = 0,
	                    .name_Debug = s_secret1,
	                    .name_LNG = 126,
	                    .timeTrial = 138240,
	                    .numTrophiesToOpen = 10,
	                    .ctrTokenGroupID = 0,
	                    .characterID_Boss = -1,
	                    .characterID_Champion = CRASH_BANDICOOT},
    [TURBO_TRACK] = {.hubID = 0,
	                 .name_Debug = s_secret2,
	                 .name_LNG = 127,
	                 .timeTrial = 144000,
	                 .numTrophiesToOpen = 15,
	                 .ctrTokenGroupID = 0,
	                 .characterID_Boss = -1,
	                 .characterID_Champion = CRASH_BANDICOOT},
    [NITRO_COURT] = {.hubID = 4,
	                 .name_Debug = s_battle1,
	                 .name_LNG = 98,
	                 .timeTrial = 172800,
	                 .numTrophiesToOpen = 4,
	                 .ctrTokenGroupID = 4,
	                 .characterID_Boss = -1,
	                 .characterID_Champion = -1},
    [RAMPAGE_RUINS] = {.hubID = 2,
	                   .name_Debug = s_battle2,
	                   .name_LNG = 99,
	                   .timeTrial = 172800,
	                   .numTrophiesToOpen = 2,
	                   .ctrTokenGroupID = 4,
	                   .characterID_Boss = -1,
	                   .characterID_Champion = -1},
    [PARKING_LOT] = {.hubID = -1,
	                 .name_Debug = s_battle3,
	                 .name_LNG = 100,
	                 .timeTrial = 172800,
	                 .numTrophiesToOpen = 0,
	                 .ctrTokenGroupID = 4,
	                 .characterID_Boss = -1,
	                 .characterID_Champion = -1},
    [SKULL_ROCK] = {.hubID = 1,
	                .name_Debug = s_battle4,
	                .name_LNG = 101,
	                .timeTrial = 172800,
	                .numTrophiesToOpen = 1,
	                .ctrTokenGroupID = 4,
	                .characterID_Boss = -1,
	                .characterID_Champion = -1},
    [THE_NORTH_BOWL] = {.hubID = -1,
	                    .name_Debug = s_battle5,
	                    .name_LNG = 102,
	                    .timeTrial = 172800,
	                    .numTrophiesToOpen = 0,
	                    .ctrTokenGroupID = 4,
	                    .characterID_Boss = -1,
	                    .characterID_Champion = -1},
    [ROCKY_ROAD] = {.hubID = 3,
	                .name_Debug = s_battle6,
	                .name_LNG = 103,
	                .timeTrial = 172800,
	                .numTrophiesToOpen = 3,
	                .ctrTokenGroupID = 4,
	                .characterID_Boss = -1,
	                .characterID_Champion = -1},
    [LAB_BASEMENT] = {.hubID = -1,
	                  .name_Debug = s_battle7,
	                  .name_LNG = 104,
	                  .timeTrial = 172800,
	                  .numTrophiesToOpen = 0,
	                  .ctrTokenGroupID = 4,
	                  .characterID_Boss = -1,
	                  .characterID_Champion = -1},
    [GEM_STONE_VALLEY] = {.hubID = -1,
	                      .name_Debug = s_hub1,
	                      .name_LNG = 128,
	                      .timeTrial = 172800,
	                      .numTrophiesToOpen = 0,
	                      .ctrTokenGroupID = 0,
	                      .characterID_Boss = -1,
	                      .characterID_Champion = -1},
    [N_SANITY_BEACH] = {.hubID = -1,
	                    .name_Debug = s_hub2,
	                    .name_LNG = 129,
	                    .timeTrial = 172800,
	                    .numTrophiesToOpen = 0,
	                    .ctrTokenGroupID = 0,
	                    .characterID_Boss = -1,
	                    .characterID_Champion = -1},
    [THE_LOST_RUINS] = {.hubID = -1,
	                    .name_Debug = s_hub3,
	                    .name_LNG = 130,
	                    .timeTrial = 172800,
	                    .numTrophiesToOpen = 0,
	                    .ctrTokenGroupID = 0,
	                    .characterID_Boss = -1,
	                    .characterID_Champion = -1},
    [GLACIER_PARK] = {.hubID = -1,
	                  .name_Debug = s_hub4,
	                  .name_LNG = 131,
	                  .timeTrial = 172800,
	                  .numTrophiesToOpen = 1,
	                  .ctrTokenGroupID = 0,
	                  .characterID_Boss = -1,
	                  .characterID_Champion = -1},
    [CITADEL_CITY] = {.hubID = -1,
	                  .name_Debug = s_hub5,
	                  .name_LNG = 132,
	                  .timeTrial = 172800,
	                  .numTrophiesToOpen = 2,
	                  .ctrTokenGroupID = 0,
	                  .characterID_Boss = -1,
	                  .characterID_Champion = -1},
    [INTRO_RACE_TODAY] = {.hubID = -1,
	                      .name_Debug = s_intro1,
	                      .name_LNG = 0,
	                      .timeTrial = 172800,
	                      .numTrophiesToOpen = 2,
	                      .ctrTokenGroupID = 0,
	                      .characterID_Boss = -1,
	                      .characterID_Champion = -1},
    [INTRO_COCO] = {.hubID = -1,
	                .name_Debug = s_intro2,
	                .name_LNG = 0,
	                .timeTrial = 172800,
	                .numTrophiesToOpen = 2,
	                .ctrTokenGroupID = 0,
	                .characterID_Boss = -1,
	                .characterID_Champion = -1},
    [INTRO_TINY] = {.hubID = -1,
	                .name_Debug = s_intro3,
	                .name_LNG = 0,
	                .timeTrial = 172800,
	                .numTrophiesToOpen = 2,
	                .ctrTokenGroupID = 0,
	                .characterID_Boss = -1,
	                .characterID_Champion = -1},
    [INTRO_POLAR] = {.hubID = -1,
	                 .name_Debug = s_intro4,
	                 .name_LNG = 0,
	                 .timeTrial = 172800,
	                 .numTrophiesToOpen = 2,
	                 .ctrTokenGroupID = 0,
	                 .characterID_Boss = -1,
	                 .characterID_Champion = -1},
    [INTRO_DINGODILE] = {.hubID = -1,
	                     .name_Debug = s_intro5,
	                     .name_LNG = 0,
	                     .timeTrial = 172800,
	                     .numTrophiesToOpen = 2,
	                     .ctrTokenGroupID = 0,
	                     .characterID_Boss = -1,
	                     .characterID_Champion = -1},
    [INTRO_CORTEX] = {.hubID = -1,
	                  .name_Debug = s_intro6,
	                  .name_LNG = 0,
	                  .timeTrial = 172800,
	                  .numTrophiesToOpen = 2,
	                  .ctrTokenGroupID = 0,
	                  .characterID_Boss = -1,
	                  .characterID_Champion = -1},
    [INTRO_SPACE] = {.hubID = -1,
	                 .name_Debug = s_intro7,
	                 .name_LNG = 0,
	                 .timeTrial = 172800,
	                 .numTrophiesToOpen = 2,
	                 .ctrTokenGroupID = 0,
	                 .characterID_Boss = -1,
	                 .characterID_Champion = -1},
    [INTRO_CRASH] = {.hubID = -1,
	                 .name_Debug = s_intro8,
	                 .name_LNG = 0,
	                 .timeTrial = 172800,
	                 .numTrophiesToOpen = 2,
	                 .ctrTokenGroupID = 0,
	                 .characterID_Boss = -1,
	                 .characterID_Champion = -1},
    [INTRO_OXIDE] = {.hubID = -1,
	                 .name_Debug = s_intro9,
	                 .name_LNG = 0,
	                 .timeTrial = 172800,
	                 .numTrophiesToOpen = 2,
	                 .ctrTokenGroupID = 0,
	                 .characterID_Boss = -1,
	                 .characterID_Champion = -1},
    [MAIN_MENU_LEVEL] = {.hubID = -1,
	                     .name_Debug = s_screen15,
	                     .name_LNG = 0,
	                     .timeTrial = 172800,
	                     .numTrophiesToOpen = 2,
	                     .ctrTokenGroupID = 0,
	                     .characterID_Boss = -1,
	                     .characterID_Champion = -1},
    [ADVENTURE_GARAGE] = {.hubID = -1,
	                      .name_Debug = s_garage1,
	                      .name_LNG = 0,
	                      .timeTrial = 172800,
	                      .numTrophiesToOpen = 2,
	                      .ctrTokenGroupID = 0,
	                      .characterID_Boss = -1,
	                      .characterID_Champion = -1},
    [NAUGHTY_DOG_CRATE] = {.hubID = -1,
	                       .name_Debug = s_ndi_needToRename,
	                       .name_LNG = 0,
	                       .timeTrial = 172800,
	                       .numTrophiesToOpen = 2,
	                       .ctrTokenGroupID = 0,
	                       .characterID_Boss = -1,
	                       .characterID_Champion = -1},
    [OXIDE_ENDING] = {.hubID = -1,
	                  .name_Debug = s_ending1,
	                  .name_LNG = 0,
	                  .timeTrial = 172800,
	                  .numTrophiesToOpen = 2,
	                  .ctrTokenGroupID = 0,
	                  .characterID_Boss = -1,
	                  .characterID_Champion = -1},
    [OXIDE_TRUE_ENDING] = {.hubID = -1,
	                       .name_Debug = s_ending2,
	                       .name_LNG = 0,
	                       .timeTrial = 172800,
	                       .numTrophiesToOpen = 2,
	                       .ctrTokenGroupID = 0,
	                       .characterID_Boss = -1,
	                       .characterID_Champion = -1},
    [CREDITS_CRASH] = {.hubID = -1,
	                   .name_Debug = s_credit1,
	                   .name_LNG = 0,
	                   .timeTrial = 172800,
	                   .numTrophiesToOpen = 2,
	                   .ctrTokenGroupID = 0,
	                   .characterID_Boss = -1,
	                   .characterID_Champion = -1},
    [CREDITS_CORTEX] = {.hubID = -1,
	                    .name_Debug = s_credit2,
	                    .name_LNG = 0,
	                    .timeTrial = 172800,
	                    .numTrophiesToOpen = 2,
	                    .ctrTokenGroupID = 0,
	                    .characterID_Boss = -1,
	                    .characterID_Champion = -1},
    [CREDITS_TINY] = {.hubID = -1,
	                  .name_Debug = s_credit3,
	                  .name_LNG = 0,
	                  .timeTrial = 172800,
	                  .numTrophiesToOpen = 2,
	                  .ctrTokenGroupID = 0,
	                  .characterID_Boss = -1,
	                  .characterID_Champion = -1},
    [CREDITS_COCO] = {.hubID = -1,
	                  .name_Debug = s_credit4,
	                  .name_LNG = 0,
	                  .timeTrial = 172800,
	                  .numTrophiesToOpen = 2,
	                  .ctrTokenGroupID = 0,
	                  .characterID_Boss = -1,
	                  .characterID_Champion = -1},
    [CREDITS_N_GIN] = {.hubID = -1,
	                   .name_Debug = s_credit5,
	                   .name_LNG = 0,
	                   .timeTrial = 172800,
	                   .numTrophiesToOpen = 2,
	                   .ctrTokenGroupID = 0,
	                   .characterID_Boss = -1,
	                   .characterID_Champion = -1},
    [CREDITS_DINGO] = {.hubID = -1,
	                   .name_Debug = s_credit6,
	                   .name_LNG = 0,
	                   .timeTrial = 172800,
	                   .numTrophiesToOpen = 2,
	                   .ctrTokenGroupID = 0,
	                   .characterID_Boss = -1,
	                   .characterID_Champion = -1},
    [CREDITS_POLAR] = {.hubID = -1,
	                   .name_Debug = s_credit7,
	                   .name_LNG = 0,
	                   .timeTrial = 172800,
	                   .numTrophiesToOpen = 2,
	                   .ctrTokenGroupID = 0,
	                   .characterID_Boss = -1,
	                   .characterID_Champion = -1},
    [CREDITS_PURA] = {.hubID = -1,
	                  .name_Debug = s_credit8,
	                  .name_LNG = 0,
	                  .timeTrial = 172800,
	                  .numTrophiesToOpen = 2,
	                  .ctrTokenGroupID = 0,
	                  .characterID_Boss = -1,
	                  .characterID_Champion = -1},
    [CREDITS_PINSTRIPE] = {.hubID = -1,
	                       .name_Debug = s_credit9,
	                       .name_LNG = 0,
	                       .timeTrial = 172800,
	                       .numTrophiesToOpen = 2,
	                       .ctrTokenGroupID = 0,
	                       .characterID_Boss = -1,
	                       .characterID_Champion = -1},
    [CREDITS_PAPU] = {.hubID = -1,
	                  .name_Debug = s_credit10,
	                  .name_LNG = 0,
	                  .timeTrial = 172800,
	                  .numTrophiesToOpen = 2,
	                  .ctrTokenGroupID = 0,
	                  .characterID_Boss = -1,
	                  .characterID_Champion = -1},
    [CREDITS_ROO] = {.hubID = -1,
	                 .name_Debug = s_credit11,
	                 .name_LNG = 0,
	                 .timeTrial = 172800,
	                 .numTrophiesToOpen = 2,
	                 .ctrTokenGroupID = 0,
	                 .characterID_Boss = -1,
	                 .characterID_Champion = -1},
    [CREDITS_JOE] = {.hubID = -1,
	                 .name_Debug = s_credit12,
	                 .name_LNG = 0,
	                 .timeTrial = 172800,
	                 .numTrophiesToOpen = 2,
	                 .ctrTokenGroupID = 0,
	                 .characterID_Boss = -1,
	                 .characterID_Champion = -1},
    [CREDITS_TROPY] = {.hubID = -1,
	                   .name_Debug = s_credit13,
	                   .name_LNG = 0,
	                   .timeTrial = 172800,
	                   .numTrophiesToOpen = 2,
	                   .ctrTokenGroupID = 0,
	                   .characterID_Boss = -1,
	                   .characterID_Champion = -1},
    [CREDITS_PENTA] = {.hubID = -1,
	                   .name_Debug = s_credit14,
	                   .name_LNG = 0,
	                   .timeTrial = 172800,
	                   .numTrophiesToOpen = 2,
	                   .ctrTokenGroupID = 0,
	                   .characterID_Boss = -1,
	                   .characterID_Champion = -1},
    [CREDITS_FAKE_CRASH] = {.hubID = -1,
	                        .name_Debug = s_credit15,
	                        .name_LNG = 0,
	                        .timeTrial = 172800,
	                        .numTrophiesToOpen = 2,
	                        .ctrTokenGroupID = 0,
	                        .characterID_Boss = -1,
	                        .characterID_Champion = -1},
    [CREDITS_OXIDE] = {.hubID = -1,
	                   .name_Debug = s_credit16,
	                   .name_LNG = 0,
	                   .timeTrial = 172800,
	                   .numTrophiesToOpen = 2,
	                   .ctrTokenGroupID = 0,
	                   .characterID_Boss = -1,
	                   .characterID_Champion = -1},
    [CREDITS_AMI] = {.hubID = -1,
	                 .name_Debug = s_credit17,
	                 .name_LNG = 0,
	                 .timeTrial = 172800,
	                 .numTrophiesToOpen = 2,
	                 .ctrTokenGroupID = 0,
	                 .characterID_Boss = -1,
	                 .characterID_Champion = -1},
    [CREDITS_ISABELLA] = {.hubID = -1,
	                      .name_Debug = s_credit18,
	                      .name_LNG = 0,
	                      .timeTrial = 172800,
	                      .numTrophiesToOpen = 2,
	                      .ctrTokenGroupID = 0,
	                      .characterID_Boss = -1,
	                      .characterID_Champion = -1},
    [CREDITS_LIZ] = {.hubID = -1,
	                 .name_Debug = s_credit19,
	                 .name_LNG = 0,
	                 .timeTrial = 172800,
	                 .numTrophiesToOpen = 2,
	                 .ctrTokenGroupID = 0,
	                 .characterID_Boss = -1,
	                 .characterID_Champion = -1},
    [CREDITS_MEGUMI] = {.hubID = -1,
	                    .name_Debug = s_credit20,
	                    .name_LNG = 0,
	                    .timeTrial = 172800,
	                    .numTrophiesToOpen = 2,
	                    .ctrTokenGroupID = 0,
	                    .characterID_Boss = -1,
	                    .characterID_Champion = -1},
    [SCRAPBOOK] = {.hubID = -1,
	               .name_Debug = s_screen18,
	               .name_LNG = 0,
	               .timeTrial = 172800,
	               .numTrophiesToOpen = 2,
	               .ctrTokenGroupID = 0,
	               .characterID_Boss = -1,
	               .characterID_Champion = -1},
};
s16 BeatBossPrize[6] CTR_PSX_MATCH_SECTION(".data.BeatBossPrize") = {0x62, 0x5E, 0x5F, 0x60, 0x61};
int advCupTrackIDs[5 * 4] CTR_PSX_MATCH_SECTION(".data.advCupTrackIDs") = {// Red Gem Cup
                                                                           CRASH_COVE, MYSTERY_CAVES, BLIZZARD_BLUFF, PAPU_PYRAMID,

                                                                           // Green Gem Cup
                                                                           ROO_TUBES, COCO_PARK, POLAR_PASS, CORTEX_CASTLE,

                                                                           // Blue Gem Cup
                                                                           TIGER_TEMPLE, SEWER_SPEEDWAY, DRAGON_MINES, N_GIN_LABS,

                                                                           // Yellow Gem Cup
                                                                           DINGO_CANYON, TINY_ARENA, HOT_AIR_SKYWAY, OXIDE_STATION,

                                                                           // Purple Gem Cup
                                                                           ROO_TUBES, PAPU_PYRAMID, DRAGON_MINES, HOT_AIR_SKYWAY};
s16 advHubTrackIDs[16] CTR_PSX_MATCH_SECTION(".data.advHubTrackIDs") = {// N Sane Beach
                                                                        CRASH_COVE, ROO_TUBES, MYSTERY_CAVES, SEWER_SPEEDWAY,

                                                                        // Lost Ruins
                                                                        TIGER_TEMPLE, COCO_PARK, DINGO_CANYON, PAPU_PYRAMID,

                                                                        // Glacier Park
                                                                        BLIZZARD_BLUFF, DRAGON_MINES, POLAR_PASS, TINY_ARENA,

                                                                        // Citadel City
                                                                        CORTEX_CASTLE, HOT_AIR_SKYWAY, N_GIN_LABS, OXIDE_STATION};
struct AdventureCup AdvCups[5] CTR_PSX_MATCH_SECTION(".data.AdvCups") = {
    // Red Gem Cup
    {0xB9, {0x6c, 8, 8}},

    // Green Gem Cup
    {0xBA, {8, 0x6c, 8}},

    // Blue Gem Cup
    {0xBB, {0, 0, 0x80}},

    // Yellow Gem Cup
    {0xBC, {0x80, 0x80, 0}},

    // Purple Gem Cup
    {0xBD, {0x6c, 8, 0x6c}},
};
s16 lng_challenge[6] CTR_PSX_MATCH_SECTION(".data.lng_challenge") = {0x163, 0x164, 0x165, 0x166, 0x167, 0x168};
struct ArcadeCup ArcadeCups[4] CTR_PSX_MATCH_SECTION(".data.ArcadeCups") = {// Wumpa Cup
                                                                            {.lngIndex_CupName = 0xC0,
                                                                             .CupTrack =
                                                                                 {
                                                                                     {0x3, 0x51}, // Crash Cove
                                                                                     {0x4, 0x59}, // Tiger Temple
                                                                                     {0x2, 0x4F}, // Blizzard Bluff
                                                                                     {0xE, 0x43}  // Coco Park
                                                                                 }},

                                                                            {.lngIndex_CupName = 0xC1,
                                                                             .CupTrack =
                                                                                 {
                                                                                     {0x6, 0x5B}, // Roo Tubes
                                                                                     {0x0, 0x53}, // Dingo Canyon
                                                                                     {0x1, 0x54}, // Dragon Mines
                                                                                     {0x8, 0x57}  // Sewer Speedway
                                                                                 }},

                                                                            {.lngIndex_CupName = 0xC2,
                                                                             .CupTrack =
                                                                                 {
                                                                                     {0x9, 0x4e}, // Mystery Caves
                                                                                     {0x5, 0x5A}, // Papu Pyramid
                                                                                     {0xA, 0x4D}, // Cortex Castle
                                                                                     {0xF, 0x44}  // Tiny Arena
                                                                                 }},

                                                                            {.lngIndex_CupName = 0xC3,
                                                                             .CupTrack = {
                                                                                 {0xC, 0x50}, // Polar Pass
                                                                                 {0xB, 0x52}, // N Gin Labs
                                                                                 {0x7, 0x4C}, // Hot Air Skyway
                                                                                 {0x10, 0x55} // Slide Col
                                                                             }}};

char s_credit9[8] CTR_PSX_MATCH_SECTION(".data.s_credit9") = "credit9";
char s_credit8[8] CTR_PSX_MATCH_SECTION(".data.s_credit8") = "credit8";
char s_credit7[8] CTR_PSX_MATCH_SECTION(".data.s_credit7") = "credit7";
char s_credit6[8] CTR_PSX_MATCH_SECTION(".data.s_credit6") = "credit6";
char s_credit5[8] CTR_PSX_MATCH_SECTION(".data.s_credit5") = "credit5";
char s_credit4[8] CTR_PSX_MATCH_SECTION(".data.s_credit4") = "credit4";
char s_credit3[8] CTR_PSX_MATCH_SECTION(".data.s_credit3") = "credit3";
char s_credit2[8] CTR_PSX_MATCH_SECTION(".data.s_credit2") = "credit2";
char s_credit1[8] CTR_PSX_MATCH_SECTION(".data.s_credit1") = "credit1";
char s_ending2[8] CTR_PSX_MATCH_SECTION(".data.s_ending2") = "ending2";
char s_ending1[8] CTR_PSX_MATCH_SECTION(".data.s_ending1") = "ending1";
char s_ndi_needToRename[4] CTR_PSX_MATCH_SECTION(".data.s_ndi_needToRename") = "ndi";
char s_garage1[8] CTR_PSX_MATCH_SECTION(".data.s_garage1") = "garage1";
char s_intro9[8] CTR_PSX_MATCH_SECTION(".data.s_intro9") = "intro9";
char s_intro8[8] CTR_PSX_MATCH_SECTION(".data.s_intro8") = "intro8";
char s_intro7[8] CTR_PSX_MATCH_SECTION(".data.s_intro7") = "intro7";
char s_intro6[8] CTR_PSX_MATCH_SECTION(".data.s_intro6") = "intro6";
char s_intro5[8] CTR_PSX_MATCH_SECTION(".data.s_intro5") = "intro5";
char s_intro4[8] CTR_PSX_MATCH_SECTION(".data.s_intro4") = "intro4";
char s_intro3[8] CTR_PSX_MATCH_SECTION(".data.s_intro3") = "intro3";
char s_intro2[8] CTR_PSX_MATCH_SECTION(".data.s_intro2") = "intro2";
char s_intro1[8] CTR_PSX_MATCH_SECTION(".data.s_intro1") = "intro1";
char s_hub5[8] CTR_PSX_MATCH_SECTION(".data.s_hub5") = "hub5";
char s_hub4[8] CTR_PSX_MATCH_SECTION(".data.s_hub4") = "hub4";
char s_hub3[8] CTR_PSX_MATCH_SECTION(".data.s_hub3") = "hub3";
char s_hub2[8] CTR_PSX_MATCH_SECTION(".data.s_hub2") = "hub2";
char s_hub1[8] CTR_PSX_MATCH_SECTION(".data.s_hub1") = "hub1";
char s_battle7[8] CTR_PSX_MATCH_SECTION(".data.s_battle7") = "battle7";
char s_battle6[8] CTR_PSX_MATCH_SECTION(".data.s_battle6") = "battle6";
char s_battle5[8] CTR_PSX_MATCH_SECTION(".data.s_battle5") = "battle5";
char s_battle4[8] CTR_PSX_MATCH_SECTION(".data.s_battle4") = "battle4";
char s_battle3[8] CTR_PSX_MATCH_SECTION(".data.s_battle3") = "battle3";
char s_battle2[8] CTR_PSX_MATCH_SECTION(".data.s_battle2") = "battle2";
char s_battle1[8] CTR_PSX_MATCH_SECTION(".data.s_battle1") = "battle1";
char s_secret2[8] CTR_PSX_MATCH_SECTION(".data.s_secret2") = "secret2";
char s_secret1[8] CTR_PSX_MATCH_SECTION(".data.s_secret1") = "secret1";
char s_space[8] CTR_PSX_MATCH_SECTION(".data.s_space") = "space";
char s_ice1[8] CTR_PSX_MATCH_SECTION(".data.s_ice1") = "ice1";
char s_labs1[8] CTR_PSX_MATCH_SECTION(".data.s_labs1") = "labs1";
char s_castle1[8] CTR_PSX_MATCH_SECTION(".data.s_castle1") = "castle1";
char s_cave1[8] CTR_PSX_MATCH_SECTION(".data.s_cave1") = "cave1";
char s_sewer1[8] CTR_PSX_MATCH_SECTION(".data.s_sewer1") = "sewer1";
char s_blimp1[8] CTR_PSX_MATCH_SECTION(".data.s_blimp1") = "blimp1";
char s_tube1[8] CTR_PSX_MATCH_SECTION(".data.s_tube1") = "tube1";
char s_temple2[8] CTR_PSX_MATCH_SECTION(".data.s_temple2") = "temple2";
char s_temple1[8] CTR_PSX_MATCH_SECTION(".data.s_temple1") = "temple1";
char s_island1[8] CTR_PSX_MATCH_SECTION(".data.s_island1") = "island1";
char s_desert2[8] CTR_PSX_MATCH_SECTION(".data.s_desert2") = "desert2";
char s_proto9[8] CTR_PSX_MATCH_SECTION(".data.s_proto9") = "proto9";
char s_proto8[8] CTR_PSX_MATCH_SECTION(".data.s_proto8") = "proto8";
// NOTE(aalhendi): Sibling LOAD units address bigfile and loading state via $gp in retail.
extern struct BigHeader *ptrBigfileCdPos_2 CTR_PSX_MATCH_SECTION(".sdata");
extern s32 load_inProgress CTR_PSX_MATCH_SECTION(".sdata");
extern struct Model *modelMaskHints3D CTR_PSX_MATCH_SECTION(".sdata");

// NOTE(aalhendi): packID is the other hub's pack, as returned by
// LOAD_GetAdvPackIndex(). The current hub uses 3 - that index.
void LOAD_TalkingMask(int packID, int maskID)
{
	register int maskOffset CTR_PSX_REGISTER("$17");
	register int packOffset CTR_PSX_REGISTER("$16");
	register int subfileIndex CTR_PSX_REGISTER("$6");
	register int requestType CTR_PSX_REGISTER("$5");
	register void *destination CTR_PSX_REGISTER("$7");
	register struct BigHeader *bigfile CTR_PSX_REGISTER("$4");

	modelMaskHints3D = 0;

	// invalidate alternative-hub, because
	// the mask will load in that level's RAM
	GAME_TRACKER->levID_in_each_mempack[packID] = -1;

	// Swap to pack of hub you're NOT on,
	// wipe the pack to reload the new MASK
	MEMPACK_SwapPacks(packID);
	MEMPACK_ClearLowMem();

	maskOffset = maskID;
	CTR_PSX_SHIFT_LEFT_IN_PLACE(maskOffset, 2);
	CTR_PSX_OBSERVE_VALUE(maskOffset);
	requestType = LT_VRAM;
	CTR_PSX_OBSERVE_VALUE(requestType);
	packOffset = packID - 1;
	CTR_PSX_SHIFT_LEFT_IN_PLACE(packOffset, 1);
#ifdef CTR_NATIVE
	subfileIndex = packOffset + BI_UKAHEAD;
#else
	// NOTE(aalhendi): GCC 2.8.1 otherwise reassociates the two offsets.
	__asm__("addiu %0,%1,%2" : "=r"(subfileIndex) : "r"(packOffset), "I"(BI_UKAHEAD));
#endif
	CTR_PSX_ADD_U32(subfileIndex, maskOffset, subfileIndex);
	CTR_PSX_OBSERVE_VALUE(subfileIndex);
	destination = NULL;
	CTR_PSX_OBSERVE_VALUE(destination);
	bigfile = ptrBigfileCdPos_2;
	CTR_PSX_OBSERVE_VALUE(bigfile);
	load_inProgress = 1;

	// NOTE(aalhendi): Retail queues legacy VRAM type 3 with no final callback.
	LOAD_AppendQueue(bigfile, requestType, subfileIndex, destination, NULL);

	requestType = LT_GETADDR;
	CTR_PSX_OBSERVE_VALUE(requestType);
	packOffset += BI_UKAHEAD + 1;
	subfileIndex = maskOffset + packOffset;
	destination = NULL;
	CTR_PSX_OBSERVE_VALUE(destination);
	bigfile = ptrBigfileCdPos_2;
	LOAD_AppendQueue(bigfile, requestType, subfileIndex, destination, LOAD_Callback_MaskHints3D);
}

void LOAD_LevelFile(int levelID)
{
	struct GameTracker *gGT = GAME_TRACKER;

	// A new level invalidates the previous mask-model hints.
	modelMaskHints3D = 0;

	gGT->hudFlags &= HUD_FLAG_CLEAR_RACE_HUD_MASK;
	// NOTE(aalhendi): Preserve the retail order of the HUD byte store and
	// following level-ID loads.
	CTR_PSX_MEMORY_BARRIER();

	gGT->prevLEV = gGT->levelID;
	gGT->levelID = levelID;

	// disable all rendering except checkeredFlag
	GAME_TRACKER_RELOAD()->renderFlags &= RENDER_FLAG_CHECKERED_FLAG;

	if (RaceFlag_IsFullyOffScreen() == 1)
	{
		RaceFlag_BeginTransition(1);
	}

	// start loading
	GAME_LOADING_STAGE = LOAD_TEN_STAGES_0;
}
