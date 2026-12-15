#ifndef CTR_NATIVE_FUNCTIONS_H
#define CTR_NATIVE_FUNCTIONS_H

struct CharacterReference;

// Retail overlay address labels; declared as functions to preserve existing address-taking call sites.
void OVR_Region1(void);
void OVR_Region2(void);
void OVR_Region3(void);
void CS_EndOfFile(void);
void RB_EndOfFile(void);
void AH_EndOfFile(void);
void MM_EndOfFile(void);

void CAM_ClearScreen(struct GameTracker *gGT);
void CAM_Init(struct CameraDC *cDC, s32 cameraID, struct Driver *d, struct PushBuffer *pb);
int CAM_Path_GetNumPoints(void);
u8 CAM_Path_Move(int frameIndex, s16 *position, s16 *rotation, s16 *pathFlagsOut);
int CAM_MapRange_PosPoints(SVec3 *pos1, SVec3 *pos2, SVec3 *currPos);
void CAM_SetDesiredPosRot(struct CameraDC *cDC, const SVec3 *pos, const SVec3 *rot);

void BOTS_Adv_AdjustDifficulty(int racerCount);
void BOTS_EmptyFunc(void);
void BOTS_UpdateGlobals(void);
void BOTS_GotoStartingLine(struct Driver *d);

b32 CDSYS_Init(b32 boolUseDisc);
u32 CDSYS_GetFilePosInt(char *fileString, int *filePos);
void CDSYS_SetMode_StreamData(void);
void CDSYS_SetMode_StreamAudio(void);
int CDSYS_SetXAToLang(int lang);
void CDSYS_XaCallbackCdSync(u8 result, u8 *unk);  //+unk to adhere to *CdlCB
void CDSYS_XaCallbackCdReady(u8 result, u8 *unk); //+unk to adhere to *CdlCB
void CDSYS_SpuCallbackIRQ(void);
void CDSYS_SpuCallbackTransfer(void);
void CDSYS_SpuEnableIRQ(void);
void CDSYS_SpuDisableIRQ(void);
void CDSYS_SpuGetMaxSample(void);
void CDSYS_SpuGetMaxSampleAtOffset(int xaCurrOffset);
int CDSYS_XAGetNumTracks(int categoryID);
int CDSYS_XAGetTrackLength(int categoryID, int xaID);
int CDSYS_XAPlay(int categoryID, int xaID);
int CDSYS_XAPlayLocalized(int categoryID, int xaID);
void CDSYS_XAPauseRequest(void);
void CDSYS_XAPauseForce(void);
void CDSYS_XAPauseAtEnd(void);

struct MetaDataMODEL *COLL_LevModelMeta(u32 id);
// 3P/4P split-screen uses reduced detail unless the level is loaded at full detail.
static inline bool GAME_IsReducedDetailSplitScreen(void)
{
	return GAME_TRACKER->numPlyrCurrGame > 2 && !sdata->highDetailSplitScreenLevel;
}

static inline CollSearchFlags COLL_SearchLodFlag(void)
{
	return GAME_IsReducedDetailSplitScreen() ? 0 : COLL_SEARCH_HIGH_LOD;
}
void COLL_SearchBSP_CallbackQUADBLK(const SVec3 *top, const SVec3 *bottom, struct ScratchpadStruct *sps, s32 hitRadius);
void COLL_SearchBSP_CallbackPARAM(struct BSP *root, struct BoundingBox *bbox, CollBspLeafCallback callback, struct ScratchpadStruct *sps);

void CTR_CycleTex_AllModels(u32 numModels, struct Model **pModelArray, int timer);
void CTR_CycleTex_LEV(struct AnimTex *animtex, int timer);
void CTR_ErrorScreen(u8 r, u8 g, u8 b);
void CTR_CycleTex_Model(struct AnimTex *animtex, int timer);
void CTR_CycleTex_2p3p4pWumpaHUD(u32 *ptrActiveTex, u32 *ptrArray, int numFrames);
void CTR_ClearRenderLists_1P2P(struct GameTracker *gGT, int numPlyrCurrGame);
void CTR_ClearRenderLists_3P4P(struct GameTracker *gGT, int numPlyrCurrGame);
void CTR_EmptyFunc_MainFrame_ResetDB(void);
void CTR_MatrixToRot(SVECTOR *rot, MATRIX *matrix, u32 flags);
void CTR_ScrambleGhostString(char *dst, const char *src);
void CTR_unknownMaybeThunk1(void *dst, void *src);
void CTR_unknownMaybeThunk2(void *dst, void *src);
void CTR_unknownMaybeThunk3(void *dst, void *src, int byteCount);
u32 PSX_BIOS_GetRandSeed(void);
void PSX_BIOS_SetRandSeed(u32 seed);
int rand(void);
void srand(unsigned int seed);

void CTR_Box_DrawWirePrims(s16 x1, s16 y1, s16 x2, s16 y2, s32 r, s32 g, s32 b, u32 *ot, struct PrimMem *primMem);
void CTR_Box_DrawWireBox(RECT *r, const Color *color, void *ot, struct PrimMem *primMem);
void CTR_Box_DrawClearBox(const RECT *r, const Color *color, s32 transparency, u32 *ot, struct PrimMem *primMem);
void CTR_Box_DrawSolidBox(RECT *r, const Color *color, u32 *ot, struct PrimMem *primMem);
void CTR_Box_DrawGradientBox(RECT *r, const Color *top, const Color *bottom, u32 *ot, struct PrimMem *primMem);

// decal
u32 DecalFont_boolRacingWheel(void);
void DecalFont_DrawLine(char *str, s16 posX, s16 posY, s16 fontType, s16 flags);
void DecalFont_DrawLineStrlen(char *str, s16 len, s16 posX, s16 posY, s16 fontType, s16 flags);
s32 DecalFont_DrawMultiLine(char *str, s16 posX, s16 posY, s16 maxPixLen, s16 fontType, s16 flags);
void DecalGlobal_EmptyFunc_MainFrame_ResetDB(struct GameTracker *tracker);
void DecalGlobal_Clear(struct GameTracker *gGT);
void DecalGlobal_Store(struct GameTracker *gGT, struct LevTexLookup *LTL);
// Lookup keys contain 16 readable bytes (including padding), word-aligned on PSX.
struct IconGroup *DecalGlobal_FindInLEV(struct Level *level, const char *name);
struct Icon *DecalGlobal_FindInMPK(struct Icon *icons, const char *name);
void DecalHUD_DrawPolyFT4(struct Icon *icon, s32 posX, s32 posY, struct PrimMem *primMem, u32 *ot, u8 transparency, s16 scale);
void DecalHUD_DrawPolyGT4(struct Icon *icon, s32 posX, s32 posY, struct PrimMem *primMem, u32 *ot, Color color0, Color color1, Color color2, Color color3,
                          u8 transparency, s16 scale);
void DecalMP_01(struct GameTracker *gGT);
void DecalMP_02(struct GameTracker *gGT);
void DecalMP_03(struct GameTracker *gGT);

struct DisplayBlurTile;
u32 *DISPLAY_Blur_SubFunc(u32 *prim, struct DisplayBlurTile *tile);
void DISPLAY_Blur_Main(struct PushBuffer *pb, s32 strength);
void DISPLAY_Swap(void);


void DropRain_MakeSound(struct GameTracker *gGT);
void DropRain_Reset(struct GameTracker *gGT);

void EngineSound_Player(struct Driver *driver);
int EngineSound_VolumeAdjust(int desired, int current, int step);
void EngineSound_AI(struct Driver *ai, struct Driver *cameraDriver, int slotIndex, int distance, int distanceDelta, u32 lr);
void EngineSound_NearestAIs(void);

// ElimBG
void ElimBG_Activate(struct GameTracker *gGT);
void ElimBG_Deactivate(struct GameTracker *gGT);
void ElimBG_HandleState(struct GameTracker *gGT);
void ElimBG_SaveScreenshot_Full(struct GameTracker *gGT);

// gamepad
void GAMEPAD_Init(struct GamepadSystem *gGamepads);
void GAMEPAD_SetMainMode(void);
void GAMEPAD_PollVsync(struct GamepadSystem *gGamepads);
s32 GAMEPAD_GetNumConnected(struct GamepadSystem *gGamepads);
s32 GAMEPAD_ProcessHold(struct GamepadSystem *gGamepads);
void GAMEPAD_ProcessSticks(struct GamepadSystem *gGamepads);
s32 GAMEPAD_ProcessTapRelease(struct GamepadSystem *gGamepads);
void GAMEPAD_ProcessMotors(struct GamepadSystem *gGamepads);
s32 GAMEPAD_ProcessAnyoneVars(struct GamepadSystem *gGamepads);
void GAMEPAD_ProcessState(struct GamepadBuffer *pad, s32 padState, s32 id);
void GAMEPAD_ShockForce2(struct Driver *d, s32 frame, s32 val);

b32 GAMEPROG_CheckGhostsBeaten(s32 ghostID);
void GAMEPROG_AdvPercent(struct AdvProgress *adv);
// Like AdvPercent, for the profile of a card slot that need not be the one being played.
void GAMEPROG_NewGame_OnBoot(void);
void GAMEPROG_GetPtrHighScoreTrack(void);
struct HighScoreTrack *GAMEPROG_CustomHighScoreTrack(int levelID);
// The custom character identity slot of a record entry, NULL when the entry is not a record.
uint64_t *GAMEPROG_HighScoreIdentity(const struct HighScoreEntry *entry);
void GAMEPROG_CustomBeginLevel(int levelID);
void GAMEPROG_CustomSaveHighScore(int levelID);
int GAMEPROG_CustomLoadGhost(int levelID, struct GhostHeader *ghost);
int GAMEPROG_CustomSaveGhost(int levelID, const struct GhostHeader *ghost);
void GAMEPROG_InitFullMemcard(struct MemcardData *mcd);
void GAMEPROG_ResetAdvMultiplayer(struct AdvMultiplayerSettings *settings);
void GAMEPROG_ResetChaosSettings(struct ChaosSettings *settings);
int GAMEPROG_RelicTargetTime(int levelID, int tier);
int GAMEPROG_AdventureTimeLimit(int time);
int GAMEPROG_AdventureBossLosses(int losses);
// How often the race on a level was lost, counted by the pad it was entered from.
int GAMEPROG_AdventureBotDifficulty(int difficulty);
int GAMEPROG_AdventureLossIndex(int losses);
void GAMEPROG_SaveCupProgress(void);
void GAMEPROG_SyncGameAndCard(struct GameProgress *memcardProg, struct GameProgress *currentProg);

// ghost
void GhostReplay_Init1(void);
void GhostReplay_Init2(void);
void GhostReplay_ThTick(struct Thread *t);
void GhostTape_Destroy(void);
void GhostTape_End(void);
void GhostTape_Start(void);
void GhostTape_WriteBoosts(s32 addReserve, u32 type, s32 speedCap);
void GhostTape_WriteMoves(s16 raceFinished);

