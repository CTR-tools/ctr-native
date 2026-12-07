#include "platform/native_checkpoint.h"

#include <common.h>
#include <macros.h>

#include <platform.h>
#include "ctr_scratchpad.h"
#include "platform/native_memory.h"
#include "platform/native_state.h"

#include <string.h>

#define NATIVE_CHECKPOINT_FOURCC(a, b, c, d) ((u32)(a) | ((u32)(b) << 8) | ((u32)(c) << 16) | ((u32)(d) << 24))

// NOTE(aalhendi): Whole-machine checkpoints are included after native memory
// and retail globals are defined, so they can snapshot the same process-local
// regions the game mutates.
#define NATIVE_CHECKPOINT_MAGIC              NATIVE_CHECKPOINT_FOURCC('C', 'T', 'R', 'C')
#define NATIVE_CHECKPOINT_VERSION            30u
#define NATIVE_CHECKPOINT_ADDRESS_RANGE_CAP  128u
#define NATIVE_CHECKPOINT_POINTER_SLOT_CAP   65536u
#define NATIVE_CHECKPOINT_CREDITS_STRING_CAP 4096u
#define NATIVE_CHECKPOINT_LNG_STRING_CAP     4096u

enum NativeCheckpointRegionKind
{
	NATIVE_CHECKPOINT_REGION_DATA = NATIVE_CHECKPOINT_FOURCC('D', 'A', 'T', 'A'),  // resident data globals
	NATIVE_CHECKPOINT_REGION_R230 = NATIVE_CHECKPOINT_FOURCC('R', '2', '3', '0'),  // main-menu overlay static data
	NATIVE_CHECKPOINT_REGION_D230 = NATIVE_CHECKPOINT_FOURCC('D', '2', '3', '0'),  // main-menu overlay data
	NATIVE_CHECKPOINT_REGION_V230 = NATIVE_CHECKPOINT_FOURCC('V', '2', '3', '0'),  // main-menu video BSS
	NATIVE_CHECKPOINT_REGION_R231 = NATIVE_CHECKPOINT_FOURCC('R', '2', '3', '1'),  // race/battle overlay static data
	NATIVE_CHECKPOINT_REGION_D231 = NATIVE_CHECKPOINT_FOURCC('D', '2', '3', '1'),  // race/battle overlay data
	NATIVE_CHECKPOINT_REGION_R232 = NATIVE_CHECKPOINT_FOURCC('R', '2', '3', '2'),  // adventure overlay static data
	NATIVE_CHECKPOINT_REGION_D232 = NATIVE_CHECKPOINT_FOURCC('D', '2', '3', '2'),  // adventure overlay data
	NATIVE_CHECKPOINT_REGION_CSTN = NATIVE_CHECKPOINT_FOURCC('C', 'S', 'T', 'N'),  // cutscene thread names
	NATIVE_CHECKPOINT_REGION_CSPN = NATIVE_CHECKPOINT_FOURCC('C', 'S', 'P', 'N'),  // podium names
	NATIVE_CHECKPOINT_REGION_CSIN = NATIVE_CHECKPOINT_FOURCC('C', 'S', 'I', 'N'),  // intro names
	NATIVE_CHECKPOINT_REGION_CSCN = NATIVE_CHECKPOINT_FOURCC('C', 'S', 'C', 'N'),  // credits names
	NATIVE_CHECKPOINT_REGION_D233 = NATIVE_CHECKPOINT_FOURCC('D', '2', '3', '3'),  // cutscene overlay mutable data
	NATIVE_CHECKPOINT_REGION_GAR3 = NATIVE_CHECKPOINT_FOURCC('G', 'A', 'R', '3'),  // garage runtime state
	NATIVE_CHECKPOINT_REGION_CRD3 = NATIVE_CHECKPOINT_FOURCC('C', 'R', 'D', '3'),  // credits runtime state
	NATIVE_CHECKPOINT_REGION_MPAK = NATIVE_CHECKPOINT_FOURCC('M', 'P', 'A', 'K'),  // mempack backing store
	NATIVE_CHECKPOINT_REGION_SCRP = NATIVE_CHECKPOINT_FOURCC('S', 'C', 'R', 'P'),  // PS1 scratchpad RAM
	NATIVE_CHECKPOINT_REGION_PMAP = NATIVE_CHECKPOINT_FOURCC('P', 'M', 'A', 'P'),  // native pointer-map relocation slots
	NATIVE_CHECKPOINT_REGION_NATS = NATIVE_CHECKPOINT_FOURCC('N', 'A', 'T', 'S'),  // native subsystem state bundle
	NATIVE_CHECKPOINT_REGION_GLOB = NATIVE_CHECKPOINT_FOURCC('G', 'L', 'O', 'B'),  // extracted standalone C globals
};

struct NativeCheckpointRegion
{
	u32 kind;
	u32 offset;
	u32 size;
};

struct NativeCheckpointAddressRange
{
	u32 kind;
	u32 start;
	u32 size;
};

struct NativeCheckpointPointerSlotRecord
{
	u32 slotRegion;
	u32 slotOffset;
};

struct NativeCheckpointPointerSlotState
{
	u32 count;
	u32 reserved[3];
	struct NativeCheckpointPointerSlotRecord records[NATIVE_CHECKPOINT_POINTER_SLOT_CAP];
};

enum NativeCheckpointFieldRelocationKind
{
	NATIVE_CHECKPOINT_FIELD_POINTER,
	NATIVE_CHECKPOINT_FIELD_IMAGE_POINTER,
	NATIVE_CHECKPOINT_FIELD_POINTER_OR_IMAGE,
};

struct NativeCheckpointFieldRelocation
{
	u32 offset;
	u32 kind;
};

#define NATIVE_CHECKPOINT_FIELD_PTR(type, field)          {OFFSETOF(type, field), NATIVE_CHECKPOINT_FIELD_POINTER}
#define NATIVE_CHECKPOINT_FIELD_IMAGE(type, field)        {OFFSETOF(type, field), NATIVE_CHECKPOINT_FIELD_IMAGE_POINTER}
#define NATIVE_CHECKPOINT_FIELD_PTR_OR_IMAGE(type, field) {OFFSETOF(type, field), NATIVE_CHECKPOINT_FIELD_POINTER_OR_IMAGE}

struct NativeCheckpointHeader
{
	u32 magic;
	u32 version;
	u32 size;
	u32 regionCount;
	struct PlatformMempackArena mempackArena;
	u32 psxRandSeed;
	s32 activeMempackIndex;
	u32 addressRangeCount;
	u32 codeAnchor;
	struct NativeCheckpointAddressRange addressRanges[NATIVE_CHECKPOINT_ADDRESS_RANGE_CAP];
	struct NativeCheckpointRegion regions[15];
};

struct NativeCheckpointGlobalSlot
{
	void *ptr;
	u32 size;
	u32 rangeKind;
};

