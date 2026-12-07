#ifndef COMMON_H
#define COMMON_H

// Project base types and helpers.
#include <macros.h>
#include <psx/psx_prelude.h>

// Project-owned helpers layered on top of the PSX-shaped SDK headers.
#include <ctr_math.h>
#include <ctr_gte.h>
#include <ctr_scratchpad.h>
#include <prim.h>

#include <game_layouts.h>

// NOTE(aalhendi): Native and unbound PSX units use the canonical runtime
// aggregates. Matching supplies direct resident bindings before this header.
#ifndef GAME_TRACKER
#define GAME_TRACKER (g_gameTrackerPtr)
#endif
#ifndef GAMEPADS
#define GAMEPADS (g_gamepadsPtr)
#endif
#define GAME_LOADING_STAGE         (g_loadingStage)
#define GAME_LANGUAGE_STRING_COUNT (numLngStrings)
#define GAME_ADD_CONFIG_0          (g_loadingAddBitsConfig0)
#define GAME_REMOVE_CONFIG_0       (g_loadingRemBitsConfig0)
#define GAME_ADD_CONFIG_8          (g_loadingAddBitsConfig8)
#define GAME_REMOVE_CONFIG_8       (g_loadingRemBitsConfig8)
#define GAME_LOAD_IN_PROGRESS      (load_inProgress)
#define GAME_LOAD_QUEUE_READY      (queueReady)
#define GAME_LOAD_VRAM_FINISHED    (frameFinishedVRAM)
#define GAME_LOAD_FILE_LABEL       (s_FILE)
#define GAME_LEVEL_BIG_LOD_INDEX   (levBigLodIndex)
#define GAME_LEVEL_PREFIX_NDI      (s_ndi)
#define GAME_LEVEL_PREFIX_ENDING   (s_ending)
#define GAME_LEVEL_PREFIX_INTRO    (s_intro)
#define GAME_LEVEL_PREFIX_SCREEN   (s_screen)
#define GAME_LEVEL_PREFIX_GARAGE   (s_garage)
#define GAME_LEVEL_PREFIX_HUB      (s_hub)
#define GAME_LEVEL_PREFIX_CREDIT   (s_credit)
#define GAME_AUDIO_ENABLED         (boolAudioEnabled)

#ifndef GAME_POSITION_SUFFIX_INDICES
#define GAME_POSITION_SUFFIX_INDICES (data.stringIndexSuffix)
#define GAME_BATTLE_SCORE_COLORS     (data.battleScoreColor)
#define GAME_CHARACTER_METADATA      (data.MetaDataCharacters)
#define GAME_CHARACTER_IDS           (data.characterIDs)
#define GAME_2P_AI_SETS              (data.characterIDs_2P_AIs)
#define GAME_OVERLAY_CALLBACKS       (data.overlayCallbackFuncs)
#define GAME_LEVEL_METADATA          (data.metaDataLEV)
#define GAME_DATA_NAME(name)         (data.name)
#define GAME_PRIM_MEM_SIZES_1P       (data.primMem_SizePerLEV_1P)
#define GAME_PRIM_MEM_SIZES_2P       (data.primMem_SizePerLEV_2P)
#define GAME_PRIM_MEM_SIZES_4P       (data.primMem_SizePerLEV_4P)
#define GAME_CLIP_BUFFERS            (data.PtrClipBuffer)
#define GAME_BOSS_WEAPON_METADATA    (data.bossWeaponMetaPtr)
#define GAME_DRIVER_MODEL_EXTRAS     (data.driverModelExtras)
#define GAME_NOTE_FREQUENCY          (data.noteFrequency)
#define GAME_DISTORT_CONST_MUSIC     (data.distortConst_Music)
#define GAME_VOLUME_LR               (data.volumeLR)
#define GAME_DISTORT_CONST_OTHER_FX  (data.distortConst_OtherFX)
#define GAME_HOWL_REVERB_PARAMS      (data.reverbParams)
#define GAME_MEMCARD_ICON_CRASH      (data.memcardIcon_CrashHead)
#define GAME_MEMCARD_ICON_GHOST      (data.memcardIcon_Ghost)
#define GAME_MEMCARD_ICON_HAND       (data.memcardIcon_PsyqHand)
#endif