// howl
int CountSounds(void);
int OtherFX_Play(u32 soundID, int flags);
void OtherFX_Play_Echo(u32 soundID, int flags, int echoFlag);
int OtherFX_Play_LowLevel(u32 soundID, u8 boolAntiSpam, u32 flags);
u32 OtherFX_Modify(u32 soundId, u32 flags);
void OtherFX_Stop1(int soundID_count);
void OtherFX_Stop2(int soundID_count);
void OtherFX_RecycleNew(u32 *soundID_Count, u32 newSoundID, u32 modifyFlags);
void OtherFX_RecycleMute(u32 *soundID_Count);
b32 EngineAudio_InitOnce(u32 soundID, u32 flags);
s16 EngineAudio_Recalculate(u32 soundID, u32 sfx);
void EngineAudio_Stop(u32 soundID);
void SetReverbMode(u16 newReverbMode);
int CseqMusic_Start(u16 songID, s32 deltaBPM, struct SongSet *songSet, int songSetActiveBits, b32 boolLoopAtEnd);
void CseqMusic_Pause(void);
void CseqMusic_Resume(void);
void CseqMusic_ChangeVolume(u16 songID, int newVol, int newStep);
void CseqMusic_Restart(u16 songID, int newStep);
void CseqMusic_ChangeTempo(u16 songID, s32 deltaBPM);
void CseqMusic_AdvHubSwap(u16 songID, struct SongSet *songSet, int songSetActiveBits);
void CseqMusic_Stop(u16 songID);
void CseqMusic_StopAll(void);
int CustomSca_Serve(void *destination, int sector, int count);
void Bank_ResetAllocator(void);
int Bank_Alloc(int bankID, struct Bank *ptrBank);
int Bank_AssignSpuAddrs(void);
void Bank_Destroy(struct Bank *ptrLastBank);
void Bank_ClearInRange(u16 min, u16 max);
int Bank_Load(int bankID, struct Bank *ptrBank);
bool Bank_EnsureOtherFX(u16 soundID);
bool Bank_LocalizedVoice(u16 soundID, struct OtherFX *meta, u16 *spuAddr);
void Bank_ClearLocalizedVoices(u16 min, u16 size);
void Bank_InvalidateLocalizedVoices(void);
int Bank_DestroyLast(void);
void Bank_DestroyUntilIndex(int index);
void Bank_DestroyAll(void);
u32 howl_InstrumentPitch(int basePitch, int pitchIndex, u32 distort);
int howl_InitGlobals(char *filename);
void howl_ParseHeader(struct HowlHeader *hh);
void howl_ParseCseqHeader(struct CseqHeader *ch);
int howl_LoadHeader(char *filename);
int howl_SetSong(int songID);
int howl_LoadSong(void);
void howl_ErasePtrCseqHeader(void);
u8 *howl_GetNextNote(u8 *currNote, int *noteLen);
void cseq_opcode00_empty(struct SongSeq *seq);
void cseq_opcode01_noteoff(struct SongSeq *seq);
void cseq_opcode02_empty(struct SongSeq *seq);
void cseq_opcode03(struct SongSeq *seq);
void cseq_opcode04_empty(struct SongSeq *seq);
void howl_InitChannelAttr_Music(struct SongSeq *seq, struct ChannelAttr *attr, int index, int channelVol);
void cseq_opcode_from06and07(struct SongSeq *seq);
void cseq_opcode05_noteon(struct SongSeq *seq);
void cseq_opcode06(struct SongSeq *seq);
void cseq_opcode07(struct SongSeq *seq);
void cseq_opcode08(struct SongSeq *seq);
void cseq_opcode09(struct SongSeq *seq);
void cseq_opcode0a(struct SongSeq *seq);
struct SongSeq *SongPool_FindFreeChannel(void);
u32 SongPool_CalculateTempo(s16 const60, s16 tpqn, s16 bpm);
void SongPool_ChangeTempo(struct Song *song, s32 deltaBPM);
void SongPool_Start(struct Song *song, u16 songID, s32 deltaBPM, b32 boolLoopAtEnd, struct SongSet *songSet, int songSetActiveBits);
void SongPool_Volume(struct Song *song, int newVol, int newStep, b32 boolImm);
void SongPool_AdvHub1(struct Song *song, int seqID, int vol, b32 boolImm);
void SongPool_AdvHub2(struct Song *song, struct SongSet *songSet, int songSetActiveBits);
void SongPool_StopCseq(struct SongSeq *seq);
void SongPool_StopAllCseq(struct Song *song);
b32 howl_Disable(void);
void UpdateChannelVol_EngineFX(struct EngineFX *engineFX, struct ChannelAttr *attr, u32 vol, s32 LR);
void UpdateChannelVol_OtherFX(struct OtherFX *otherFX, struct ChannelAttr *attr, u32 vol, s32 LR);
void UpdateChannelVol_Music(struct SongSeq *songSeq, struct ChannelAttr *attr, s32 index, u32 vol);
void UpdateChannelVol_EngineFX_All(void);
void UpdateChannelVol_Music_All(void);
void UpdateChannelVol_OtherFX_All(void);
s32 howl_VolumeGet(s32 type);
void howl_VolumeSet(s32 type, u8 vol);
s32 howl_ModeGet(void);
void howl_ModeSet(s32 newMode);
void OptionsMenu_TestSound(s32 newRow, b32 newBoolPlay);
void Smart_EnterCriticalSection(void);
void Smart_ExitCriticalSection(void);
void Channel_SetVolume(struct ChannelAttr *attr, int volume, int LR);
int Channel_FindSound(int soundID);
struct ChannelStats *Channel_AllocSlot_AntiSpam(u16 soundID, u8 boolUseAntiSpam, int flags, struct ChannelAttr *attr);
struct ChannelStats *Channel_AllocSlot(int flags, struct ChannelAttr *attr);
struct ChannelStats *Channel_SearchFX_EditAttr(int type, int soundID, int updateFlags, struct ChannelAttr *attr);
struct ChannelStats *Channel_SearchFX_Destroy(int type, int soundID, int flags);
void Channel_DestroyAll_LowLevel(int opt1, b32 boolKeepMusic, u8 type);
void Channel_ParseSongToChannels(void);
void Channel_UpdateChannels(void);
void Cutscene_VolumeBackup(void);
void Cutscene_VolumeRestore(void);
void howl_PlayAudio_Update(void);
void howl_InitChannelAttr_EngineFX(struct EngineFX *engineFX, struct ChannelAttr *attr, int vol, int LR, int distort);
void howl_InitChannelAttr_OtherFX(struct OtherFX *otherFX, struct ChannelAttr *attr, int vol, int LR, int distort);
void howl_PauseAudio(void);
void howl_UnPauseChannel(struct ChannelStats *stats);
void howl_UnPauseAudio(void);
void howl_StopAudio(b32 boolErasePauseBackup, b32 boolEraseMusic, b32 boolDestroyAllFX);
void Voiceline_PoolInit(void);
void Voiceline_ClearTimeStamp(void);
void Voiceline_PoolClear(void);
void Voiceline_StopAll(void);
void Voiceline_ToggleEnable(int toggle);
void Voiceline_RequestPlay(u32 voiceID, u32 characterID, u32 characterID2);
void Voiceline_RequestPlayOwned(u32 voiceID, u32 characterID, u32 characterID2, const struct Driver *speaker);
void Voiceline_StartPlay(struct Item *voiceLine);
void Voiceline_Update(void);
void Voiceline_PlayWrongWay(struct Driver *driver);
void Voiceline_EmptyFunc(void);
void Voiceline_SetDefaults(void);
void Audio_SetState(u32 state);
void Audio_SetState_Safe(int state);
void Audio_AdvHub_SwapSong(int levelID);
void Audio_SetMaskSong(u32 tempo);
void Audio_Update1(void);
void Audio_SetDefaults(void);
void Audio_SetReverbMode(int levelID);
void Music_SetIntro(void);
void Music_LoadBanks(void);
struct NativeTrackMetadata;
void MusicPreview_Request(int retail, const struct NativeTrackMetadata *track);
void MusicPreview_Restore(void);
void MusicPreview_Update(void);
int MusicPreview_Busy(void);
u32 Music_AsyncParseBanks(void);
void Music_SetDefaults(void);
void Music_Adjust(u32 songID, int newTempo, struct SongSet *set, u32 songSetActiveBits);
void Music_LowerVolume(void);
void Music_RaiseVolume(void);
void Music_Restart(void);
void Music_Stop(void);
void Music_Start(u32 songID);
void Music_End(void);
u32 Music_GetHighestSongPlayIndex(void);
void GTE_AudioLR_Inst(MATRIX *matrix, s32 *vec);
void GTE_AudioLR_Driver(MATRIX *matrix, struct Driver *driver, s32 *out);
int GTE_GetSquaredLength(s32 *vec);
int GTE_GetSquaredDistance(s16 *pos1, s16 *pos2);
void CalculateVolumeFromDistance(u32 *soundIDCount, u32 soundID, int distance);
void PlayWarppadSound(u32 distance);
void Level_SoundLoopSet(int *soundIDCount, u32 soundID, u32 volume);
void Level_SoundLoopFade(struct SoundFadeInput *fade, u32 soundID, int desiredVolume, int fadeStep);
void Level_RandomFX(int *cooldown, u32 soundID, int baseCooldown, u32 randomRange, int volumeScale);
void Level_AmbientSound(void);
void PlaySound3D(u32 soundID, struct Instance *inst);
void PlaySound3D_Flags(u32 *flags, u32 soundID, struct Instance *inst);
void Garage_Init(void);
void Garage_Enter(int charId);
void Garage_PlayFX(u32 soundId, int charId);
void Garage_LerpFX(void);
void Garage_MoveLR(int desiredId);
void Garage_Leave(void);

// INSTANCE
void INSTANCE_Birth(struct Instance *inst, struct Model *model, const char *name, struct Thread *th, u32 flags);
struct Instance *INSTANCE_Birth2D(struct Model *model, const char *name, struct Thread *th);
struct Instance *INSTANCE_Birth3D(struct Model *model, const char *name, struct Thread *th);
struct Instance *INSTANCE_BirthWithThread(s32 modelID, const char *name, s32 poolType, s32 bucket, void *funcThTick, s32 objSize, struct Thread *parent);
struct Instance *INSTANCE_Birth2DWithThread(s32 modelID, const char *name, s32 poolType, s32 bucket, void *funcThTick, s32 objSize, struct Thread *parent);
struct Instance *INSTANCE_BirthWithThread_Stack(const struct InstanceBirthParams *params);
void INSTANCE_Death(struct Instance *inst);
s32 INSTANCE_GetNumAnimFrames(struct Instance *pInstance, s32 animIndex);
void INSTANCE_LevInitAll(struct InstDef *definitions, s32 count);

// JitPool
int JitPool_Add(struct JitPool *AP);
void JitPool_Clear(struct JitPool *AP);
void JitPool_Init(struct JitPool *AP, int maxItems, int itemSize, char *name);
void JitPool_Remove(struct JitPool *AP, struct Item *item);

// LevInstDef
void LevInstDef_UnPack(struct mesh_info *ptr_mesh_info);
void LevInstDef_RePack(struct mesh_info *ptr_mesh_info, b32 boolAdvHub);

struct Instance *LinkedCollide_Hitbox_Desc(struct HitboxDesc *objBoxDesc);
struct Instance *LinkedCollide_Hitbox(struct Instance *objInst, struct Thread *_objTh, struct Thread *thBucket, struct BoundingBox bbox);
struct Instance *LinkedCollide_Radius(struct Instance *objInst, struct Thread *_objTh, struct Thread *thBucket, u32 hitRadius);
void LHMatrix_Parent(struct Instance *pDst, struct Instance *pSrc, const SVec3 *transVec);

// LIST
void LIST_AddBack(struct LinkedList *L, struct Item *I);
void LIST_AddFront(struct LinkedList *L, struct Item *I);
void LIST_Clear(struct LinkedList *L);
void *LIST_GetFirstItem(struct LinkedList *L);
void *LIST_GetNextItem(struct Item *I);

void LOAD_AppendQueue(struct BigHeader *bigfile, int type, int fileIndex, void *destinationPtr, void (*callback)(struct LoadQueueSlot *));
int LOAD_DriverMPK(struct BigHeader *bigfile, int levelLOD, void (*callback)(struct LoadQueueSlot *));
int LOAD_PredictRaceFieldSize(int gameMode1, s32 cupID, int playerCount);
b32 MM_Characters_IsCharacterUnlocked(s16 characterID);
void LOAD_Hub_Main(struct BigHeader *bigfilePtr);
void LOAD_Hub_ReadFile(struct BigHeader *bigfile, int levID, int packID);
void LIST_Init(struct LinkedList *L, struct Item *item, int itemSize, int numItems);
struct Item *LIST_RemoveBack(struct LinkedList *L);
struct Item *LIST_RemoveFront(struct LinkedList *L);
struct Item *LIST_RemoveMember(struct LinkedList *L, struct Item *I);

void LOAD_Callback_Overlay_Generic(struct LoadQueueSlot *);
void LOAD_Callback_Overlay_230(void);
void LOAD_Callback_Overlay_231(void);
void LOAD_Callback_Overlay_232(void);
void LOAD_Callback_Overlay_233(void);
void OVR230_ResetRuntimeState(void);
void OVR230_InitData(void);
void OVR231_ResetRuntimeState(void);
void OVR231_InitData(void);
void OVR232_ResetRuntimeState(void);
void OVR232_InitData(void);
void OVR233_ResetRuntimeState(void);
void OVR233_InitData(void);
void LOAD_ReadFileASyncCallback(u8 result, u8 *unk);

// same hack as AppendQueue, see notes there
#define LOAD_ReadFile(a, b, c, d) LOAD_ReadFile_ex(a, b, c, d, &data.currSlot.size_UNUSED, NULL)
void *LOAD_ReadFile_ex(struct BigHeader *bigfile, u32 loadType, int subfileIndex, void *ptrDst, u32 *sizePtr, void (*callback)(struct LoadQueueSlot *));
int LOAD_ApplyLanguage(int slot);
int LOAD_RetailDiscActive(void);
const char *LOAD_LanguageSelfName(int slot);
// void* LOAD_ReadFile(struct BigHeader* bigfile, /*u32 loadType,*/ int subfileIndex, void* destination, /*int *size,*/ void * callback);


void *LOAD_VramFile(void *bigfilePtr, int subfileIndex, void *ptrDestination, u32 *sizePtr, int callbackOrFlags);
void *LOAD_DramFile(void *bigfilePtr, int subfileIndex, void *ptrDestination, u32 *sizePtr, int callbackOrFlags);
void *LOAD_ReadDirectory(char *filename);
void *LOAD_XnfFile(char *filename, void *ptrDestination, int *size);
int LOAD_TenStages(struct GameTracker *gGT, int loadingStage, struct BigHeader *bigfile);
void LOAD_LevelFile(int levelID);

void LOAD_HowlCallback(u8 result, u8 *unk);
int LOAD_HowlSectorChainStart(CdlFILE *cdlFileHWL, void *ptrDestination, int firstSector,
                              int numSector); // 2nd param might be `struct SampleBlockHeader*`
int LOAD_HowlSectorChainEnd(void);
void MainLoadVLC_Callback(struct LoadQueueSlot *param_1);

void LOAD_InitCD(void);
int LOAD_InitCDvol(void);
void LOAD_RunPtrMap(char *origin, int *patchArr, int numPtrs); // 1st param might be `struct Level*`, 2nd param might be `char*`
int LOAD_LangFile(int bigfilePtr, int lang);

void LOAD_NextQueuedFile(void);
void LOAD_FinishVramUploadNow(void);
void LOAD_AdvanceStages(struct GameTracker *gGT, struct BigHeader *bigfile, uint32_t startMS);
void LOAD_UpdateSoundFade(const struct GameTracker *gGT);
bool LOAD_RequiresFixedPacing(void);
bool LOAD_KeepsSoundBanks(int levelID);

void MainDB_OTMem(struct OTMem *otMem, u32 size);
void MainDB_PrimMem(struct PrimMem *primMem, u32 size);
void MainDB_PrimMemAt(struct PrimMem *primMem, void *start, u32 size);
void MainDB_BindPrimMemRegion(int index, const void *start, size_t size);

void MainDrawCb_Vsync(void);
void MainDrawCb_DrawSync(void);