// NOTE(aalhendi): Standalone C globals extracted out of monolithic sdata/data
// aggregates are serialized sequentially into NATIVE_CHECKPOINT_REGION_GLOB.
// Entries that can be pointed into also supply a FourCC rangeKind so pointer
// relocation tracks them across ASLR runs.
local_persist const struct NativeCheckpointGlobalSlot s_nativeCheckpointGlobals[] = {
    {&boolGhostsDrawing, (u32)sizeof(boolGhostsDrawing), 0u},
    {&boolGhostTooBigToSave, (u32)sizeof(boolGhostTooBigToSave), 0u},
    {&ghostOverflowTextTimer, (u32)sizeof(ghostOverflowTextTimer), 0u},
    {ptrGhostTape, (u32)sizeof(ptrGhostTape), 0u},
    {&ptrGhostTapePlaying, (u32)sizeof(ptrGhostTapePlaying), 0u},
    {&boolCanSaveGhost, (u32)sizeof(boolCanSaveGhost), 0u},
    {&boolReplayHumanGhost, (u32)sizeof(boolReplayHumanGhost), 0u},
    {&GhostRecording, (u32)sizeof(GhostRecording), 0u},
    {&wumpaShineTheta, (u32)sizeof(wumpaShineTheta), 0u},
    {&wumpaShineResult, (u32)sizeof(wumpaShineResult), 0u},
    {wumpaShineColor1, (u32)sizeof(wumpaShineColor1), 0u},
    {wumpaShineColor2, (u32)sizeof(wumpaShineColor2), 0u},
    {&relicTime_1min, (u32)sizeof(relicTime_1min), 0u},
    {&ptrRelic, (u32)sizeof(ptrRelic), 0u},
    {&relicTime_1ms, (u32)sizeof(relicTime_1ms), 0u},
    {&ptrHudCrystal, (u32)sizeof(ptrHudCrystal), 0u},
    {&ptrMenuCrystal, (u32)sizeof(ptrMenuCrystal), 0u},
    {&ptrHudT, (u32)sizeof(ptrHudT), 0u},
    {&ptrHudR, (u32)sizeof(ptrHudR), 0u},
    {&ptrHudC, (u32)sizeof(ptrHudC), 0u},
    {&ptrToken, (u32)sizeof(ptrToken), 0u},
    {&relicTime_10ms, (u32)sizeof(relicTime_10ms), 0u},
    {&ptrTimebox1, (u32)sizeof(ptrTimebox1), 0u},
    {&WrongWayDirection_bool, (u32)sizeof(WrongWayDirection_bool), 0u},
    {&relicTime_10sec, (u32)sizeof(relicTime_10sec), 0u},
    {&framesDrivingSameDirection, (u32)sizeof(framesDrivingSameDirection), 0u},
    {&relicTime_1sec, (u32)sizeof(relicTime_1sec), 0u},
    {lapMinuteUnits, (u32)sizeof(lapMinuteUnits), 0u},
    {lapCentisecondTens, (u32)sizeof(lapCentisecondTens), 0u},
    {lapCentisecondUnits, (u32)sizeof(lapCentisecondUnits), 0u},
    {lapSecondTens, (u32)sizeof(lapSecondTens), 0u},
    {lapSecondUnits, (u32)sizeof(lapSecondUnits), 0u},
    {&rcntTotalUnits, (u32)sizeof(rcntTotalUnits), 0u},
    {&boolHasLoadedOptions, (u32)sizeof(boolHasLoadedOptions), 0u},
    {&boolSaveCupProgress, (u32)sizeof(boolSaveCupProgress), 0u},
    {&stringIndexSaveCupProgress, (u32)sizeof(stringIndexSaveCupProgress), 0u},
    {&framesRemainingInMenu, (u32)sizeof(framesRemainingInMenu), 0u},
    {&menuRowHighlight_Green, (u32)sizeof(menuRowHighlight_Green), 0u},
    {&menuRowHighlight_Normal, (u32)sizeof(menuRowHighlight_Normal), 0u},
    {&AnyPlayerTap, (u32)sizeof(AnyPlayerTap), 0u},
    {&activeSubMenu, (u32)sizeof(activeSubMenu), 0u},
    {&AnyPlayerHold, (u32)sizeof(AnyPlayerHold), 0u},
    {ghostStrTrackTime, (u32)sizeof(ghostStrTrackTime), 0u},
    {buttonHeldPerPlayer, (u32)sizeof(buttonHeldPerPlayer), 0u},
    {buttonTapPerPlayer, (u32)sizeof(buttonTapPerPlayer), 0u},
    {&numAudioBanks, (u32)sizeof(numAudioBanks), 0u},
    {&bankLoadStage, (u32)sizeof(bankLoadStage), 0u},
    {&criticalSectionCount, (u32)sizeof(criticalSectionCount), 0u},
    {&numBackup_ChannelStats, (u32)sizeof(numBackup_ChannelStats), 0u},
    {&OptionSlider_BoolPlay, (u32)sizeof(OptionSlider_BoolPlay), 0u},
    {&OptionSlider_Index, (u32)sizeof(OptionSlider_Index), 0u},
    {&OptionSlider_soundID, (u32)sizeof(OptionSlider_soundID), 0u},
    {&songLoadStage, (u32)sizeof(songLoadStage), 0u},
    {&vol_FX, (u32)sizeof(vol_FX), 0u},
    {&ptrCseqHeader, (u32)sizeof(ptrCseqHeader), 0u},
    {&vol_Music, (u32)sizeof(vol_Music), 0u},
    {&vol_Voice, (u32)sizeof(vol_Voice), 0u},
    {&ptrHowlHeader, (u32)sizeof(ptrHowlHeader), 0u},
    {&boolStereoEnabled, (u32)sizeof(boolStereoEnabled), 0u},
    {&howl_metaEngineFX, (u32)sizeof(howl_metaEngineFX), 0u},
    {&howl_metaOtherFX, (u32)sizeof(howl_metaOtherFX), 0u},
    {&howl_spuAddrs, (u32)sizeof(howl_spuAddrs), 0u},
    {&howl_bankOffsets, (u32)sizeof(howl_bankOffsets), 0u},
    {&boolCanPlayVoicelines, (u32)sizeof(boolCanPlayVoicelines), 0u},
    {&audioState, (u32)sizeof(audioState), 0u},
    {&nTropyVoiceCount, (u32)sizeof(nTropyVoiceCount), 0u},
    {&cseqBoolPlay, (u32)sizeof(cseqBoolPlay), 0u},
    {&howlChainState, (u32)sizeof(howlChainState), 0u},
    {howlBanks, (u32)sizeof(howlBanks), NATIVE_CHECKPOINT_FOURCC('H', 'B', 'N', 'K')},
    {ChannelUpdateFlags, (u32)sizeof(ChannelUpdateFlags), 0u},
    {channelAttrNew, (u32)sizeof(channelAttrNew), 0u},
    {channelAttrCur, (u32)sizeof(channelAttrCur), 0u},
    {channelStatsCurr, (u32)sizeof(channelStatsCurr), 0u},
    {songSeq, (u32)sizeof(songSeq), NATIVE_CHECKPOINT_FOURCC('H', 'S', 'E', 'Q')},
    {&channelTaken, (u32)sizeof(channelTaken), 0u},
    {&channelFree, (u32)sizeof(channelFree), 0u},
    {howlSongBuffer, (u32)sizeof(howlSongBuffer), NATIVE_CHECKPOINT_FOURCC('H', 'S', 'B', 'F')},
    {songPool, (u32)sizeof(songPool), 0u},
    {&KartHWL_CdFile, (u32)sizeof(KartHWL_CdFile), NATIVE_CHECKPOINT_FOURCC('H', 'C', 'D', 'F')},
    {channelStatsPrev, (u32)sizeof(channelStatsPrev), NATIVE_CHECKPOINT_FOURCC('H', 'C', 'S', 'P')},
    {voicelineBackup, (u32)sizeof(voicelineBackup), 0u},
    {&Voiceline1, (u32)sizeof(Voiceline1), 0u},
    {&Voiceline2, (u32)sizeof(Voiceline2), 0u},
    {voicelinePool, (u32)sizeof(voicelinePool), NATIVE_CHECKPOINT_FOURCC('H', 'V', 'P', 'L')},
    {timeSet1, (u32)sizeof(timeSet1), 0u},
    {timeSet2, (u32)sizeof(timeSet2), 0u},
    {&soundFadeInput0, (u32)sizeof(soundFadeInput0), 0u},
    {&soundFadeInput1, (u32)sizeof(soundFadeInput1), 0u},
    {garageSoundPool, (u32)sizeof(garageSoundPool), 0u},
    {&unk_8008d73C_relatedToRowHighlighted, (u32)sizeof(unk_8008d73C_relatedToRowHighlighted), 0u},
    {&HwCARD_EvSpIOE, (u32)sizeof(HwCARD_EvSpIOE), 0u},
    {&SwCARD_EvSpIOE, (u32)sizeof(SwCARD_EvSpIOE), 0u},
    {&typeTimer, (u32)sizeof(typeTimer), 0u},
    {&ptrLoadSaveObj, (u32)sizeof(ptrLoadSaveObj), 0u},
    {&selectProfileMode, (u32)sizeof(selectProfileMode), 0u},
    {&selectProfileActionActive, (u32)sizeof(selectProfileActionActive), 0u},
    {&selectProfileExitToPrevious, (u32)sizeof(selectProfileExitToPrevious), 0u},
    {&selectProfileActionDone, (u32)sizeof(selectProfileActionDone), 0u},
    {&selectProfileOverwritePrompt, (u32)sizeof(selectProfileOverwritePrompt), 0u},
    {&selectProfileTimeoutPrompt, (u32)sizeof(selectProfileTimeoutPrompt), 0u},
    {&selectProfileTimerSaveComplete, (u32)sizeof(selectProfileTimerSaveComplete), 0u},
    {&selectProfileSubmitNameMode, (u32)sizeof(selectProfileSubmitNameMode), 0u},
    {&ptrDesiredMenu, (u32)sizeof(ptrDesiredMenu), 0u},
    {&unk_memcardRelated_8008d928, (u32)sizeof(unk_memcardRelated_8008d928), 0u},
    {&boolMemcardDataOutdated, (u32)sizeof(boolMemcardDataOutdated), 0u},
    {&unk8008d95c, (u32)sizeof(unk8008d95c), 0u},
    {&unk8008d964, (u32)sizeof(unk8008d964), 0u},
    {&boolAdvProfilesChecked, (u32)sizeof(boolAdvProfilesChecked), 0u},
    {&advProfileIndex, (u32)sizeof(advProfileIndex), 0u},
    {&memcardAction, (u32)sizeof(memcardAction), 0u},
    {&boolError, (u32)sizeof(boolError), 0u},
    {s_memcardFileCurr, (u32)sizeof(s_memcardFileCurr), 0u},
    {mempack, (u32)sizeof(mempack), NATIVE_CHECKPOINT_FOURCC('M', 'P', 'K', 'P')},
    {ghostFileNameFinal, (u32)sizeof(ghostFileNameFinal), NATIVE_CHECKPOINT_FOURCC('G', 'F', 'N', 'M')},
    {LoadSaveData, (u32)sizeof(LoadSaveData), NATIVE_CHECKPOINT_FOURCC('L', 'S', 'I', 'C')},
    {&advRng, (u32)sizeof(advRng), 0u},
    {&lastPathIndex, (u32)sizeof(lastPathIndex), 0u},
    {&bestHumanRank, (u32)sizeof(bestHumanRank), 0u},
    {&difficultyParamsHi, (u32)sizeof(difficultyParamsHi), 0u},
    {&difficultyParamsLo, (u32)sizeof(difficultyParamsLo), 0u},
    {accelerateOrder, (u32)sizeof(accelerateOrder), 0u},
    {&nav_ptrFirstPoint, (u32)sizeof(nav_ptrFirstPoint), 0u},
    {&nav_ptrLastPoint, (u32)sizeof(nav_ptrLastPoint), 0u},
    {&bestRobotRank, (u32)sizeof(bestRobotRank), 0u},
    {&nav_NumPointsOnPath, (u32)sizeof(nav_NumPointsOnPath), 0u},
    {&aiCollisionDelayFrameCount, (u32)sizeof(aiCollisionDelayFrameCount), 0u},
    {kartSpawnOrderArray, (u32)sizeof(kartSpawnOrderArray), 0u},
    {&doorAccessFlags, (u32)sizeof(doorAccessFlags), 0u},
    {&PLYROBJECTLIST, (u32)sizeof(PLYROBJECTLIST), 0u},
    {arcadeDiff, (u32)sizeof(arcadeDiff), NATIVE_CHECKPOINT_FOURCC('A', 'D', 'I', 'F')},
    {cupDiff, (u32)sizeof(cupDiff), NATIVE_CHECKPOINT_FOURCC('C', 'D', 'I', 'F')},
    {&blank_NavPath, (u32)sizeof(blank_NavPath), NATIVE_CHECKPOINT_FOURCC('B', 'N', 'V', 'H')},
    {NavPath_ptrNavFrameArray, (u32)sizeof(NavPath_ptrNavFrameArray), 0u},
    {NavPath_ptrHeader, (u32)sizeof(NavPath_ptrHeader), 0u},
    {navBotList, (u32)sizeof(navBotList), 0u},
    {&scratchpadStruct, (u32)sizeof(scratchpadStruct), 0u},
    {&pushBuffer_DecalMP, (u32)sizeof(pushBuffer_DecalMP), NATIVE_CHECKPOINT_FOURCC('P', 'B', 'M', 'P')},
    {&discMode, (u32)sizeof(discMode), 0u},
    {&boolUseDisc, (u32)sizeof(boolUseDisc), 0u},
    {&bool_XnfLoaded, (u32)sizeof(bool_XnfLoaded), 0u},
    {&XA_boolFinished, (u32)sizeof(XA_boolFinished), 0u},
    {&XA_MaxSampleIndex, (u32)sizeof(XA_MaxSampleIndex), 0u},
    {&XA_MaxSampleNumSaved, (u32)sizeof(XA_MaxSampleNumSaved), 0u},
    {&irqAddr, (u32)sizeof(irqAddr), 0u},
    {&XA_VolumeDeduct, (u32)sizeof(XA_VolumeDeduct), 0u},
    {&ptrArray_numSongs, (u32)sizeof(ptrArray_numSongs), 0u},
    {&ptrArray_firstSongIndex, (u32)sizeof(ptrArray_firstSongIndex), 0u},
    {&XA_CurrPos, (u32)sizeof(XA_CurrPos), 0u},
    {&countPass_CdTransferCallback, (u32)sizeof(countPass_CdTransferCallback), 0u},
    {&xa_numTypes, (u32)sizeof(xa_numTypes), 0u},
    {&XA_Playing_Index, (u32)sizeof(XA_Playing_Index), 0u},
    {&XA_Playing_Category, (u32)sizeof(XA_Playing_Category), 0u},
    {&ptrArray_XaSize, (u32)sizeof(ptrArray_XaSize), 0u},
    {&XA_PauseFrame, (u32)sizeof(XA_PauseFrame), 0u},
    {&XA_StartPos, (u32)sizeof(XA_StartPos), 0u},
    {&XA_MaxSampleValInArr, (u32)sizeof(XA_MaxSampleValInArr), 0u},
    {&XA_CurrOffset, (u32)sizeof(XA_CurrOffset), 0u},
    {&ptrArray_NumXAs, (u32)sizeof(ptrArray_NumXAs), 0u},
    {&unused_8008d700, (u32)sizeof(unused_8008d700), 0u},
    {&countPass_CdReadyCallback, (u32)sizeof(countPass_CdReadyCallback), 0u},
    {&XA_State, (u32)sizeof(XA_State), 0u},
    {&XA_VolumeBitshift, (u32)sizeof(XA_VolumeBitshift), 0u},
    {&XA_EndPos, (u32)sizeof(XA_EndPos), 0u},
    {&XA_MaxSampleVal, (u32)sizeof(XA_MaxSampleVal), 0u},
    {&ptrArray_XaCdPos, (u32)sizeof(ptrArray_XaCdPos), 0u},
    {&ptrArray_firstXaIndex, (u32)sizeof(ptrArray_firstXaIndex), 0u},
    {&countFail_CdSyncCallback, (u32)sizeof(countFail_CdSyncCallback), 0u},
    {&countFail_CdReadyCallback, (u32)sizeof(countFail_CdReadyCallback), 0u},
    {SpuDecodedBuf, (u32)sizeof(SpuDecodedBuf), 0u},
    {unused400, (u32)sizeof(unused400), 0u},
    {cdlFile_CdReady, (u32)sizeof(cdlFile_CdReady), 0u},
    {XA_MaxSampleValArr, (u32)sizeof(XA_MaxSampleValArr), 0u},
    {&voicelineCooldown, (u32)sizeof(voicelineCooldown), 0u},
    {&desiredXA_RaceIntroIndex, (u32)sizeof(desiredXA_RaceIntroIndex), 0u},
    {&desiredXA_FinalLapIndex, (u32)sizeof(desiredXA_FinalLapIndex), 0u},
    {&desiredXA_RaceEndIndex, (u32)sizeof(desiredXA_RaceEndIndex), 0u},
    {&boolNeedXASeek, (u32)sizeof(boolNeedXASeek), 0u},
    {&bankCount, (u32)sizeof(bankCount), 0u},
    {&bankPodiumStage, (u32)sizeof(bankPodiumStage), 0u},
    {&bankLoad54, (u32)sizeof(bankLoad54), 0u},
    {&cseqHighestIndex, (u32)sizeof(cseqHighestIndex), 0u},
    {&cseqTempo, (u32)sizeof(cseqTempo), 0u},
    {engineAudioDefaults, (u32)sizeof(engineAudioDefaults), 0u},
    {engineDistanceDefaults, (u32)sizeof(engineDistanceDefaults), 0u},
    {enginePanDefaults, (u32)sizeof(enginePanDefaults), 0u},
    {&levelAudioInvalidSpawn, (u32)sizeof(levelAudioInvalidSpawn), 0u},
    {&musicLoadInProgress, (u32)sizeof(musicLoadInProgress), 0u},
    {&musicLoadStage, (u32)sizeof(musicLoadStage), 0u},
    {&lastFeedbackFrame, (u32)sizeof(lastFeedbackFrame), 0u},
    {&ptrActiveHighScoreEntry, (u32)sizeof(ptrActiveHighScoreEntry), 0u},
    {&lngFile, (u32)sizeof(lngFile), 0u},
    {&instMaskHints3D, (u32)sizeof(instMaskHints3D), 0u},
    {&ptrBigfile1, (u32)sizeof(ptrBigfile1), 0u},
    {&AkuAkuHintState, (u32)sizeof(AkuAkuHintState), 0u},
    {&lngStrings, (u32)sizeof(lngStrings), 0u},
    {&videoSTR_src_vramRect, (u32)sizeof(videoSTR_src_vramRect), 0u},
    {&boolDraw3D_AdvMask, (u32)sizeof(boolDraw3D_AdvMask), 0u},
    {&errorMessagePosIndex, (u32)sizeof(errorMessagePosIndex), 0u},
    {&videoSTR_dst_vramX, (u32)sizeof(videoSTR_dst_vramX), 0u},
    {&videoSTR_dst_vramY, (u32)sizeof(videoSTR_dst_vramY), 0u},
    {&boolSoundPaused, (u32)sizeof(boolSoundPaused), 0u},
    {&ptrActiveMenu, (u32)sizeof(ptrActiveMenu), 0u},
    {&advCharSelectIndex_curr, (u32)sizeof(advCharSelectIndex_curr), 0u},
    {&advCharSelectIndex_prev, (u32)sizeof(advCharSelectIndex_prev), 0u},
    {&uselessLapRowCopy, (u32)sizeof(uselessLapRowCopy), 0u},
    {&trackSelBackup, (u32)sizeof(trackSelBackup), 0u},
    {&characterSelectFlags, (u32)sizeof(characterSelectFlags), 0u},
    {teamOfEachPlayer, (u32)sizeof(teamOfEachPlayer), 0u},
    {&mainMenuState, (u32)sizeof(mainMenuState), 0u},
    {&demoModeIndex, (u32)sizeof(demoModeIndex), 0u},
    {&flags_timeTrialEndOfRace, (u32)sizeof(flags_timeTrialEndOfRace), 0u},
    {&blank_debug_DispEnv, (u32)sizeof(blank_debug_DispEnv), 0u},
    {battleSettings, (u32)sizeof(battleSettings), 0u},
    {characterIDs_backup, (u32)sizeof(characterIDs_backup), 0u},
    {&memcardFileSize, (u32)sizeof(memcardFileSize), 0u},
    {&memoryCard_SizeRemaining, (u32)sizeof(memoryCard_SizeRemaining), 0u},
    {&crc16_checkpoint_byteIndex, (u32)sizeof(crc16_checkpoint_byteIndex), 0u},
    {&HwCARD_EvSpERROR, (u32)sizeof(HwCARD_EvSpERROR), 0u},
    {&memcardSlot, (u32)sizeof(memcardSlot), 0u},
    {&HwCARD_EvSpNEW, (u32)sizeof(HwCARD_EvSpNEW), 0u},
    {&SwCARD_EvSpNEW, (u32)sizeof(SwCARD_EvSpNEW), 0u},
    {&SwCARD_EvSpERROR, (u32)sizeof(SwCARD_EvSpERROR), 0u},
    {&memcardStatusFlags, (u32)sizeof(memcardStatusFlags), 0u},
    {&crc16_checkpoint_status, (u32)sizeof(crc16_checkpoint_status), 0u},
    {&memcardIconSize, (u32)sizeof(memcardIconSize), 0u},
    {&HwCARD_EvSpTIMOUT, (u32)sizeof(HwCARD_EvSpTIMOUT), 0u},
    {&SwCARD_EvSpTIMOUT, (u32)sizeof(SwCARD_EvSpTIMOUT), 0u},
    {&frameCounter, (u32)sizeof(frameCounter), 0u},
    {&gameSave, (u32)sizeof(gameSave), NATIVE_CHECKPOINT_FOURCC('G', 'S', 'A', 'V')},
    {&advProgress, (u32)sizeof(advProgress), 0u},
    {&matrixTableBaked, (u32)sizeof(matrixTableBaked), 0u},
    {&boolIsMaskThreadAlive, (u32)sizeof(boolIsMaskThreadAlive), 0u},
    {&boolOpenTokenRelicMenu, (u32)sizeof(boolOpenTokenRelicMenu), 0u},
    {&ptrPushBufferUI, (u32)sizeof(ptrPushBufferUI), 0u},
    {&ptrFruitDisp, (u32)sizeof(ptrFruitDisp), 0u},
    {&menuReadyToPass, (u32)sizeof(menuReadyToPass), 0u},
    {raceClockStr, 8u, 0u},
    {s_Ln, 4u, 0u},
    {s_printDividing, 4u, 0u},
    {s_spacebar, 4u, 0u},
    {&framesSinceRaceEnded, (u32)sizeof(framesSinceRaceEnded), 0u},
    {&Battle_EndOfRace, (u32)sizeof(Battle_EndOfRace), 0u},
    {&numIconsEOR, (u32)sizeof(numIconsEOR), 0u},
    {&PtrMempack, (u32)sizeof(PtrMempack), 0u},
    {&randomNumber, (u32)sizeof(randomNumber), 0u},
    {&bossPathRequestTimer, (u32)sizeof(bossPathRequestTimer), 0u},
    {&bossPathRequestPhase, (u32)sizeof(bossPathRequestPhase), 0u},
    {&bossJuiceCounter, (u32)sizeof(bossJuiceCounter), 0u},
    {&battleSetupExpandMenu, (u32)sizeof(battleSetupExpandMenu), 0u},
    {&battleSetupRowHighlighted, (u32)sizeof(battleSetupRowHighlighted), 0u},
    {&battleSetupWeaponHighlighted, (u32)sizeof(battleSetupWeaponHighlighted), 0u},
    {&RaceFlag_AnimationType, (u32)sizeof(RaceFlag_AnimationType), 0u},
    {&RaceFlag_Position, (u32)sizeof(RaceFlag_Position), 0u},
    {&RaceFlag_TransitionSpeed, (u32)sizeof(RaceFlag_TransitionSpeed), 0u},
    {&RaceFlag_CanDraw, (u32)sizeof(RaceFlag_CanDraw), 0u},
    {&RaceFlag_DrawInitialized, (u32)sizeof(RaceFlag_DrawInitialized), 0u},
    {&RaceFlag_DrawOrder, (u32)sizeof(RaceFlag_DrawOrder), 0u},
    {&RaceFlag_LoadingTextAnimFrame, (u32)sizeof(RaceFlag_LoadingTextAnimFrame), 0u},
    {&RaceFlag_Transition, (u32)sizeof(RaceFlag_Transition), 0u},
    {&RaceFlag_ElapsedTime, (u32)sizeof(RaceFlag_ElapsedTime), 0u},
    {&RaceFlag_CopyLoadStage, (u32)sizeof(RaceFlag_CopyLoadStage), 0u},
    {&ptrToMemcardBuffer1, (u32)sizeof(ptrToMemcardBuffer1), 0u},
    {&ptrToMemcardBuffer2, (u32)sizeof(ptrToMemcardBuffer2), 0u},
    {&mcStart, (u32)sizeof(mcStart), 0u},
    {&mcScreenText, (u32)sizeof(mcScreenText), 0u},
    {memcardBytes, (u32)sizeof(memcardBytes), NATIVE_CHECKPOINT_FOURCC('M', 'C', 'B', 'F')},
    {finalLapTextTimer, (u32)sizeof(finalLapTextTimer), 0u},
    {&TurboDisplayPos_Only1P, (u32)sizeof(TurboDisplayPos_Only1P), 0u},
    {&numPlayersFinishedRace, (u32)sizeof(numPlayersFinishedRace), 0u},
    {&g_gameTrackerPtr, (u32)sizeof(g_gameTrackerPtr), 0u},
    {&g_gamepadsPtr, (u32)sizeof(g_gamepadsPtr), 0u},
    {&vsyncTillFlip, (u32)sizeof(vsyncTillFlip), 0u},
    {&boolPlayVideoSTR, (u32)sizeof(boolPlayVideoSTR), 0u},
    {&AkuHint_RequestedHint, (u32)sizeof(AkuHint_RequestedHint), 0u},
    {&AkuHint_boolInterruptWarppad, (u32)sizeof(AkuHint_boolInterruptWarppad), 0u},
    {&raceWheelConfigDisplayValue, (u32)sizeof(raceWheelConfigDisplayValue), 0u},
    {&MainDrawCb_DrawSyncPtr, (u32)sizeof(MainDrawCb_DrawSyncPtr), 0u},
    {&ptrVlcTable, (u32)sizeof(ptrVlcTable), 0u},
    {&bool_IsLoaded_VlcTable, (u32)sizeof(bool_IsLoaded_VlcTable), 0u},
    {&memcard_stage, (u32)sizeof(memcard_stage), 0u},
    {&memcard_ptrStart, (u32)sizeof(memcard_ptrStart), 0u},
    {&memcard_fd, (u32)sizeof(memcard_fd), 0u},
    {&memcard_remainingAttempts, (u32)sizeof(memcard_remainingAttempts), 0u},
    {&g_gamepadSystem, (u32)sizeof(g_gamepadSystem), NATIVE_CHECKPOINT_FOURCC('G', 'P', 'A', 'D')},
    {&g_gameTracker, (u32)sizeof(g_gameTracker), NATIVE_CHECKPOINT_FOURCC('G', 'T', 'R', 'K')},
    {&mainGameState, (u32)sizeof(mainGameState), 0u},
    {&g_loadingStage, (u32)sizeof(g_loadingStage), 0u},
    {&g_loadingLevIdToLoad, (u32)sizeof(g_loadingLevIdToLoad), 0u},
    {&g_loadingAddBitsConfig0, (u32)sizeof(g_loadingAddBitsConfig0), 0u},
    {&g_loadingRemBitsConfig0, (u32)sizeof(g_loadingRemBitsConfig0), 0u},
    {&g_loadingAddBitsConfig8, (u32)sizeof(g_loadingAddBitsConfig8), 0u},
    {&g_loadingRemBitsConfig8, (u32)sizeof(g_loadingRemBitsConfig8), 0u},
    {&numLngStrings, (u32)sizeof(numLngStrings), 0u},
    {&audioRNG, (u32)sizeof(audioRNG), 0u},
    {&boolAudioEnabled, (u32)sizeof(boolAudioEnabled), 0u},
    {&ptrMPK, (u32)sizeof(ptrMPK), 0u},
    {&ptrLevelFile, (u32)sizeof(ptrLevelFile), 0u},
    {&PatchMem_Ptr, (u32)sizeof(PatchMem_Ptr), 0u},
    {&PatchMem_Size, (u32)sizeof(PatchMem_Size), 0u},
    {&g_loadBookmarkID, (u32)sizeof(g_loadBookmarkID), 0u},
    {&ptrBigfileCdPos_2, (u32)sizeof(ptrBigfileCdPos_2), 0u},
    {&queueReady, (u32)sizeof(queueReady), 0u},
    {&queueRetry, (u32)sizeof(queueRetry), 0u},
    {&g_loadQueueLength, (u32)sizeof(g_loadQueueLength), 0u},
    {&load_inProgress, (u32)sizeof(load_inProgress), 0u},
    {&frameFinishedVRAM, (u32)sizeof(frameFinishedVRAM), 0u},
    {&boolFirstBoot, (u32)sizeof(boolFirstBoot), 0u},
    {&modelMaskHints3D, (u32)sizeof(modelMaskHints3D), 0u},
    {&arcade_difficultyParams, (u32)sizeof(arcade_difficultyParams), 0u},
    {&cup_difficultyParams, (u32)sizeof(cup_difficultyParams), 0u},
    {driver_pathIndexIDs, (u32)sizeof(driver_pathIndexIDs), 0u},
    {&boolDebugDispEnv, (u32)sizeof(boolDebugDispEnv), 0u},
    {&LevClearColorR, (u32)sizeof(LevClearColorR), 0u},
    {&LevClearColorG, (u32)sizeof(LevClearColorG), 0u},
    {&LevClearColorB, (u32)sizeof(LevClearColorB), 0u},
    {&HudAndDebugFlags, (u32)sizeof(HudAndDebugFlags), 0u},
    {&trafficLightsTimer_prevFrame, (u32)sizeof(trafficLightsTimer_prevFrame), 0u},
    {PausePtrsVRAM_Texture, (u32)sizeof(PausePtrsVRAM_Texture), 0u},
    {PausePtrsVRAM_RawStrip, (u32)sizeof(PausePtrsVRAM_RawStrip), 0u},
    {PausePtrsVRAM_PackedStrip, (u32)sizeof(PausePtrsVRAM_PackedStrip), 0u},
    {&pause_backup_renderFlags, (u32)sizeof(pause_backup_renderFlags), 0u},
    {&pause_backup_hudFlags, (u32)sizeof(pause_backup_hudFlags), 0u},
    {&pause_state, (u32)sizeof(pause_state), 0u},
    {&debugFont_u, (u32)sizeof(debugFont_u), 0u},
    {&debugFont_v, (u32)sizeof(debugFont_v), 0u},
    {&debugFont_clut, (u32)sizeof(debugFont_clut), 0u},
    {&debugFont_tpage, (u32)sizeof(debugFont_tpage), 0u},
    {&countSounds, (u32)sizeof(countSounds), 0u},
    {&curReverb, (u32)sizeof(curReverb), 0u},
    {&audioAllocSize, (u32)sizeof(audioAllocSize), 0u},
    {&numAudioSectors, (u32)sizeof(numAudioSectors), 0u},
    {&g_audioAllocPtr, (u32)sizeof(g_audioAllocPtr), 0u},
    {&bankSectorOffset, (u32)sizeof(bankSectorOffset), 0u},
    {&bankFlags, (u32)sizeof(bankFlags), 0u},
    {&ptrLastBank, (u32)sizeof(ptrLastBank), 0u},
    {&ptrSampleBlock1, (u32)sizeof(ptrSampleBlock1), 0u},
    {&ptrSampleBlock2, (u32)sizeof(ptrSampleBlock2), 0u},
    {&currentVolume, (u32)sizeof(currentVolume), 0u},
    {&storedVolume, (u32)sizeof(storedVolume), 0u},
    {&boolStoringVolume, (u32)sizeof(boolStoringVolume), 0u},
    {&songSectorOffset, (u32)sizeof(songSectorOffset), 0u},
    {&ptrCseqSongStartOffset, (u32)sizeof(ptrCseqSongStartOffset), 0u},
    {&ptrCseqShortSamples, (u32)sizeof(ptrCseqShortSamples), 0u},
    {&ptrCseqSongData, (u32)sizeof(ptrCseqSongData), 0u},
    {&howl_endOfHowl, (u32)sizeof(howl_endOfHowl), 0u},
    {&howl_songOffsets, (u32)sizeof(howl_songOffsets), 0u},
    {&ptrCseqLongSamples, (u32)sizeof(ptrCseqLongSamples), 0u},
    {&boolCanPlayWrongWaySFX, (u32)sizeof(boolCanPlayWrongWaySFX), 0u},
    {&g_loadLevelLOD, (u32)sizeof(g_loadLevelLOD), 0u},
    {&g_loadLevelID, (u32)sizeof(g_loadLevelID), 0u},
    {&howlChain_cdlFile, (u32)sizeof(howlChain_cdlFile), 0u},
    {&howlChain_ptrDest, (u32)sizeof(howlChain_ptrDest), 0u},
    {&howlChain_firstSector, (u32)sizeof(howlChain_firstSector), 0u},
    {&howlChain_numSector, (u32)sizeof(howlChain_numSector), 0u},
    {&ptrHubAlloc, (u32)sizeof(ptrHubAlloc), 0u},
    {&callbackCdReadSuccess, (u32)sizeof(callbackCdReadSuccess), 0u},
    {&boolOpenWheelConfig, (u32)sizeof(boolOpenWheelConfig), 0u},
    {&WheelConfigOption, (u32)sizeof(WheelConfigOption), 0u},
    {&gamepadID_OwnerRaceWheelConfig, (u32)sizeof(gamepadID_OwnerRaceWheelConfig), 0u},
    {&raceWheelConfigOptionIndex, (u32)sizeof(raceWheelConfigOptionIndex), 0u},
    {&raceWheelConfigPageIndex, (u32)sizeof(raceWheelConfigPageIndex), 0u},
    {&bossWeaponCooldown, (u32)sizeof(bossWeaponCooldown), 0u},
    {&bossWeaponMeta, (u32)sizeof(bossWeaponMeta), 0u},
    {&botCrashNavRot, (u32)sizeof(botCrashNavRot), 0u},
    {&vehicleCollisionImpactStrength, (u32)sizeof(vehicleCollisionImpactStrength), 0u},
    {&talkMaskXASamplePeak, (u32)sizeof(talkMaskXASamplePeak), 0u},
    {&talkMaskMaxMouthFrame, (u32)sizeof(talkMaskMaxMouthFrame), 0u},
    {&talkMask_boolDead, (u32)sizeof(talkMask_boolDead), 0u},
    {&rotXYZ, (u32)sizeof(rotXYZ), 0u},
    {&rotXZ, (u32)sizeof(rotXZ), 0u},
    {queueSlots, (u32)sizeof(queueSlots), 0u},
    {quadBlocksRendered, (u32)sizeof(quadBlocksRendered), NATIVE_CHECKPOINT_FOURCC('Q', 'B', 'R', 'N')},
    {s_memcardFindGhostFile, (u32)sizeof(s_memcardFindGhostFile), NATIVE_CHECKPOINT_FOURCC('M', 'F', 'G', 'F')},
    {memcardIcon_HeaderGHOST, (u32)sizeof(memcardIcon_HeaderGHOST), NATIVE_CHECKPOINT_FOURCC('M', 'C', 'I', 'H')},
    {&g_memcardState, (u32)sizeof(g_memcardState), NATIVE_CHECKPOINT_FOURCC('M', 'C', 'S', 'T')},
    {&veh_physCrashForward, (u32)sizeof(veh_physCrashForward), 0u},
    {&veh_physCrashMatrix, (u32)sizeof(veh_physCrashMatrix), 0u},
    {s_timeString_empty, (u32)sizeof(s_timeString_empty), NATIVE_CHECKPOINT_FOURCC('T', 'S', 'T', 'R')},
    {g_nativeRenderBucketScratch, (u32)sizeof(g_nativeRenderBucketScratch), NATIVE_CHECKPOINT_FOURCC('R', 'B', 'S', 'C')},
    {g_characterIDs, (u32)sizeof(g_characterIDs), NATIVE_CHECKPOINT_FOURCC('C', 'I', 'D', 'S')},
    {rankIconsDesired, (u32)sizeof(rankIconsDesired), 0u},
    {rankIconsCurr, (u32)sizeof(rankIconsCurr), 0u},
    {rankIconsTransitionTimer, (u32)sizeof(rankIconsTransitionTimer), 0u},
    {trackerTimer, (u32)sizeof(trackerTimer), 0u},
    {trackerDist, (u32)sizeof(trackerDist), 0u},
    {trackerType, (u32)sizeof(trackerType), 0u},
    {&menuRetryExit, (u32)sizeof(menuRetryExit), NATIVE_CHECKPOINT_FOURCC('R', 'T', 'R', 'Y')},
    {&endRaceQuips, (u32)sizeof(endRaceQuips), NATIVE_CHECKPOINT_FOURCC('Q', 'U', 'I', 'P')},
    {cupPositionPerPlayer, (u32)sizeof(cupPositionPerPlayer), 0u},
    {memcardIcon_PsyqHand, (u32)sizeof(memcardIcon_PsyqHand), 0u},
    {BossWeaponOxide, (u32)sizeof(BossWeaponOxide), NATIVE_CHECKPOINT_FOURCC('B', 'W', 'O', 'X')},
    {BossWeaponRoo, (u32)sizeof(BossWeaponRoo), NATIVE_CHECKPOINT_FOURCC('B', 'W', 'R', 'O')},
    {BossWeaponPapu, (u32)sizeof(BossWeaponPapu), NATIVE_CHECKPOINT_FOURCC('B', 'W', 'P', 'A')},
    {BossWeaponJoe, (u32)sizeof(BossWeaponJoe), NATIVE_CHECKPOINT_FOURCC('B', 'W', 'J', 'O')},
    {BossWeaponPinstripe, (u32)sizeof(BossWeaponPinstripe), NATIVE_CHECKPOINT_FOURCC('B', 'W', 'P', 'S')},
    {&s_refreshCardGhostPatterns, (u32)sizeof(s_refreshCardGhostPatterns), NATIVE_CHECKPOINT_FOURCC('G', 'S', 'T', 'R')},
    {checkerFlagVariables, (u32)sizeof(checkerFlagVariables), 0u},
    {&menuSaveGame, (u32)sizeof(menuSaveGame), NATIVE_CHECKPOINT_FOURCC('M', 'S', 'A', 'V')},
    {&menuQueueLoadTrack, (u32)sizeof(menuQueueLoadTrack), NATIVE_CHECKPOINT_FOURCC('M', 'Q', 'L', 'T')},
    {&menuGreenLoadSave, (u32)sizeof(menuGreenLoadSave), NATIVE_CHECKPOINT_FOURCC('M', 'G', 'L', 'S')},
    {&menuFourAdvProfiles, (u32)sizeof(menuFourAdvProfiles), NATIVE_CHECKPOINT_FOURCC('M', 'F', 'A', 'P')},
    {&menuGhostSelection, (u32)sizeof(menuGhostSelection), NATIVE_CHECKPOINT_FOURCC('M', 'G', 'H', 'S')},
    {&menuWarning2, (u32)sizeof(menuWarning2), NATIVE_CHECKPOINT_FOURCC('M', 'W', 'R', '2')},
    {&menuSubmitName, (u32)sizeof(menuSubmitName), NATIVE_CHECKPOINT_FOURCC('M', 'S', 'B', 'N')},
    {&menuQueueLoadHub, (u32)sizeof(menuQueueLoadHub), NATIVE_CHECKPOINT_FOURCC('M', 'Q', 'L', 'H')},
    {&menuOverwriteAdv, (u32)sizeof(menuOverwriteAdv), NATIVE_CHECKPOINT_FOURCC('M', 'O', 'V', 'A')},
    {&menuOverwriteGhost, (u32)sizeof(menuOverwriteGhost), NATIVE_CHECKPOINT_FOURCC('M', 'O', 'V', 'G')},
    {driverModelExtras, (u32)sizeof(driverModelExtras), NATIVE_CHECKPOINT_FOURCC('D', 'M', 'E', 'X')},
    {g_podiumModels, (u32)sizeof(g_podiumModels), NATIVE_CHECKPOINT_FOURCC('P', 'D', 'M', 'D')},
    {&g_loadCurrSlot, (u32)sizeof(g_loadCurrSlot), NATIVE_CHECKPOINT_FOURCC('L', 'C', 'S', 'L')},
    {g_rwd, (u32)sizeof(g_rwd), NATIVE_CHECKPOINT_FOURCC('R', 'W', 'D', 'A')},
    {PtrClipBuffer, (u32)sizeof(PtrClipBuffer), 0u},
    {Options_HighlightBar, (u32)sizeof(Options_HighlightBar), 0u},
    {rowsAdvHub, (u32)sizeof(rowsAdvHub), NATIVE_CHECKPOINT_FOURCC('R', 'A', 'H', 'B')},
    {&menuRacingWheelConfig, (u32)sizeof(menuRacingWheelConfig), NATIVE_CHECKPOINT_FOURCC('M', 'R', 'W', 'C')},
    {&menuQuit, (u32)sizeof(menuQuit), NATIVE_CHECKPOINT_FOURCC('M', 'Q', 'U', 'I')},
    {&menuAdvHub, (u32)sizeof(menuAdvHub), NATIVE_CHECKPOINT_FOURCC('M', 'A', 'H', 'B')},
    {&menuAdvRace, (u32)sizeof(menuAdvRace), NATIVE_CHECKPOINT_FOURCC('M', 'A', 'R', 'C')},
    {&menuAdvCup, (u32)sizeof(menuAdvCup), NATIVE_CHECKPOINT_FOURCC('M', 'A', 'C', 'P')},
    {&g_menuBattle, (u32)sizeof(g_menuBattle), NATIVE_CHECKPOINT_FOURCC('M', 'B', 'A', 'T')},
    {&menuArcadeCup, (u32)sizeof(menuArcadeCup), NATIVE_CHECKPOINT_FOURCC('M', 'A', 'C', 'C')},
    {&menuArcadeRace, (u32)sizeof(menuArcadeRace), NATIVE_CHECKPOINT_FOURCC('M', 'A', 'R', 'A')},
};

