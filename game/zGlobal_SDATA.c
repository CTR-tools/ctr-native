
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
                             .s_ghost0 = "ghost0"};