void MainFrame_GameLogic(struct GameTracker *gGT, struct GamepadSystem *gGamepads);
void MainFrame_EndTick(struct GameTracker *game, struct GamepadSystem *pads);
bool MainFrame_BuildScene(struct GameTracker *game, struct GamepadSystem *pads, struct Level *level);
void MainFrame_FinishScene(struct GameTracker *game, struct Level *level);
void DrawUnpluggedMsg(struct GameTracker *gGT, struct GamepadSystem *gGamepads);
void RainLogic(struct GameTracker *gGT);
void MenuHighlight(void);
void RenderAllWeather(struct GameTracker *gGT);
void RenderAllConfetti(struct GameTracker *gGT);
void RenderAllHUD(struct GameTracker *gGT);
void RenderAllBeakerRain(struct GameTracker *gGT);
void RenderAllBoxSceneSplitLines(struct GameTracker *gGT);
void RenderBucket_QueueAllInstances(struct GameTracker *gGT);
void RenderAllNormalParticles(struct GameTracker *gGT);
void RenderDispEnv_World(struct GameTracker *gGT);
void RenderAllFlag0x40(struct GameTracker *gGT);
void RenderAllTitleDPP(struct GameTracker *gGT);
void RenderBucket_ExecuteAllInstances(struct GameTracker *gGT);
void RenderAllTires(struct GameTracker *gGT);
void RenderAllShadows(struct GameTracker *gGT);
void RenderAllHeatParticles(struct GameTracker *gGT);
void RenderAllLevelGeometry(struct GameTracker *gGT, struct Level *level1, struct mesh_info *ptr_mesh_info);
void RenderStars(struct PushBuffer *pb, struct PrimMem *primMem, struct Stars *stars, u8 numPlyr);
void RenderWeather(struct PushBuffer *pb, struct PrimMem *primMem, struct RainBuffer *rainBuffer, u8 numPlyr, int gameMode1);
void DrawConfetti(struct PushBuffer *pb, struct PrimMem *primMem, struct GameTrackerConfetti *confetti, int frameTimer, int gameMode1);
void RedBeaker_RenderRain(struct PushBuffer *pb, struct PrimMem *primMem, struct JitPool *rain, u8 numPlyr, int gameMode1);
void *RenderBucket_QueueLevInstances(struct CameraDC *cDC, struct OTMem *otMem, void *rbi, u32 lodMask, u8 numPlyr, int gameMode1);
void *RenderBucket_QueueNonLevInstances(struct Item *item, struct OTMem *otMem, void *rbi, u32 lodMask, u8 numPlyr, int gameMode1);
void RenderBucket_Execute(void *param_1, struct PrimMem *param_2);
void DrawTires_Solid(struct Thread *thread, struct PrimMem *primMem, u8 numPlyr);
void DrawTires_Reflection(struct Thread *thread, struct PrimMem *primMem, u8 numPlyr);
// Extra tire threads drawn with the drivers'; level initialization clears them.
void DrawTires_SetStandIns(struct Thread *threads);
struct Thread *DrawTires_GetStandIns(void);
void Torch_Main(void *particleList_heatWarp, struct PushBuffer *pb, struct PrimMem *primMem, u8 numPlyr, int swapchainIndex);
void AnimateWater1P(int timer, int numWaterVertices, struct WaterVert *waterVert, const struct TextureLayout *waterEnvMap, int *visOVertList);
void AnimateQuad(int timer, int numSCVert, struct SCVert *scVert, int *visSCVertList);
void RenderLists_PreInit(void);
void RenderBucket_InitDepthGTE(void);
void WindowBoxLines(struct GameTracker *gGT);
void WindowDivsionLines(struct GameTracker *gGT);
void RenderDispEnv_UI(struct GameTracker *gGT);
void RenderVSYNC(struct GameTracker *gGT);
void RenderFMV(void);
void RenderSubmit(struct GameTracker *gGT);
void MainFrame_ResetDB(struct GameTracker *gGT);
void MainFrame_InitVideoSTR(u32 boolPlayVideoStr, RECT *r, s16 posX, s16 posY);
void MainFrame_VisMemFullFrame(struct GameTracker *gGT, struct Level *level);
void MainFrame_RequestMaskHint(s16 hintId, s16 interruptWarpPad);
void MainFrame_TogglePauseAudio(b32 bool_pause);
void MainFrame_Tow_Update(struct GameTracker *gGT, struct GamepadSystem *gGamepads);

void StateZero(void);
void startSP(void);

void MainFreeze_SafeAdvDestroy(void);
void MainFreeze_MenuPtrQuit(struct RectMenu *menu);
void MainFreeze_MenuPtrDefault(struct RectMenu *menu);
void MainFreeze_IfPressStart(void);

void MainGameStart_Initialize(struct GameTracker *gGT, b32 boolStopAudio);
void MainGameStart_SkipCountdown(struct GameTracker *gGT);
void MainGameStart_FinishIntro(struct GameTracker *gGT);

void MainInit_VisMem(struct GameTracker *gGT);
void MainInit_RainBuffer(struct GameTracker *gGT);
void MainInit_Drivers(struct GameTracker *gGT);
void MainInit_JitPoolsNew(struct GameTracker *gGT);
int MainInit_ConfiguredDriverCount(struct GameTracker *gGT);
void MainInit_JitPoolsReset(struct GameTracker *gGT);

void MainInit_PrimMem(struct GameTracker *gGT);

void MainInit_OTMem(struct GameTracker *gGT);
void MainInit_FinalizeInit(struct GameTracker *gGT);
int MainInit_StringToLevID(char *str);
void MainInit_VRAMClear(void);
void MainInit_VRAMDisplay(void);

void MainRaceTrack_StartLoad(s16 levelID);
void MainRaceTrack_RequestLoad(s16 levelID);

int MATH_Sin(u32 angle);
int MATH_Cos(u32 angle);
s32 MATH_FastSqrt(u32 value, s32 shift);
void TRIG_AngleSinCos_r19r17r18(u32 angle, s32 *sine, s32 *cosine);
void TRIG_AngleSinCos_r15r16r17(u32 angle, s32 *sine, s32 *cosine);
void TRIG_AngleSinCos_r16r17r18_duplicate(u32 angle, u32 *sine, u32 *cosine);
void TRIG_AngleSinCos_r9r8r10(u32 angle, s32 *sine, s32 *cosine);
void TRIG_AngleSinCos_r16r17r18(u32 angle, s32 *sine, s32 *cosine);
void MATH_HitboxMatrix(MATRIX *output, MATRIX *input);
void ConvertRotToMatrix_InverseTranspose_NoRotY(MATRIX *m, const SVec3 *rot);
void ConvertRotToMatrix_InverseTranspose(MATRIX *m, const SVec3 *rot);
void ConvertRotToMatrix(MATRIX *m, const SVec3 *rot);
void ConvertRotToMatrix_Transpose(MATRIX *m, const SVec3 *rot);
void MatrixRotate(void *dst, MATRIX *src, MATRIX *rot);
void Unknown_8006c49c(u32 *r0, u32 *r1, u32 *r2, u32 *r3, u32 *r4);
void MATRIX_SET_r11r12r13r14r15(u32 r0, u32 r1, u32 r2, u32 r3, u32 r4);
void Unknown_8006c558(u32 *r0, u32 *r1, u32 *r2, u32 *r3, u32 *r4);
void Unknown_8006c600(u32 r0, u32 r1, u32 r2, u32 r3, u32 r4);
int SquareRoot0_stub(int param_1);
VECTOR *Unknown_8006c6c8(VECTOR *input, VECTOR *output, MATRIX *matrix);
VECTOR *ApplyMatrixLV_stub(VECTOR *input, VECTOR *output);
void MATH_MatrixMul(MATRIX *output, MATRIX *input, MATRIX *transform);
s32 Unknown_8006ef98(s32 radicand);

void MEMCARD_InitCard(void);
void MEMCARD_SetIcon(int iconID);
u32 MEMCARD_CRC16(u32 crc, int nextByte);
void MEMCARD_ChecksumSave(u8 *saveBytes, int len);
int MEMCARD_ChecksumLoad(u8 *saveBytes, int len);
char *MEMCARD_StringInit(int slotIndex, char *dstString);
void MEMCARD_StringSet(char *dstString, int slotIdx, char *srcString);
void MEMCARD_CloseCard(void);
s32 MEMCARD_GetNextSwEvent(void);
s32 MEMCARD_GetNextHwEvent(void);
s32 MEMCARD_SkipEvents(void);
int MEMCARD_NewTask(int slotIdx, char *name, u8 *ptrMemcard, int memcardFileSize);
void MEMCARD_CloseFile(void);
int MEMCARD_ReadFile(int start_offset, int size);
u8 MEMCARD_WriteFile(int start_offset, const u8 *data, int size);
void MEMCARD_GetFreeBytes(int slotIdx);
s32 MEMCARD_GetInfo(int slotIdx);
s32 MEMCARD_Format(int slotIdx);
int MEMCARD_IsFile(int slotIdx, char *save_name);
char *MEMCARD_FindFirstGhost(int slotIdx, char *srcString);
char *MEMCARD_FindNextGhost(void);
s32 MEMCARD_EraseFile(int slotIdx, char *srcString);
int MEMCARD_HandleEvent(void);
s32 MEMCARD_WaitForHwEvent(void);
s32 MEMCARD_Load(int slotIdx, char *name, u8 *ptrMemcard, int memcardFileSize, u32 loadFlags);
bool MEMCARD_ReadPrefix(int slotIdx, const char *name, u8 *dst, int byteCount);
s32 MEMCARD_Save(int slotIdx, char *name, char *icon, u8 *ptrMemcard, int memcardFileSize, u32 saveFlags);

void RaceConfig_LoadGameOptions(void);
bool RaceConfig_ApplyAudioConfig(void);
void RaceConfig_StoreAudioConfig(void);

void RefreshCard_Entry(void);
s16 RefreshCard_CountGhostProfilesForLEV(s16 trackID);
void RefreshCard_GhostEncodeProfile(u32 slotIndex, s16 characterID, s16 levelID, int time, char *name);
int RefreshCard_GhostDecodeByte(int value);
void RefreshCard_GhostDecodeProfile(struct GhostProfile *profile, char *fileName);
b32 RefreshCard_GetResult(int result);
void RefreshCard_NextMemcardAction(int slot, int action, char *fileName, char *fileIconHeader, struct GhostHeader *ptrGhostHeader, int fileSize);
u32 RefreshCard_GhostEncodeByte(int currByte);
void RefreshCard_StartMemcardAction(int action);
void RefreshCard_StopMemcardAction(void);
void RefreshCard_SetScreenText(int screenText);
void RefreshCard_Unknown2(void);
void RefreshCard_GetNumGhostsTotal(void);
void RefreshCard_GameProgressAndOptions(void);
void RefreshCard_Unknown3(void);
void RefreshCard_Unknown4(void);

void SelectProfile_MuteCursors(void);
void SelectProfile_UnMuteCursors(void);
void SelectProfile_ThTick(struct Thread *t);
void SelectProfile_PrintInteger(int value, int posX, int posY, b16 usePaddedFormat, int color);
int SelectProfile_UI_ConvertX(int screenX, int scale);
int SelectProfile_UI_ConvertY(int screenY, int scale);
void SelectProfile_DrawAdvProfile(struct AdvProgress *adv, int posX, int posY, s16 isHighlighted, s16 slotIndex, b32 isChaos, s16 menuFlag);
void SelectProfile_GetTrackID(void);
void SelectProfile_ShowSaveMenu(b32 useGreenStyle);
void SelectProfile_Init(s16 flags);
void SelectProfile_Destroy(void);
void SelectProfile_Close(struct RectMenu *menu);
void SelectProfile_InitAndDestroy(void);
u32 SelectProfile_InputLogic(struct RectMenu *menu, s16 numRows, u32 confirmFlags);
void SelectProfile_QueueLoadHub_MenuProc(struct RectMenu *menu);
void SelectProfile_AdvPickMode_MenuProc(struct RectMenu *menu);
void SelectProfile_AllProfiles_MenuProc(struct RectMenu *menu);
void SelectProfile_ToggleMode(u32 mode);
int SelectProfile_AdvMultiplayerIsCoop(const struct AdvMultiplayerSettings *settings);
s16 SelectProfile_AdvMultiplayerPartner(const struct AdvMultiplayerSettings *settings);

void MEMPACK_Init(s32 ramSize);
void MEMPACK_SwapPacks(s32 index);
void MEMPACK_NewPack(void *start, s32 size);
s32 MEMPACK_GetFreeBytes(void);
// NOTE(aalhendi): Retail keeps the allocation label argument but does not use it.
void *MEMPACK_AllocMem(s32 size, const char *name);
void *MEMPACK_AllocHighMem(s32 size, const char *name);
void MEMPACK_ClearHighMem(void);
void *MEMPACK_ReallocMem(s32 size);
s32 MEMPACK_PushState(void);
void MEMPACK_ClearLowMem(void);
void MEMPACK_PopState(void);
void MEMPACK_PopToState(s32 id);

void RECTMENU_DrawInnerRect(RECT *r, int x, u32 *ot);
void RECTMENU_DrawInnerRectWithGaps(RECT *r, int type, u32 *ot, int topGap, int bottomGap, int rightGap);
void RECTMENU_DrawQuip(char *comment, s16 startX, s16 startY, s16 sizeX, s16 fontType, s16 textFlag, s16 boxFlag);
void RECTMENU_DrawFullRect(struct RectMenu *menu, RECT *inner);
void RECTMENU_DrawSelf(struct RectMenu *menu, s16 posX, s16 posY, s16 width);
void RECTMENU_DrawPolyGT4(struct Icon *icon, s32 posX, s32 posY, struct PrimMem *primMem, u32 *ot, Color color0, Color color1, Color color2, Color color3,
                          u8 transparency, s16 scale);