internal int NativeCheckpoint_GetGlobalsSize(void)
{
	u32 total = 0;

	for (u32 i = 0; i < len(s_nativeCheckpointGlobals); i++)
	{
		total += s_nativeCheckpointGlobals[i].size;
	}

	return (int)total;
}

internal int NativeCheckpoint_CaptureGlobals(void *dst, int dstSize)
{
	u8 *cursor = (u8 *)dst;
	int expected = NativeCheckpoint_GetGlobalsSize();

	if ((dst == NULL) || (dstSize != expected))
	{
		return 0;
	}

	for (u32 i = 0; i < len(s_nativeCheckpointGlobals); i++)
	{
		memcpy(cursor, s_nativeCheckpointGlobals[i].ptr, s_nativeCheckpointGlobals[i].size);
		cursor += s_nativeCheckpointGlobals[i].size;
	}

	return 1;
}

internal int NativeCheckpoint_RestoreGlobals(const void *src, int srcSize)
{
	const u8 *cursor = (const u8 *)src;
	int expected = NativeCheckpoint_GetGlobalsSize();

	if ((src == NULL) || (srcSize != expected))
	{
		return 0;
	}

	for (u32 i = 0; i < len(s_nativeCheckpointGlobals); i++)
	{
		memcpy(s_nativeCheckpointGlobals[i].ptr, cursor, s_nativeCheckpointGlobals[i].size);
		cursor += s_nativeCheckpointGlobals[i].size;
	}

	return 1;
}