#ifndef GAME_HUD_LAYOUTS
#define GAME_HUD_LAYOUTS (data.hudStructPtr)
#endif

#ifndef GAME_LOAD_UI_COLOR_TABLE
#define GAME_LOAD_UI_COLOR_TABLE(result) ((result) = data.ptrColor)
#endif

#ifndef GAME_LEVEL_FX_BANKS
#define GAME_LEVEL_FX_BANKS (data.levBank_FX)
#endif
#ifndef GAME_LEVEL_SONG_BANKS
#define GAME_LEVEL_SONG_BANKS (data.levBank_Song)
#endif
// NOTE(aalhendi): MainDrawCb addresses the root-counter total absolutely on
// PSX while Timer.c overrides to .sbss.
extern s32 rcntTotalUnits CTR_PSX_MATCH_SECTION(".bss");
extern b16 boolHasLoadedOptions;

#ifndef GAME_BATTLE_CAMERA_HEIGHTS
#define GAME_BATTLE_CAMERA_HEIGHTS (data.Spin360_heightOffset_cameraPos)
#endif

#ifndef GAME_SPIN360_DRIVER_HEIGHTS
#define GAME_SPIN360_DRIVER_HEIGHTS (data.Spin360_heightOffset_driverPos)
#endif

// NOTE(aalhendi): External callers address these small globals absolutely on
// PSX; owning and sibling resident units override to .sbss where needed.
extern struct RngDeadCoedState advRng CTR_PSX_MATCH_SECTION(".bss");
extern u32 doorAccessFlags CTR_PSX_MATCH_SECTION(".bss");
extern struct HighScoreEntry *ptrActiveHighScoreEntry CTR_PSX_MATCH_SECTION(".bss");
extern void *lngFile;
extern struct Instance *instMaskHints3D CTR_PSX_MATCH_SECTION(".bss");
extern struct BigHeader *ptrBigfile1 CTR_PSX_MATCH_SECTION(".bss");
extern struct Model **PLYROBJECTLIST CTR_PSX_MATCH_SECTION(".bss");
extern s16 AkuAkuHintState CTR_PSX_MATCH_SECTION(".bss");
extern char **lngStrings CTR_PSX_MATCH_SECTION(".bss");
extern RECT videoSTR_src_vramRect CTR_PSX_MATCH_SECTION(".bss");
extern s16 boolDraw3D_AdvMask CTR_PSX_MATCH_SECTION(".bss");
extern s16 errorMessagePosIndex CTR_PSX_MATCH_SECTION(".bss");
extern s16 videoSTR_dst_vramX CTR_PSX_MATCH_SECTION(".bss");
extern s16 videoSTR_dst_vramY CTR_PSX_MATCH_SECTION(".bss");
extern s32 boolSoundPaused CTR_PSX_MATCH_SECTION(".bss");
extern struct RectMenu *ptrActiveMenu CTR_PSX_MATCH_SECTION(".bss");
extern s16 advCharSelectIndex_curr CTR_PSX_MATCH_SECTION(".bss");
extern s16 advCharSelectIndex_prev CTR_PSX_MATCH_SECTION(".bss");
extern u16 uselessLapRowCopy CTR_PSX_MATCH_SECTION(".bss");
extern s16 trackSelBackup CTR_PSX_MATCH_SECTION(".bss");
extern u16 characterSelectFlags CTR_PSX_MATCH_SECTION(".bss");
extern u8 teamOfEachPlayer[4] CTR_PSX_MATCH_SECTION(".bss");
extern u16 frameCounter CTR_PSX_MATCH_SECTION(".bss");
extern MainMenuState mainMenuState CTR_PSX_MATCH_SECTION(".bss");
extern s16 demoModeIndex CTR_PSX_MATCH_SECTION(".bss");
extern u32 flags_timeTrialEndOfRace CTR_PSX_MATCH_SECTION(".bss");
extern struct LinkedList navBotList[3];
extern DISPENV blank_debug_DispEnv;
extern s16 battleSettings[6];
extern s16 characterIDs_backup[8];