b32 RECTMENU_BoolHidden(struct RectMenu *m);
void RECTMENU_ClearInput(void);
void RECTMENU_ClearInputAndTaps(void);
void RECTMENU_CollectInput(void);
void RECTMENU_ProcessState(void);
s32 RECTMENU_ProcessInput(struct RectMenu *m);
void RECTMENU_DrawOuterRect_Edge(RECT *r, const Color *color, u32 param_3, u32 *otMem);
void RECTMENU_DrawOuterRect_HighLevel(RECT *r, const Color *color, s16 param_3, u32 *otMem);
void RECTMENU_DrawOuterRect_LowLevel(RECT *p, s16 xOffset, u16 yOffset, const Color *color, s16 param_5, u32 *otMem);
char *RECTMENU_DrawTime(s32 ticks);
void RECTMENU_DrawRwdBlueRect_Subset(s16 *pos, const Color *color, u32 *ot, struct PrimMem *primMem);
void RECTMENU_DrawRwdBlueRect(RECT *rect, char *metas, u32 *ot, struct PrimMem *primMem);
void RECTMENU_DrawRwdTriangle(s16 *position, char *color, u32 *otMem, struct PrimMem *primMem);
void RECTMENU_GetWidth(struct RectMenu *m, s16 *width, b32 boolCheckSubmenu);
const char *LANG_GetString(s32 stringIndex);
void LANG_Refresh(int slot);
void RECTMENU_GetHeight(struct RectMenu *m, s16 *height, b16 boolCheckSubmenu);
void RECTMENU_Hide(struct RectMenu *m);
void RECTMENU_Show(struct RectMenu *m);

s32 MixRNG_Scramble(void);
s32 MixRNG_Particles(s32 range);
u32 MixRNG_GetValue(s32 seed);
s32 RngDeadCoed(struct RngDeadCoedState *state);

void MainStats_ClearBattleVS(void);
void MainStats_RestartRaceCountLoss(void);

void Particle_UpdateAllParticles(void);
void Particle_RenderList(struct PushBuffer *pb, void *particleList);

void PickupBots_Init(void);
void PickupBots_Update(void);

struct Thread *PROC_BirthWithObject(ThreadFlags flags, void *funcThTick, const char *name, struct Thread *relativeTh);
void PROC_CheckAllForDead(void);
void PROC_CheckBloodlineForDead(struct Thread **replaceSelf, struct Thread *th);
void PROC_CollidePointWithBucket(struct Thread *th, struct BucketSearchParams *buf);
void PROC_CollidePointWithSelf(struct Thread *th, struct BucketSearchParams *buf);
void PROC_CollideHitboxWithBucket(struct Thread *collThread, struct ScratchpadStruct *sps, struct Thread *ignoredThread);
void PROC_DestroyInstance(struct Thread *t);
void PROC_DestroyObject(void *object, ThreadFlags threadFlags);
void PROC_DestroySelf(struct Thread *t);
void PROC_DestroyTracker(struct Thread *t);
void PROC_PerBspLeaf_CheckInstances(struct BSP *bspLeaf, struct ScratchpadStruct *sps);
struct Thread *PROC_SearchForModel(struct Thread *th, s32 modelID);
void PROC_StartSearch_Self(struct ScratchpadStruct *sps);

void ThTick_SetAndExec(struct Thread *thread, void (*funcThTick)(struct Thread *));

void PushBuffer_Init(struct PushBuffer *pb, int id, int total);
void PushBuffer_UpdateFrustum(struct PushBuffer *pb);
s32 PushBuffer_GetFrustumSavedCameraZ(void);
void PushBuffer_SetPsyqGeom(struct PushBuffer *pb);
void PushBuffer_SetMatrixVP(struct PushBuffer *pb);
s32 PushBuffer_SetFrustumPlane(struct PushBufferFrustumPlane *frustumPlane, struct FrustumCornerOUT *fc1, const SVec3 *camPos, struct FrustumCornerOUT *fc2);

void PushBuffer_SetDrawEnv_DecalMP(void *ot, struct DB *backBuffer, RECT *viewport, s16 offsetX, s16 offsetY, u8 r0, u8 g0, u8 b0, s32 dtd, s32 isbg);
void PushBuffer_SetDrawEnv_Normal(void *ot, struct PushBuffer *pb, struct DB *backBuffer, s16 *copyDrawEnvNULL, int isbg);

void PushBuffer_FadeOneWindow(struct PushBuffer *pb);
void PushBuffer_FadeAllWindows(void);

void QueueLoadTrack_MenuProc(struct RectMenu *menu);
struct RectMenu *QueueLoadTrack_GetMenuPtr(void);

void TakeCupProgress_MenuProc(struct RectMenu *menu);
void TakeCupProgress_Activate(s16 stringIndex);

void RaceFlag_SetCanDraw(s16 canDraw);
void RaceFlag_BeginTransition(s32 direction);
void RaceFlag_SetFullyOnScreen(void);
void RaceFlag_BeginMenuFade(void);
void RaceFlag_SetFullyOffScreen(void);
void RaceFlag_ResetTextAnim(void);
void RaceFlag_DrawSelf(void);

s16 SubmitName_DrawMenu(u16 string);
void SubmitName_MenuProc(struct RectMenu *menu);
void SubmitName_RestoreName(s16 submitNameMode);
void SubmitName_UseKeyboard(int key);

void Timer_Init(void);
void Timer_Destroy(void);
s32 Timer_GetTime_Total(void);
s32 Timer_GetTime_Elapsed(s32 oldVal, s32 *retVal);

// UI
void UI_ThTick_CountPickup(struct Thread *bucket);
void UI_ThTick_Reward(struct Thread *bucket);
void UI_ThTick_CtrLetters(struct Thread *bucket);
void UI_ThTick_big1(struct Thread *bucket);

int UI_ConvertX_2(int posX, int scale);
int UI_ConvertY_2(int posY, int scale);

u32 UI_AdventurePrizeColor(int reward);
char *UI_ChallengeAwardText(void);
void UI_INSTANCE_InitAll(void);
int UI_RelicHudShift(void);
int UI_WumpaHudShift(int driverID);
struct Instance *UI_INSTANCE_BirthWithThread(int modelID, int tickFunc, int hudSlot, int rotateToHud, int pushBuffer, int threadName);

void UI_DrawBattleScores(int posX, int posY, struct Driver *d);
void UI_BattleDrawHeadArrows(struct Driver *player);
void UI_TrackerSelf(struct Driver *d);
void UI_DrawLapCount(s16 posX, int posY, int unusedScale, struct Driver *d);
void UI_Weapon_DrawSelf(s16 posX, s16 posY, s16 scale, struct Driver *d);
void UI_Weapon_DrawBG(s16 posX, s16 posY, s16 scale, struct Driver *d);
void UI_WeaponBG_AnimateShine(void);
void UI_WeaponBG_DrawShine(struct Icon *icon, s16 posX, s16 posY, struct PrimMem *primMem, u32 *ot, char transparency, s16 angleX, s16 angleY, int unusedColor);
void UI_TrackerBG(struct Icon *targetIcon, s16 centerX, s16 centerY, struct PrimMem *primMem, u32 *ot, char transparency, s16 angleX, s16 angleY, int color, int anchorX);
void UI_DrawNumWumpa(s16 param_1, s16 param_2, struct Driver *d);
void UI_DrawNumKey(s16 posX, s16 posY, struct Driver *driver);
void UI_DrawNumRelic(s16 posX, s16 posY, struct Driver *driver);
void UI_DrawNumTrophy(s16 posX, s16 posY, struct Driver *driver);
void UI_DrawNumCrystal(s16 posX, s16 posY);
void UI_DrawHudCount(s16 posX, s16 posY, s32 num);
void UI_AdventureCounters_Birth(void);
void UI_AdventureResults_Birth(void);
void UI_DrawAdventureCounters(void);
bool UI_AdventureCounters_AimPrize(int model, SVec2 *screenPos);
int UI_Crystal_CountCollected(const struct GameTracker *gGT);
void UI_DrawNumTimebox(s16 posX, s16 posY, int collected);
void UI_DrawSpeedBG(void);
void UI_DrawSpeedNeedle(s16 posX, s16 posY, struct Driver *driver);
void UI_JumpMeter_Draw(s16 posX, s16 posY, struct Driver *driver);
void UI_JumpMeter_Update(struct Driver *d);
void UI_DrawSlideMeter(s16 posX, s16 posY, struct Driver *driver);
void UI_DrawReservesMeter(s16 posX, s16 posY, struct Driver *driver);
void UI_DrawVolumeSlider(const RECT *rect, int volume, u32 *ot);
u32 UI_VsQuipReadDriver(struct Driver *driver, int offset, int size);
void UI_VsQuipAssign(struct Driver *driver, struct QuipMeta *meta, struct Driver *bestDriver, int characterID);
void UI_VsQuipAssignAll(void);
void UI_VsQuipDrawAll(void);
void UI_VsWaitForPressX(void);
void UI_RaceStart_IntroText1P(void);
void UI_DrawRankedDrivers(void);
u32 UI_PosSuffix_ReverseWarmRamp(u32 color);
void UI_DrawDriverIcon(struct Icon *icon, s16 posX, s16 posY, struct PrimMem *primMem, u32 *ot, char transparency, s16 scale, u32 color);
int DecalHUD_BeginIcon(struct Icon *icon, struct PrimMem *primMem, u32 *ot, size_t primitiveBytes, u32 *texture);
void DecalHUD_EndIcon(struct Icon *icon, u32 texture, struct PrimMem *primMem, u32 *ot);
void UI_RenderFrame_AdvHub(void);
void UI_RenderFrame_Racing(void);
void UI_DrawWrongWay(const struct Driver *driver);
void UI_RenderFrame_Wumpa3D_2P3P4P(struct GameTracker *gGT);
void UI_CupStandings_FinalizeCupRanks(void);
void UI_CupStandings_UpdateCupRanks(void);
void UI_CupStandings_InputAndDraw(void);

void UI_SaveLapTime(int numLaps, int lapTime, s16 driverID);

void UI_Map_GetIconPos(struct UIMap *map, s32 *posX, s32 *posY);
void UI_Map_DrawMap(struct Icon *mapTop, struct Icon *mapBottom, s32 posX, s32 posY, struct PrimMem *primMem, u32 *otMem, u8 colorID);

void UI_Lerp2D_Angular(SVec2 *pos, s16 drawnPosition, s16 absolutePosition, s16 frameCounter);
void UI_Lerp2D_Linear(s16 *ptrPos, s16 startX, s16 startY, s16 endX, s16 endY, s32 curFrame, s16 endFrame);
void UI_Lerp2D_HUD(s16 *ptrPos, s16 startX, s16 startY, s16 endX, s16 endY, s32 curFrame, s16 endFrame);

void UI_RaceEnd_MenuProc(struct RectMenu *);
void UI_RaceEnd_SetMenuLayout(struct RectMenu *menu, SVec2 *promptPos);

// VEH
void VehBirth_TeleportSelf(struct Driver *d, u32 spawnFlag, int spawnPosY);
void VehBirth_TeleportAll(struct GameTracker *gGT, u32 spawnFlags);
struct Model *VehBirth_GetModelByName(char *searchName);
void VehBirth_SetConsts(struct Driver *driver);
void VehBirth_SetConstsForClass(struct Driver *driver, int engineID);
int VehBirth_EngineClassForPlayer(int player, int defaultClass);
void VehBirth_EngineAudio_AllPlayers(void);
void VehBirth_TireSprites(struct Thread *t);
void VehBirth_SetWheels(struct Driver *driver, bool wheels);
void VehBirth_SetWheelSizeForCharacter(struct Driver *driver, int character);
// Default tire sprites, wheel size and color, without any other driver state.
void VehBirth_SetTireAppearance(struct Driver *driver);
void VehBirth_NonGhost(struct Thread *t, int index);
struct Driver *VehBirth_Player(int index);

struct Terrain *VehAfterColl_GetTerrain(u32 terrainType);
u32 VehCalc_FastSqrt(u32 n, u32 shift);
struct Particle *VehEmitter_Exhaust(struct Driver *driver, VECTOR *pos, VECTOR *vel);
void VehEmitter_Sparks_Ground(struct Driver *driver, struct ParticleEmitter *emSet);
void VehEmitter_Terrain_Ground(struct Driver *driver, struct ParticleEmitter *emSet);
void VehEmitter_Sparks_Wall(struct Driver *driver, struct ParticleEmitter *emSet);
void VehEmitter_DriverMain(struct Thread *thread, struct Driver *driver);
int VehFrameInst_GetStartFrame(int animIndex, int numFrames);
u32 VehFrameInst_GetNumAnimFrames(struct Instance *inst, int animIndex);
int VehFrameInst_GetRestFrame(struct Instance *inst);
struct MaskHeadWeapon *VehPickupItem_MaskUseWeapon(struct Driver *driver, b32 boolPlaySound);
void VehPickupItem_ApplyClockHit(struct Driver *victim, bool juiced);
void VehPickupItem_ApplyInvisibility(struct Driver *driver);
struct MaskHeadWeapon *VehPickupItem_MaskCreateRescue(struct Driver *driver);

void VehPhysGeneral_PhysAngular(struct Thread *t, struct Driver *d);

void VehPhysProc_Driving_PhysLinear(struct Thread *t, struct Driver *d);
void VehPhysProc_Driving_Audio(struct Thread *t, struct Driver *d);
void VehPhysProc_Driving_Update(struct Thread *t, struct Driver *d);
void VehPhysProc_Driving_Init(struct Thread *t, struct Driver *d);

void VehPhysProc_FreezeEndEvent_PhysLinear(struct Thread *t, struct Driver *d);
void VehPhysProc_FreezeEndEvent_Init(struct Thread *t, struct Driver *d);
void VehStuckProc_PlantEaten_Init(struct Thread *t, struct Driver *d);
void VehStuckProc_RIP_Init(struct Thread *t, struct Driver *d);

void VehPhysProc_FreezeVShift_ReverseOneFrame(struct Thread *t, struct Driver *d);
void VehPhysProc_FreezeVShift_Update(struct Thread *t, struct Driver *d);
void VehPhysProc_FreezeVShift_Init(struct Thread *t, struct Driver *d);