global_variable void *s_nativeCheckpointPointerSlots[NATIVE_CHECKPOINT_POINTER_SLOT_CAP];
global_variable u32 s_nativeCheckpointPointerSlotCount;

internal int NativeCheckpoint_InitHeader(struct NativeCheckpointHeader *header);

internal u32 NativeCheckpoint_Align4(u32 value)
{
	return (value + 3u) & ~3u;
}

internal b32 NativeCheckpoint_PtrToU32(const void *ptr, u32 *out)
{
	uintptr_t value = (uintptr_t)ptr;

	if ((ptr == NULL) || (out == NULL) || (value > 0xffffffffu))
	{
		return 0;
	}

	*out = (u32)value;
	return 1;
}

internal b32 NativeCheckpoint_ReadU32Slot(const void *slot, u32 *out)
{
	if ((slot == NULL) || (out == NULL))
	{
		return 0;
	}

	memcpy(out, slot, sizeof(*out));
	return 1;
}

internal void NativeCheckpoint_WriteU32Slot(void *slot, u32 value)
{
	if (slot != NULL)
	{
		memcpy(slot, &value, sizeof(value));
	}
}

void NativeCheckpoint_OnMempackArenaReset(void)
{
	s_nativeCheckpointPointerSlotCount = 0;
}

void NativeCheckpoint_RegisterPointerSlot(void *slot)
{
	if (slot == NULL)
	{
		return;
	}
	if (s_nativeCheckpointPointerSlotCount >= NATIVE_CHECKPOINT_POINTER_SLOT_CAP)
	{
		return;
	}
	for (u32 i = 0; i < s_nativeCheckpointPointerSlotCount; i++)
	{
		if (s_nativeCheckpointPointerSlots[i] == slot)
		{
			return;
		}
	}

	s_nativeCheckpointPointerSlots[s_nativeCheckpointPointerSlotCount++] = slot;
}

internal int NativeCheckpoint_GetActiveMempackIndex(void)
{
	for (int i = 0; i < 4; i++)
	{
		if (PtrMempack == &mempack[i])
		{
			return i;
		}
	}

	if ((g_gameTracker.activeMempackIndex >= 0) && (g_gameTracker.activeMempackIndex < 4))
	{
		return g_gameTracker.activeMempackIndex;
	}

	return 0;
}

internal int NativeCheckpoint_GetRegionSize(u32 kind)
{
	switch (kind)
	{
	case NATIVE_CHECKPOINT_REGION_DATA:
		return (int)sizeof(data);
	case NATIVE_CHECKPOINT_REGION_R230:
		return (int)sizeof(R230);
	case NATIVE_CHECKPOINT_REGION_D230:
		return (int)sizeof(D230);
	case NATIVE_CHECKPOINT_REGION_V230:
		return (int)sizeof(V230);
	case NATIVE_CHECKPOINT_REGION_R231:
		return (int)sizeof(R231);
	case NATIVE_CHECKPOINT_REGION_D231:
		return (int)sizeof(D231);
	case NATIVE_CHECKPOINT_REGION_R232:
		return (int)sizeof(R232);
	case NATIVE_CHECKPOINT_REGION_D232:
		return (int)sizeof(D232);
	case NATIVE_CHECKPOINT_REGION_CSTN:
		return (int)sizeof(csThreadNames);
	case NATIVE_CHECKPOINT_REGION_CSPN:
		return (int)sizeof(csPodiumNames);
	case NATIVE_CHECKPOINT_REGION_CSIN:
		return (int)sizeof(csIntroNames);
	case NATIVE_CHECKPOINT_REGION_CSCN:
		return (int)sizeof(csCreditsNames);
	case NATIVE_CHECKPOINT_REGION_D233:
		return (int)sizeof(D233);
	case NATIVE_CHECKPOINT_REGION_GAR3:
		return (int)sizeof(gGarage);
	case NATIVE_CHECKPOINT_REGION_CRD3:
		return (int)sizeof(creditsBSS) - OFFSETOF(struct Ovr233_Credits_BSS, creditThread);
	case NATIVE_CHECKPOINT_REGION_MPAK:
		return Platform_GetMempackBackingSize();
	case NATIVE_CHECKPOINT_REGION_SCRP:
		return (int)CTR_SCRATCHPAD_SIZE;
	case NATIVE_CHECKPOINT_REGION_PMAP:
		return (int)sizeof(struct NativeCheckpointPointerSlotState);
	case NATIVE_CHECKPOINT_REGION_NATS:
		return NativeState_GetSize();
	case NATIVE_CHECKPOINT_REGION_GLOB:
		return NativeCheckpoint_GetGlobalsSize();
	}

	return 0;
}

internal void *NativeCheckpoint_GetRegionPtr(u32 kind)
{
	switch (kind)
	{
	case NATIVE_CHECKPOINT_REGION_DATA:
		return &data;
	case NATIVE_CHECKPOINT_REGION_R230:
		return &R230;
	case NATIVE_CHECKPOINT_REGION_D230:
		return &D230;
	case NATIVE_CHECKPOINT_REGION_V230:
		return &V230;
	case NATIVE_CHECKPOINT_REGION_R231:
		return &R231;
	case NATIVE_CHECKPOINT_REGION_D231:
		return &D231;
	case NATIVE_CHECKPOINT_REGION_R232:
		return &R232;
	case NATIVE_CHECKPOINT_REGION_D232:
		return &D232;
	case NATIVE_CHECKPOINT_REGION_CSTN:
		return (void *)&csThreadNames;
	case NATIVE_CHECKPOINT_REGION_CSPN:
		return (void *)&csPodiumNames;
	case NATIVE_CHECKPOINT_REGION_CSIN:
		return (void *)&csIntroNames;
	case NATIVE_CHECKPOINT_REGION_CSCN:
		return (void *)&csCreditsNames;
	case NATIVE_CHECKPOINT_REGION_D233:
		return &D233;
	case NATIVE_CHECKPOINT_REGION_GAR3:
		return &gGarage;
	case NATIVE_CHECKPOINT_REGION_CRD3:
		return &creditsBSS.creditThread;
	case NATIVE_CHECKPOINT_REGION_MPAK:
		return Platform_GetMempackBacking();
	case NATIVE_CHECKPOINT_REGION_SCRP:
		return CTR_SCRATCHPAD_BASE;
	}

	return NULL;
}

internal int NativeCheckpoint_AddAddressRangeSpan(struct NativeCheckpointHeader *header, u32 kind, const void *ptr, u32 size)
{
	u32 start;

	if ((header == NULL) || (ptr == NULL) || (size == 0u))
	{
		return 0;
	}
	if (header->addressRangeCount >= NATIVE_CHECKPOINT_ADDRESS_RANGE_CAP)
	{
		return 0;
	}
	if (!NativeCheckpoint_PtrToU32(ptr, &start))
	{
		return 0;
	}
	if (start + size < start)
	{
		return 0;
	}

	struct NativeCheckpointAddressRange *range = &header->addressRanges[header->addressRangeCount++];
	range->kind = kind;
	range->start = start;
	range->size = size;
	return 1;
}

internal int NativeCheckpoint_AddAddressRange(struct NativeCheckpointHeader *header, u32 kind)
{
	void *ptr = NativeCheckpoint_GetRegionPtr(kind);
	int size = NativeCheckpoint_GetRegionSize(kind);

	if (size <= 0)
	{
		return 0;
	}

	return NativeCheckpoint_AddAddressRangeSpan(header, kind, ptr, (u32)size);
}

internal int NativeCheckpoint_FillAddressRanges(struct NativeCheckpointHeader *header)
{
	local_persist const u32 rangeKinds[] = {
	    NATIVE_CHECKPOINT_REGION_DATA, NATIVE_CHECKPOINT_REGION_R230, NATIVE_CHECKPOINT_REGION_D230, NATIVE_CHECKPOINT_REGION_V230,
	    NATIVE_CHECKPOINT_REGION_R231, NATIVE_CHECKPOINT_REGION_D231, NATIVE_CHECKPOINT_REGION_R232, NATIVE_CHECKPOINT_REGION_D232,
	    NATIVE_CHECKPOINT_REGION_CSTN, NATIVE_CHECKPOINT_REGION_CSPN, NATIVE_CHECKPOINT_REGION_CSIN, NATIVE_CHECKPOINT_REGION_D233,
	    NATIVE_CHECKPOINT_REGION_CSCN, NATIVE_CHECKPOINT_REGION_GAR3, NATIVE_CHECKPOINT_REGION_CRD3, NATIVE_CHECKPOINT_REGION_MPAK,
	    NATIVE_CHECKPOINT_REGION_SCRP,
	};

	if (header == NULL)
	{
		return 0;
	}

	header->addressRangeCount = 0;
	for (u32 i = 0; i < len(rangeKinds); i++)
	{
		if (!NativeCheckpoint_AddAddressRange(header, rangeKinds[i]))
		{
			return 0;
		}
	}
	for (u32 i = 0; i < len(s_nativeCheckpointGlobals); i++)
	{
		if (s_nativeCheckpointGlobals[i].rangeKind != 0u)
		{
			if (!NativeCheckpoint_AddAddressRangeSpan(header, s_nativeCheckpointGlobals[i].rangeKind, s_nativeCheckpointGlobals[i].ptr,
			                                          s_nativeCheckpointGlobals[i].size))
			{
				return 0;
			}
		}
	}

	return 1;
}

internal const struct NativeCheckpointAddressRange *NativeCheckpoint_FindAddressRange(const struct NativeCheckpointHeader *header, u32 kind)
{
	if (header == NULL)
	{
		return NULL;
	}

	for (u32 i = 0; i < header->addressRangeCount; i++)
	{
		const struct NativeCheckpointAddressRange *range = &header->addressRanges[i];

		if (range->kind == kind)
		{
			return range;
		}
	}

	return NULL;
}