extern s32 randomNumber;
extern s16 bossPathRequestTimer;
extern s16 bossPathRequestPhase;
extern s16 bossJuiceCounter;
extern s16 battleSetupExpandMenu CTR_PSX_MATCH_SECTION(".data");
extern s16 battleSetupRowHighlighted CTR_PSX_MATCH_SECTION(".data");
extern s16 battleSetupWeaponHighlighted CTR_PSX_MATCH_SECTION(".data");
extern s32 RaceFlag_AnimationType;
extern s16 RaceFlag_Position;
extern s16 RaceFlag_TransitionSpeed;
extern s16 RaceFlag_CanDraw;
extern s16 RaceFlag_DrawInitialized;
extern s16 RaceFlag_DrawOrder;
extern s32 RaceFlag_LoadingTextAnimFrame;
extern s32 RaceFlag_Transition;
extern s32 RaceFlag_ElapsedTime;
extern s32 RaceFlag_CopyLoadStage;

extern struct GameTracker g_gameTracker;
extern struct GamepadSystem g_gamepadSystem;
extern struct GameTracker *g_gameTrackerPtr CTR_PSX_MATCH_SECTION(".data");
extern struct GamepadSystem *g_gamepadsPtr CTR_PSX_MATCH_SECTION(".data");
extern u16 finalLapTextTimer[4] CTR_PSX_MATCH_SECTION(".data");
extern s16 TurboDisplayPos_Only1P CTR_PSX_MATCH_SECTION(".data");
extern s16 numPlayersFinishedRace CTR_PSX_MATCH_SECTION(".data");
extern s32 vsyncTillFlip;
extern char s_PrimMem[] CTR_PSX_MATCH_SECTION(".data");
extern char s_OTMem[] CTR_PSX_MATCH_SECTION(".data");
extern s32 boolPlayVideoSTR;
extern s16 AkuHint_RequestedHint;
extern s16 AkuHint_boolInterruptWarppad;
extern char levelLodTable[8] CTR_PSX_MATCH_SECTION(".data");
extern s32 analogConfigWheelCenterY;
extern s32 analogConfigNamcoCenterY;
extern s16 posY_MultiLine[4] CTR_PSX_MATCH_SECTION(".data");
extern s16 posY_Arrows[4] CTR_PSX_MATCH_SECTION(".data");
extern s32 raceWheelConfigDisplayValue;
struct MainGameEndTieSlots;
extern const struct MainGameEndTieSlots MainGameEnd_TieSeed;
struct MainGameEndTieSlots
{
	s16 slots[4];
};
extern char s_ot0[] CTR_PSX_MATCH_SECTION(".data");
extern char s_ot1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_PLAYER[] CTR_PSX_MATCH_SECTION(".data");
extern char s_PLYR[] CTR_PSX_MATCH_SECTION(".data");
extern char s_ROBOT[] CTR_PSX_MATCH_SECTION(".data");
extern char s_RBOT[] CTR_PSX_MATCH_SECTION(".data");
extern char s_STATIC[] CTR_PSX_MATCH_SECTION(".data");
extern char s_STAT[] CTR_PSX_MATCH_SECTION(".data");
extern char s_MINE[] CTR_PSX_MATCH_SECTION(".data");
extern char s_WARPPAD[] CTR_PSX_MATCH_SECTION(".data");
extern char s_WRPD[] CTR_PSX_MATCH_SECTION(".data");
extern char s_TRKG[] CTR_PSX_MATCH_SECTION(".data");
extern char s_BURST[] CTR_PSX_MATCH_SECTION(".data");
extern char s_BRST[] CTR_PSX_MATCH_SECTION(".data");
extern char s_BLOWUP[] CTR_PSX_MATCH_SECTION(".data");
extern char s_BLWP[] CTR_PSX_MATCH_SECTION(".data");
extern char s_TURBO_again[] CTR_PSX_MATCH_SECTION(".data");
extern char s_TRBO[] CTR_PSX_MATCH_SECTION(".data");
extern char s_SPIDER[] CTR_PSX_MATCH_SECTION(".data");
extern char s_SPDR[] CTR_PSX_MATCH_SECTION(".data");
extern char s_FLWR[] CTR_PSX_MATCH_SECTION(".data");
extern char s_STXT[] CTR_PSX_MATCH_SECTION(".data");
extern char s_OTHER[] CTR_PSX_MATCH_SECTION(".data");
extern char s_OTHR[] CTR_PSX_MATCH_SECTION(".data");
extern char s_AKUAKU[] CTR_PSX_MATCH_SECTION(".data");
extern char s_AKUU[] CTR_PSX_MATCH_SECTION(".data");
extern char s_CAMERA[] CTR_PSX_MATCH_SECTION(".data");
extern char s_CAMR[] CTR_PSX_MATCH_SECTION(".data");
extern char s_HUD[] CTR_PSX_MATCH_SECTION(".data");
extern char s_THUD[] CTR_PSX_MATCH_SECTION(".data");
extern char s_PAUSE[] CTR_PSX_MATCH_SECTION(".data");
extern char s_PAUS[] CTR_PSX_MATCH_SECTION(".data");
extern void *MainDrawCb_DrawSyncPtr;
extern void *ptrVlcTable;
extern s32 bool_IsLoaded_VlcTable;
extern s32 mainGameState;
extern LoadStage g_loadingStage CTR_PSX_MATCH_SECTION(".data");
extern u32 g_loadingLevIdToLoad CTR_PSX_MATCH_SECTION(".data");
extern u32 g_loadingAddBitsConfig0 CTR_PSX_MATCH_SECTION(".data");
extern u32 g_loadingRemBitsConfig0 CTR_PSX_MATCH_SECTION(".data");
extern u32 g_loadingAddBitsConfig8 CTR_PSX_MATCH_SECTION(".data");
extern u32 g_loadingRemBitsConfig8 CTR_PSX_MATCH_SECTION(".data");
extern s32 numLngStrings CTR_PSX_MATCH_SECTION(".data");
extern char s_credit9[] CTR_PSX_MATCH_SECTION(".data");
extern char s_credit8[] CTR_PSX_MATCH_SECTION(".data");
extern char s_credit7[] CTR_PSX_MATCH_SECTION(".data");
extern char s_credit6[] CTR_PSX_MATCH_SECTION(".data");
extern char s_credit5[] CTR_PSX_MATCH_SECTION(".data");
extern char s_credit4[] CTR_PSX_MATCH_SECTION(".data");
extern char s_credit3[] CTR_PSX_MATCH_SECTION(".data");
extern char s_credit2[] CTR_PSX_MATCH_SECTION(".data");
extern char s_credit1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_ending2[] CTR_PSX_MATCH_SECTION(".data");
extern char s_ending1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_ndi_needToRename[] CTR_PSX_MATCH_SECTION(".data");
extern char s_garage1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_intro9[] CTR_PSX_MATCH_SECTION(".data");
extern char s_intro8[] CTR_PSX_MATCH_SECTION(".data");
extern char s_intro7[] CTR_PSX_MATCH_SECTION(".data");
extern char s_intro6[] CTR_PSX_MATCH_SECTION(".data");
extern char s_intro5[] CTR_PSX_MATCH_SECTION(".data");
extern char s_intro4[] CTR_PSX_MATCH_SECTION(".data");
extern char s_intro3[] CTR_PSX_MATCH_SECTION(".data");
extern char s_intro2[] CTR_PSX_MATCH_SECTION(".data");
extern char s_intro1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_hub5[] CTR_PSX_MATCH_SECTION(".data");
extern char s_hub4[] CTR_PSX_MATCH_SECTION(".data");
extern char s_hub3[] CTR_PSX_MATCH_SECTION(".data");
extern char s_hub2[] CTR_PSX_MATCH_SECTION(".data");
extern char s_hub1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_battle7[] CTR_PSX_MATCH_SECTION(".data");
extern char s_battle6[] CTR_PSX_MATCH_SECTION(".data");
extern char s_battle5[] CTR_PSX_MATCH_SECTION(".data");
extern char s_battle4[] CTR_PSX_MATCH_SECTION(".data");
extern char s_battle3[] CTR_PSX_MATCH_SECTION(".data");
extern char s_battle2[] CTR_PSX_MATCH_SECTION(".data");
extern char s_battle1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_secret2[] CTR_PSX_MATCH_SECTION(".data");
extern char s_secret1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_space[] CTR_PSX_MATCH_SECTION(".data");
extern char s_ice1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_labs1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_castle1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_cave1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_sewer1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_blimp1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_tube1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_temple2[] CTR_PSX_MATCH_SECTION(".data");
extern char s_temple1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_island1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_desert2[] CTR_PSX_MATCH_SECTION(".data");
extern char s_proto9[] CTR_PSX_MATCH_SECTION(".data");
extern char s_proto8[] CTR_PSX_MATCH_SECTION(".data");
extern s32 ptrMPK;
extern struct Level *ptrLevelFile;
extern void *PatchMem_Ptr;
extern s32 PatchMem_Size;
extern s32 g_loadBookmarkID;
extern struct BigHeader *ptrBigfileCdPos_2 CTR_PSX_MATCH_SECTION(".data");
extern char queueReady CTR_PSX_MATCH_SECTION(".data");
extern char queueRetry;
extern s16 g_loadQueueLength CTR_PSX_MATCH_SECTION(".data");
extern s32 load_inProgress CTR_PSX_MATCH_SECTION(".data");
extern s32 frameFinishedVRAM;
extern char s_FILE[] CTR_PSX_MATCH_SECTION(".data");
extern u8 levBigLodIndex[8] CTR_PSX_MATCH_SECTION(".data");
extern s32 boolFirstBoot;
extern char s_ndi[] CTR_PSX_MATCH_SECTION(".data");
extern char s_ending[] CTR_PSX_MATCH_SECTION(".data");
extern char s_intro[] CTR_PSX_MATCH_SECTION(".data");
extern char s_screen[] CTR_PSX_MATCH_SECTION(".data");
extern char s_garage[] CTR_PSX_MATCH_SECTION(".data");
extern char s_hub[] CTR_PSX_MATCH_SECTION(".data");
extern char s_credit[] CTR_PSX_MATCH_SECTION(".data");
extern struct Model *modelMaskHints3D CTR_PSX_MATCH_SECTION(".data");
extern s32 langBufferSize;
extern char s_camera[] CTR_PSX_MATCH_SECTION(".data");
extern char s_DCH[4] CTR_PSX_MATCH_SECTION(".data");
extern char s_SPN[4] CTR_PSX_MATCH_SECTION(".data");
extern char s_ITL[4] CTR_PSX_MATCH_SECTION(".data");
extern char s_GRM[4] CTR_PSX_MATCH_SECTION(".data");
extern char s_FRN[4] CTR_PSX_MATCH_SECTION(".data");
extern char s_ENG[4] CTR_PSX_MATCH_SECTION(".data");
extern char s_JPN[4] CTR_PSX_MATCH_SECTION(".data");
extern char s_XINF[] CTR_PSX_MATCH_SECTION(".data");
extern char s_BLADE[] CTR_PSX_MATCH_SECTION(".data");
extern char s_TURBO[] CTR_PSX_MATCH_SECTION(".data");
extern char s_SPRING[] CTR_PSX_MATCH_SECTION(".data");
extern char s_GATE[] CTR_PSX_MATCH_SECTION(".data");
extern char s_NO_FUNC[] CTR_PSX_MATCH_SECTION(".data");
extern s32 boolDebugDispEnv;
extern s32 LevClearColorR;
extern s32 LevClearColorG;
extern s32 LevClearColorB;
extern u32 HudAndDebugFlags CTR_PSX_MATCH_SECTION(".data");
extern s32 trafficLightsTimer_prevFrame;
extern char *PausePtrsVRAM_Texture[2];
extern char *PausePtrsVRAM_RawStrip[2];
extern char *PausePtrsVRAM_PackedStrip[2];
extern u32 pause_backup_renderFlags;
extern u16 pause_backup_hudFlags;
extern s16 pause_state CTR_PSX_MATCH_SECTION(".data");
extern u8 padActuatorAlignment[8];
extern u32 debugFont_u;
extern u32 debugFont_v;
extern u16 debugFont_clut;
extern u16 debugFont_tpage;
extern s16 g_loadLevelLOD;
extern s16 g_loadLevelID;
extern CdlFILE *howlChain_cdlFile;
extern void *howlChain_ptrDest;
extern s32 howlChain_firstSector;
extern s32 howlChain_numSector;
extern void *ptrHubAlloc;
extern void (*callbackCdReadSuccess)(struct LoadQueueSlot *);
extern b16 boolOpenWheelConfig;
extern s16 WheelConfigOption;
extern s16 gamepadID_OwnerRaceWheelConfig;
extern s16 raceWheelConfigOptionIndex;
extern s16 raceWheelConfigPageIndex;
extern s16 bossWeaponCooldown;
extern struct MetaDataBOSS *bossWeaponMeta;
extern SVec3 botCrashNavRot;
extern s32 vehicleCollisionImpactStrength;
extern s32 talkMaskXASamplePeak;
extern s32 talkMaskMaxMouthFrame;
extern u8 talkMask_boolDead;
extern MATRIX rotXYZ;
extern MATRIX rotXZ;
extern struct LoadQueueSlot queueSlots[LOAD_QUEUE_SLOT_COUNT];
extern struct QuadBlock *quadBlocksRendered[0x100];
extern char s_memcardFindGhostFile[0x20];
extern char memcardIcon_HeaderGHOST[0x40];
extern struct MemcardState g_memcardState;
extern Vec3 veh_physCrashForward;
extern MATRIX veh_physCrashMatrix;
extern char s_asphalt2_thisAppearsTwice[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_robotcar[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_lensflare[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_ghost_record_buffer[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_GhostTape_[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_LoadSampleBlock[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_lang_buffer[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_HUB_ALLOC[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_Patch_Table_Memory[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_circle[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_clod[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_dustpuff[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_smokering[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_sparkle[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_lightredoff[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_lightredon[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_lightgreenoff[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_lightgreenon[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_screen18[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_credit20[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_credit19[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_credit18[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_credit17[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_credit16[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_credit15[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_credit14[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_credit13[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_credit12[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_credit11[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_credit10[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_screen15[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_asphalt2[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_asphalt1[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_ThreadPool[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_InstancePool[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_SmallStackPool[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_MediumStackPool[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_LargeStackPool[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_ParticlePool[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_OscillatorPool[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_RainPool[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_RENDER_BUCKET_INSTANCE[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_Clip_Buffer[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_TRACKING[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_FOLLOWER[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_STARTTEXT[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_PathTo_SpyroExe[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_VlcTable[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_PathTo_Bigfile[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_timeString[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_LoadSave[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_loadsave[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_crystal1[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_fruitdisp[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_timebox1[] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_timeString_empty[0xC] CTR_PSX_MATCH_SECTION(".rdata");
extern char s_lapString[] CTR_PSX_MATCH_SECTION(".rdata");
extern struct UI_VsWaitRdata uiVsWait;

extern s16 CupCompletion_curr[] CTR_PSX_MATCH_SECTION(".data");
extern s16 CupCompletion_prev[] CTR_PSX_MATCH_SECTION(".data");
extern s16 UnlockBattleMap[] CTR_PSX_MATCH_SECTION(".data");
extern u8 matrixTableBaked;
extern char s_NOSCRUB[8] CTR_PSX_MATCH_SECTION(".data");
extern char s_ROAD[8] CTR_PSX_MATCH_SECTION(".data");
extern char s_SANDBAG[8] CTR_PSX_MATCH_SECTION(".data");
extern char s_RUBBER[8] CTR_PSX_MATCH_SECTION(".data");
extern char s_SOILD[8] CTR_PSX_MATCH_SECTION(".data");
extern char s_mud[4] CTR_PSX_MATCH_SECTION(".data");
extern char s_metal[8] CTR_PSX_MATCH_SECTION(".data");
extern char s_none[8] CTR_PSX_MATCH_SECTION(".data");
extern char s_snow[8] CTR_PSX_MATCH_SECTION(".data");
extern char s_track[8] CTR_PSX_MATCH_SECTION(".data");
extern char s_ice[4] CTR_PSX_MATCH_SECTION(".data");
extern char s_stone[8] CTR_PSX_MATCH_SECTION(".data");
extern char s_water[8] CTR_PSX_MATCH_SECTION(".data");
extern char s_wood[8] CTR_PSX_MATCH_SECTION(".data");
extern char s_grass[8] CTR_PSX_MATCH_SECTION(".data");
extern char s_dirt[8] CTR_PSX_MATCH_SECTION(".data");
extern char s_asphalt[8] CTR_PSX_MATCH_SECTION(".data");
extern char s_player[] CTR_PSX_MATCH_SECTION(".data");
extern char s_turbo1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_turbo2[] CTR_PSX_MATCH_SECTION(".data");
extern char s_doctor1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_bomb1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_shield[] CTR_PSX_MATCH_SECTION(".data");
extern char s_nitro1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_tnt1[] CTR_PSX_MATCH_SECTION(".data");
extern char s_beaker1[] CTR_PSX_MATCH_SECTION(".data");
extern u8 boolIsMaskThreadAlive;
extern char s_head[] CTR_PSX_MATCH_SECTION(".data");

#define GAME_ADV_PROGRESS (advProgress)
#define GAME_SAVE         (gameSave)
#define GAME_PROGRESS     (gameSave.progress)

#ifndef GAME_AUDIO_BANK_COUNT_LOAD_AFTER
#define GAME_AUDIO_BANK_COUNT_LOAD_AFTER(result, dependency) \
	do                                                       \
	{                                                        \
		(result) = numAudioBanks;                            \
		(void)(dependency);                                  \
	} while (0)
#endif

#ifndef GAME_TRACKER_SYMBOLIC
#define GAME_TRACKER_SYMBOLIC GAME_TRACKER
#endif

// NOTE(aalhendi): Retail sometimes rereads the pointer slot rather than reusing
// a cached tracker. Qualify the access, not the shared declaration.
#define GAME_TRACKER_RELOAD() (*(struct GameTracker *volatile *)&GAME_TRACKER)

#if defined(CTR_NATIVE)
#include <platform.h>
#endif

// Game declarations and GPU helpers that depend on the layout headers above.
#include <functions.h>
#include <gpu.h>

#if defined(CTR_NATIVE)
static inline void *CTR_PsyqMemmove(void *dest, const void *src, s32 count)
{
	// NOTE(aalhendi): Retail PSYQ memmove at 0x80077e38 returns
	// immediately for signed lengths <= 0. Host libc takes u32, so native
	// must preserve the signed PSYQ contract for retail-shaped game code.
	if (count <= 0)
	{
		return dest;
	}

	return memmove(dest, src, (u32)count);
}

#define memmove(dest, src, count) CTR_PsyqMemmove((dest), (src), (s32)(count))
#endif

#endif
