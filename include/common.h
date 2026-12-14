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
// globals. Matching supplies direct resident bindings before this header.
#ifndef GAME_TRACKER
#define GAME_TRACKER (g_gameTrackerPtr)
#endif
#ifdef CTR_NATIVE
// distToFinish as retail reads it through a null restart table: the halfword at 0x80000006.
#define CTR_LOW_MEMORY_DIST_TO_FINISH 0x275a
#endif

#ifndef GAME_LOAD_UI_COLOR_TABLE
#define GAME_LOAD_UI_COLOR_TABLE(result) ((result) = g_ptrColor)
#endif
// NOTE(aalhendi): MainDrawCb addresses the root-counter total absolutely on
// PSX while Timer.c overrides to .sbss.
extern s32 rcntTotalUnits CTR_PSX_MATCH_SECTION(".bss");
extern b16 boolHasLoadedOptions;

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
extern char s_PrimMem[];
extern char s_OTMem[];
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
extern char s_ot0[];
extern char s_ot1[];
extern char s_PLAYER[];
extern char s_PLYR[];
extern char s_ROBOT[];
extern char s_RBOT[];
extern char s_STATIC[];
extern char s_STAT[];
extern char s_MINE[];
extern char s_WARPPAD[];
extern char s_WRPD[];
extern char s_TRKG[];
extern char s_BURST[];
extern char s_BRST[];
extern char s_BLOWUP[];
extern char s_BLWP[];
extern char s_TURBO_again[];
extern char s_TRBO[];
extern char s_SPIDER[];
extern char s_SPDR[];
extern char s_FLWR[];
extern char s_STXT[];
extern char s_OTHER[];
extern char s_OTHR[];
extern char s_AKUAKU[];
extern char s_AKUU[];
extern char s_CAMERA[];
extern char s_CAMR[];
extern char s_HUD[];
extern char s_THUD[];
extern char s_PAUSE[];
extern char s_PAUS[];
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
extern char s_credit9[];
extern char s_credit8[];
extern char s_credit7[];
extern char s_credit6[];
extern char s_credit5[];
extern char s_credit4[];
extern char s_credit3[];
extern char s_credit2[];
extern char s_credit1[];
extern char s_ending2[];
extern char s_ending1[];
extern char s_ndi_needToRename[];
extern char s_garage1[];
extern char s_intro9[];
extern char s_intro8[];
extern char s_intro7[];
extern char s_intro6[];
extern char s_intro5[];
extern char s_intro4[];
extern char s_intro3[];
extern char s_intro2[];
extern char s_intro1[];
extern char s_hub5[];
extern char s_hub4[];
extern char s_hub3[];
extern char s_hub2[];
extern char s_hub1[];
extern char s_battle7[];
extern char s_battle6[];
extern char s_battle5[];
extern char s_battle4[];
extern char s_battle3[];
extern char s_battle2[];
extern char s_battle1[];
extern char s_secret2[];
extern char s_secret1[];
extern char s_space[];
extern char s_ice1[];
extern char s_labs1[];
extern char s_castle1[];
extern char s_cave1[];
extern char s_sewer1[];
extern char s_blimp1[];
extern char s_tube1[];
extern char s_temple2[];
extern char s_temple1[];
extern char s_island1[];
extern char s_desert2[];
extern char s_proto9[];
extern char s_proto8[];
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
extern char s_FILE[];
extern u8 levBigLodIndex[8] CTR_PSX_MATCH_SECTION(".data");
extern s32 boolFirstBoot;
extern char s_ndi[];
extern char s_ending[];
extern char s_intro[];
extern char s_screen[];
extern char s_garage[];
extern char s_hub[];
extern char s_credit[];
extern struct Model *modelMaskHints3D CTR_PSX_MATCH_SECTION(".data");
extern s32 langBufferSize;
extern char s_camera[];
extern char s_DCH[4] CTR_PSX_MATCH_SECTION(".data");
extern char s_SPN[4] CTR_PSX_MATCH_SECTION(".data");
extern char s_ITL[4] CTR_PSX_MATCH_SECTION(".data");
extern char s_GRM[4] CTR_PSX_MATCH_SECTION(".data");
extern char s_FRN[4] CTR_PSX_MATCH_SECTION(".data");
extern char s_ENG[4] CTR_PSX_MATCH_SECTION(".data");
extern char s_JPN[4] CTR_PSX_MATCH_SECTION(".data");
extern char s_XINF[];
extern char s_BLADE[];
extern char s_TURBO[];
extern char s_SPRING[];
extern char s_GATE[];
extern char s_NO_FUNC[];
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
extern char s_asphalt2_thisAppearsTwice[];
extern char s_robotcar[];
extern char s_lensflare[];
extern char s_ghost_record_buffer[];
extern char s_GhostTape_[];
extern char s_LoadSampleBlock[];
extern char s_lang_buffer[];
extern char s_HUB_ALLOC[];
extern char s_Patch_Table_Memory[];
extern char s_circle[];
extern char s_clod[];
extern char s_dustpuff[];
extern char s_smokering[];
extern char s_sparkle[];
extern char s_lightredoff[];
extern char s_lightredon[];
extern char s_lightgreenoff[];
extern char s_lightgreenon[];
extern char s_ThreadPool[];
extern char s_InstancePool[];
extern char s_SmallStackPool[];
extern char s_MediumStackPool[];
extern char s_LargeStackPool[];
extern char s_ParticlePool[];
extern char s_OscillatorPool[];
extern char s_RainPool[];
extern char s_RENDER_BUCKET_INSTANCE[];
extern char s_Clip_Buffer[];
extern char s_TRACKING[];
extern char s_FOLLOWER[];
extern char s_STARTTEXT[];
extern char s_PathTo_SpyroExe[];
extern char s_VlcTable[];
extern char s_PathTo_Bigfile[];
extern char s_timeString[];
extern char s_LoadSave[];
extern char s_loadsave[];
extern char s_crystal1[];
extern char s_fruitdisp[];
extern char s_timebox1[];
extern char s_timeString_empty[0xC];
extern char s_lapString[];
extern struct UI_VsWaitRdata uiVsWait;
#ifdef CTR_NATIVE
extern u32 g_nativeRenderBucketScratch[0x2000 / sizeof(u32)];
#endif