void VehStuckProc_MaskGrab_FindDestPos(struct Driver *d, struct QuadBlock *quad);
void VehStuckProc_MaskGrab_Update(struct Thread *t, struct Driver *d);
void VehStuckProc_MaskGrab_PhysLinear(struct Thread *t, struct Driver *d);
void VehStuckProc_MaskGrab_Animate(struct Thread *t, struct Driver *d);
void VehStuckProc_MaskGrab_SetFallPose(struct Driver *driver);
void VehStuckProc_MaskGrab_Init(struct Thread *t, struct Driver *d);

void VehPhysProc_PowerSlide_PhysAngular(struct Thread *t, struct Driver *d);
void VehPhysProc_PowerSlide_Finalize(struct Driver *d);
void VehPhysProc_PowerSlide_Update(struct Thread *t, struct Driver *d);
void VehPhysProc_PowerSlide_PhysLinear(struct Thread *t, struct Driver *d);
void VehPhysProc_PowerSlide_InitSetUpdate(struct Thread *t, struct Driver *d);
void VehPhysProc_PowerSlide_Init(struct Thread *t, struct Driver *d);

void VehPhysProc_SlamWall_Animate(struct Thread *t, struct Driver *d);
void VehPhysProc_SlamWall_PhysAngular(struct Thread *t, struct Driver *d);
void VehPhysProc_SlamWall_Update(struct Thread *t, struct Driver *d);
void VehPhysProc_SlamWall_PhysLinear(struct Thread *t, struct Driver *d);
void VehPhysProc_SlamWall_Init(struct Thread *t, struct Driver *d);

void VehPhysProc_SpinFirst_Update(struct Thread *t, struct Driver *d);
void VehPhysProc_SpinFirst_PhysLinear(struct Thread *t, struct Driver *d);
void VehPhysProc_SpinFirst_PhysAngular(struct Thread *t, struct Driver *d);
void VehPhysProc_SpinFirst_InitSetUpdate(struct Thread *t, struct Driver *d);
void VehPhysProc_SpinFirst_Init(struct Thread *t, struct Driver *d);

void VehPhysProc_SpinLast_Update(struct Thread *t, struct Driver *d);
void VehPhysProc_SpinLast_PhysLinear(struct Thread *t, struct Driver *d);
void VehPhysProc_SpinLast_PhysAngular(struct Thread *t, struct Driver *d);
void VehPhysProc_SpinLast_Init(struct Thread *t, struct Driver *d);

void VehPhysProc_SpinStop_Animate(struct Thread *t, struct Driver *d);
void VehPhysProc_SpinStop_Update(struct Thread *t, struct Driver *d);
void VehPhysProc_SpinStop_PhysLinear(struct Thread *t, struct Driver *d);
void VehPhysProc_SpinStop_PhysAngular(struct Thread *t, struct Driver *d);
void VehPhysProc_SpinStop_Init(struct Thread *t, struct Driver *d);

void PlayLevel_UpdateLapStats(void);
void PlayLevel_EndRace(struct GameTracker *gGT, bool endedByOthersArrived);
void PlayLevel_FinishRaceNow(struct Driver *driver, bool coopRace);
void PlayLevel_MarkBackwardsCrossing(struct Driver *driver);
void PlayLevel_CrossFinishLine(struct Driver *driver, bool leadingHuman, bool coopRace);
bool PlayLevel_CanAutoEndRace(struct GameTracker *gGT);
void MainGameEnd_SoloRaceGetReward(int subtractTimeCrateBonus);
void MainGameEnd_SoloRaceSaveHighScore(void);
void MainGameEnd_Initialize(void);
b32 MainGameEnd_IsCoopRace(struct GameTracker *gGT);
struct Driver *MainGameEnd_GradeDriver(struct GameTracker *gGT);
int MainGameEnd_TimeCratesCollected(struct GameTracker *gGT);
b32 MainGameEnd_GotAllTimeCrates(struct GameTracker *gGT);
int MainGameEnd_RelicTier(struct GameTracker *gGT, struct Driver *driver);
b32 MainGameEnd_AdventureRaceWon(struct GameTracker *gGT);
void MainGameEnd_CollectAllCTRLetters(struct GameTracker *gGT, struct Driver *collector);
b32 MainGameEnd_AllCTRLettersCollected(struct GameTracker *gGT);
b32 MainGameEnd_PodiumSharesWin(struct GameTracker *gGT);
b32 MainGameEnd_AllHumansFinished(struct GameTracker *gGT);
void Podium_InitModels(struct GameTracker *gGT);
void VehLap_UpdateProgress(struct Driver *driver);

void VehStuckProc_RevEngine_Update(struct Thread *t, struct Driver *d);
void VehStuckProc_RevEngine_PhysLinear(struct Thread *t, struct Driver *d);
void VehStuckProc_RevEngine_Animate(struct Thread *t, struct Driver *d);
void VehStuckProc_RevEngine_Init(struct Thread *t, struct Driver *d);

void VehStuckProc_Warp_AddDustPuff2(struct Driver *d, struct DriverWarpState *warp);
void VehStuckProc_Warp_PhysAngular(struct Thread *t, struct Driver *d);
void VehStuckProc_Warp_Init(struct Thread *t, struct Driver *d);

void VehPhysForce_ConvertSpeedToVec(struct Driver *driver, Vec3 *velocity);
void VehPhysForce_AccelTerrainSlope(struct Driver *driver);
void VehPhysForce_RotAxisAngle(MATRIX *m, s16 *normVec, s32 angle);
void VehPhysForce_OnApplyForces(struct Thread *t, struct Driver *d);
int VehPhysGeneral_GetBaseSpeed(struct Driver *driver);
void VehPhysGeneral_SetHeldItem(struct Driver *driver);
void VehPhysProc_AssignHeldItem(struct Driver *driver, u8 itemID);
void VehPhysProc_RemoveHeldItem(struct Driver *driver);
void VehPhysProc_StartItemRoulette(struct Driver *driver);
void VehPhysProc_RefreshWarpballHeld(void);
void VehPhysProc_PlayItemAcquireSound(const struct Driver *driver);
void VehPickupItem_ShootOnCirclePress(struct Driver *d);
void VehFire_Audio(struct Driver *driver, int speed_cap);
void VehFire_Increment(struct Driver *driver, int reserves, u32 type, int fireLevel);
void VehFire_SetLevel(struct Driver *driver, struct Turbo *turbo, int fireLevel);
void VehFire_SetReserves(struct Driver *driver, int reserves);
void VehTurbo_ProcessBucket(struct Thread *turboThread);
void VehTurbo_ThTick(struct Thread *t);
void VehTurbo_ThDestroy(struct Thread *t);

void VehGroundShadow_Main(void);
void VehGroundSkids_Main(struct Thread *thread, struct PushBuffer *pb);

void Vector_SpecLightSpin2D(struct Instance *inst, const SVec3 *rot, const SVec3 *lightDir);
void Vector_BakeMatrixTable(void);

void VehStuckProc_Tumble_Update(struct Thread *thread, struct Driver *driver);
void VehStuckProc_Tumble_PhysLinear(struct Thread *thread, struct Driver *driver);
void VehStuckProc_Tumble_PhysAngular(struct Thread *thread, struct Driver *driver);
void VehStuckProc_Tumble_Animate(struct Thread *thread, struct Driver *driver);
void VehStuckProc_Tumble_Init(struct Thread *thread, struct Driver *driver);

// 230
void MM_Battle_DrawIcon_Character(struct Icon *icon, s32 posX, s32 posY, struct PrimMem *primMem, u32 *ot, u8 transparency, s16 scale);
s32 MM_TransitionInOut(struct TransitionMeta *meta, s32 framesPassed, s32 numFrames);
s32 MM_MenuAnimation_CountDown(s32 frame);
s32 MM_MenuAnimation_CountUp(s32 frame, s32 doneFrame);
void MM_Title_MenuUpdate(void);
void MM_Title_DrawBranding(void);
void MM_Title_SetTrophyDPP(void);
void MM_Title_CameraMove(struct Title *title, s16 frameIndex);
u16 MM_Title_ThTick(struct Thread *title);
void MM_Title_Init(void);
void MM_Title_CameraReset(void);
void MM_Title_KillThread(void);
void MM_ParseCheatCodes(void);
void MM_QuickRace_RequestStart(struct RectMenu *mainMenu);
void MM_QuickRace_SetupRace(void);
void MM_MenuProc_Main(struct RectMenu *mainMenu);
void MM_ConfigMenu_Open(struct RectMenu *returnMenu, enum ConfigMenuContext context);
// In a preview capture process, makes the track the first level to load.
void MM_TrackPreviewCapture_BootProcess(struct GameTracker *gGT);
// True while the level being loaded or running is there only to be looked at:
// no pickups, countdown or race HUD, and a hidden, motionless kart that only
// anchors the camera on the start line.
bool MM_TrackPreviewCapture_SceneOnly(void);
void MM_TrackPreviewCapture_Update(struct GameTracker *gGT);
void MM_TrackPreviewCapture_Draw(void);
void MM_CustomContent_Open(struct RectMenu *menu, b32 allowImport);
void MM_CustomContent_ResetNavigation(void);
b32 MM_CustomContent_Update(struct RectMenu *menu);
// Character management inside Custom Content. Update returns false once closed.
void MM_CustomCharacters_Open(struct RectMenu *menu, b32 allowEditing);
void MM_CustomCharacters_ResetNavigation(void);
b32 MM_CustomCharacters_Update(struct RectMenu *menu, struct GamepadBuffer *pad, struct GameTracker *gGT, uint32_t *ot);
int MM_ContentImport_Update(u32 buttons);
const char *MM_ContentImport_Message(void);
bool MM_ContentImport_DrawLog(struct GameTracker *gGT, uint32_t *ot);
bool MM_ContentImport_DrawReview(struct GameTracker *gGT, uint32_t *ot);
b32 MM_ConfigMenu_IsActive(void);
void MM_MenuProc_Audio(struct RectMenu *menu);
void MM_AudioConfig_Leave(void);
void MM_ToggleRows_PlayerCount(void);
void MM_MenuProc_1p2p(struct RectMenu *menu);
void MM_MenuProc_2p3p4p(struct RectMenu *menu);
void MM_ToggleRows_Difficulty(void);
void MM_MenuProc_Difficulty(struct RectMenu *menu);
void MM_MenuProc_SingleCup(struct RectMenu *menu);
void MM_MenuProc_NewLoad(struct RectMenu *menu);
void MM_MenuProc_Chaos(struct RectMenu *menu);
void MM_MenuProc_AdvDifficulty(struct RectMenu *menu);

// Cascading menu navigation, the only place a menu box is linked to another or
// The new-file chain: the screens between the Adventure new/load menu and a new
// race. Each step is optional and gated on its own option, so "New" walks this
// rather than any screen naming what follows it. A step stacks below the step
// before it, so the boxes already answered stay on screen.
void MM_NewLoad_Advance(struct RectMenu *screen);
void MM_NewLoad_Retreat(struct RectMenu *screen);
void MM_NewLoad_ReopenCharacterSelect(void);

// The full-screen setup of a new Adventure: `Enter` builds it and returns its menu,
// `Resume` comes back to it from Chaos Setup.
struct RectMenu *MM_AdventureOptions_Enter(void);
void MM_AdventureOptions_Resume(void);
// Shows a text there until the next button.
void MM_AdventureOptions_Notify(int text);
struct RectMenu *MM_AdventureRandomize_Enter(void);
struct RectMenu *MM_AdventureCustomize_Enter(void);
// Customizes other rules than the new Adventure's. `apply` keeps them, or reports that it could
// not; leaving goes to `returnMenu`.
struct AdventureRules;
struct RectMenu *MM_AdventureCustomize_Edit(const struct AdventureRules *rules, bool (*apply)(const struct AdventureRules *rules),
                                            struct RectMenu *returnMenu);

// The player's library of custom adventures: to choose the new Adventure from it, to add the new
// Adventure to it, or to edit it. Leaving goes to `returnMenu`.
struct RectMenu *MM_AdventureLibrary_Load(struct RectMenu *returnMenu);
struct RectMenu *MM_AdventureLibrary_Save(struct RectMenu *returnMenu);
struct RectMenu *MM_AdventureLibrary_Manage(struct RectMenu *returnMenu);
// Changes the name or the author to a text the player typed; false if it cannot be one.
struct NativeAdventureDetails;
bool MM_AdventureLibrary_SetText(struct NativeAdventureDetails *details, bool isName, const char *text);
// Adds a file from outside the library to it, and says in `text` what came of it.
void MM_AdventureLibrary_ImportFile(const char *path, char *text, size_t capacity);
void MM_ChaosConfig_OnEnter(void);
// Whether the chosen Chaos rules leave something to play with.
bool MM_ChaosConfig_CanConfirm(void);
void MM_ChaosConfig_OpenReadOnly(struct RectMenu *returnMenu);
void MM_ChaosConfig_OpenSession(void);
void MM_ChaosSession_FinishSetup(bool confirm);

// Index of one of the strings this port appends past the retail .lng table, or
// RECTMENU_STRING_NONE when the table could not be extended. The indices depend
// on the asset's string count, so they must never be hardcoded.