internal b32 NativeCheckpoint_IsAddressRangeValid(const struct NativeCheckpointAddressRange *range)
{
	if ((range == NULL) || (range->size == 0))
	{
		return false;
	}

	return range->start + range->size >= range->start;
}

internal const struct NativeCheckpointAddressRange *NativeCheckpoint_FindAddressOwner(const struct NativeCheckpointHeader *header, u32 address, u32 *offsetOut)
{
	if (header == NULL)
	{
		return NULL;
	}

	for (u32 i = 0; i < header->addressRangeCount; i++)
	{
		const struct NativeCheckpointAddressRange *range = &header->addressRanges[i];
		const u32 end = range->start + range->size;

		if (NativeCheckpoint_IsAddressRangeValid(range) && (address >= range->start) && (address < end))
		{
			if (offsetOut != NULL)
			{
				*offsetOut = address - range->start;
			}
			return range;
		}
	}

	return NULL;
}

internal void *NativeCheckpoint_GetAddressFromRangeOffset(const struct NativeCheckpointHeader *header, u32 kind, u32 offset)
{
	const struct NativeCheckpointAddressRange *range = NativeCheckpoint_FindAddressRange(header, kind);

	if (!NativeCheckpoint_IsAddressRangeValid(range) || (offset >= range->size))
	{
		return NULL;
	}

	return (void *)(uintptr_t)(range->start + offset);
}

internal int NativeCheckpoint_RelocateAddress(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader, u32 oldAddress,
                                              u32 *newAddressOut)
{
	u32 offset;

	if ((oldAddress == 0) || (newAddressOut == NULL))
	{
		return 0;
	}

	const struct NativeCheckpointAddressRange *oldRange = NativeCheckpoint_FindAddressOwner(oldHeader, oldAddress, &offset);
	if (oldRange == NULL)
	{
		return 0;
	}

	const struct NativeCheckpointAddressRange *liveRange = NativeCheckpoint_FindAddressRange(liveHeader, oldRange->kind);
	if ((liveRange == NULL) || (offset >= liveRange->size))
	{
		return 0;
	}

	*newAddressOut = liveRange->start + offset;
	return 1;
}

internal int NativeCheckpoint_IsLivePointer(const struct NativeCheckpointHeader *liveHeader, const void *ptr)
{
	u32 address;

	if (!NativeCheckpoint_PtrToU32(ptr, &address))
	{
		return 0;
	}

	return NativeCheckpoint_FindAddressOwner(liveHeader, address, NULL) != NULL;
}

internal void NativeCheckpoint_RelocatePointerSlot(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader, void *slot)
{
	u32 oldAddress;
	u32 newAddress;

	if (!NativeCheckpoint_ReadU32Slot(slot, &oldAddress))
	{
		return;
	}

	if (NativeCheckpoint_RelocateAddress(oldHeader, liveHeader, oldAddress, &newAddress))
	{
		NativeCheckpoint_WriteU32Slot(slot, newAddress);
	}
}

internal void NativeCheckpoint_RelocateImagePointerSlot(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                        void *slot)
{
	u32 oldAddress;

	if ((oldHeader == NULL) || (liveHeader == NULL) || (oldHeader->codeAnchor == 0) || (liveHeader->codeAnchor == 0))
	{
		return;
	}
	if (!NativeCheckpoint_ReadU32Slot(slot, &oldAddress) || (oldAddress == 0) || (oldAddress == 0xffffffffu) || (oldAddress == 0xfffffffeu))
	{
		return;
	}

	u32 newAddress = oldAddress + (liveHeader->codeAnchor - oldHeader->codeAnchor);
	NativeCheckpoint_WriteU32Slot(slot, newAddress);
}

internal void NativeCheckpoint_RelocatePointerOrImageSlot(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                          void *slot)
{
	u32 oldAddress;
	u32 newAddress;

	if (!NativeCheckpoint_ReadU32Slot(slot, &oldAddress))
	{
		return;
	}

	if (NativeCheckpoint_RelocateAddress(oldHeader, liveHeader, oldAddress, &newAddress))
	{
		NativeCheckpoint_WriteU32Slot(slot, newAddress);
	}
	else
	{
		NativeCheckpoint_RelocateImagePointerSlot(oldHeader, liveHeader, slot);
	}
}

internal void NativeCheckpoint_RelocateFields(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader, void *base,
                                              const struct NativeCheckpointFieldRelocation *fields, u32 fieldCount)
{
	u8 *bytes = (u8 *)base;

	if ((base == NULL) || (fields == NULL))
	{
		return;
	}

	for (u32 i = 0; i < fieldCount; i++)
	{
		void *slot = &bytes[fields[i].offset];

		switch (fields[i].kind)
		{
		case NATIVE_CHECKPOINT_FIELD_POINTER:
			NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, slot);
			break;
		case NATIVE_CHECKPOINT_FIELD_IMAGE_POINTER:
			NativeCheckpoint_RelocateImagePointerSlot(oldHeader, liveHeader, slot);
			break;
		case NATIVE_CHECKPOINT_FIELD_POINTER_OR_IMAGE:
			NativeCheckpoint_RelocatePointerOrImageSlot(oldHeader, liveHeader, slot);
			break;
		}
	}
}

internal void NativeCheckpoint_RelocateRectMenu(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                struct RectMenu *menu)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR_OR_IMAGE(struct RectMenu, rows),
	    NATIVE_CHECKPOINT_FIELD_IMAGE(struct RectMenu, funcPtr),
	    NATIVE_CHECKPOINT_FIELD_PTR_OR_IMAGE(struct RectMenu, ptrNextBox_InHierarchy),
	    NATIVE_CHECKPOINT_FIELD_PTR_OR_IMAGE(struct RectMenu, ptrPrevBox_InHierarchy),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, menu, fields, len(fields));
}

internal void NativeCheckpoint_RelocateTitle(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                             struct Title *title)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Title, t),
	};

	if (title == NULL)
	{
		return;
	}

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, title, fields, len(fields));
	for (u32 i = 0; i < len(title->i); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &title->i[i]);
	}
}

internal void NativeCheckpoint_RelocateAdventurePauseObject(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                            struct PauseObject *pauseObject)
{
	if (pauseObject == NULL)
	{
		return;
	}

	for (u32 i = 0; i < len(pauseObject->members); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &pauseObject->members[i].inst);
	}
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &pauseObject->t);
}

internal void NativeCheckpoint_RelocateLoadQueueSlot(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                     struct LoadQueueSlot *slot)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct LoadQueueSlot, ptrBigfileCdPos_UNUSED),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct LoadQueueSlot, ptrDestination),
	    NATIVE_CHECKPOINT_FIELD_IMAGE(struct LoadQueueSlot, callbackFuncPtr),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, slot, fields, len(fields));
}

internal void NativeCheckpoint_RelocateLinkedList(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                  struct LinkedList *list)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct LinkedList, first),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct LinkedList, last),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, list, fields, len(fields));
}

internal void NativeCheckpoint_RelocateItemLinks(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                 struct Item *item)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Item, next),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Item, prev),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, item, fields, len(fields));
}

internal void NativeCheckpoint_RelocateJitPool(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                               struct JitPool *pool)
{
	if (pool == NULL)
	{
		return;
	}

	NativeCheckpoint_RelocateLinkedList(oldHeader, liveHeader, &pool->free);
	NativeCheckpoint_RelocateLinkedList(oldHeader, liveHeader, &pool->taken);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &pool->ptrPoolData);

	if ((pool->ptrPoolData == NULL) || (pool->maxItems <= 0) || (pool->itemSize <= 0))
	{
		return;
	}

	u32 itemStep = ((u32)pool->itemSize >> 2) << 2;
	if (itemStep == 0)
	{
		return;
	}

	uintptr_t currSlot = (uintptr_t)pool->ptrPoolData;
	for (int itemIndex = 0; itemIndex < pool->maxItems; itemIndex++)
	{
		NativeCheckpoint_RelocateItemLinks(oldHeader, liveHeader, (struct Item *)currSlot);
		currSlot += itemStep;
	}
}

internal void NativeCheckpoint_RelocatePrimMem(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                               struct PrimMem *primMem)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct PrimMem, start),           NATIVE_CHECKPOINT_FIELD_PTR(struct PrimMem, end),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct PrimMem, cursor),          NATIVE_CHECKPOINT_FIELD_PTR(struct PrimMem, guardEnd),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct PrimMem, allocationStart),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, primMem, fields, len(fields));
}

internal void NativeCheckpoint_RelocateOTMem(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                             struct OTMem *otMem)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct OTMem, start),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct OTMem, end),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct OTMem, cursor),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct OTMem, uiOT),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, otMem, fields, len(fields));
}

internal void NativeCheckpoint_RelocateDB(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader, struct DB *db)
{
	if (db == NULL)
	{
		return;
	}

	NativeCheckpoint_RelocatePrimMem(oldHeader, liveHeader, &db->primMem);
	NativeCheckpoint_RelocateOTMem(oldHeader, liveHeader, &db->otMem);
}

internal void NativeCheckpoint_RelocatePushBuffer(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                  struct PushBuffer *pushBuffer)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct PushBuffer, ptrOT),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct PushBuffer, renderBucketOTRangeEnd),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, pushBuffer, fields, len(fields));
}

internal void NativeCheckpoint_RelocateCameraDC(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                struct CameraDC *camera)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct CameraDC, visLeafSrc),   NATIVE_CHECKPOINT_FIELD_PTR(struct CameraDC, visFaceSrc),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct CameraDC, visInstSrc),   NATIVE_CHECKPOINT_FIELD_PTR(struct CameraDC, visOVertSrc),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct CameraDC, visSCVertSrc), NATIVE_CHECKPOINT_FIELD_PTR(struct CameraDC, driverToFollow),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct CameraDC, pushBuffer),   NATIVE_CHECKPOINT_FIELD_PTR(struct CameraDC, trackPathNode),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct CameraDC, currEOR),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, camera, fields, len(fields));
}

internal void NativeCheckpoint_RelocateInstDrawPerPlayer(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                         struct InstDrawPerPlayer *idpp)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct InstDrawPerPlayer, pushBuffer),    NATIVE_CHECKPOINT_FIELD_PTR(struct InstDrawPerPlayer, ptrCurrFrame),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct InstDrawPerPlayer, ptrNextFrame),  NATIVE_CHECKPOINT_FIELD_PTR(struct InstDrawPerPlayer, ptrCommandList),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct InstDrawPerPlayer, ptrTexLayout),  NATIVE_CHECKPOINT_FIELD_PTR(struct InstDrawPerPlayer, ptrColorLayout),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct InstDrawPerPlayer, ptrDeltaArray), NATIVE_CHECKPOINT_FIELD_PTR(struct InstDrawPerPlayer, mh),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct InstDrawPerPlayer, otRangeNormal), NATIVE_CHECKPOINT_FIELD_PTR(struct InstDrawPerPlayer, otRangeSecondary),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, idpp, fields, len(fields));
}

internal void NativeCheckpoint_RelocateInstance(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                struct Instance *inst, s32 numPlayers)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Instance, next),   NATIVE_CHECKPOINT_FIELD_PTR(struct Instance, prev),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Instance, model),  NATIVE_CHECKPOINT_FIELD_PTR(struct Instance, instDef),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Instance, thread),
	};

	if (inst == NULL)
	{
		return;
	}

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, inst, fields, len(fields));

	if ((numPlayers < 1) || (numPlayers > 4))
	{
		numPlayers = 4;
	}

	struct InstDrawPerPlayer *idpp = INST_GETIDPP(inst);
	for (s32 playerIndex = 0; playerIndex < numPlayers; playerIndex++)
	{
		NativeCheckpoint_RelocateInstDrawPerPlayer(oldHeader, liveHeader, &idpp[playerIndex]);
	}
}

internal void NativeCheckpoint_RelocateThread(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                              struct Thread *thread)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Thread, next),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Thread, prev),
	    NATIVE_CHECKPOINT_FIELD_PTR_OR_IMAGE(struct Thread, name),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Thread, parentThread),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Thread, siblingThread),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Thread, childThread),
	    NATIVE_CHECKPOINT_FIELD_IMAGE(struct Thread, funcThDestroy),
	    NATIVE_CHECKPOINT_FIELD_IMAGE(struct Thread, funcThCollide),
	    NATIVE_CHECKPOINT_FIELD_IMAGE(struct Thread, funcThTick),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Thread, object),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Thread, inst),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, thread, fields, len(fields));
}

internal void NativeCheckpoint_RelocateDriver(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                              struct Driver *driver)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, wheelSprites),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, instBombThrow),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, instBubbleHold),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, instTntRecv),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, instSelf),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, instTntSend),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, currBlockTouching),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, underDriver),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, lastValid),
	    NATIVE_CHECKPOINT_FIELD_PTR_OR_IMAGE(struct Driver, terrainMeta1),
	    NATIVE_CHECKPOINT_FIELD_PTR_OR_IMAGE(struct Driver, terrainMeta2),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, instBigNum),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, instFruitDisp),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, thCloud),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, thTrackingMe),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, plantEatingMe),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, wakeInst),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, pendingDamageAttacker),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, botData.botNavFrame),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, botData.maskObj),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, EndOfRaceComment_ptrQuip),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Driver, ghostTape),
	};

	if (driver == NULL)
	{
		return;
	}

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, driver, fields, len(fields));

	for (u32 i = 0; i < len(driver->funcPtrs); i++)
	{
		NativeCheckpoint_RelocateImagePointerSlot(oldHeader, liveHeader, &driver->funcPtrs[i]);
	}

	for (u32 i = 0; i < len(driver->driverAudioPtrs); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &driver->driverAudioPtrs[i]);
	}

	NativeCheckpoint_RelocateItemLinks(oldHeader, liveHeader, &driver->botData.item);

	if (driver->kartState == KS_MASK_GRABBED)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &driver->KartStates.MaskGrab.maskObj);
	}
	else if (driver->kartState == KS_ENGINE_REVVING)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &driver->KartStates.RevEngine.maskObj);
	}
}

internal void NativeCheckpoint_RelocateMaskHeadWeapon(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                      struct MaskHeadWeapon *weapon)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct MaskHeadWeapon, maskBeamInst),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, weapon, fields, len(fields));
}

internal void NativeCheckpoint_RelocateTrackerWeapon(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                     struct TrackerWeapon *weapon)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct TrackerWeapon, driverTarget), NATIVE_CHECKPOINT_FIELD_PTR(struct TrackerWeapon, driverParent),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct TrackerWeapon, instParent),   NATIVE_CHECKPOINT_FIELD_PTR(struct TrackerWeapon, ptrParticle),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct TrackerWeapon, ptrNodeCurr),  NATIVE_CHECKPOINT_FIELD_PTR(struct TrackerWeapon, ptrNodeNext),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, weapon, fields, len(fields));
}

internal void NativeCheckpoint_RelocateRainLocal(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                 struct RainLocal *rain)
{
	if (rain == NULL)
	{
		return;
	}

	NativeCheckpoint_RelocateItemLinks(oldHeader, liveHeader, (struct Item *)rain);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &rain->cloudInst);
}

