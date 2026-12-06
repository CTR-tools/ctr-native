
#ifndef CTR_NATIVE
#define NO_BSS 1
#endif

#include <common.h>

struct sData sdata_static = {.langBufferSize = 0x3F04,

                             .arcade_difficultyParams = &arcadeDiff[0],
                             .cup_difficultyParams = &cupDiff[0],

                             .driver_pathIndexIDs = {0, -1, -1, 2, 0, -1, -1, 2},

                             // Start-line acceleration delay per acceleration-order slot.
                             .AI_AccelFrameCount = 0x0a,
                             .AI_AccelFrameSteps = 0x18,

                             .AI_VelY_WhenBlasted_0x3000 = 0x3000,

                             .s_camera = "camera",

                             .FirstPersonCamera =
                                 {
                                     .posOffset = {0, 0x60, 0},
                                     .rotOffset = {0x800, 0x800, 0},
                                 },

                             .s_DCH = "DCH",
                             .s_SPN = "SPN",
                             .s_ITL = "ITL",
                             .s_GRM = "GRM",
                             .s_FRN = "FRN",
                             .s_ENG = "ENG",
                             .s_JPN = "JPN",

                             .s_XINF = "XINF",

                             .s_BLADE = "BLADE",
                             .s_TURBO = "TURBO",
                             .s_SPRING = "SPRING",
                             .s_GATE = "GATE",

                             .s_NO_FUNC = "NO_FUNC",

                             .boolDebugDispEnv = 0,
                             .LevClearColorRGB = {0, 0, 0},

                             .HudAndDebugFlags = 0x100,

                             .matrixToRotInitialAxis = {0, 1, 2, 0},
                             .matrixToRotNextAxis = {1, 2, 0, 1},

                             .trafficLightsTimer_prevFrame = 0,

                             //.PausePtrsVRAM = {},
                             .pause_backup_renderFlags = 0,
                             .pause_state = 0,

                             .padActuatorAlignment = {0, 1, -1, -1, -1, -1, 1, 0},

                             .s_ghost = "ghost",
                             .s_ghost1 = "ghost1",
                             .s_ghost0 = "ghost0",

                             .audioRNG = 0x15A37E63,
                             .boolAudioEnabled = 0,
                             .s_HOWL = "HOWL",

                             .advHubSongSet =
                                 {
                                     .numSeqs = 0x14,
                                     .ptrSongSetBits = &data.advHubSongSetBytes[0],
                                 },

                             .reverbModeBossID = {3, 1, 1, 0, 3, 3,

                                                  // padding
                                                  0, 0},

                             .songBankBossID = {0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1E,

                                                // padding
                                                0, 0},

                             .garageSoundIDs = {0xDC, 0xDF, 0, 0xE7, 0, 0xEE, 0xF0, 0},

                             .ptrMPK = 0,
                             .ptrLevelFile = 0,
                             .PatchMem_Ptr = 0,

                             .PatchMem_Size = 0,

                             .bookmarkID = 0,
                             .ptrBigfileCdPos_2 = 0,

                             .queueReady = 1,
                             .queueRetry = 0,
                             .queueLength = 0,

                             .load_inProgress = 0,
                             .frameFinishedVRAM = 0,

                             .s_FILE = "FILE",


                             .levBigLodIndex = {0, 2, 4, 4, 6, 6, 6, 6},

                             .boolFirstBoot = 1,

                             .s_ndi = "ndi",
                             .s_ending = "ending",
                             .s_intro = "intro",
                             .s_screen = "screen",
                             .s_garage = "garage",
                             .s_hub = "hub",
                             .s_credit = "credit",

                             .modelMaskHints3D = 0};