void MM_MenuProc_QuitConfirm(struct RectMenu *menu);
struct RectMenu *MM_AdvNewLoad_GetMenuPtr(void);
void MM_Characters_AnimateColors(u8 *colorData, s16 playerID, s16 flag);
s32 MM_Characters_GetNextDriver(s32 direction, s16 characterID);
struct CharacterReference MM_Characters_GetReference(int entry);
b32 MM_Characters_boolIsInvalid(s16 *globalIconPerPlayer, s16 characterID, s32 player);
void MM_Characters_DrawWindows(b32 boolShowDrivers);
void MM_Characters_SetMenuLayout(void);
void MM_Characters_BackupIDs(void);
void MM_Characters_PreventOverlap(void);
void MM_Characters_RestoreIDs(void);
// Receives the character picked, or NULL when none was, and returns the menu to go to.
typedef struct RectMenu *(*MM_CharacterPicked)(const struct CharacterReference *character);
// Opens character select for one character that is not a player's, which stay as they are.
void MM_Characters_Pick(struct CharacterReference current, MM_CharacterPicked picked);
void MM_Characters_HideDrivers(void);
// Racer models show their wheels; podium poses have no kart to put them on.
// animation plays one racing animation; -1 shows the straight pose.
void MM_Characters_DrawPreview(const RECT *window, struct Model *model, bool wheels, int animation);
void MM_Characters_ClosePreview(void);
b32 MM_Characters_PreviewActive(void);
void MM_Characters_MenuProc(struct RectMenu *unused);
void MM_TrackSelect_Video_SetDefaults(void);
void MM_TrackSelect_Video_State(b32 resetPreview);
void MM_TrackSelect_Video_Draw(RECT *r, struct MainMenu_LevelRow *selectMenu, s16 trackIndex, s32 stopVideo, u16 rectFlags);
b16 MM_TrackSelect_boolTrackOpen(struct MainMenu_LevelRow *menuSelect);
void MM_TrackSelect_Init(void);
void MM_TrackSelect_MenuProc(struct RectMenu *menu);
struct RectMenu *MM_TrackSelect_GetMenuPtr(void);
void MM_CupSelect_Init(void);
void MM_CupSelect_MenuProc(struct RectMenu *menu);
void MM_Battle_CloseSubMenu(struct RectMenu *menu);
void MM_Battle_DrawIcon_Weapon(struct Icon *icon, u32 posX, s32 posY, struct PrimMem *primMem, u32 *ot, s8 transparency, s32 scale, u16 rotation,
                               const u32 *color);
void MM_Battle_Init(void);
void MM_Battle_MenuProc(struct RectMenu *unused);
void MM_HighScore_Text3D(char *string, s32 posX, s32 posY, s16 font, u32 flags);
void MM_HighScore_Draw(s16 trackIndex, s32 rowIndex, s32 posX, s32 posY);
void MM_HighScore_Init(void);
void MM_HighScore_MenuProc(struct RectMenu *unused);
void MM_Scrapbook_Init(void);
void MM_Scrapbook_PlayMovie(struct RectMenu *menu);
void MM_ResetAllMenus(void);
void MM_JumpTo_Title_Returning(void);
void MM_JumpTo_Title_FirstTime(void);
void MM_JumpTo_BattleSetup(void);
void MM_JumpTo_TrackSelect(void);
void MM_JumpTo_Characters(void);
void MM_JumpTo_Scrapbook(void);

// soon to have DECOMP prefix
void MM_Video_DecDCToutCallbackFunc(void);
void MM_Video_KickCD(CdlLOC *location);
void MM_Video_VLC_Decode(void);
void MM_Video_StartStream(s32 cdStartSector, s32 numFrames);
void MM_Video_StopStream(void);
void MM_Video_AllocMem(s32 width, s16 height, s32 flags, s32 ringSectorCount, s32 vlcBufferShift);
void MM_Video_ClearMem(void);
b32 MM_Video_DecodeFrame(s16 offsetX, s16 offsetY);
b32 MM_Video_CheckIfFinished(s32 pollCdReady);

// 231 (undone)
void RB_Player_ModifyWumpa(struct Driver *driver, int wumpaDelta);
void RB_MakeInstanceReflective(struct ScratchpadStruct *sps, struct Instance *inst);
void RB_Player_KillPlayer(struct Driver *attacker, struct Driver *victim);
void RB_MinePool_Init(void);
void RB_MinePool_Remove(struct MineWeapon *mw);
void RB_MinePool_Add(struct MineWeapon *mw);
void RB_Potion_OnShatter_TeethSearch(struct Instance *inst);

void RB_MaskWeapon_FadeAway(struct Thread *t);
void RB_MaskWeapon_ThTick(struct Thread *maskTh);

struct Instance *RB_Hazard_CollideWithDrivers(struct Instance *weaponInst, s16 parentSafetyFrames, int hitRadius, struct Instance *mineDriverInst);

struct Instance *RB_Hazard_CollideWithBucket(struct Instance *weaponInst, struct Thread *weaponTh, struct Thread *bucket, s16 parentSafetyFrames, int hitRadius,
                                             struct Instance *mineDriverInst);

int RB_Hazard_ThCollide_Missile(struct Thread *thread, struct Thread *other, void *funcThCollide, struct ScratchpadStruct *sps);
int RB_Hazard_ThCollide_Generic(struct Thread *thread, struct Thread *other, void *funcThCollide, struct ScratchpadStruct *sps);
int RB_Hazard_ThCollide_Generic_Alt(struct ThreadCollisionArgs *collision);
s32 RB_Hazard_CollLevInst(struct ScratchpadStruct *sps, struct Thread *th);

int RB_Hazard_InterpolateValue(s16 currRot, s16 desiredRot, s16 rotSpeed);

void RB_MovingExplosive_ThTick(struct Thread *t);

void RB_MovingExplosive_Explode(struct Thread *t, struct Instance *inst, struct TrackerWeapon *tw);

void RB_RainCloud_FadeAway(struct Thread *t);
void RB_RainCloud_ThTick(struct Thread *t);
void RB_RainCloud_Init(struct Driver *d);
void RB_Explosion_ThTick(struct Thread *t);
void RB_Explosion_InitPotion(struct Instance *inst);
void RB_Explosion_InitGeneric(struct Instance *inst);
void RB_Blowup_ThTick(struct Thread *t);
void RB_Blowup_Init(struct Instance *weaponInst);
void RB_Burst_CollThBucket(struct ScratchpadStruct *sps, void *hitObject);
void RB_Burst_CollLevInst(struct ScratchpadStruct *sps, void *hitObject);
void RB_Burst_ThTick(struct Thread *t);
void RB_Burst_DrawAll(struct GameTracker *gGT);
void RB_Fruit_ThTick(struct Thread *fruitTh);
void RB_Default_LInB(struct Instance *inst);
void RB_Fruit_LInB(struct Instance *inst);
int RB_Fruit_LInC(struct Instance *fruitInst, struct Thread *driverTh, struct ScratchpadStruct *sps);

struct Thread *RB_GetThread_ClosestTracker(struct Driver *d);
void RB_Baron_ThTick(struct Thread *t);
void RB_Baron_LInB(struct Instance *inst);

void RB_Blade_ThTick(struct Thread *t);
void RB_Blade_LInB(struct Instance *inst);

void RB_Armadillo_ThTick_TurnAround(struct Thread *t);
void RB_Armadillo_ThTick_Rolling(struct Thread *t);
void RB_Armadillo_LInB(struct Instance *inst);

void RB_Fireball_ThTick(struct Thread *t);
void RB_Fireball_LInB(struct Instance *inst);

void RB_GenericMine_ThTick(struct Thread *t);
void RB_GenericMine_ThDestroy(struct Thread *t, struct Instance *inst, struct MineWeapon *mw);
void RB_GenericMine_LInB(struct Instance *inst);
void RB_ShieldDark_ThTick_Grow(struct Thread *th);
void RB_ShieldDark_ThTick_Pop(struct Thread *t);
void RB_TNT_ThTick_ThrowOffHead(struct Thread *t);
void RB_TNT_ThTick_SitOnHead(struct Thread *t);
void RB_TNT_ThTick_ThrowOnHead(struct Thread *t);

void RB_Minecart_ThTick(struct Thread *t);
void RB_Minecart_LInB(struct Instance *inst);

void RB_Potion_ThTick_InAir(struct Thread *t);
void RB_Potion_OnShatter_TeethCallback(struct ScratchpadStruct *sps, void *hitObject);

int RB_CrateWeapon_LInC(struct Instance *crateInst, struct Thread *collidingTh, struct ScratchpadStruct *sps);
int RB_CrateFruit_LInC(struct Instance *crateInst, struct Thread *collidingTh, struct ScratchpadStruct *sps);
int RB_CrateTime_LInC(struct Instance *crateInst, struct Thread *driverTh, struct ScratchpadStruct *sps);

void RB_Banner_LInB(struct Instance *inst);
void RB_CtrLetter_LInB(struct Instance *inst);
int RB_CtrLetter_LInC(struct Instance *letterInst, struct Thread *driverTh, struct ScratchpadStruct *sps);

void RB_Crystal_LInB(struct Instance *inst);
int RB_Crystal_LInC(struct Instance *crystalInst, struct Thread *driverTh, struct ScratchpadStruct *sps);

void RB_FlameJet_LInB(struct Instance *inst);

void RB_Orca_LInB(struct Instance *inst);

void RB_Plant_LInB(struct Instance *inst);
void RB_Plant_ThTick_Rest(struct Thread *t);

void RB_Seal_ThTick_Move(struct Thread *t);
void RB_Seal_ThTick_TurnAround(struct Thread *t);
void RB_Seal_LInB(struct Instance *inst);

void RB_Snowball_ThTick(struct Thread *t);
void RB_Snowball_LInB(struct Instance *inst);

void RB_Spider_ThTick(struct Thread *t);
void RB_Spider_LInB(struct Instance *inst);

void RB_StartText_ProcessBucket(struct Thread *thread);
void RB_StartText_LInB(struct Instance *inst);

void RB_Teeth_LInB(struct Instance *inst);
int RB_Teeth_LInC(struct Instance *teethInst, struct Thread *t, struct ScratchpadStruct *sps);

void RB_Turtle_ThTick(struct Thread *t);
int RB_Turtle_LInC(struct Instance *inst, struct Thread *driverTh, struct ScratchpadStruct *sps);
void RB_Turtle_LInB(struct Instance *inst);

void RB_Warpball_FadeAway(struct Thread *t);
void RB_Warpball_Death(struct Thread *t);
struct CheckpointNode *RB_Warpball_NewPathNode(struct CheckpointNode *cn, struct Driver *d);
void RB_Warpball_Start(struct TrackerWeapon *tw);
struct Driver *RB_Warpball_GetDriverTarget(struct TrackerWeapon *tw, struct Instance *inst);
void RB_Warpball_SetTargetDriver(struct TrackerWeapon *tw);
void RB_Warpball_SeekDriver(struct TrackerWeapon *tw, u32 checkpointIndex, struct Driver *d);
void RB_Warpball_ThTick(struct Thread *t);
void RB_Warpball_TurnAround(struct Thread *t);

void RB_Player_ToggleInvisible(void);
void RB_Player_ToggleFlicker(void);
void RB_Burst_ProcessBucket(struct Thread *thread);
void RB_Blowup_ProcessBucket(struct Thread *thread);
void RB_Follower_ThTick(struct Thread *t);
void RB_Follower_ProcessBucket(struct Thread *thread);

// 232
s16 *AH_WarpPad_GetSpawnPosRot(s16 *posData);
void AH_WarpPad_AllWarppadNum(void);
void AH_WarpPad_MenuProc(struct RectMenu *menu);

void AH_WarpPad_SpinRewards(struct Instance *prizeInst, struct WarpPad *warppadObj, s16 index, s32 count, Vec3 position);

void AH_WarpPad_ThTick(struct Thread *t);
void AH_WarpPad_ThDestroy(struct Thread *t);
void AH_WarpPad_LInB(struct Instance *inst);
// The displayed name of a retail or custom track.
char *AH_WarpPad_Title(int pad);
void AH_Garage_ThDestroy(struct Thread *t);
void AH_Garage_Open(struct ScratchpadStruct *sps, void *hitObject);
void AH_Garage_ThTick(struct Thread *t);
void AH_Garage_LInB(struct Instance *inst);
void AH_SaveObj_ThDestroy(struct Thread *t);
void AH_SaveObj_ThTick(struct Thread *t);
void AH_SaveObj_LInB(struct Instance *savInst);
void AH_Door_ThDestroy(struct Thread *t);
void AH_Door_ThTick(struct Thread *t);
void AH_Door_LInB(struct Instance *inst);
void AH_Sign_LInB(struct Instance *inst);

void AH_Map_LoadSave_Prim(const SVec2 *vertPos, char *vertCol, void *ot, struct PrimMem *primMem);

void AH_Map_LoadSave_Full(s32 posX, s32 posY, const SVec2 *vertPos, char *vertCol, s16 scale, s32 angle);

void AH_Map_HubArrow(s32 posX, s32 posY, const SVec2 *vertPos, char *vertCol, s16 scale, s32 angle);

void AH_Map_HubArrowOuter(struct UIMap *map, int arrowIndex, int posX, int posY, int inputAngle, int type);

void AH_Map_HubItems(struct UIMap *map, s16 *arrowCounter);
void AH_Map_Warppads(struct UIMap *map, struct Thread *warppadThread, s16 *arrowCounter);
void AH_Map_Main(void);
void AH_Pause_Destroy(void);
void AH_Pause_Draw(s32 pageID, s32 posX);
void AH_Pause_Update(void);
void AH_HintMenu_FiveArrows(int posY, s16 rotation);
void AH_HintMenu_MaskPosRot(void);
void AH_HintMenu_MenuProc(struct RectMenu *menu);
void AH_MaskHint_Start(s16 hintId, b16 bool_interruptWarppad);
b32 AH_MaskHint_boolCanSpawn(void);
void AH_MaskHint_SetAnim(int scale);

void AH_MaskHint_SpawnParticles(s16 numParticles, struct ParticleEmitter *emSet, int maskAnim);

void AH_MaskHint_LerpVol(int blend);
void AH_MaskHint_Update(void);

struct Particle *Particle_Init(u32 param_1, struct IconGroup *ig, struct ParticleEmitter *emSet);
void Particle_FuncPtr_PotionShatter(struct Particle *p);
void Particle_FuncPtr_SpitTire(struct Particle *p);
void Particle_FuncPtr_ExhaustUnderwater(struct Particle *p);
void Vector_SpecLightSpin3D(struct Instance *inst, const SVec3 *rot, const SVec3 *lightDir);
void Vector_SpecLightNoSpin3D(struct Instance *inst, const SVec3 *rot, const SVec3 *lightDir);