internal void NativeCheckpoint_RelocateRainCloud(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                 struct RainCloud *cloud)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct RainCloud, rainLocal),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, cloud, fields, len(fields));
}

internal void NativeCheckpoint_RelocateMaskHint(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                struct MaskHint *maskHint)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct MaskHint, self),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, maskHint, fields, len(fields));
}

internal void NativeCheckpoint_RelocateShield(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                              struct Shield *shield)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Shield, instColor),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Shield, instHighlight),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, shield, fields, len(fields));
}

internal void NativeCheckpoint_RelocateMineWeapon(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                  struct MineWeapon *weapon)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct MineWeapon, driverTarget),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct MineWeapon, instParent),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct MineWeapon, crateInst),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct MineWeapon, weaponSlot231),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, weapon, fields, len(fields));
}

internal void NativeCheckpoint_RelocateBaron(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                             struct Baron *baron)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Baron, otherInst),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, baron, fields, len(fields));
}

internal void NativeCheckpoint_RelocateFollower(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                struct Follower *follower)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Follower, driver),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Follower, mineTh),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, follower, fields, len(fields));
}

internal void NativeCheckpoint_RelocateFruit(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                             struct Fruit *fruit)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Fruit, driver),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, fruit, fields, len(fields));
}

internal void NativeCheckpoint_RelocateSpider(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                              struct Spider *spider)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Spider, shadowInst),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, spider, fields, len(fields));
}

internal void NativeCheckpoint_RelocateTurbo(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                             struct Turbo *turbo)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Turbo, inst),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Turbo, driver),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, turbo, fields, len(fields));
}

internal void NativeCheckpoint_RelocateBlowupSlots(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader, s32 *slots)
{
	if (slots == NULL)
	{
		return;
	}

	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &slots[0]);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &slots[1]);
}

internal void NativeCheckpoint_RelocateBurstSlots(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader, s32 *slots)
{
	if (slots == NULL)
	{
		return;
	}

	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &slots[0]);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &slots[1]);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &slots[2]);
}

internal void NativeCheckpoint_RelocateBossGarageDoor(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                      struct BossGarageDoor *door)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct BossGarageDoor, garageTopInst),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, door, fields, len(fields));
}

internal void NativeCheckpoint_RelocateWoodDoor(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                struct WoodDoor *door)
{
	if (door == NULL)
	{
		return;
	}

	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &door->otherDoor);
	for (u32 i = 0; i < len(door->keyInst); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &door->keyInst[i]);
	}
}

internal void NativeCheckpoint_RelocateWarpPad(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                               struct WarpPad *warpPad)
{
	if (warpPad == NULL)
	{
		return;
	}

	for (u32 i = 0; i < len(warpPad->slots.inst); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &warpPad->slots.inst[i]);
	}
}

internal void NativeCheckpoint_RelocateSaveObj(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                               struct SaveObj *saveObj)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct SaveObj, inst),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, saveObj, fields, len(fields));
}

internal void NativeCheckpoint_RelocateCutsceneObj(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                   struct CutsceneObj *cutscene)
{
	if (cutscene == NULL)
	{
		return;
	}

	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &cutscene->ptrIcons);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &cutscene->metadataMeta);
	for (u32 i = 0; i < len(cutscene->currOpcode); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &cutscene->currOpcode[i]);
	}
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &cutscene->prevOpcode);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &cutscene->frameOverrideRoot);
}

internal void NativeCheckpoint_RelocateSelectProfileLoadSaveObj(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                                struct SelectProfileLoadSaveObj *obj)
{
	if (obj == NULL)
	{
		return;
	}

	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &obj->thread);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &obj->icons);

	if (NativeCheckpoint_IsLivePointer(liveHeader, obj->icons))
	{
		for (u32 i = 0; i < 12; i++)
		{
			NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &obj->icons[i].inst);
		}
	}
}

internal void NativeCheckpoint_RelocateThreadObject(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                    struct Thread *thread)
{
	if ((thread == NULL) || (thread->object == NULL))
	{
		return;
	}

	if (thread->funcThTick == GhostReplay_ThTick)
	{
		NativeCheckpoint_RelocateDriver(oldHeader, liveHeader, (struct Driver *)thread->object);
		return;
	}

	if (thread->funcThTick == VehTalkMask_ThTick)
	{
		NativeCheckpoint_RelocateMaskHint(oldHeader, liveHeader, (struct MaskHint *)thread->object);
	}
	else if ((thread->funcThTick == RB_MaskWeapon_ThTick) || (thread->funcThTick == RB_MaskWeapon_FadeAway))
	{
		NativeCheckpoint_RelocateMaskHeadWeapon(oldHeader, liveHeader, (struct MaskHeadWeapon *)thread->object);
	}
	else if ((thread->funcThTick == RB_MovingExplosive_ThTick) || (thread->funcThTick == RB_Warpball_ThTick) || (thread->funcThTick == RB_Warpball_FadeAway) ||
	         (thread->funcThTick == RB_Warpball_TurnAround))
	{
		NativeCheckpoint_RelocateTrackerWeapon(oldHeader, liveHeader, (struct TrackerWeapon *)thread->object);
	}
	else if ((thread->funcThTick == RB_GenericMine_ThTick) || (thread->funcThTick == RB_TNT_ThTick_ThrowOffHead) ||
	         (thread->funcThTick == RB_TNT_ThTick_SitOnHead) || (thread->funcThTick == RB_TNT_ThTick_ThrowOnHead) ||
	         (thread->funcThTick == RB_Potion_ThTick_InAir))
	{
		NativeCheckpoint_RelocateMineWeapon(oldHeader, liveHeader, (struct MineWeapon *)thread->object);
	}
	else if ((thread->funcThTick == RB_RainCloud_ThTick) || (thread->funcThTick == RB_RainCloud_FadeAway))
	{
		NativeCheckpoint_RelocateRainCloud(oldHeader, liveHeader, (struct RainCloud *)thread->object);
	}
	else if ((thread->funcThTick == RB_ShieldDark_ThTick_Grow) || (thread->funcThTick == RB_ShieldDark_ThTick_Pop))
	{
		NativeCheckpoint_RelocateShield(oldHeader, liveHeader, (struct Shield *)thread->object);
	}
	else if (thread->funcThTick == RB_Baron_ThTick)
	{
		NativeCheckpoint_RelocateBaron(oldHeader, liveHeader, (struct Baron *)thread->object);
	}
	else if (thread->funcThTick == RB_Follower_ThTick)
	{
		NativeCheckpoint_RelocateFollower(oldHeader, liveHeader, (struct Follower *)thread->object);
	}
	else if (thread->funcThTick == RB_Fruit_ThTick)
	{
		NativeCheckpoint_RelocateFruit(oldHeader, liveHeader, (struct Fruit *)thread->object);
	}
	else if (thread->funcThTick == RB_Spider_ThTick)
	{
		NativeCheckpoint_RelocateSpider(oldHeader, liveHeader, (struct Spider *)thread->object);
	}
	else if (thread->funcThTick == VehTurbo_ThTick)
	{
		NativeCheckpoint_RelocateTurbo(oldHeader, liveHeader, (struct Turbo *)thread->object);
	}
	else if (thread->funcThTick == RB_Blowup_ThTick)
	{
		NativeCheckpoint_RelocateBlowupSlots(oldHeader, liveHeader, (s32 *)thread->object);
	}
	else if (thread->funcThTick == RB_Burst_ThTick)
	{
		NativeCheckpoint_RelocateBurstSlots(oldHeader, liveHeader, (s32 *)thread->object);
	}
	else if (thread->funcThTick == AH_Garage_ThTick)
	{
		NativeCheckpoint_RelocateBossGarageDoor(oldHeader, liveHeader, (struct BossGarageDoor *)thread->object);
	}
	else if (thread->funcThTick == AH_Door_ThTick)
	{
		NativeCheckpoint_RelocateWoodDoor(oldHeader, liveHeader, (struct WoodDoor *)thread->object);
	}
	else if (thread->funcThTick == AH_WarpPad_ThTick)
	{
		NativeCheckpoint_RelocateWarpPad(oldHeader, liveHeader, (struct WarpPad *)thread->object);
	}
	else if (thread->funcThTick == AH_SaveObj_ThTick)
	{
		NativeCheckpoint_RelocateSaveObj(oldHeader, liveHeader, (struct SaveObj *)thread->object);
	}
	else if (thread->funcThTick == CS_Thread_ThTick)
	{
		NativeCheckpoint_RelocateCutsceneObj(oldHeader, liveHeader, (struct CutsceneObj *)thread->object);
	}
	else if (thread->funcThTick == SelectProfile_ThTick)
	{
		NativeCheckpoint_RelocateSelectProfileLoadSaveObj(oldHeader, liveHeader, (struct SelectProfileLoadSaveObj *)thread->object);
	}
}

internal void NativeCheckpoint_RelocateThreadsInPool(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                     struct JitPool *pool)
{
	s32 guard = 0;

	if (pool == NULL)
	{
		return;
	}

	struct Item *item = pool->taken.first;
	while ((item != NULL) && (guard++ < pool->maxItems))
	{
		struct Item *next = item->next;
		NativeCheckpoint_RelocateThread(oldHeader, liveHeader, (struct Thread *)item);
		item = next;
	}
}

internal void NativeCheckpoint_RelocateThreadObjectsInPool(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                           struct JitPool *pool)
{
	s32 guard = 0;

	if (pool == NULL)
	{
		return;
	}

	struct Item *item = pool->taken.first;
	while ((item != NULL) && (guard++ < pool->maxItems))
	{
		struct Item *next = item->next;
		NativeCheckpoint_RelocateThreadObject(oldHeader, liveHeader, (struct Thread *)item);
		item = next;
	}
}

internal void NativeCheckpoint_RelocateInstancesInPool(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                       struct JitPool *pool, s32 numPlayers)
{
	s32 guard = 0;

	if (pool == NULL)
	{
		return;
	}

	struct Item *item = pool->taken.first;
	while ((item != NULL) && (guard++ < pool->maxItems))
	{
		struct Item *next = item->next;
		NativeCheckpoint_RelocateInstance(oldHeader, liveHeader, (struct Instance *)item, numPlayers);
		item = next;
	}
}

internal void NativeCheckpoint_RelocateRainPool(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                struct JitPool *pool)
{
	s32 guard = 0;

	if (pool == NULL)
	{
		return;
	}

	struct Item *item = pool->taken.first;
	while ((item != NULL) && (guard++ < pool->maxItems))
	{
		struct Item *next = item->next;
		NativeCheckpoint_RelocateRainLocal(oldHeader, liveHeader, (struct RainLocal *)item);
		item = next;
	}
}

internal void NativeCheckpoint_RelocateParticle(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                struct Particle *particle)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Particle, ptrIconArray),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Particle, ptrIconGroup),
	    NATIVE_CHECKPOINT_FIELD_IMAGE(struct Particle, funcPtr),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct Particle, owner.driverInst),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, particle, fields, len(fields));
}

internal void NativeCheckpoint_RelocateParticleList(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                    struct Particle *particle, s32 maxParticles)
{
	s32 guard = 0;

	while ((particle != NULL) && (guard++ < maxParticles))
	{
		struct Particle *next = particle->next;
		NativeCheckpoint_RelocateParticle(oldHeader, liveHeader, particle);
		particle = next;
	}
}

internal void NativeCheckpoint_RelocateMetaDataModel(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                     struct MetaDataMODEL *meta)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR_OR_IMAGE(struct MetaDataMODEL, name),
	    NATIVE_CHECKPOINT_FIELD_IMAGE(struct MetaDataMODEL, LInB),
	    NATIVE_CHECKPOINT_FIELD_IMAGE(struct MetaDataMODEL, LInC),
	};

	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, meta, fields, len(fields));
}

internal void NativeCheckpoint_RelocateDataPointers(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader)
{
	for (u32 i = 0; i < len(data.xaLanguagePtrs); i++)
	{
		NativeCheckpoint_RelocatePointerOrImageSlot(oldHeader, liveHeader, &data.xaLanguagePtrs[i]);
	}
	for (u32 i = 0; i < len(data.MetaDataModels); i++)
	{
		NativeCheckpoint_RelocateMetaDataModel(oldHeader, liveHeader, &data.MetaDataModels[i]);
	}
	for (u32 i = 0; i < len(data.ptrRenderedQuadblockDestination_forEachPlayer); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &data.ptrRenderedQuadblockDestination_forEachPlayer[i]);
	}
	for (u32 i = 0; i < len(data.ptrRenderedQuadblockDestination_again); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &data.ptrRenderedQuadblockDestination_again[i]);
	}
	for (u32 i = 0; i < len(data.ptrColor); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &data.ptrColor[i]);
	}
	for (u32 i = 0; i < len(data.opcodeFunc); i++)
	{
		NativeCheckpoint_RelocateImagePointerSlot(oldHeader, liveHeader, &data.opcodeFunc[i]);
	}
	for (u32 i = 0; i < len(data.voiceData); i++)
	{
		for (u32 j = 0; j < len(data.voiceData[i].voiceSet); j++)
		{
			NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &data.voiceData[i].voiceSet[j].ptr);
		}
	}
	for (u32 i = 0; i < len(data.voiceSetPtr); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &data.voiceSetPtr[i]);
	}
}

internal void NativeCheckpoint_RelocateLanguagePointers(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader)
{
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &lngFile);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &lngStrings);

	if ((numLngStrings > 0) && ((u32)numLngStrings <= NATIVE_CHECKPOINT_LNG_STRING_CAP) && NativeCheckpoint_IsLivePointer(liveHeader, lngStrings))
	{
		for (s32 i = 0; i < numLngStrings; i++)
		{
			NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &lngStrings[i]);
		}
	}
}

internal void NativeCheckpoint_RelocateGhostRecording(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader)
{
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &GhostRecording.ptrGhost);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &GhostRecording.ptrStartOffset);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &GhostRecording.ptrEndOffset);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &GhostRecording.ptrCurrOffset);
}

internal void NativeCheckpoint_RelocateHowlLists(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader)
{
	NativeCheckpoint_RelocateLinkedList(oldHeader, liveHeader, &channelTaken);
	NativeCheckpoint_RelocateLinkedList(oldHeader, liveHeader, &channelFree);
	for (u32 i = 0; i < len(channelStatsPrev); i++)
	{
		NativeCheckpoint_RelocateItemLinks(oldHeader, liveHeader, &channelStatsPrev[i].link.item);
	}
	for (u32 i = 0; i < len(songSeq); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &songSeq[i].firstNote);
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &songSeq[i].currNote);
	}
	for (u32 i = 0; i < len(songPool); i++)
	{
		for (u32 j = 0; j < len(songPool[i].CseqSequences); j++)
		{
			NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &songPool[i].CseqSequences[j]);
		}
	}

	NativeCheckpoint_RelocateLinkedList(oldHeader, liveHeader, &Voiceline1);
	NativeCheckpoint_RelocateLinkedList(oldHeader, liveHeader, &Voiceline2);
	for (u32 i = 0; i < len(voicelinePool); i++)
	{
		NativeCheckpoint_RelocateItemLinks(oldHeader, liveHeader, &voicelinePool[i].item);
	}
}