extern struct MetaDataCHAR MetaDataCharacters[0x10];
extern s16 g_characterIDs[8];
extern struct BakedGteMatrixTable bakedGteMath[BAKED_GTE_MATRIX_COUNT];
extern struct Scrub MetaDataScrub[7];
extern struct Terrain MetaDataTerrain[0x15];
extern struct MetaPhys g_metaPhys[65];
extern struct ParticleEmitter emSet_DirtLR[8];
extern struct ParticleEmitter emSet_GrassL[10];
extern struct ParticleEmitter emSet_GrassR[10];
extern struct ParticleEmitter emSet_SnowLR[6];
extern struct ParticleEmitter emSet_Exhaust_Water[7];
extern struct ParticleEmitter emSet_Exhaust_High[8];
extern struct ParticleEmitter emSet_Exhaust_Med[8];
extern struct ParticleEmitter emSet_Exhaust_Low[8];
extern struct ParticleEmitter emSet_GroundSparks[9];
extern struct ParticleEmitter emSet_WallSparks[9];
extern struct ParticleEmitter emSet_MudSplash[0xA];
extern struct ParticleEmitter emSet_BurnSmoke[8];
extern struct ParticleEmitter emSet_Falling[6];
extern struct ParticleEmitter emSet_Warpball[0xB];
extern struct ParticleEmitter emSet_Maskgrab[0x1C];
extern struct ParticleEmitter emSet_Warppad[0x8];
extern char RNG_itemSetRace1[0x14];
extern char RNG_itemSetRace2[0x34];
extern char RNG_itemSetRace3[0x14];
extern char RNG_itemSetRace4[0x14];
extern char RNG_itemSetBossrace[0x14];
extern char RNG_itemSetBattleDefault[0x14];
extern struct UiElement2D hudElements[7 * UI_HUD_SLOT_COUNT];
extern struct UiElement2D *g_hudStructPtr[4];
extern s16 trackerAnim1[8 * 2];
extern s16 trackerAnim2[0xb * 2];
extern s16 rankIconsDesired[8];
extern s16 rankIconsCurr[8];
extern s16 rankIconsTransitionTimer[8];
extern s16 trackerTimer[4] CTR_PSX_MATCH_SECTION(".data");
extern s16 trackerDist[4] CTR_PSX_MATCH_SECTION(".data");
extern s16 trackerType[4] CTR_PSX_MATCH_SECTION(".data");
extern struct MenuRow rowsRetryExit[3];
extern struct RectMenu menuRetryExit;
extern int RelicTime[3 * 18];
extern SVec2 uiMapArrowPos[3];
extern s32 uiMapArrowColors[2][3];
extern s16 stringIndexSuffix[8];
extern s16 battleScoreColor[4][4];
extern Point speedometerBG_vertData[2][14];
extern struct EndRaceQuipData endRaceQuips;
extern s16 advCupStringIndex[6];
extern s16 arcadeVsCupStringIndex[6];
extern int cupPositionPerPlayer[8];
extern int cupPointsPerPosition[8];
extern struct TrigTable g_trigApprox[0x400];
extern int memcardIcon_CrashHead[0x40];
extern int memcardIcon_Ghost[0x40];
extern int memcardIcon_PsyqHand[0x40];
extern struct MetaDataBOSS BossWeaponOxide[7 * 2];
extern struct MetaDataBOSS BossWeaponRoo[3 * 2];
extern struct MetaDataBOSS BossWeaponPapu[3 * 2];
extern struct MetaDataBOSS BossWeaponJoe[3 * 2];
extern struct MetaDataBOSS BossWeaponPinstripe[3 * 2];
extern struct MetaDataBOSS *bossWeaponMetaPtr[5];
extern char s_BASCUS_94426_SLOTS[0x14];
extern u8 memcardIcon_HeaderSLOTS[0x38];
extern struct RefreshCardGhostPatterns s_refreshCardGhostPatterns;
extern struct MenuRow rowsSaveGame[3];
extern struct RectMenu menuSaveGame;
extern struct RectMenu menuQueueLoadTrack;
extern MATRIX matrixTitleFlag;
extern int checkerFlagVariables[5];
extern s16 PlayerCommentBoxHeight[4] CTR_PSX_MATCH_SECTION(".data");
extern s16 PlayerCommentBoxY[4] CTR_PSX_MATCH_SECTION(".data");
extern int messageScreens[10];
extern struct MenuRow rowsGreenLoadSave[5];
extern struct RectMenu menuGreenLoadSave;
extern struct RectMenu menuFourAdvProfiles;
extern struct RectMenu menuGhostSelection;
extern struct RectMenu menuWarning2;
extern struct RectMenu menuSubmitName;
extern struct RectMenu menuQueueLoadHub;
extern struct MetaDataLoadSaveEntry MetaDataLoadSave[3 * 4];
extern s16 spinOffset_LoadSave[];
extern s16 lngIndex_LoadSave[4] CTR_PSX_MATCH_SECTION(".data");
extern struct MenuRow rowsOverwrite[3];
extern struct RectMenu menuOverwriteAdv;
extern struct RectMenu menuOverwriteGhost;
extern s16 lngStringsSaveLoadDelete[6];
extern u16 unicodeAscii[40];
extern int soundIndexArray[6];
extern DriverModelExtraSlot driverModelExtras[LOAD_DRIVER_MODEL_EXTRA_COUNT];
extern struct Model *g_podiumModels[8];
extern struct LoadQueueSlot g_loadCurrSlot;
extern u8 characterIDs_2P_AIs[LOAD_2P_AI_SET_COUNT][LOAD_2P_AI_SET_RACER_COUNT];
extern void *overlayCallbackFuncs[4];
extern struct MetaDataLEV metaDataLEV[0x41];
extern s16 BeatBossPrize[6];
extern int advCupTrackIDs[5 * 4];
extern s16 advHubTrackIDs[16];
extern struct AdventureCup AdvCups[5];
extern s16 lng_challenge[6];
extern struct ArcadeCup ArcadeCups[4];
extern struct RectMenu menuRacingWheelConfig;
extern struct MenuRow rowsQuit[3];
extern struct RectMenu menuQuit;
extern struct RacingWheelData g_rwd[4];
extern char kartHwlPath[0x14];
extern void *PtrClipBuffer[4];
extern s16 lngIndex_unused_multiplayerDirections[6];
extern s16 lngIndex_gamepadUnplugged[6];
extern s16 errorPosY[];
extern struct RaceWheelConfigOption raceConfig_DeadZone[4];
extern struct RaceWheelConfigOption raceConfig_Range[5];
extern u16 raceConfig_unk80084290[14];
extern u8 raceConfig_colors_arrows[0xc];
extern u8 raceConfig_colors_blueRect[0x18];
extern u8 jogConTriangleColors[0xc];
extern s16 unkNamcoGamepad_800842DC[0x30 / 2];
extern int gGT_gameMode1_VibPerPlayer[4];
extern s16 Options_StringIDs_Gamepads[6];
extern s16 Options_StringIDs_Audio[];
extern char Options_VolumeSlider_Colors[0x14];
extern struct OptionsHighlightBar Options_HighlightBar[9];
extern struct MenuRow rowsAdvHub[5];
extern struct RectMenu menuAdvHub;
extern struct MenuRow rowsAdvRace[5];
extern struct RectMenu menuAdvRace;
extern struct MenuRow rowsAdvCup[4];
extern struct RectMenu menuAdvCup;
extern struct MenuRow g_rowsBattle[8];
extern struct RectMenu g_menuBattle;
extern struct MenuRow rowsArcadeCup[4];
extern struct RectMenu menuArcadeCup;
extern struct MenuRow rowsArcadeRace[7];
extern struct RectMenu menuArcadeRace;
extern struct TimeTrialFlagBits bitIndex_timeTrialFlags_saveData CTR_PSX_MATCH_SECTION(".data");
extern struct TimeTrialFlagBits bitIndex_timeTrialFlags_flashingText CTR_PSX_MATCH_SECTION(".data");
extern u8 primMem_SizePerLEV_1P[0x1c];
extern u8 primMem_SizePerLEV_2P[0x1c];
extern u8 primMem_SizePerLEV_4P[0x1c];
extern SpuReverbAttr reverbParams[5];
extern int distortConst_Engine[0x100];
extern int distortConst_OtherFX[0x100];
extern u8 volumeLR[0x100];
extern u16 noteFrequency[0x6C];
extern u16 distortConst_Music[0x40];
extern void (*opcodeFunc[0xb])(struct SongSeq *);
extern int opcodeOffset[0xb];
extern struct HowlVoiceData voiceData[0x10];
extern int voiceSetPtr[0x10];
extern u8 g_voiceID[0x18];
extern u8 advHubSongSetBytes[0x14];
extern s16 nTropyXA[6];
extern char reverbMode[0x38];
extern char levBank_FX[0x20];
extern char levBank_Song[0x20];
extern u8 levAmbientSound[0x84];
extern struct BotsData g_botsData;
extern MATRIX g_identityMatrix;
extern struct ZoomData g_camZoomData[4];
extern s16 EndOfRace_Camera_Size[];
extern int Spin360_heightOffset_cameraPos[5];
extern int Spin360_heightOffset_driverPos[5];
extern char s_XA_ENG_XNF[0x10];
extern char s_XA_MUSIC[0x14];
extern char s_XA_ENG_EXTRA[0x18];
extern char s_XA_ENG_GAME[0x18];
extern char *xaLanguagePtrs[8];
extern struct AudioMeta audioMeta[3];
extern struct MetaDataMODEL MetaDataModels[NUM_MDM];
extern void *ptrRenderedQuadblockDestination_forEachPlayer[4];
extern void *ptrRenderedQuadblockDestination_again[4];
extern u32 g_colors[NUM_COLORS][4];
extern u32 *g_ptrColor[NUM_COLORS];
extern u16 ghostScrambleData[0x2ae];
extern s16 font_IconGroupID[FONT_NUM] CTR_PSX_MATCH_SECTION(".data");
extern s16 font_charPixWidth[];
extern s16 font_charPixHeight[];
extern s16 font_puncPixWidth[FONT_NUM] CTR_PSX_MATCH_SECTION(".data");
extern u8 font_characterIconID[0xE0];
extern s16 font_buttonScale[FONT_NUM] CTR_PSX_MATCH_SECTION(".data");
extern s16 font_buttonPixWidth[FONT_NUM] CTR_PSX_MATCH_SECTION(".data");
extern s16 font_buttonPixHeight[FONT_NUM] CTR_PSX_MATCH_SECTION(".data");
extern char font_indentIconID[FONT_NUM * 2] CTR_PSX_MATCH_SECTION(".data");
extern s16 font_indentPixDimensions[FONT_NUM * 2];
extern u16 pauseScreenStrip[0x10];
extern struct GamepadButtonMap gamepadMapBtn[20];

extern s16 CupCompletion_curr[];
extern s16 CupCompletion_prev[];
extern s16 UnlockBattleMap[];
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
extern char s_player[];
extern char s_turbo1[];
extern char s_turbo2[];
extern char s_doctor1[];
extern char s_bomb1[];
extern char s_shield[];
extern char s_nitro1[];
extern char s_tnt1[];
extern char s_beaker1[];
extern u8 boolIsMaskThreadAlive;
extern char s_head[];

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