// 233
void CS_Garage_ZoomOut(s16 zoomState);
void CS_Garage_MenuProc(struct RectMenu *param_1);
void CS_Garage_Init(void);
struct RectMenu *CS_Garage_GetMenuPtr(void);
void CS_BoxScene_InstanceSplitLines(void);
void ThTick_RunBucket(struct Thread *thread);
void ThTick_FastRET(struct Thread *thread);
void CS_Thread_LInB(struct Instance *inst);
void CS_Cutscene_Start(void);
void CS_LoadBossCallback(struct LoadQueueSlot *lqs);
void CS_Camera_ThTick_Boss(struct Thread *t);
void CS_Camera_EndBoss(void);
b32 CS_Camera_BoolGotoBoss(void);
// Moves on to the boss scene that follows the one playing, if any.
b32 CS_Camera_NextBossScene(void);
void CS_Camera_ThTick_Podium(struct Thread *th);
void CS_OVR233_ResetData(void);
char *CS_OVR233_TranslateRetailOpcodePointer(char *opCodeAt);
void CS_ScriptCmd_OpcodeNext(struct CutsceneObj *cs);
s16 CS_ScriptCmd_ReadOpcode_GetShort(char **cursor);
u32 CS_ScriptCmd_ReadOpcode_GetInt(char **cursor);
u32 CS_ScriptCmd_ReadOpcode_GetInt_dup(char **cursor);
void CS_ScriptCmd_ReadOpcode_Main(struct CutsceneObj *cs);
void CS_ScriptCmd_OpcodeAt(struct CutsceneObj *cs, char *opCodeAt);
void CS_Instance_GetFrameData(struct Instance *inst, int animIndex, s32 animFrame, SVec3 *pos, SVec3 *rotOut, int offset);
int CS_Instance_SafeCheckAnimFrame(struct Instance *inst, int animIndex, int LOD, int desiredFrame);
b32 CS_Instance_BoolPlaySound(struct CutsceneObj *cs, struct Instance *desiredInst);
void CS_Instance_InitMatrix(void);
int CS_Thread_UseOpcode(struct Instance *instance, struct CutsceneObj *cs);
void CS_Thread_AnimateScale(struct Thread *t);
void CS_Thread_MoveOnPath(struct Thread *t);
void CS_Thread_Particles(struct Thread *t);
void CS_Thread_InterpolateFramesMS(struct Thread *t);
void CS_Thread_ThTick(struct Thread *t);
struct Thread *CS_Thread_Init(s32 modelID, const char *name, struct CsThreadInitData *initData, s16 yawOffset, struct Thread *parent);
// Gives a podium rank its own model, which may share its ID with another rank's. A model
// without animations stands still; the dance follows the rank rather than the shared ID.
void CS_Thread_SetPodiumModel(struct Thread *t, struct Model *model, b32 celebrates);
void CS_Podium_Prize_ThDestroy(struct Thread *t);
void CS_Podium_Prize_Spin(struct Instance *inst, struct Prize *prize);
void CS_Podium_Prize_ThTick1(struct Thread *th);
void CS_Podium_Prize_ThTick2(struct Thread *th);
void CS_Podium_Prize_ThTick3(struct Thread *th);
void CS_Podium_Prize_Init(u32 prizeModel, const char *prizeName, const SVec3Slot *podiumPos);
void CS_Podium_Stand_ThTick(struct Thread *t);
void CS_Podium_Stand_Init(struct CsThreadInitData *podiumData);
void CS_Podium_FullScene_Init(void);
// Hides the top two ranks while the camera pan would draw them over the podium columns.
void CS_Podium_UpdateRankVisibility(struct Instance *inst);
void CS_Podium_ClearTires(void);
void CS_DestroyPodium_StartDriving(void);
void CS_Credits_Init(void);
char *CS_Credits_GetNextString(char *str);
void CS_Credits_DestroyCreditGhost(void);
void CS_Credits_AnimateCreditGhost(struct Instance *dst, struct Instance *src, s16 index);
void CS_Credits_ThTick(void);
void CS_Credits_ThDestroy(struct Thread *self);
b32 CS_Credits_IsTextValid(void);
void CS_Credits_NewDancer(struct Thread *dancerTh, s16 dancerModelID);
int CS_Credits_NewCreditGhosts(void);
void CS_Credits_End(void);
void CS_Credits_DrawNames(struct CreditsObj *co);
void CS_Credits_DrawEpilogue(struct CreditsObj *co);

void CC_EndEvent_DrawMenu(void);
void AA_EndEvent_DrawMenu(void);
void RR_EndEvent_DrawMenu(void);
void TT_EndEvent_DrawMenu(void);
void TT_EndEvent_DisplayTime(s32 paramX, s16 paramY, u32 raceClockFlags);
void TT_EndEvent_DrawHighScore(s16 startX, s32 startY, s16 scoreMode);
void VB_EndEvent_DrawMenu(void);

void MM_Cheat_MaxWumpa(void);
void MM_Cheat_UnlockRoo(void);
void MM_Cheat_UnlockPapu(void);
void MM_Cheat_UnlockJoe(void);
void MM_Cheat_UnlockPinstripe(void);
void MM_Cheat_UnlockFakeCrash(void);
void MM_Cheat_UnlockPenta(void);
void MM_Cheat_UnlockTropy(void);
void MM_Cheat_UnlockScrapbook(void);
void MM_Cheat_UnlockTracks(void);
void MM_Cheat_InfiniteMasks(void);
void MM_Cheat_MaxTurbos(void);
void MM_Cheat_MaxInvisibility(void);
void MM_Cheat_MaxEngine(void);
void MM_Cheat_MaxBombs(void);
void MM_Cheat_AdvDifficulty(void);
void MM_Cheat_SuperHard(void);
void MM_Cheat_IcyTracks(void);
void MM_Cheat_SuperTurboPads(void);
void MM_Cheat_OneLap(void);
void MM_Cheat_TurboCounter(void);
void MM_Cheat_EnableDevHacks(void);

void VehTalkMask_ThTick(struct Thread *t);

void Channel_DestroySelf(struct ChannelStats *stats);

//=====================================================================================================================
// this section is forward decls to fix warnings by TheUbMunster.
// any commented out entries were hoisted from files, then commented because they're already present in this file.
// these decls should probably be moved into the upper portion of this file & sorted at some point.
//=====================================================================================================================

// int UI_ConvertX_2(int x, int const_0x200);
// int UI_ConvertY_2(int y, int const_0x200);
// void UI_DrawNumCrystal(s16 x, s16 y, struct Driver* d);
void UI_DrawLimitClock(s16 posX, s16 posY, s16 fontType, s16 justify);
void AA_EndEvent_DisplayTime(s16 driverId, s16 timeOffsetFrames);
void UI_DrawPosSuffix(s16 posX, s16 posY, struct Driver *d, s16 flags);
struct UiPositionBlock UI_PositionBlockAtSuffix(s16 suffixX, s16 suffixY);
struct UiPositionBlock UI_PositionBlockFromAnchors(SVec2 number, SVec2 suffix);
void UI_DrawPositionBlock(const struct UiPositionBlock *block, struct Driver *driver, s16 font, s16 flags);
// How far a two-digit number pushes the block to the right of a one-digit one.
int UI_PositionExtraWidth(const struct Driver *driver);
int UI_PosSuffixOffset(s16 posX, struct Driver *d);
int UI_PosSuffixNumberX(s16 suffixX, s16 numberX, struct Driver *d);
void UI_DrawRaceClock(s16 labelPosX, s16 labelPosY, u32 flags, struct Driver *driver);
// Lap time rows listed above a results total; zero when the race keeps none.
int UI_GetRaceClockLapRows(void);
int UI_GetRaceClockResultsWidth(b32 compactResults);
s32 DecalFont_GetLineWidth(char *str, s16 fontType);
void RR_EndEvent_UnlockAward(void);
void RR_EndEvent_DrawHighScore(s16 startX, s32 startY, s16 scoreMode);
bool RR_EndEvent_RelicFlownOut(void);
b32 LOAD_IsOpen_RacingOrBattle(void);
void GAMEPROG_NewProfile_InsideAdv(struct AdvProgress *adv);
s32 RaceFlag_MoveModels(s32 frameIndex, s32 numFrames);
void MainKillGame_LaunchSpyro2(void);
void DecalFont_DrawLineOT(char *str, s16 posX, s16 posY, s16 fontType, s16 flags, u32 *ot);
void DecalFont_DrawLineScaledOT(char *str, s16 posX, s16 posY, s16 fontType, s16 flags, s32 scale, u32 *ot);
enum EngineStatsFormat { ENGINE_STATS_SMALL, ENGINE_STATS_LARGE };
void UI_EngineStats_Draw(int x, int y, int engine, enum EngineStatsFormat format, bool retailClassNames);
const char *UI_EngineStats_ClassName(int engine);
const char *UI_EngineStats_ClassAbbreviation(int engine);
void DecalHUD_Arrow2D(struct Icon *icon, s32 posX, s32 posY, struct PrimMem *primMem, u32 *ot, Color color0, Color color1, Color color2, Color color3,
                      u8 transparency, s16 scale, u16 rot);
void RaceFlag_SetDrawOrder(b32 drawAfterFlag);
b32 RaceFlag_IsFullyOnScreen(void);
b32 RaceFlag_IsFullyOffScreen(void);
void RB_Teeth_OpenDoor(struct Instance *teethInst);
int VehCalc_InterpBySpeed(int val, int speed, int desired);
int VehCalc_MapToRange(int val, int oldMin, int oldMax, int newMin, int newMax);
// void VehStuckProc_Tumble_Animate(struct Thread* thread, struct Driver* driver);
b32 VehPickupItem_MaskBoolGoodGuy(struct Driver *d);
b32 VehPickupItem_ApplyMaskMode(struct Driver *driver);
int RB_Hazard_HurtDriver(struct Driver *driverVictim, int damageType, struct Driver *driverAttacker, int reason);
void VehPickupItem_ShootNow(struct Driver *d, s32 weaponID, s32 flags);
bool VehPickupItem_IsTargetable(const struct Driver *driver);
void VehPickupItem_ShootWarpball(struct Driver *driver, struct Driver *target);
int VehPickState_NewState(struct Driver *victimDriver, int damageType, struct Driver *attackDriver, int reason);
int VehPickState_ForceDamage(struct Driver *driver, int damageType);
void RB_Follower_Init(struct Driver *d, struct Thread *mineTh);
void VehPhysForce_CounterSteer(struct Driver *driver);
bool VehPhysForce_IsSlowTerrainType(u32 terrainType);
bool VehPhysForce_IsOnSlowTerrain(const struct Driver *driver);
b32 LOAD_IsOpen_AdvHub(void);
int VehPhysJoystick_ReturnToRest(int stickVal, int half, struct RacingWheelData *rwd);
int VehPhysJoystick_GetStrengthAbsolute(int stickVal, int maxSteer, struct RacingWheelData *rwd);
int VehPhysJoystick_GetStrength(int val, int max, struct RacingWheelData *rwd);
int VehPhysGeneral_LerpQuarterStrength(int current, int desired);
int VehPhysGeneral_LerpToForwards(struct Driver *d, int currentAngle, int currentVelocity, int targetAngle);
int VehCalc_SteerAccel(int steeringFrameCount, int stage2FirstFrame, int stage2FrameLength, int stage4FirstFrame, int stage1MinSteer, int stage1MaxSteer);
void VehFrameProc_Driving(struct Thread *t, struct Driver *d);
void VehFrameProc_Spinning(struct Thread *t, struct Driver *d);
void VehFrameProc_LastSpin(struct Thread *t, struct Driver *d);
void VehGroundSkids_Subset1(u32 *currXY, u32 *prevXY, int depth, struct VehGroundSkidsScratch *scratch);
void VehGroundSkids_Subset2(struct VehGroundSkidsScratch *scratch, const SVECTOR *v1, const SVECTOR *v2, const SVECTOR *v3);
void GAMEPAD_ShockForce1(struct Driver *d, s32 frame, s32 val);
u32 *RaceFlag_GetOT(void);
void RaceFlag_DrawLoadingString(void);
s32 DecalFont_GetLineWidthStrlen(char *str, s16 len, s16 fontType);
void RB_Burst_InitVisual(struct Instance *weaponInst);
void RB_Burst_Init(struct Instance *weaponInst);
void GAMEPAD_ShockFreq(struct Driver *d, s32 frame, s32 val);
b32 RaceFlag_IsTransitioning(void);
void LOAD_Robots1P(int characterID);
b32 LOAD_UsesExtendedMultiplayerGrid(void);
int LOAD_AdventureBossDriverSlot(void);
void UI_Map_DrawRawIcon(struct UIMap *map, const s32 worldPos[3], s32 iconID, s32 colorID, s32 unused, s16 scale);
s32 RaceFlag_GetCanDraw(void);
void UI_Map_DrawDrivers(struct UIMap *map, struct Thread *bucket, s16 *driverIconCounter);
b32 VehTalkMask_boolNoXA(void);
void VehTalkMask_End(void);
struct Instance *VehTalkMask_Init(void);
void VehTalkMask_PlayXA(struct Instance *i, s32 id);
struct RectMenu *MainFreeze_GetMenuPtr(void);
void LOAD_TalkingMask(int packID, int maskID);
int LOAD_GetAdvPackIndex(void);
void CAM_ProcessTransition(SVec3 *currPos, SVec3 *currRot, SVec3 *startPos, SVec3 *startRot, SVec3 *endPos, SVec3 *endRot, s32 frame);
struct ScratchpadStruct *CAM_StartLine_FlyIn_FixY(SVec3 *posRot);
void CAM_LookAtPosition(struct CameraScratchWork *scratchWork, Vec3 *positions, SVec3 *desiredPos, SVec3 *desiredRot);
void CAM_FollowDriver_Spin360(struct CameraDC *cDC, struct CameraScratchWork *scratchWork, struct Driver *d, SVec3 *desiredPos, SVec3 *desiredRot);
void CAM_FollowDriver_AngleAxis(struct CameraDC *cDC, struct Driver *d, struct CameraAngleAxisScratch *scratchWork, SVec3 *pushBufferPos, SVec3 *pushBufferRot);
int MainDB_GetClipSize(u32 levelID, int numPlyrCurrGame);
int MainDB_GetOTMemSize(u32 gameMode1, int numPlyrCurrGame);
void DrawLevelOvr1P_DrawMultiViewport(void *LevRenderList, struct PushBuffer *pb, struct BSP *bspList, struct PrimMem *primMem,
                                      const int *const *visFaceLists, int numViewports, const struct TextureLayout *waterEnvMap);