internal void NativeCheckpoint_RelocateGlobalPointers(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader)
{
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &menuRacingWheelConfig);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &menuQuit);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &menuAdvHub);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &menuAdvRace);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &menuAdvCup);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &g_menuBattle);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &menuArcadeCup);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &menuArcadeRace);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &menuSaveGame);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &menuQueueLoadTrack);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &menuGreenLoadSave);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &menuFourAdvProfiles);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &menuGhostSelection);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &menuWarning2);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &menuSubmitName);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &menuQueueLoadHub);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &menuOverwriteAdv);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &menuOverwriteGhost);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &menuRetryExit);
	for (u32 i = 0; i < len(endRaceQuips.vsMetadata); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &endRaceQuips.vsMetadata[i].ptrQuipStrCurr);
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &endRaceQuips.vsMetadata[i].ptrQuipStrNext);
	}
	for (u32 i = 0; i < len(endRaceQuips.battleMetadata); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &endRaceQuips.battleMetadata[i].ptrQuipStrCurr);
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &endRaceQuips.battleMetadata[i].ptrQuipStrNext);
	}
	for (u32 i = 0; i < len(driverModelExtras); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &driverModelExtras[i].fileBase);
	}
	for (u32 i = 0; i < len(g_podiumModels); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &g_podiumModels[i]);
	}
	NativeCheckpoint_RelocateLoadQueueSlot(oldHeader, liveHeader, &g_loadCurrSlot);
	for (u32 i = 0; i < len(PtrClipBuffer); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &PtrClipBuffer[i]);
	}
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &arcade_difficultyParams);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &cup_difficultyParams);
	for (u32 i = 0; i < len(PausePtrsVRAM_Texture); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &PausePtrsVRAM_Texture[i]);
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &PausePtrsVRAM_RawStrip[i]);
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &PausePtrsVRAM_PackedStrip[i]);
	}

	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrMPK);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrLevelFile);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &PatchMem_Ptr);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrBigfileCdPos_2);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &modelMaskHints3D);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &g_gameTrackerPtr);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &g_gamepadsPtr);
	NativeCheckpoint_RelocateImagePointerSlot(oldHeader, liveHeader, &MainDrawCb_DrawSyncPtr);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrVlcTable);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &memcard_ptrStart);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &PtrMempack);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrToMemcardBuffer1);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrToMemcardBuffer2);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &bestHumanRank);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &difficultyParamsHi);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &difficultyParamsLo);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &nav_ptrFirstPoint);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &nav_ptrLastPoint);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &bestRobotRank);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrArray_XaSize);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrArray_NumXAs);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrArray_XaCdPos);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrArray_firstXaIndex);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrArray_numSongs);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrArray_firstSongIndex);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrActiveHighScoreEntry);
	for (u32 i = 0; i < len(ptrGhostTape); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrGhostTape[i]);
	}
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrGhostTapePlaying);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrLastBank);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrSampleBlock1);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrSampleBlock2);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrCseqHeader);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrCseqSongStartOffset);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrHowlHeader);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrCseqShortSamples);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrCseqSongData);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &howl_metaEngineFX);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &howl_metaOtherFX);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &howl_spuAddrs);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &howl_songOffsets);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &howl_bankOffsets);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrCseqLongSamples);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &howlChain_cdlFile);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &howlChain_ptrDest);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrHubAlloc);
	NativeCheckpoint_RelocateLanguagePointers(oldHeader, liveHeader);
	NativeCheckpoint_RelocateGhostRecording(oldHeader, liveHeader);
	NativeCheckpoint_RelocateHowlLists(oldHeader, liveHeader);
	NativeCheckpoint_RelocateImagePointerSlot(oldHeader, liveHeader, &callbackCdReadSuccess);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &instMaskHints3D);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrBigfile1);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &PLYROBJECTLIST);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &bossWeaponMeta);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrLoadSaveObj);
	NativeCheckpoint_RelocatePointerOrImageSlot(oldHeader, liveHeader, &ptrActiveMenu);
	NativeCheckpoint_RelocatePointerOrImageSlot(oldHeader, liveHeader, &ptrDesiredMenu);
	NativeCheckpoint_RelocatePointerOrImageSlot(oldHeader, liveHeader, &activeSubMenu);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrPushBufferUI);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrFruitDisp);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrRelic);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrHudCrystal);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrMenuCrystal);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrHudT);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrHudR);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrHudC);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrToken);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &ptrTimebox1);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &blank_NavPath.header.last);

	for (u32 i = 0; i < len(NavPath_ptrNavFrameArray); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &NavPath_ptrNavFrameArray[i]);
	}
	for (u32 i = 0; i < len(NavPath_ptrHeader); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &NavPath_ptrHeader[i]);
	}
	for (u32 i = 0; i < len(navBotList); i++)
	{
		NativeCheckpoint_RelocateLinkedList(oldHeader, liveHeader, &navBotList[i]);
	}
	for (u32 i = 0; i < len(queueSlots); i++)
	{
		NativeCheckpoint_RelocateLoadQueueSlot(oldHeader, liveHeader, &queueSlots[i]);
	}
	for (u32 i = 0; i < len(quadBlocksRendered); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &quadBlocksRendered[i]);
	}

	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &g_memcardState.ghostProfile_ptrGhostHeader);
	NativeCheckpoint_RelocatePointerOrImageSlot(oldHeader, liveHeader, &g_memcardState.ghostProfile_fileName);
	NativeCheckpoint_RelocatePointerOrImageSlot(oldHeader, liveHeader, &g_memcardState.ghostProfile_fileIconHeader);
	NativeCheckpoint_RelocatePushBuffer(oldHeader, liveHeader, &pushBuffer_DecalMP);
}

internal void NativeCheckpoint_RelocateD230Pointers(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader)
{
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuMainMenu);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuPlayers1P2P);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuPlayers2P3P4P);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuDifficulty);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuRaceType);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuAdventure);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuCharacterSelect);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuTrackSelect);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuCupSelect);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuBattleWeapons);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuHighScores);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuScrapbook);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuLapSel);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuBattleType);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuBattleLengthLifeTime);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuBattleLengthTimeTime);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuBattleLengthPoints);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuBattleLengthLifeLife);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuBattleStartGame);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D230.menuHighScore);

	for (u32 i = 0; i < len(D230.arrayMenuPtrs); i++)
	{
		NativeCheckpoint_RelocatePointerOrImageSlot(oldHeader, liveHeader, &D230.arrayMenuPtrs[i]);
	}
	for (u32 i = 0; i < len(D230.battleMenuArray); i++)
	{
		NativeCheckpoint_RelocatePointerOrImageSlot(oldHeader, liveHeader, &D230.battleMenuArray[i]);
	}
	for (u32 i = 0; i < len(D230.cheats); i++)
	{
		NativeCheckpoint_RelocateImagePointerSlot(oldHeader, liveHeader, &D230.cheats[i].handler);
	}
	for (u32 i = 0; i < len(D230.characterSelectWindowPosByLayout); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &D230.characterSelectWindowPosByLayout[i]);
	}
	for (u32 i = 0; i < len(D230.characterSelectMetaByLayout); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &D230.characterSelectMetaByLayout[i]);
	}
	for (u32 i = 0; i < len(D230.characterSelectTransitionByPlayerCount); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &D230.characterSelectTransitionByPlayerCount[i]);
	}
	for (u32 i = 0; i < len(D230.playerNumberStrings); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &D230.playerNumberStrings[i]);
	}

	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &D230.titleObj);
	if (NativeCheckpoint_IsLivePointer(liveHeader, D230.titleObj))
	{
		NativeCheckpoint_RelocateTitle(oldHeader, liveHeader, D230.titleObj);
	}

	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &D230.activeCharacterSelectWindowPos);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &D230.activeCharacterSelectMeta);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &D230.titleIntroCameraPath);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &D230.characterSelectTransitionMeta);
}

internal void NativeCheckpoint_RelocateV230Pointers(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader)
{
	for (u32 i = 0; i < len(V230.in_Buf); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &V230.in_Buf[i]);
	}
	for (u32 i = 0; i < len(V230.out_Buf); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &V230.out_Buf[i]);
	}
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &V230.ptrCdLoc);
}

internal void NativeCheckpoint_RelocateD231Pointers(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader)
{
	for (u32 i = 0; i < len(D231.minePoolItem); i++)
	{
		NativeCheckpoint_RelocateItemLinks(oldHeader, liveHeader, &D231.minePoolItem[i].item);
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &D231.minePoolItem[i].mineWeapon);
	}

	NativeCheckpoint_RelocateLinkedList(oldHeader, liveHeader, &D231.minePoolTaken);
	NativeCheckpoint_RelocateLinkedList(oldHeader, liveHeader, &D231.minePoolFree);
}

internal void NativeCheckpoint_RelocateD232Pointers(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader)
{
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D232.menuTokenRelic);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &D232.menuHintMenu);

	for (u32 i = 0; i < len(D232.hubItemsXY_ptrArray); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &D232.hubItemsXY_ptrArray[i]);
	}

	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &D232.ptrPauseObject);
	NativeCheckpoint_RelocateAdventurePauseObject(oldHeader, liveHeader, &D232.pauseObject);
	if ((D232.ptrPauseObject != &D232.pauseObject) && NativeCheckpoint_IsLivePointer(liveHeader, D232.ptrPauseObject))
	{
		NativeCheckpoint_RelocateAdventurePauseObject(oldHeader, liveHeader, D232.ptrPauseObject);
	}
}

internal void NativeCheckpoint_RelocateD233Pointers(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader)
{
	struct
	{
		char **slots;
		u32 count;
	} tables[] = {
	    {D233.danceFirstScripts, len(D233.danceFirstScripts)},
	    {D233.danceOtherScripts, len(D233.danceOtherScripts)},
	    {D233.introModelScripts, len(D233.introModelScripts)},
	    {D233.introCutsceneOpcodes, len(D233.introCutsceneOpcodes)},
	    {D233.creditsCutsceneOpcodes, len(D233.creditsCutsceneOpcodes)},
	    {D233.boxModelScripts, len(D233.boxModelScripts)},
	    {D233.advCharSelectSelectOpcodes, len(D233.advCharSelectSelectOpcodes)},
	    {D233.advCharSelectDeselectOpcodes, len(D233.advCharSelectDeselectOpcodes)},
	    {D233.boxAndAdvCharSelectExtraOpcodes, len(D233.boxAndAdvCharSelectExtraOpcodes)},
	};

	for (u32 i = 0; i < len(tables); i++)
		for (u32 j = 0; j < tables[i].count; j++)
			NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &tables[i].slots[j]);
	for (u32 i = 0; i < len(D233.particleConfigs); i++)
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &D233.particleConfigs[i].emitter);
	for (u32 i = 0; i < len(D233.cs_initMatrixTable); i++)
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &D233.cs_initMatrixTable[i].data);
	for (u32 i = 0; i < len(D233.bossCS); i++)
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &D233.bossCS[i].opcode);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &D233.bossModels[CS_BOSS_MODEL_HEAD]);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &D233.bossModels[CS_BOSS_MODEL_BODY]);
}

internal void NativeCheckpoint_RelocateCreditsObjPointers(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                          struct CreditsObj *creditsObj)
{
	local_persist const struct NativeCheckpointFieldRelocation fields[] = {
	    NATIVE_CHECKPOINT_FIELD_PTR(struct CreditsObj, creditDanceInst),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct CreditsObj, creditsTopString),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct CreditsObj, epilogueTopString),
	    NATIVE_CHECKPOINT_FIELD_PTR(struct CreditsObj, epilogueNextString),
	};

	if (creditsObj == NULL)
	{
		return;
	}

	for (u32 i = 0; i < len(creditsObj->creditGhostModel); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &creditsObj->creditGhostModel[i]);
	}
	for (u32 i = 0; i < len(creditsObj->creditGhostInst); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &creditsObj->creditGhostInst[i]);
	}
	NativeCheckpoint_RelocateFields(oldHeader, liveHeader, creditsObj, fields, len(fields));
}

internal void NativeCheckpoint_RelocateCreditsPointers(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader)
{
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &creditsBSS.creditThread);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &creditsBSS.dancerThread);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &creditsBSS.dancerInst_invisible);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &creditsBSS.ptrStrings);

	if ((creditsBSS.numStrings > 0) && ((u32)creditsBSS.numStrings <= NATIVE_CHECKPOINT_CREDITS_STRING_CAP) &&
	    NativeCheckpoint_IsLivePointer(liveHeader, creditsBSS.ptrStrings))
	{
		for (s32 i = 0; i < creditsBSS.numStrings; i++)
		{
			NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &creditsBSS.ptrStrings[i]);
		}
	}

	NativeCheckpoint_RelocateCreditsObjPointers(oldHeader, liveHeader, &creditsBSS.creditsObj);
}

internal void NativeCheckpoint_RelocateGameTrackerPointers(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader)
{
	struct GameTracker *gGT = &g_gameTracker;

	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->backBuffer);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->frontBuffer);
	for (u32 i = 0; i < len(gGT->db); i++)
	{
		NativeCheckpoint_RelocateDB(oldHeader, liveHeader, &gGT->db[i]);
	}
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->level1);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->level2);

	for (u32 i = 0; i < len(gGT->pushBuffer); i++)
	{
		NativeCheckpoint_RelocatePushBuffer(oldHeader, liveHeader, &gGT->pushBuffer[i]);
	}
	for (u32 i = 0; i < len(gGT->DecalMP); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->DecalMP[i].inst);
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->DecalMP[i].pb.ptrOT);
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->DecalMP[i].pb.renderBucketOTRangeEnd);
	}
	NativeCheckpoint_RelocatePushBuffer(oldHeader, liveHeader, &gGT->pushBuffer_UI);
	for (u32 i = 0; i < len(gGT->cameraDC); i++)
	{
		NativeCheckpoint_RelocateCameraDC(oldHeader, liveHeader, &gGT->cameraDC[i]);
	}

	for (u32 player = 0; player < len(gGT->LevRenderLists); player++)
	{
		for (u32 listIndex = 0; listIndex < len(gGT->LevRenderLists[player].list); listIndex++)
		{
			NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->LevRenderLists[player].list[listIndex].ptrQuadBlocksRendered);
			NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->LevRenderLists[player].list[listIndex].bspListStart);
		}
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->LevRenderLists[player].bspListStart_FullDynamic);
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->LevRenderLists[player].ptrQuadBlocksRendered_FullDynamic);
	}

	for (u32 i = 0; i < len(gGT->otSwapchainDB); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->otSwapchainDB[i]);
	}

	NativeCheckpoint_RelocateJitPool(oldHeader, liveHeader, &gGT->JitPools.thread);
	NativeCheckpoint_RelocateJitPool(oldHeader, liveHeader, &gGT->JitPools.instance);
	NativeCheckpoint_RelocateJitPool(oldHeader, liveHeader, &gGT->JitPools.smallStack);
	NativeCheckpoint_RelocateJitPool(oldHeader, liveHeader, &gGT->JitPools.mediumStack);
	NativeCheckpoint_RelocateJitPool(oldHeader, liveHeader, &gGT->JitPools.largeStack);
	NativeCheckpoint_RelocateJitPool(oldHeader, liveHeader, &gGT->JitPools.particle);
	NativeCheckpoint_RelocateJitPool(oldHeader, liveHeader, &gGT->JitPools.oscillator);
	NativeCheckpoint_RelocateJitPool(oldHeader, liveHeader, &gGT->JitPools.rain);

	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->visMem1);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->visMem2);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->ptrCircle);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->ptrClod);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->ptrDustpuff);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->ptrSmoking);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->ptrSparkle);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->mpkIcons);
	for (u32 i = 0; i < len(gGT->iconGroup); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->iconGroup[i]);
	}

	for (u32 i = 0; i < len(gGT->threadBuckets); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->threadBuckets[i].thread);
		NativeCheckpoint_RelocatePointerOrImageSlot(oldHeader, liveHeader, &gGT->threadBuckets[i].s_longName);
		NativeCheckpoint_RelocatePointerOrImageSlot(oldHeader, liveHeader, &gGT->threadBuckets[i].s_shortName);
	}

	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->ptrRenderBucketInstance);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->particleList_ordinary);
	NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->particleList_heatWarp);
	NativeCheckpoint_RelocateParticleList(oldHeader, liveHeader, gGT->particleList_ordinary, gGT->JitPools.particle.maxItems);
	NativeCheckpoint_RelocateParticleList(oldHeader, liveHeader, gGT->particleList_heatWarp, gGT->JitPools.particle.maxItems);
	for (u32 i = 0; i < len(gGT->trafficLights.all); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->trafficLights.all[i]);
	}
	for (u32 i = 0; i < len(gGT->ptrIcons); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->ptrIcons[i]);
	}
	for (u32 i = 0; i < len(gGT->modelPtr); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->modelPtr[i]);
	}
	for (u32 i = 0; i < len(gGT->drivers); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->drivers[i]);
	}
	for (u32 i = 0; i < len(gGT->driversInRaceOrder); i++)
	{
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &gGT->driversInRaceOrder[i]);
	}

	NativeCheckpoint_RelocateThreadsInPool(oldHeader, liveHeader, &gGT->JitPools.thread);
	NativeCheckpoint_RelocateInstancesInPool(oldHeader, liveHeader, &gGT->JitPools.instance, gGT->numPlyrCurrGame);
	NativeCheckpoint_RelocateRainPool(oldHeader, liveHeader, &gGT->JitPools.rain);
	NativeCheckpoint_RelocateThreadObjectsInPool(oldHeader, liveHeader, &gGT->JitPools.thread);
	for (u32 i = 0; i < len(gGT->drivers); i++)
	{
		NativeCheckpoint_RelocateDriver(oldHeader, liveHeader, gGT->drivers[i]);
	}
}

internal void NativeCheckpoint_RelocateRuntimePointers(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader)
{
	NativeCheckpoint_RelocateDataPointers(oldHeader, liveHeader);
	NativeCheckpoint_RelocateGlobalPointers(oldHeader, liveHeader);
	NativeCheckpoint_RelocateD230Pointers(oldHeader, liveHeader);
	NativeCheckpoint_RelocateV230Pointers(oldHeader, liveHeader);
	NativeCheckpoint_RelocateD231Pointers(oldHeader, liveHeader);
	NativeCheckpoint_RelocateD232Pointers(oldHeader, liveHeader);
	NativeCheckpoint_RelocateD233Pointers(oldHeader, liveHeader);
	NativeCheckpoint_RelocateRectMenu(oldHeader, liveHeader, &gGarage.menuGarage);
	NativeCheckpoint_RelocateCreditsPointers(oldHeader, liveHeader);
	NativeCheckpoint_RelocateGameTrackerPointers(oldHeader, liveHeader);
}

internal int NativeCheckpoint_CapturePointerSlotState(void *dst, int dstSize)
{
	struct NativeCheckpointHeader liveHeader;
	struct NativeCheckpointPointerSlotState *state = (struct NativeCheckpointPointerSlotState *)dst;
	u32 count = 0;

	if ((dst == NULL) || (dstSize != (int)sizeof(*state)))
	{
		return 0;
	}
	if (!NativeCheckpoint_InitHeader(&liveHeader))
	{
		return 0;
	}

	memset(state, 0, sizeof(*state));

	for (u32 i = 0; i < s_nativeCheckpointPointerSlotCount; i++)
	{
		u32 slotAddress;
		u32 slotOffset;

		if (count >= NATIVE_CHECKPOINT_POINTER_SLOT_CAP)
		{
			return 0;
		}
		if (!NativeCheckpoint_PtrToU32(s_nativeCheckpointPointerSlots[i], &slotAddress))
		{
			continue;
		}

		const struct NativeCheckpointAddressRange *slotRange = NativeCheckpoint_FindAddressOwner(&liveHeader, slotAddress, &slotOffset);
		if (slotRange == NULL)
		{
			continue;
		}

		state->records[count].slotRegion = slotRange->kind;
		state->records[count].slotOffset = slotOffset;
		count++;
	}

	state->count = count;
	return 1;
}

internal int NativeCheckpoint_ApplyPointerSlotState(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader,
                                                    const void *src, int srcSize)
{
	const struct NativeCheckpointPointerSlotState *state = (const struct NativeCheckpointPointerSlotState *)src;

	if ((oldHeader == NULL) || (liveHeader == NULL) || (src == NULL) || (srcSize != (int)sizeof(*state)))
	{
		return 0;
	}
	if (state->count > NATIVE_CHECKPOINT_POINTER_SLOT_CAP)
	{
		return 0;
	}

	s_nativeCheckpointPointerSlotCount = 0;

	for (u32 i = 0; i < state->count; i++)
	{
		const struct NativeCheckpointPointerSlotRecord *record = &state->records[i];
		void *slot = NativeCheckpoint_GetAddressFromRangeOffset(liveHeader, record->slotRegion, record->slotOffset);

		if (slot == NULL)
		{
			return 0;
		}

		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, slot);
		NativeCheckpoint_RegisterPointerSlot(slot);
	}

	return 1;
}

internal void NativeCheckpoint_RelocateMempackPointers(const struct NativeCheckpointHeader *oldHeader, const struct NativeCheckpointHeader *liveHeader)
{
	for (u32 i = 0; i < len(mempack); i++)
	{
		struct Mempack *pack = &mempack[i];

		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &pack->start);
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &pack->lastFreeByte);
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &pack->endOfAllocator);
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &pack->endOfMemory);
		NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &pack->firstFreeByte);

		for (u32 bookmarkIndex = 0; bookmarkIndex < len(pack->bookmarks); bookmarkIndex++)
		{
			NativeCheckpoint_RelocatePointerSlot(oldHeader, liveHeader, &pack->bookmarks[bookmarkIndex]);
		}
	}
}

internal int NativeCheckpoint_CaptureRegion(u32 kind, void *dst, int dstSize)
{
	if (kind == NATIVE_CHECKPOINT_REGION_PMAP)
	{
		return NativeCheckpoint_CapturePointerSlotState(dst, dstSize);
	}
	if (kind == NATIVE_CHECKPOINT_REGION_NATS)
	{
		return NativeState_Capture(dst, dstSize);
	}
	if (kind == NATIVE_CHECKPOINT_REGION_GLOB)
	{
		return NativeCheckpoint_CaptureGlobals(dst, dstSize);
	}

	void *src = NativeCheckpoint_GetRegionPtr(kind);
	if (src == NULL)
	{
		return 0;
	}

	memcpy(dst, src, (size_t)dstSize);
	return 1;
}

internal int NativeCheckpoint_RestoreRegion(u32 kind, const void *src, int srcSize)
{
	if (kind == NATIVE_CHECKPOINT_REGION_GLOB)
	{
		return NativeCheckpoint_RestoreGlobals(src, srcSize);
	}

	void *dst = NativeCheckpoint_GetRegionPtr(kind);
	if (dst == NULL)
	{
		return 0;
	}

	memcpy(dst, src, (size_t)srcSize);
	return 1;
}

internal int NativeCheckpoint_InitHeader(struct NativeCheckpointHeader *header)
{
	u32 offset = NativeCheckpoint_Align4((u32)sizeof(*header));
	local_persist const u32 regionKinds[] = {
	    NATIVE_CHECKPOINT_REGION_DATA, NATIVE_CHECKPOINT_REGION_D230, NATIVE_CHECKPOINT_REGION_V230, NATIVE_CHECKPOINT_REGION_D231,
	    NATIVE_CHECKPOINT_REGION_D232, NATIVE_CHECKPOINT_REGION_D233, NATIVE_CHECKPOINT_REGION_GAR3, NATIVE_CHECKPOINT_REGION_CRD3,
	    NATIVE_CHECKPOINT_REGION_MPAK, NATIVE_CHECKPOINT_REGION_SCRP, NATIVE_CHECKPOINT_REGION_PMAP, NATIVE_CHECKPOINT_REGION_NATS,
	    NATIVE_CHECKPOINT_REGION_GLOB,
	};

	memset(header, 0, sizeof(*header));
	header->magic = NATIVE_CHECKPOINT_MAGIC;
	header->version = NATIVE_CHECKPOINT_VERSION;
	header->regionCount = (u32)len(regionKinds);
	if (!NativeCheckpoint_PtrToU32((const void *)(uintptr_t)&NativeCheckpoint_GetSize, &header->codeAnchor))
	{
		return 0;
	}
	if (!NativeCheckpoint_FillAddressRanges(header))
	{
		return 0;
	}

	if (header->regionCount > len(header->regions))
	{
		return 0;
	}

	for (u32 i = 0; i < header->regionCount; i++)
	{
		const int regionSize = NativeCheckpoint_GetRegionSize(regionKinds[i]);

		if (regionSize <= 0)
		{
			return 0;
		}

		header->regions[i].kind = regionKinds[i];
		header->regions[i].offset = offset;
		header->regions[i].size = (u32)regionSize;
		offset = NativeCheckpoint_Align4(offset + (u32)regionSize);
	}

	header->size = offset;
	return 1;
}

internal int NativeCheckpoint_ValidateHeader(const struct NativeCheckpointHeader *header, int srcSize)
{
	struct NativeCheckpointHeader liveHeader;
	u32 i;

	if ((header == NULL) || (srcSize < (int)sizeof(*header)))
	{
		return 0;
	}
	if ((header->magic != NATIVE_CHECKPOINT_MAGIC) || (header->version != NATIVE_CHECKPOINT_VERSION))
	{
		return 0;
	}
	if ((header->size < sizeof(*header)) || (header->size > (u32)srcSize))
	{
		return 0;
	}
	if (!NativeCheckpoint_InitHeader(&liveHeader))
	{
		return 0;
	}
	if ((header->size != liveHeader.size) || (header->regionCount != liveHeader.regionCount))
	{
		return 0;
	}
	if (header->addressRangeCount != liveHeader.addressRangeCount)
	{
		return 0;
	}

	for (i = 0; i < header->addressRangeCount; i++)
	{
		const struct NativeCheckpointAddressRange *range = &header->addressRanges[i];
		const struct NativeCheckpointAddressRange *liveRange = &liveHeader.addressRanges[i];

		if ((range->kind != liveRange->kind) || (range->size != liveRange->size))
		{
			return 0;
		}
		if (!NativeCheckpoint_IsAddressRangeValid(range) || !NativeCheckpoint_IsAddressRangeValid(liveRange))
		{
			return 0;
		}
	}

	for (i = 0; i < header->regionCount; i++)
	{
		const struct NativeCheckpointRegion *region = &header->regions[i];
		const struct NativeCheckpointRegion *liveRegion = &liveHeader.regions[i];
		const u32 end = region->offset + region->size;

		if ((region->kind != liveRegion->kind) || (region->offset != liveRegion->offset) || (region->size != liveRegion->size))
		{
			return 0;
		}
		if ((region->size == 0) || (region->offset < sizeof(*header)) || (end < region->offset) || (end > header->size))
		{
			return 0;
		}
	}

	return 1;
}

int NativeCheckpoint_GetSize(void)
{
	struct NativeCheckpointHeader header;

	if (!NativeCheckpoint_InitHeader(&header))
	{
		return 0;
	}

	return (int)header.size;
}

int NativeCheckpoint_Capture(void *dst, int dstSize)
{
	struct NativeCheckpointHeader header;
	u8 *bytes = (u8 *)dst;

	if (!NativeCheckpoint_InitHeader(&header))
	{
		return 0;
	}
	if ((dst == NULL) || (dstSize < (int)header.size))
	{
		return 0;
	}

	header.mempackArena = *Platform_GetMempackArena();
	header.psxRandSeed = PSX_BIOS_GetRandSeed();
	header.activeMempackIndex = NativeCheckpoint_GetActiveMempackIndex();

	memset(dst, 0, header.size);
	memcpy(dst, &header, sizeof(header));

	for (u32 i = 0; i < header.regionCount; i++)
	{
		struct NativeCheckpointRegion *region = &header.regions[i];

		if (!NativeCheckpoint_CaptureRegion(region->kind, &bytes[region->offset], (int)region->size))
		{
			return 0;
		}
	}

	return 1;
}

int NativeCheckpoint_Restore(const void *src, int srcSize)
{
	const struct NativeCheckpointHeader *header = (const struct NativeCheckpointHeader *)src;
	const u8 *bytes = (const u8 *)src;
	const struct NativeCheckpointRegion *nativeStateRegion = NULL;
	const struct NativeCheckpointRegion *pointerMapRegion = NULL;
	struct NativeCheckpointHeader liveHeader;

	if (!NativeCheckpoint_ValidateHeader(header, srcSize))
	{
		return 0;
	}
	if (!NativeCheckpoint_InitHeader(&liveHeader))
	{
		return 0;
	}

	// NOTE(aalhendi): Restore defaults for uncaptured data, such as the credits
	// position prefix. The regions restored below include the complete D233 image.
	OVR233_ResetRuntimeState();

	for (u32 i = 0; i < header->regionCount; i++)
	{
		const struct NativeCheckpointRegion *region = &header->regions[i];

		if (region->kind == NATIVE_CHECKPOINT_REGION_NATS)
		{
			nativeStateRegion = region;
		}
		else if (region->kind == NATIVE_CHECKPOINT_REGION_PMAP)
		{
			pointerMapRegion = region;
		}
		else
		{
			if (!NativeCheckpoint_RestoreRegion(region->kind, &bytes[region->offset], (int)region->size))
			{
				return 0;
			}
		}
	}

	PSX_BIOS_SetRandSeed(header->psxRandSeed);
	Platform_ConfigureMempackArena();
	NativeCheckpoint_RelocateMempackPointers(header, &liveHeader);
	NativeCheckpoint_RelocateRuntimePointers(header, &liveHeader);
	if (pointerMapRegion == NULL)
	{
		return 0;
	}
	if (!NativeCheckpoint_ApplyPointerSlotState(header, &liveHeader, &bytes[pointerMapRegion->offset], (int)pointerMapRegion->size))
	{
		return 0;
	}
	Platform_RepairResidentPointers(header->activeMempackIndex);

	if (nativeStateRegion == NULL)
	{
		return 0;
	}
	if (!NativeState_Restore(&bytes[nativeStateRegion->offset], (int)nativeStateRegion->size))
	{
		return 0;
	}

	return 1;
}