void MainFreeze_ConfigDrawArrows(s16 offsetX, s16 offsetY, char *str);
void CAM_StartOfRace(struct CameraDC *cDC);
void CAM_SkyboxGlow(struct SkyboxGlowGradient *grad, struct PushBuffer *pb, struct PrimMem *primMem, u32 *ptrOT);
s32 DecalFont_DrawMultiLineStrlen(char *str, s16 len, s16 posX, s16 posY, s16 maxPixLen, s16 fontType, s16 flags);
void GAMEPROG_ResetHighScores(struct GameProgress *gameProg);
void GAMEPROG_NewProfile_OutsideAdv(struct GameSave *save);
int LOAD_FindFile(char *filename, CdlFILE *cdlFile);
int LOAD_HowlHeaderSectors(CdlFILE *cdlFileHWL, void *ptrDestination, int firstSector, int numSector);
int CDSYS_XASeek(b32 boolCdControl, int categoryID, int xaID);
void LibraryOfModels_Store(struct GameTracker *gGT, u32 numModels, struct Model **ptrModelArray);
void LOAD_DramFileCallback(struct LoadQueueSlot *lqs);
int LOAD_GetBigfileIndex(u32 levelID, int lod, int fileIndexInGroup);
void LOAD_HubSwapPtrs(struct GameTracker *gGT);
void LOAD_ResetBorrowedModels(void);
void LOAD_GlobalModelPtrs_MPK(void);
void LOAD_OvrEndRace(u32 overlayIndex);
void LOAD_OvrLOD(u32 numPlyrCurrGame);
void LOAD_OvrThreads(u32 overlayIndex);
void LibraryOfModels_Clear(struct GameTracker *gGT);
void DebugFont_Init(struct GameTracker *gGT);
void RB_Bubbles_RoosTubes(void);

void RB_GenericMine_CollideDriver(struct Thread *thread, struct Thread *driverThread);
void RB_MovingExplosive_CollideDriver(struct Thread *thread, struct Thread *driverThread);
void RB_Minecart_CollideDrivers(struct Thread *thread);
void RB_Snowball_CollideDrivers(struct Thread *thread);
void RB_Baron_CollideDrivers(struct Thread *thread);
void RB_Spider_CollideDrivers(struct Thread *thread);
void RB_FlameJet_CollideDrivers(struct Thread *thread);
void RB_FlameJet_ThTick(struct Thread *thread);
void RB_Plant_ThTick_Hungry(struct Thread *thread);
b32 LOAD_IsOpen_Podiums(void);
void RB_Spider_DrawWebs(struct Thread *t, struct PushBuffer *pb);
b32 LOAD_IsOpen_MainMenu(void);
int Particle_BitwiseClampByte(int *value);
void PROC_DestroyBloodline(struct Thread *t);
void RECTMENU_DrawFullRect(struct RectMenu *menu, RECT *inner);
void UI_Map_DrawAdvPlayer(struct UIMap *map, const s32 worldPos[3], s32 unused1, s32 unused2, s16 rot, s16 scale);
void DecalHUD_DrawWeapon(struct Icon *icon, s32 posX, s32 posY, struct PrimMem *primMem, u32 *ot, u8 transparency, s16 scale, s16 rot);
void DebugFont_DrawNumbers(int index, int screenPosX, int screenPosY);
void UI_RenderFrame_CrystChall(void);
void UI_Crystal_FinishChallenge(const struct GameTracker *gGT);
void UI_Crystal_WinChallenge(const struct GameTracker *gGT);
void UI_Map_DrawGhosts(struct UIMap *map, struct Thread *bucket);
void UI_Map_DrawTracking(struct UIMap *map, struct Thread *bucket);
void LOAD_Callback_Podiums(struct LoadQueueSlot *lqs);
void LOAD_Callback_LEV(struct LoadQueueSlot *lqs);
void LOAD_Callback_PatchMem(struct LoadQueueSlot *lqs);
void LOAD_Callback_DriverModels(struct LoadQueueSlot *lqs);
void LOAD_VramFileCallback(struct LoadQueueSlot *lqs);
void VehBirth_NullThread(struct Thread *t);
void ElimBG_SaveScreenshot_Chunk(u16 *packedStrip, u16 *rawStrip, int rawPixelCount);
void ElimBG_ToggleInstance(struct Instance *inst, b32 boolGameIsPaused);
void ElimBG_ToggleAllInstances(struct GameTracker *gGT, b32 boolGameIsPaused);
void INSTANCE_LevDelayedLInBs(struct InstDef *instDef, s32 numInstances);
void CAM_ThTick(struct Thread *t);
void FLARE_ThTick(struct Thread *th);
void FLARE_Init(s16 *pos);
bool DotLights_GetBounds(struct GameTracker *gGT, int player, s32 timer, RECT *bounds);
void LOAD_HubCallback(struct LoadQueueSlot *lqs);
void LOAD_Callback_MaskHints3D(struct LoadQueueSlot *lqs);
void LOAD_CDRequestCallback(struct LoadQueueSlot *lqs);
void LOAD_StringToUpper(char *path);

void DrawSky_Full(void *skybox, struct PushBuffer *pb, struct PrimMem *primMem);
void DrawLevelOvr1P(void *LevRenderList, struct PushBuffer *pb, struct BSP *bspList, struct PrimMem *primMem, const int *visFaceList,
                    const struct TextureLayout *waterEnvMap);
void DrawLevelOvr2P(void *LevRenderList, struct PushBuffer *pb, struct BSP *bspList, struct PrimMem *primMem, const int *visFaceList0, const int *visFaceList1,
                    const struct TextureLayout *waterEnvMap);
void DrawLevelOvr3P(void *LevRenderList, struct PushBuffer *pb, struct BSP *bspList, struct PrimMem *primMem, const int *visFaceList0, const int *visFaceList1,
                    const int *visFaceList2, const struct TextureLayout *waterEnvMap);
void DrawLevelOvr4P(void *LevRenderList, struct PushBuffer *pb, struct BSP *bspList, struct PrimMem *primMem, const int *visFaceList0, const int *visFaceList1,
                    const int *visFaceList2, const int *visFaceList3, const struct TextureLayout *waterEnvMap);
void AnimateWater2P(int timer, int numWaterVertices, struct WaterVert *waterVert, const struct TextureLayout *waterEnvMap, int *visOVertList0,
                    int *visOVertList1);
void AnimateWater3P(int timer, int numWaterVertices, struct WaterVert *waterVert, const struct TextureLayout *waterEnvMap, int *visOVertList0,
                    int *visOVertList1, int *visOVertList2);
void AnimateWater4P(int timer, int numWaterVertices, struct WaterVert *waterVert, const struct TextureLayout *waterEnvMap, int *visOVertList0,
                    int *visOVertList1, int *visOVertList2, int *visOVertList3);
int RenderLists_Init1P2P(struct BSP *bspRoot, int *visLeafList, struct PushBuffer *pb, u32 LevRenderList, void *bspList, u8 numPlyr);
int RenderLists_Init3P4P(struct BSP *bspRoot, int *visLeafList, struct PushBuffer *pb, u32 LevRenderList, void *bspList);
// TODO:
void MainLoadVLC(void);
void MainKillGame_StopCTR(void);
void VehStuckProc_MaskGrab_Particles(struct Driver *d);
b32 MainFrame_HaveAllPads(s16 numPlyrNextGame);
void RB_CtrLetter_ThTick(struct Thread *t);
void BOTS_ThTick_Drive(struct Thread *botThread);
void BOTS_ThTick_RevEngine(struct Thread *botThread);
void BOTS_SetRotation(struct Driver *driver, int useSpawnYaw);
u32 BOTS_ChangeState(struct Driver *driverVictim, int damageType, struct Driver *driverAttacker, int reason);
void BOTS_LevInstColl(struct Thread *botThread);
void BOTS_Killplane(struct Thread *botThread);
void BOTS_MaskGrab(struct Thread *botThread);
struct Driver *BOTS_Driver_Init(int driverID);
void BOTS_Driver_Convert(struct Driver *driver);
bool BOTS_Driver_Resume(struct Driver *driver);
struct NavFrame *BOTS_FindClosestNavFrame(int path, const Vec3 *position);
void VehPhysProc_TakeControl(struct Driver *driver);
void VehStuckProc_Tumble_SetFunctions(struct Driver *driver);
void UI_RaceEnd_GetDriverClock(struct Driver *d);
void GAMEPAD_JogCon2(struct Driver *d, u8 val, s16 timeMS);
void GAMEPAD_JogCon1(struct Driver *d, s32 val, u16 timeMS);
void CAM_EndOfRace(struct CameraDC *cDC, struct Driver *d);
u32 COLL_FIXED_INSTANC_TestPoint(struct ScratchpadStruct *sps, struct BSP *node);
void COLL_FIXED_BSPLEAF_TestInstance(struct BSP *node, struct ScratchpadStruct *sps);
void COLL_FIXED_BotsSearch(const SVec3 *posCurr, const SVec3 *posPrev, struct ScratchpadStruct *sps);
void COLL_FIXED_TRIANGL_Barycentrics(SVec3 *out, const SVec3 *v1, const SVec3 *v2, const SVec3 *point);
void COLL_FIXED_TRIANGL_UNUSED(struct ScratchpadStruct *sps, struct BspSearchVertex *v1, struct BspSearchVertex *v2, struct BspSearchVertex *v3);
void COLL_FIXED_TRIANGL_TestPoint(struct ScratchpadStruct *sps, struct BspSearchVertex *v1, struct BspSearchVertex *v2, struct BspSearchVertex *v3);
void COLL_FIXED_TRIANGL_GetNormVec(struct ScratchpadStruct *sps, struct BspSearchVertex *v1, struct BspSearchVertex *v2, struct BspSearchVertex *v3);
void COLL_FIXED_QUADBLK_LoadScratchpadVerts(struct ScratchpadStruct *sps);
void COLL_FIXED_QUADBLK_GetNormVecs_LoLOD(struct ScratchpadStruct *sps, struct QuadBlock *quad);
void COLL_FIXED_QUADBLK_GetNormVecs_HiLOD(struct ScratchpadStruct *sps, struct QuadBlock *quad);
void COLL_FIXED_QUADBLK_TestTriangles(struct QuadBlock *qb, struct ScratchpadStruct *sps);
void COLL_FIXED_BSPLEAF_TestQuadblocks(struct BSP *node, struct ScratchpadStruct *sps);
void COLL_FIXED_PlayerSearch(struct Thread *t, struct Driver *d);
s32 COLL_MOVED_TRIANGL_ReorderNormals(struct BspSearchResult *candidate, struct BspSearchVertex *v1, struct BspSearchVertex *v2, struct BspSearchVertex *v3);
void COLL_MOVED_TRIANGL_TestPoint(struct ScratchpadStruct *sps, struct BspSearchVertex *v1, struct BspSearchVertex *v2, struct BspSearchVertex *v3);
void COLL_MOVED_QUADBLK_TestTriangles(struct QuadBlock *quad, struct ScratchpadStruct *sps);
void COLL_MOVED_BSPLEAF_TestQuadblocks(struct BSP *node, struct ScratchpadStruct *sps);
void COLL_MOVED_FindScrub(struct QuadBlock *qb, s32 triangleID, struct ScratchpadStruct *sps);
void COLL_MOVED_PlayerSearch(struct Thread *t, struct Driver *d);
u32 COLL_MOVED_ScrubImpact(struct Driver *d, struct Thread *t, struct ScratchpadStruct *sps, struct Scrub *scrub, Vec3 *velocity);
struct Scrub *VehAfterColl_GetSurface(u32 scrubId);
void BOTS_CollideWithOtherAI(struct Driver *robot_1, struct Driver *robot_2);
void OtherFX_DriverCrashing(u32 boolEcho, u32 volume);
void VehPhysCrash_ConvertVecToSpeed(struct Driver *d, Vec3 *v);
int VehPhysCrash_BounceSelf(const SVec3 *normal, const Vec3 *origin, Vec3 *vel, b32 boolOtherDriver);
void VehPhysCrash_AI(struct Driver *bot, Vec3 *vel);
int VehPhysCrash_Attack(struct Driver *driver1, struct Driver *driver2, b32 canPlayFeedback, b32 boolPlayBubblePop);
void VehPhysCrash_AnyTwoCars(struct Thread *thread, struct DriverCollisionSearch *search, Vec3 *selfVel);
void VehPhysForce_CollideDrivers(struct Thread *thread, struct Driver *driver);
void VehPhysForce_TranslateMatrix(struct Thread *thread, struct Driver *driver);
int VehPhysForce_ScaleValue(const struct Driver *driver, int value);
float VehPhysForce_GetKartScale(const struct Driver *driver);
void VehPhysForce_ScaleParticle(const struct Driver *driver, struct Particle *particle);
void VehPhysForce_ScaleMatrix(const struct Driver *driver, MATRIX *matrix);
bool VehPhysCrash_TrySquashSmallerKart(struct Driver *first, struct Driver *second);
int VehPickState_TrySquish(struct Driver *driver);
int VehPhysGeneral_JumpGetVelY(s16 *normalVec, Vec3 *speedXYZ);
void VehPhysGeneral_JumpAndFriction(struct Thread *thread, struct Driver *driver);
void CS_LoadBoss(const struct BossCutsceneData *bcd);

#endif
