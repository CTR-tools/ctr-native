#ifndef CTR_MATCHING_RETAIL_BINDINGS_H
#define CTR_MATCHING_RETAIL_BINDINGS_H

// NOTE(aalhendi): Shared resident addresses for private matching bindings.
// Access widths and addressing forms may still differ by compilation unit.
// NOTE(aalhendi): Units that use the four-byte gp slot supply a link alias.
#ifndef RETAIL_GAME_TRACKER_ASM_NAME
#define RETAIL_GAME_TRACKER_ASM_NAME "sdata_static+832"
#endif
#define RETAIL_LANGUAGE_STRINGS_ASM_NAME                     "sdata_static+2316"
#define RETAIL_CHARACTER_METADATA_ASM_NAME                   "data+25572"
#define RETAIL_CHARACTER_IDS_ASM_NAME                        "data+25828"
#define RETAIL_2P_AI_SETS_ASM_NAME                           "data+12468"
#define RETAIL_OVERLAY_CALLBACKS_ASM_NAME                    "data+12496"
#define RETAIL_CURR_SLOT_ASM_NAME                            "data+12444"
#define RETAIL_QUEUE_SLOTS_ASM_NAME                          "sdata_static+37848"
#define RETAIL_LEVEL_METADATA_ASM_NAME                       "data+12512"
#define RETAIL_BOSS_WEAPON_META_ASM_NAME                     "data+20528"
#define RETAIL_GAME_SAVE_ASM_NAME                            "sdata_static+6012"
#define RETAIL_ADD_CONFIG_0_ASM_NAME                         "sdata_static+404"
#define RETAIL_HOWL_MAGIC_ASM_NAME                           "sdata_static+244"
#define RETAIL_MEMCARD_STATE_ASM_NAME                        "sdata_static+56004"
#define RETAIL_GHOST_TEMPLATE_ASM_NAME                       "data+20624"

// NOTE(aalhendi): LOAD_TenStages materializes these link addresses in a
// particular order. Keep the retail page and signed lows in the private ABI;
// native uses the corresponding GAME_* objects instead.
#define RETAIL_LOAD_PREFIX_PAGE                              0x80090000
#define RETAIL_LOAD_PREFIX_ENDING_LOW                        -12092
#define RETAIL_LOAD_PREFIX_INTRO_LOW                         -12084
#define RETAIL_LOAD_PREFIX_SCREEN_LOW                        -12076
#define RETAIL_LOAD_PREFIX_GARAGE_LOW                        -12068
#define RETAIL_LOAD_PREFIX_HUB_LOW                           -12060
#define RETAIL_LOAD_PREFIX_CREDIT_LOW                        -12056
#define RETAIL_LOAD_PREFIX_GARAGE_ASM_NAME                   "sdata_static+368"
#define RETAIL_LOAD_DRIVER_CALLBACK_ASM_NAME                 "LOAD_Callback_DriverModels"
#define RETAIL_LOAD_DRIVER_CALLBACK_LOW                      0x1b00
#define RETAIL_LOAD_PATCH_MEMORY_ASM_NAME                    "rdata+4552"
#define RETAIL_LOAD_PATCH_MEMORY_LOW                         4552

// NOTE(aalhendi): A per-unit CPU address avoids a live symbolic HIGH temporary
// across packet allocations; its type and storage remain the canonical GT slot.
#ifdef RETAIL_GAME_TRACKER_CPU_ADDRESS
#define GAME_TRACKER (*(__typeof__(&sdata_static.gGT))RETAIL_GAME_TRACKER_CPU_ADDRESS)
#else
#define GAME_TRACKER                                         ctr_gameTrackerPtr
#endif
// NOTE(aalhendi): A named view of the same slot keeps address materialization
// separate in units that also use the numeric CPU-address view above.
#define GAME_TRACKER_SYMBOLIC                                ctr_gameTrackerPtr
#define GAME_TRAFFIC_LIGHT_PREVIOUS_TIMER                    ctr_trafficLightPreviousTimer
#define GAME_LOADING_STAGE                                   ctr_loadingStage
#define GAME_LOAD_IN_PROGRESS                                ctr_loadInProgress
#define GAME_LANGUAGE_FILE                                   ctr_languageFile
#define GAME_LANGUAGE_BUFFER_SIZE                            ctr_languageBufferSize
#define GAME_LANGUAGE_STRING_COUNT                           ctr_languageStringCount
#define GAME_LANGUAGE_STRINGS                                ctr_languageStrings
#define GAME_POSITION_SUFFIX_INDICES                         ctr_positionSuffixIndices
#define GAME_BATTLE_SCORE_COLORS                             ctr_battleScoreColors
#define GAME_CHARACTER_METADATA                              ctr_characterMetadata
#define GAME_CHARACTER_IDS                                   ctr_characterIDs
#define GAME_HUD_LAYOUTS                                     ctr_hudLayouts
// NOTE(aalhendi): Retain the page owner separately from the indexed table;
// unsplit loads otherwise merge these address producers in the HUD loop.
#define GAME_LOAD_UI_COLOR_TABLE(result) \
	do \
	{ \
		void *colorPage; \
		CTR_PSX_WITH_RETAIL_PAGE(colorPage, 0x80080000u, 0x1d70, ctr_data_ptrColor, (result) = colorPage); \
	} while (0)
#define GAME_LAP_MINUTE_UNITS                                ctr_lapMinuteUnits
#define GAME_LAP_CENTISECOND_TENS                            ctr_lapCentisecondTens
#define GAME_LAP_CENTISECOND_UNITS                           ctr_lapCentisecondUnits
#define GAME_LAP_SECOND_TENS                                 ctr_lapSecondTens
#define GAME_LAP_SECOND_UNITS                                ctr_lapSecondUnits
#define GAME_WUMPA_HUD_VIEWPORT_2P                           ctr_wumpaHudViewport2P[0]
#define GAME_WUMPA_HUD_VIEWPORT_3P4P                         ctr_wumpaHudViewport3P4P[0]
#define GAME_BATTLE_CAMERA_HEIGHTS                           ctr_battleCameraHeights
#define GAME_SPIN360_DRIVER_HEIGHTS                          ctr_spin360DriverHeights
#define GAME_CAMERA_THREAD_NAME                              ctr_cameraThreadName
#define GAME_2P_AI_SETS                                      ctr_2pAiSets
#define GAME_OVERLAY_CALLBACKS                               ctr_overlayCallbacks
#define GAME_LEVEL_BIG_LOD_INDEX                             ctr_levelBigLodIndex
#define GAME_LEVEL_METADATA                                  ctr_levelMetadata
#define GAME_LEVEL_PREFIX_NDI                                ctr_levelPrefixNdi
#define GAME_LEVEL_PREFIX_ENDING                             ctr_levelPrefixEnding
#define GAME_LEVEL_PREFIX_INTRO                              ctr_levelPrefixIntro
#define GAME_LEVEL_PREFIX_SCREEN                             ctr_levelPrefixScreen
#define GAME_LEVEL_PREFIX_GARAGE                             ctr_levelPrefixGarage
#define GAME_LEVEL_PREFIX_HUB                                ctr_levelPrefixHub
#define GAME_LEVEL_PREFIX_CREDIT                             ctr_levelPrefixCredit
#define GAME_RDATA_NAME(name)                                ctr_retail_##name
#define GAME_DATA_NAME(name)                                 ctr_data_##name
#define GAME_SDATA_NAME(name)                                ctr_sdata_##name
#define GAME_PRIM_MEM_SIZES_1P                               ctr_primMemSizes1P
#define GAME_PRIM_MEM_SIZES_2P                               ctr_primMemSizes2P
#define GAME_PRIM_MEM_SIZES_4P                               ctr_primMemSizes4P
#define GAME_CLIP_BUFFERS                                    ctr_clipBuffers
#define GAME_LEVEL_CLEAR_RED                                 ctr_levelClearRed
#define GAME_LEVEL_CLEAR_GREEN                               ctr_levelClearGreen
#define GAME_LEVEL_CLEAR_BLUE                                ctr_levelClearBlue
#define GAME_MAIN_MENU_STATE                                 ctr_mainMenuState
#define GAME_XA_STATE                                        ctr_xaState
#define GAME_BOSS_WEAPON_METADATA                            ctr_bossWeaponMetaPtr
#define GAME_FRAMES_SINCE_RACE_ENDED                         ctr_framesSinceRaceEnded
#define GAME_MENU_READY                                      ctr_menuReady
#define GAME_ANY_PLAYER_TAP                                  ctr_anyPlayerTap
#define GAME_ADV_PROGRESS                                    ctr_advProgress
#define GAME_ADV_RNG                                         ctr_advRng
#define GAME_SAVE                                            ctr_gameSave
#define GAME_PROGRESS                                        (GAME_SAVE.progress)
#define GAMEPADS                                             ctr_gamepads
#define GAME_MENU_HIGHLIGHT                                  ctr_menuHighlight
#define GAME_TOKEN                                           ctr_token
#define GAME_ADD_CONFIG_0                                    ctr_addConfig0
#define GAME_REMOVE_CONFIG_0                                 ctr_removeConfig0
#define GAME_ADD_CONFIG_8                                    ctr_addConfig8
#define GAME_REMOVE_CONFIG_8                                 ctr_removeConfig8
#define GAME_DOOR_ACCESS_FLAGS                               ctr_doorAccessFlags
#define GAME_DRIVER_MODEL_EXTRAS                             ctr_driverModelExtras
#define GAME_PLAYER_OBJECT_LIST                              ctr_playerObjectList
#define GAME_SONG_SEQUENCES                                  ctr_songSequences
#define GAME_SONG_POOL                                       ctr_songPool
#define GAME_NOTE_FREQUENCY                                  ctr_noteFrequency
#define GAME_DISTORT_CONST_MUSIC                             ctr_distortConstMusic
#define GAME_CHANNEL_UPDATE_FLAGS                            ctr_channelUpdateFlags
#define GAME_CHANNEL_ATTR_NEW                                ctr_channelAttrNew
#define GAME_VOLUME_LR                                       ctr_volumeLR
#define GAME_WRONG_WAY_DIRECTION                             ctr_wrongWayDirection
#define GAME_SAME_DIRECTION_FRAMES                           ctr_framesDrivingSameDirection
#define GAME_DISTORT_CONST_OTHER_FX                          ctr_distortConstOtherFX
#define GAME_HOWL_REVERB_PARAMS                              ctr_howlReverbParams
#define GAME_CHANNEL_TAKEN                                   ctr_channelTaken
#define GAME_CHANNEL_FREE                                    ctr_channelFree
#define GAME_HOWL_CD_FILE                                    ctr_howlCdFile
#define GAME_AUDIO_ENABLED                                   ctr_audioEnabled
#define GAME_HOWL_BANK_OFFSETS                               ctr_howlBankOffsets
#define GAME_HOWL_HEADER                                     ctr_howlHeader
#define GAME_CSEQ_HEADER                                     ctr_cseqHeader
#define GAME_HOWL_SPU_ADDRS                                  ctr_howlSpuAddrs
#define GAME_GARAGE_SOUND_POOL                               ctr_garageSoundPool
#define GAME_MEMCARD_STATE                                   ctr_memcardState
#define GAME_MEMCARD_DIR_HEADER                              ctr_memcardDirHeader
#define GAME_MEMCARD_SW_IOE                                  ctr_memcardSwIOE
#define GAME_MEMCARD_HW_IOE                                  ctr_memcardHwIOE
#define GAME_MEMCARD_ICON_CRASH                              ctr_memcardIconCrash
#define GAME_MEMCARD_ICON_GHOST                              ctr_memcardIconGhost
#define GAME_AUDIO_BANKS                                     ctr_audioBanks
#define GAME_AUDIO_BANK_COUNT                                ctr_audioBankCount

// NOTE(aalhendi): Count is at 2048($gp); keep that ABI displacement out of game source.
#define GAME_AUDIO_BANK_COUNT_LOAD_AFTER(result, dependency) CTR_PSX_LOAD_GP_UNSIGNED_BYTE_AFTER(result, 2048, GAME_AUDIO_BANK_COUNT, dependency)

#define GAME_HOWL_SAMPLE_BLOCK_NAME                          ctr_howlLoadSampleBlockName

#define GAME_COLLISION_WORK                                  ctr_collisionWork

#define GAME_MATRIX_TABLE_BAKED                              ctr_matrixTableBaked

#define GAME_LOAD_QUEUE_READY                                ctr_loadQueueReady
#define GAME_LOAD_VRAM_FINISHED                              ctr_loadVramFinished
#define GAME_LOAD_FILE_LABEL                                 ctr_loadFileLabel


// Consolidated resident matching bindings.
// --- bank-assign-spu-addrs/retail_symbols.h ---
// NOTE(aalhendi): This is the same byte as sdata->bankLoadStage. Treating the
// entry read as a small external lets GCC schedule it before the stack frame.
#define GAME_BANK_LOAD_STAGE_INITIAL ctr_bankLoadStageInitial

// --- bots-init-difficulty/retail_symbols.h ---
// NOTE(aalhendi): Typed aliases name measured resident storage and define no data.
#define BOT_NAV_HEADERS         ctr_botsNavHeaders
#define BOT_NAV_FRAMES          ctr_botsNavFrames
#define BOT_NAV_FALLBACK_HEADER ctr_botsNavFallback
#define BOT_NAV_NUM_POINTS      ctr_botsNavCount
#define BOT_NAV_LAST_PATH       ctr_botsLastPath
#define BOTS_ADV_PROGRESS ctr_botsAdvProgress
#define BOTS_KART_ORDER   ctr_botsKartOrder
#define BOTS_DRIVER_PATHS ctr_botsDriverPaths
#define BOTS_ACCEL_ORDER  ctr_botsAccelOrder
#define BOTS_NAV_LIST     ctr_botsNavList
#define BOTS_ADV_RNG      ctr_botsAdvRng
#define BOTS_ROBOT_DEBUG_NAME ctr_botsRobotName

// --- decal-font/retail_symbols.h ---
#define FONT_ICON_GROUP        fontIconGroup
#define FONT_CHAR_WIDTH        fontCharWidth
#define FONT_CHAR_HEIGHT       fontCharHeight
#define FONT_PUNCT_WIDTH       fontPunctWidth
#define FONT_CHARACTER_ICONS   fontCharacterIcons
#define FONT_BUTTON_SCALE      fontButtonScale
#define FONT_BUTTON_WIDTH      fontButtonWidth
#define FONT_BUTTON_HEIGHT     fontButtonHeight
#define FONT_INDENT_ICONS      fontIndentIcons
#define FONT_INDENT_DIMENSIONS fontIndentDimensions
#define FONT_COLORS            fontColors
#define FONT_DRAW_POLY_GT4     fontDrawPolyGT4

// --- gamepad/retail_symbols.h ---
#define GAMEPAD_ACT_ALIGN  gamepadActAlign
#define GAMEPAD_BUTTON_MAP gamepadButtonMap
#define GAMEPAD_WHEEL_DATA gamepadWheelData

// --- ghost/retail_symbols.h ---
#define GHOST_RECORDING      ghostRecording
#define GHOST_PLAYING        ghostPlaying
#define GHOST_CAN_SAVE       ghostCanSave
#define GHOST_TOO_BIG        ghostTooBig
#define GHOST_OVERFLOW_TIMER ghostOverflowTimer
#define GHOST_DRAWING        ghostDrawing
#define GHOST_TAPES          ghostTapes
#define GHOST_REPLAY_HUMAN   ghostReplayHuman
#define GHOST_NAME           ghostName
#define GHOST_NAME_STAFF     ghostNameStaff
#define GHOST_NAME_HUMAN     ghostNameHuman

// --- howl-audio-state/retail_symbols.h ---
// Private linkage aliases retain the canonical field widths and retail addresses.
#define GAME_AUDIO_STATE        ctr_audioState
#define GAME_ADV_HUB_SONG_SET   (&ctr_audioAdvHubSongSet)
#define GAME_REVERB_BOSS        ctr_reverbBoss
#define GAME_REVERB_LEVEL       ctr_reverbLevel
#define GAME_SOUND_FADE_0       ctr_soundFade0
#define GAME_SOUND_FADE_1       ctr_soundFade1
#define GAME_AUDIO_DEFAULT_0    ctr_audioDefault0
#define GAME_AUDIO_DEFAULT_1    ctr_audioDefault1
#define GAME_AUDIO_DEFAULT_2    ctr_audioDefault2
#define GAME_AUDIO_DEFAULT_3    ctr_audioDefault3
#define GAME_AUDIO_DEFAULT_4    ctr_audioDefault4
#define GAME_AUDIO_DEFAULT_5    ctr_audioDefault5
#define GAME_AUDIO_DEFAULT_6    ctr_audioDefault6
#define GAME_AUDIO_DEFAULT_7    ctr_audioDefault7
#define GAME_AUDIO_DEFAULT_8    ctr_audioDefault8
#define GAME_XA_CATEGORY        ctr_audioXACategory
#define GAME_XA_PAUSE_FRAME     ctr_audioXAPauseFrame
#define GAME_XA_OFFSET          ctr_audioXAOffset
#define GAME_NTROPY_XA          ctr_audioNTropyXA
#define GAME_NTROPY_VOICE_COUNT ctr_audioNTropyVoiceCount

// --- howl-channel/retail_symbols.h ---
// Named entry scalars allow their loads before the resident prologues.
#define HOWL_CHANNEL_CRITICAL_INITIAL ctr_channelCriticalInitial
#define HOWL_CHANNEL_AUDIO_INITIAL    ctr_channelAudioInitial
#define HOWL_CHANNEL_ATTR_CUR         ctr_channelAttrCur
#define HOWL_CHANNEL_OPCODE_FUNCS     ctr_channelOpcodeFuncs
#define HOWL_CHANNEL_OPCODE_OFFSETS   ctr_channelOpcodeOffsets

// --- howl-cseq-opcode/retail_symbols.h ---
#define HOWL_CSEQ_MUSIC_VOLUME_INITIAL ctr_cseqMusicVolumeInitial

// --- howl-engine/retail_symbols.h ---
#define GAME_ENGINE_FX_METADATA       ctr_engineFxMetadata
#define GAME_ENGINE_VOLUME_FX         ctr_engineVolumeFx
#define GAME_ENGINE_DISTORTIONS       ctr_engineDistortions
#define GAME_ENGINE_AUDIO_DEFAULTS    ctr_engineAudioDefaults
#define GAME_ENGINE_DISTANCE_DEFAULTS ctr_engineDistanceDefaults
#define GAME_ENGINE_PAN_DEFAULTS      ctr_enginePanDefaults

// --- howl-garage/retail_symbols.h ---
#define HOWL_GARAGE_SOUND_IDS ctr_garageSoundIDs
#define HOWL_GARAGE_RNG_READ  ctr_garageRngRead
#define HOWL_GARAGE_RNG_WRITE (*(u32 *)(0x8008cf6cu + OFFSETOF(struct sData, audioRNG)))

// --- howl-level-audio/retail_symbols.h ---
#define GAME_LEVEL_AUDIO_TRACKER        ctr_gameTrackerPtr
#define GAME_LEVEL_AUDIO_FADES          ctr_levelAudioFades
#define GAME_LEVEL_AUDIO_RNG            ctr_levelAudioRng
#define GAME_LEVEL_AUDIO_AMBIENT_SOUNDS ctr_levelAudioAmbientSounds
#define GAME_LEVEL_AUDIO_INVALID_SPAWN  ctr_levelAudioInvalidSpawn
#define GAME_LEVEL_AUDIO_TRACKER_LOAD_AFTER(result, dependency)                                              \
	do                                                                                                       \
	{                                                                                                        \
		CTR_PSX_LOAD_SYMBOL_PAGE_AFTER(result, RETAIL_GAME_TRACKER_ASM_NAME, dependency);                    \
		CTR_PSX_LOAD_WORD_FROM_PAGE(result, result, RETAIL_GAME_TRACKER_ASM_NAME, GAME_LEVEL_AUDIO_TRACKER); \
	} while (0)
#define GAME_LEVEL_AUDIO_CAMERA_ECHO(result, tracker, offset, index)                                                               \
	{                                                                                                                              \
		register struct GameTracker *indexedTracker CTR_PSX_REGISTER("$3") = (struct GameTracker *)((char *)(tracker) + (offset)); \
		(result) = indexedTracker->cameraDC[0].ptrQuadBlock->quadFlags;                                                            \
	}
#define GAME_LEVEL_AUDIO_CAMERA_QUAD_LOAD(result, tracker, offset, index)                                                          \
	{                                                                                                                              \
		register struct GameTracker *indexedTracker CTR_PSX_REGISTER("$3") = (struct GameTracker *)((char *)(tracker) + (offset)); \
		(result) = indexedTracker->cameraDC[0].ptrQuadBlock;                                                                       \
	}

// --- howl-load/retail_symbols.h ---
// NOTE(aalhendi): Named scalars permit the resident entry loads before the prologue.
// Their linker addresses alias the canonical sData fields; the buffer uses an absolute address.
#define HOWL_LOAD_AUDIO_ENABLED_INITIAL ctr_howlLoadAudioEnabledInitial
#define HOWL_LOAD_STAGE_INITIAL         ctr_howlLoadStageInitial

#define HOWL_LOAD_SONG_BUFFER           ctr_howlLoadSongBuffer

// --- howl-settings/retail_symbols.h ---
// NOTE(aalhendi): Name the resident audio fields individually so small scalar
// accesses use $gp; native uses the same storage through the canonical sData.
#define HOWL_AUDIO_ENABLED   howlEnabled
#define HOWL_STEREO          howlStereo
#define HOWL_VOLUME_FX       howlVolumeFX
#define HOWL_VOLUME_MUSIC    howlVolumeMusic
#define HOWL_VOLUME_VOICE    howlVolumeVoice
#define HOWL_CHANNELS        howlChannels
#define HOWL_CHANNEL_UPDATES howlChannelUpdates
#define HOWL_CHANNEL_ATTRS   howlChannelAttrs
#define HOWL_SONG_SEQUENCES  howlSongSequences
#define HOWL_SONGS           howlSongs
#define HOWL_SLIDER_PLAYING  howlSliderPlaying
#define HOWL_SLIDER_ROW      howlSliderRow
#define HOWL_SLIDER_SOUND    howlSliderSound

// --- howl-voiceline/retail_symbols.h ---
// The named enable scalar permits the retail prologue and epilogue scheduling.
#define HOWL_VOICE_ENABLED  ctr_voiceEnabled
#define HOWL_VOICE_STATS    ctr_voiceStats
#define HOWL_VOICE_ATTR_CUR ctr_voiceAttrCur
#define HOWL_VOICE_TIMES1   ctr_voicePlayed
#define HOWL_VOICE_TIMES2   ctr_voiceTimes
#define HOWL_VOICE_FREE     ctr_voiceFree
#define HOWL_VOICE_TAKEN    ctr_voiceTaken
#define HOWL_VOICE_POOL     ctr_voicePool
#define HOWL_VOICE_BACKUP   ctr_voiceBackup
#define HOWL_VOICE_RNG      ctr_voiceRng
#define HOWL_VOICE_TYPES    ctr_voiceTypes
#define HOWL_VOICE_SETS     ctr_voiceSets

// --- load-howl/retail_symbols.h ---
#define LOAD_HOWL_CHAIN_STATE_INITIAL ctr_loadHowlChainStateInitial

// --- main-entry/retail_symbols.h ---
#define MAIN_GAME_STATE     ctr_main_gameState
#define MAIN_LOAD_STAGE     ctr_main_loadStage
#define MAIN_LEV_ID_TO_LOAD ctr_main_levIdToLoad
#define MAIN_ADD_BITS_0     ctr_main_addBits0
#define MAIN_REM_BITS_0     ctr_main_remBits0
#define MAIN_ADD_BITS_8     ctr_main_addBits8
#define MAIN_REM_BITS_8     ctr_main_remBits8
#define MAIN_GT             ctr_main_gGT
#define MAIN_GS             ctr_main_gGS
#define MAIN_DRAW_SYNC_PTR  ctr_main_drawSyncPtr
#define MAIN_VLC_LOADED     ctr_main_vlcLoaded
#define MAIN_BIGFILE_1      ctr_main_bigfile1
#define MAIN_LNG_STRINGS    ctr_main_lngStrings
#define MAIN_ADV_MASK_3D    ctr_main_boolDraw3DAdvMask
#define MAIN_SOUND_PAUSED   ctr_main_boolSoundPaused
#define MAIN_S_NDI_WORD     (ctr_main_s_ndi[0].word)
#define MAIN_PAUSE_STATE    ctr_main_pause_state
#define MAIN_XA_STATE       ctr_main_xa_state
#define MAIN_FRAME_COUNTER  ctr_main_frame_counter
#define MAIN_MENU_STATE     ctr_main_menu_state

// --- main-load-vlc/retail_symbols.h ---
#define MAIN_LOAD_VLC_BIGFILE ctr_mainLoadVlcBigfile

// --- memcard-checksum-load/retail_symbols.h ---
#define MEMCARD_CRC_LOAD_INDEX ctr_checksumLoadIndex
#define MEMCARD_CRC_LOAD_FLAGS ctr_checksumLoadFlags
#define MEMCARD_CRC_LOAD_CRC ctr_checksumLoadCrc

// --- memcard-fileio/retail_symbols.h ---
#define MEMCARD_FILEIO_STAGE ctr_fileioStage
#define MEMCARD_FILEIO_BUFFER ctr_fileioBuffer
#define MEMCARD_FILEIO_FD ctr_fileioFd
#define MEMCARD_FILEIO_RETRIES ctr_fileioRetries
#define MEMCARD_FILEIO_SIZE ctr_fileioSize
#define MEMCARD_FILEIO_SLOT ctr_fileioSlot
#define MEMCARD_FILEIO_PATH ctr_fileioPath

// --- memcard-transfer/retail_symbols.h ---
#define MEMCARD_TRANSFER_STAGE ctr_transferStage
#define MEMCARD_TRANSFER_FD ctr_transferFd
#define MEMCARD_TRANSFER_STATUS ctr_transferStatus
#define MEMCARD_TRANSFER_ICON_SIZE ctr_transferIconSize
#define MEMCARD_TRANSFER_PATH ctr_transferPath
#define MEMCARD_TRANSFER_ICON_HAND ctr_transferIconHand

// --- mempack/retail_symbols.h ---
#define MEMPACK_POOLS  mempackPools
#define MEMPACK_ACTIVE mempackActive

// --- music/retail_symbols.h ---
#define GAME_MUSIC_PLAYING_INITIAL    ctr_musicPlayingInitial
#define GAME_MUSIC_LOAD_STAGE_INITIAL ctr_musicLoadStageInitial
#define GAME_LEVEL_FX_BANKS           ctr_levelFxBanks
#define GAME_LEVEL_SONG_BANKS         ctr_levelSongBanks
#define GAME_BOSS_FX_BANKS            ctr_bossFxBanks

// --- other-fx/retail_symbols.h ---
// Resident OtherFX uses absolute addresses for these sdata fields.
#define HOWL_OTHER_FX_METADATA     ctr_otherFxMetadata
#define HOWL_OTHER_FX_VOLUME       ctr_otherFxVolume
#define HOWL_OTHER_FX_VOICE_VOLUME ctr_otherFxVoiceVolume

// --- raceconfig/retail_symbols.h ---
#define RACECONFIG_OPTIONS_LOADED raceConfigOptionsLoaded

// --- raceflag/retail_symbols.h ---
#define RACE_FLAG_LOADING_STAGE raceFlagLoadingStage
#define RACE_FLAG_CAN_DRAW      raceFlagCanDraw
#define RACE_FLAG_MATRIX        raceFlagMatrix
#define RACE_FLAG_WAVE          raceFlagWave
#define RACE_FLAG_TRIG          raceFlagTrig

// --- rectmenu/retail_symbols.h ---
#define RECTMENU_TIME_BUFFER      rectMenuTimeBuffer
#define RECTMENU_PLAYER_TAP       rectMenuPlayerTap
#define RECTMENU_PLAYER_HOLD      rectMenuPlayerHold
#define RECTMENU_FONT_HEIGHT      rectMenuFontHeight
#define RECTMENU_QUIP_PARAMS      rectMenuQuipParams
#define RECTMENU_QUIP_Y           rectMenuQuipY
#define RECTMENU_BORDER_NORMAL    rectMenuBorderNormal
#define RECTMENU_BORDER_ALT       rectMenuBorderAlt
#define RECTMENU_BOX_COLOR_0      rectMenuBoxColor0
#define RECTMENU_BOX_COLOR_1      rectMenuBoxColor1
#define RECTMENU_BOX_COLOR_2      rectMenuBoxColor2
#define RECTMENU_HIGHLIGHT_GREEN  rectMenuHighlightGreen
#define RECTMENU_ANY_TAP          rectMenuAnyTap
#define RECTMENU_ANY_HOLD         rectMenuAnyHold
#define RECTMENU_ACTIVE_SUBMENU   rectMenuActiveSub
#define RECTMENU_FRAMES_REMAINING rectMenuFramesRemaining
#define RECTMENU_ADV_RNG          rectMenuAdvRng
#define RECTMENU_DRAW_GT4         rectMenuDrawGT4

// --- refresh-card-unknown3/retail_symbols.h ---
#define REFRESHCARD_SCREEN_TEXT      ctr_refreshCardScreenText
#define REFRESHCARD_MC_START         ctr_refreshCardStart
#define REFRESHCARD_ERROR_FLAG       ctr_refreshCardError
#define REFRESHCARD_DATA_OUTDATED    ctr_refreshCardDataOutdated
#define REFRESHCARD_ACTION_MODE      ctr_refreshCardAction
#define REFRESHCARD_UNK_8008D928     ctr_refreshCardUnk8008d928
#define REFRESHCARD_HUMAN_GHOST      ctr_refreshCardHumanGhost
#define REFRESHCARD_UNK_8008D964     ctr_refreshCardUnk8008d964
#define REFRESHCARD_UNK_8008D95C     ctr_refreshCardUnk8008d95c
#define REFRESHCARD_PROFILES_CHECKED ctr_refreshCardProfilesChecked
#define REFRESHCARD_SLOTS_ICON       ctr_refreshCardSlotsIcon
#define REFRESHCARD_GHOST_FILENAME   ctr_refreshCardFinalName

// --- select-profile-all/retail_symbols.h ---
#define SELECT_PROFILE_MEMCARD_BUFFER       ctr_selectProfileMemcardBuffer
#define SELECT_PROFILE_MESSAGE_RECT_BYTES   ctr_selectProfileMessageRectBytes
#define SELECT_PROFILE_GHOST_TAPE           ctr_selectProfileGhostTape
#define SELECT_PROFILE_FREE_BYTES           ctr_selectProfileFreeBytes
#define SELECT_PROFILE_SAVE_CUP             ctr_selectProfileSaveCup
#define SELECT_PROFILE_UNK_8008D928         ctr_selectProfileUnk8008d928
#define SELECT_PROFILE_DATA_OUTDATED        ctr_selectProfileDataOutdated
#define SELECT_PROFILE_UNK_8008D95C         ctr_selectProfileUnk8008d95c
#define SELECT_PROFILE_UNK_8008D964         ctr_selectProfileUnk8008d964
#define SELECT_PROFILE_ADV_INDEX            ctr_selectProfileAdvIndex
#define SELECT_PROFILE_FRAME_COUNTER        ctr_selectProfileFrameCounter
#define SELECT_PROFILE_ERROR_FLAG           ctr_selectProfileErrorFlag
#define SELECT_PROFILE_FONT_HEIGHT          ctr_selectProfileFontHeight
#define SELECT_PROFILE_MESSAGE_SCREENS      ctr_selectProfileMessageScreens
#define SELECT_PROFILE_GHOST_TEXT           ctr_selectProfileGhostText
#define SELECT_PROFILE_ADV_TEXT             ctr_selectProfileAdvText
#define SELECT_PROFILE_MENU_SUBMIT_NAME     ctr_selectProfileMenuSubmitName
#define SELECT_PROFILE_MENU_QUEUE_LOAD_HUB  ctr_selectProfileMenuQueueLoadHub
#define SELECT_PROFILE_MENU_OVERWRITE_GHOST ctr_selectProfileMenuOverwriteGhost
#define SELECT_PROFILE_MENU_SAVE_GAME       ctr_selectProfileMenuSaveGame

// --- select-profile-support/retail_symbols.h ---
#define SELECT_PROFILE_PADDED_FORMAT        ctr_selectProfilePaddedFormat
#define SELECT_PROFILE_INTEGER_FORMAT       ctr_selectProfileIntegerFormat
#define SELECT_PROFILE_SPIN_RATE            ctr_selectProfileSpinRate
#define SELECT_PROFILE_LOAD_SAVE_META       ctr_selectProfileLoadSaveMeta
#define SELECT_PROFILE_MENU_GREEN_LOAD_SAVE ctr_selectProfileMenuGreenLoadSave
#define SELECT_PROFILE_LOAD_SAVE_OBJECT     ctr_selectProfileLoadSaveObject
#define SELECT_PROFILE_LOAD_SAVE_ICONS      ctr_selectProfileLoadSaveIcons
#define SELECT_PROFILE_SPIN_OFFSET          ctr_selectProfileSpinOffset
#define SELECT_PROFILE_DESIRED_MENU         ctr_selectProfileDesiredMenu
#define SELECT_PROFILE_INSTANCE_NAME        ctr_selectProfileInstanceName
#define SELECT_PROFILE_RED_COLOR            ctr_selectProfileRedColor
#define SELECT_PROFILE_GHOST_COLOR          ctr_selectProfileGhostColor
#define SELECT_PROFILE_HIGHLIGHT_NORMAL     ctr_selectProfileHighlightNormal
#define SELECT_PROFILE_HIGHLIGHT_GREEN      ctr_selectProfileHighlightGreen
#define SELECT_PROFILE_GREY_COLOR           ctr_selectProfileGreyColor
#define SELECT_PROFILE_GREEN_COLOR          ctr_selectProfileGreenColor
#define SELECT_PROFILE_PERCENT_TEXT         ((char *)&ctr_selectProfilePercentText)
#define SELECT_PROFILE_MENU_ADVENTURE       ctr_selectProfileMenuAdventure
#define SELECT_PROFILE_MENU_GHOST           ctr_selectProfileMenuGhost
#define SELECT_PROFILE_MENU_WARNING         ctr_selectProfileMenuWarning
#define SELECT_PROFILE_MENU_OVERWRITE       ctr_selectProfileMenuOverwrite
#define SELECT_PROFILE_MODE                 ctr_selectProfileMode
#define SELECT_PROFILE_ACTION_ACTIVE        ctr_selectProfileActionActive
#define SELECT_PROFILE_EXIT_TO_PREVIOUS     ctr_selectProfileExitToPrevious
#define SELECT_PROFILE_ACTION_DONE          ctr_selectProfileActionDone
#define SELECT_PROFILE_OVERWRITE_PROMPT     ctr_selectProfileOverwritePrompt
#define SELECT_PROFILE_TIMEOUT_PROMPT       ctr_selectProfileTimeoutPrompt
#define SELECT_PROFILE_TIMER_SAVE_COMPLETE  ctr_selectProfileTimerSaveComplete
#define SELECT_PROFILE_ACTION               ctr_selectProfileAction
#define SELECT_PROFILE_SCREEN_TEXT          ctr_selectProfileScreenText
#define SELECT_PROFILE_BUTTON_TAP           (ctr_selectProfileButtonTap[0])
#define SELECT_PROFILE_ROW_BACKUP           ctr_selectProfileRowBackup

// --- submit-name/retail_symbols.h ---
#define SUBMIT_NAME_TYPE_TIMER     ctr_submitNameTypeTimer
#define SUBMIT_NAME_MODE           ctr_submitNameMode
#define SUBMIT_NAME_UNICODE        ctr_submitNameUnicode
#define SUBMIT_NAME_SOUND_INDEX    ctr_submitNameSoundIndex
#define SUBMIT_NAME_TAPS           ctr_submitNameTaps
#define SUBMIT_NAME_EDGE_COLOR     ctr_submitNameEdgeColor
#define SUBMIT_NAME_UNDERSCORE     ctr_submitNameUnderscore
#define SUBMIT_NAME_DESIRED_MENU   ctr_submitNameDesiredMenu
#define SUBMIT_NAME_MENU_GHOST     ctr_submitNameMenuGhost
#define SUBMIT_NAME_MENU_ADVENTURE ctr_submitNameMenuAdventure

// --- take-cup-progress/retail_symbols.h ---
#define CUP_PROGRESS_STRING cupProgressString
#define CUP_PROGRESS_SAVE   cupProgressSave

// --- timer/retail_symbols.h ---
#define TIMER_TOTAL_UNITS timerTotalUnits

// --- ui-cup-standings/retail_symbols.h ---
#define GAME_CUP_TRACK_FORMAT ctr_cupTrackFormat
#define GAME_CUP_COMPLETION_CURRENT  ctr_cupCurrentAbsolute
#define GAME_CUP_COMPLETION_PREVIOUS ctr_cupPreviousAbsolute
#define GAME_CUP_BATTLE_MAP_UNLOCKS  ctr_cupBattleAbsolute
#define GAME_CUP_LOAD_CHARACTER_METADATA(result)                                                       \
	do                                                                                                 \
	{                                                                                                  \
		void *page;                                                                                    \
		CTR_PSX_WITH_RETAIL_PAGE(page, 0x80080000u, 0x6d84, GAME_CHARACTER_METADATA, (result) = page); \
	} while (0)
#define GAME_CUP_LOAD_CHARACTER_IDS(result)                                                       \
	do                                                                                            \
	{                                                                                             \
		void *page;                                                                               \
		CTR_PSX_WITH_RETAIL_PAGE(page, 0x80080000u, 0x6e84, GAME_CHARACTER_IDS, (result) = page); \
	} while (0)
#define GAME_CUP_SELECT_DRIVER_ICON(tracker, iconID)                                 \
	({                                                                               \
		struct GameTracker *iconTracker = (tracker);                                 \
		s16 iconValue = (iconID);                                                    \
		s32 iconByteOffset = (s32)iconValue * (s32)sizeof(iconTracker->ptrIcons[0]); \
		u8 *iconBase = (u8 *)iconTracker;                                            \
		CTR_PSX_DEPEND_VALUE(iconByteOffset, iconValue);                             \
		iconBase += iconByteOffset;                                                  \
		*(struct Icon **)(iconBase + offsetof(struct GameTracker, ptrIcons));        \
	})

// --- ui-draw-num/retail_symbols.h ---
#define UI_NUM_X             uiNumX
#define UI_NUM_INT           uiNumInt
#define UI_NUM_LONG          uiNumLong
#define UI_NUM_COLORS        uiNumColors
#define UI_NUM_DRAW_POLY_GT4 uiNumDrawPolyGT4

// --- ui-map/retail_symbols.h ---
#define UI_MAP_COLORS       uiMapColors
#define UI_MAP_ARROW_POS    uiMapArrowPos
#define UI_MAP_ARROW_COLORS uiMapArrowColors


// --- vehicle/retail_symbols.h ---
#define VEH_BAKED_GTE_MATH_ASM_NAME      "data+30036"
#define VEH_TRIG_APPROX_ASM_NAME         "data+15360"
#define VEH_LAST_FEEDBACK_FRAME_ASM_NAME "sdata_static+2252"
#define VEH_TUMBLE_INIT_PAGE                                                           0x80070000
#define VEH_TUMBLE_INIT_FROM_PAGE(page)                                                ((DriverFunc)((u32)(page) - 32092))
#define VEH_LOAD_CHARACTER_IDS_PAGE(page)                                              CTR_PSX_LOAD_SYMBOL_PAGE((page), RETAIL_CHARACTER_IDS_ASM_NAME)
#define VEH_ADD_CHARACTER_IDS_LOW(result, page) CTR_PSX_ADD_SYMBOL_LOW((result), (page), RETAIL_CHARACTER_IDS_ASM_NAME, GAME_CHARACTER_IDS)
#define VEH_META_PHYS                                                                  veh_metaPhys
#define VEH_BAKED_GTE_PHYS_ENTRY(index)                                                ((void *)(u32)veh_bakedGteMathWords[(index) * 2])
#define VEH_BAKED_GTE_NUM_ENTRIES(index)                                               ((int)veh_bakedGteMathWords[((index) * 2) + 1])
#define VEH_TRIG_APPROX(index)                                                         veh_trigApprox[(index)]
#define VEH_ADV_RNG                                                                    veh_advRng
#define VEH_KART_SPAWN_ORDER                                                           veh_kartSpawnOrder
#define VEH_ITEM_SET_RACE1                                                             veh_itemSetRace1
#define VEH_ITEM_SET_RACE2                                                             veh_itemSetRace2
#define VEH_ITEM_SET_RACE3                                                             veh_itemSetRace3
#define VEH_ITEM_SET_RACE4                                                             veh_itemSetRace4
#define VEH_ITEM_SET_BOSS_RACE                                                         veh_itemSetBossRace
#define VEH_ITEM_SET_BATTLE_DEFAULT                                                    veh_itemSetBattleDefault
#define VEH_MODEL_MASK_HINTS_3D                                                        veh_modelMaskHints3D
#define VEH_XA_MAX_SAMPLE_VALUE                                                        veh_XAMaxSampleValInArr
#define VEH_XA_STATE                                                                   veh_xaState
#define VEH_MASK_THREAD_ALIVE                                                          veh_maskThreadAlive
#define VEH_TALK_MASK_DEAD                                                             veh_talkMaskDead
#define VEH_TALK_MASK_HEAD                                                             veh_talkMaskHead
#define VEH_PLAYER_THREAD_NAME                                                         veh_playerThreadName
#define VEH_TURBO1_NAME                                                                veh_turbo1Name
#define VEH_TURBO2_NAME                                                                veh_turbo2Name
#define VEH_BOT_CRASH_NAV_ROT_ARG                                                      veh_botCrashNavRotArg
#define VEH_PHYS_CRASH_FORWARD                                                         veh_physCrashForward
#define VEH_PHYS_CRASH_MATRIX                                                          veh_physCrashMatrix
#define VEH_PICKUP_DOCTOR_NAME                                                         veh_pickupDoctorName
#define VEH_PICKUP_BOMB_NAME                                                           veh_pickupBombName
#define VEH_PICKUP_NITRO_NAME                                                          veh_pickupNitroName
#define VEH_PICKUP_TNT_NAME                                                            veh_pickupTntName
#define VEH_PICKUP_BEAKER_NAME                                                         veh_pickupBeakerName
#define VEH_PICKUP_SHIELD_NAME                                                         veh_pickupShieldName
#define VEH_PICKUP_SHIELD_DARK_NAME                                                    veh_pickupShieldDarkName
#define VEH_PICKUP_HIGHLIGHT_NAME                                                      veh_pickupHighlightName
#define VEH_PICKUP_SHOOT_NOW_DISPATCH(weaponId)                                        goto *veh_pickupShootNowJumpTable[(weaponId)]
#define VEH_CONVERT_VEC_TO_SPEED(driver, velocity)                                     veh_convertVecToSpeedThreeArgs((driver), (velocity), 0)
#define VEH_MAP_TO_RANGE_STAGED_FIFTH(value, inputMin, inputMax, outputMin, outputMax) veh_mapToRangeFourArgs((value), (inputMin), (inputMax), (outputMin))
#define VEH_EMITTER_JOG_CON2                                                           veh_emitterJogCon2
#define VEH_EMITTER_JOG_CON1_CURRENT_DRIVER(driver, value, duration) \
	do                                                               \
	{                                                                \
		register struct Driver *driverArg __asm__("$4");             \
		__asm__("" : "=r"(driverArg));                               \
		veh_emitterJogCon1(driverArg, (value), (duration));          \
	} while (0)
#define VEH_LOAD_META_PHYS_BASE(result, page)                                  \
	do                                                                         \
	{                                                                          \
		CTR_PSX_LOAD_SYMBOL_PAGE((page), "data+32876");                        \
		CTR_PSX_ADD_SYMBOL_LOW((result), (page), "data+32876", VEH_META_PHYS); \
	} while (0)
#define VEH_LOAD_GAME_TRACKER(result)                                                                \
	do                                                                                               \
	{                                                                                                \
		CTR_PSX_LOAD_SYMBOL_PAGE((result), RETAIL_GAME_TRACKER_ASM_NAME);                            \
		CTR_PSX_LOAD_WORD_FROM_PAGE((result), (result), RETAIL_GAME_TRACKER_ASM_NAME, GAME_TRACKER); \
	} while (0)

#include <common.h>

// NOTE(aalhendi): Bind SDK pointer storage, not MMIO pointees. Declare these
// before hwregs.h; GCC 2.8.1 keeps the first declaration's assembler name.
extern volatile u8 *psxCdReg0 asm("data+48448");
extern volatile u8 *psxCdReg1 asm("data+48452");
extern volatile u8 *psxCdReg2 asm("data+48456");
extern volatile u8 *psxCdReg3 asm("data+48460");
extern volatile u16 *psxSpuRegs asm("data+48468");

// NOTE(aalhendi): These declarations name existing resident storage. Native
// accesses the same fields through the canonical sData and Data aggregates.
extern struct GameTracker *ctr_gameTrackerPtr asm(RETAIL_GAME_TRACKER_ASM_NAME);
extern u32 *ctr_data_ptrColor[NUM_COLORS] asm("data+5072");
extern s32 ctr_trafficLightPreviousTimer asm("168($28)");
extern __typeof__(sdata_static.HudAndDebugFlags) ctr_sdata_HudAndDebugFlags asm("sdata_static+148");
extern u8 ctr_sdata_matrixToRotInitialAxis[8] asm("sdata_static+152");
extern u8 ctr_sdata_matrixToRotNextAxis[8] asm("sdata_static+160");
extern char *ctr_sdata_PausePtrsVRAM[6] asm("sdata_static+172");
extern s16 ctr_sdata_pause_state;
extern struct GhostRecording ctr_sdata_GhostRecording asm("sdata_static+11400");
extern struct GhostHeader *ctr_sdata_ptrGhostTapePlaying asm("sdata_static+2024");
extern b16 ctr_sdata_boolReplayHumanGhost asm("sdata_static+2540");
extern b16 ctr_sdata_boolGhostsDrawing asm("sdata_static+2004");
extern struct RectMenu *ctr_sdata_ptrDesiredMenu asm("sdata_static+2488");
extern u32 ctr_sdata_battleSetup_Color_UI_1 asm("sdata_static+1228");
extern u8 ctr_matrixTableBaked asm("1572($28)");
extern b8 ctr_loadQueueReady asm("308($28)");
extern s32 ctr_loadVramFinished asm("316($28)");
// NOTE(aalhendi): An unspecified extent keeps the FILE allocation label
// absolute rather than classifying its eight-byte storage as small data.
extern char ctr_loadFileLabel[] asm("sdata_static+320");
extern struct ScratchpadStruct ctr_collisionWork asm("sdata_static+2992");
extern LoadStage ctr_loadingStage asm("sdata_static+396");
extern s32 ctr_loadInProgress asm("312($28)");
extern void *ctr_languageFile asm("2284($28)");
// NOTE(aalhendi): +0 avoids classifying the full sData aggregate as a four-byte small-data object.
extern s32 ctr_languageBufferSize asm("sdata_static+0");
extern s32 ctr_languageStringCount asm("sdata_static+420");
extern char **ctr_languageStrings asm(RETAIL_LANGUAGE_STRINGS_ASM_NAME);
extern s16 ctr_positionSuffixIndices[8] asm("data+23196");
extern s16 ctr_battleScoreColors[4][4] asm("data+23212");
extern s16 ctr_data_font_charPixWidth[] asm("data+6592");
extern s16 ctr_data_font_charPixHeight[] asm("data+6600");
// NOTE(aalhendi): Unspecified string extents retain absolute resident addresses.
extern char ctr_retail_s_timeString_empty[] asm("rdata+5844");
extern char ctr_sdata_raceClockStr[] asm("sdata_static+1432");
// NOTE(aalhendi): Link aliases preserve these four-byte fields' GP-relative
// addressing and named storage, distinct from outgoing stack arguments.
extern s32 ctr_sdata_relicTime_1min;
extern s32 ctr_sdata_relicTime_10sec;
extern s32 ctr_sdata_relicTime_1sec;
extern s32 ctr_sdata_relicTime_10ms;
extern s32 ctr_sdata_relicTime_1ms;
extern s32 ctr_sdata_menuReadyToPass;
extern s32 ctr_sdata_ptrPushBufferUI;
extern s32 ctr_sdata_ptrFruitDisp;
extern struct Instance *ctr_sdata_ptrRelic;
extern struct Instance *ctr_sdata_ptrHudCrystal;
extern struct Instance *ctr_sdata_ptrMenuCrystal;
extern struct Instance *ctr_sdata_ptrHudT;
extern struct Instance *ctr_sdata_ptrHudR;
extern struct Instance *ctr_sdata_ptrHudC;
extern struct Instance *ctr_sdata_ptrToken;
extern struct Instance *ctr_sdata_ptrTimebox1;
extern s32 ctr_sdata_wumpaShineTheta;
extern s32 ctr_sdata_wumpaShineResult;
extern u8 ctr_sdata_wumpaShineColor1[3][4];
extern u8 ctr_sdata_wumpaShineColor2[3][4];
extern char ctr_sdata_s_Ln[] asm("sdata_static+1440");
extern char ctr_sdata_s_int[] asm("sdata_static+1444");
extern char ctr_sdata_s_intDividing[] asm("sdata_static+1448");
extern char ctr_sdata_s_printDividing[] asm("sdata_static+1456");
extern char ctr_sdata_s_longInt[] asm("sdata_static+1460");
// NOTE(aalhendi): Keep the four-byte quantity buffer absolute under G8.
extern char ctr_sdata_s_spacebar[] asm("sdata_static+1464");
extern __typeof__(sdata_static.TurboDisplayPos_Only1P) ctr_sdata_TurboDisplayPos_Only1P asm("sdata_static+828");
extern char ctr_sdata_s_subtractLongInt[] asm("sdata_static+1476");
extern char ctr_sdata_s_additionLongInt[] asm("sdata_static+1484");
extern char ctr_sdata_s_subtractInt[] asm("sdata_static+1492");
extern char ctr_sdata_s_999[] asm("sdata_static+1496");
extern char ctr_sdata_s_intSpace[] asm("sdata_static+1504");
extern char ctr_sdata_s_str[] asm("sdata_static+1508");
extern struct MetaDataCHAR ctr_characterMetadata[16] asm(RETAIL_CHARACTER_METADATA_ASM_NAME);
extern s16 ctr_characterIDs[8] asm(RETAIL_CHARACTER_IDS_ASM_NAME);
// NOTE(aalhendi): The owned HUD-layout pointer table is indexed by player count minus one.
extern struct UiElement2D *ctr_hudLayouts[4] asm("data+22716");
extern __typeof__(data.trackerAnim1) ctr_data_trackerAnim1 asm("data+22732");
extern __typeof__(data.trackerAnim2) ctr_data_trackerAnim2 asm("data+22764");
extern __typeof__(data.trackerTimer) ctr_data_trackerTimer asm("data+22856");
extern __typeof__(data.trackerDist) ctr_data_trackerDist asm("data+22864");
extern __typeof__(data.trackerType) ctr_data_trackerType asm("data+22872");
extern struct AdventureCup ctr_data_AdvCups[5] asm("data+14196");
extern s16 ctr_data_rankIconsCurr[8] asm("data+22824");
extern __typeof__(data.rankIconsDesired) ctr_data_rankIconsDesired asm("data+22808");
extern s16 ctr_data_rankIconsTransitionTimer[8] asm("data+22840");
extern s16 ctr_data_EndOfRace_Camera_Size[] asm("data+1552");
extern s32 ctr_data_RelicTime[54] asm("data+22944");
extern Point ctr_data_speedometerBG_vertData[2][14] asm("data+23244");
extern u16 ctr_sdata_finalLapTextTimer[4] asm("sdata_static+820");
extern s16 ctr_sdata_numPlayersFinishedRace asm("sdata_static+830");
extern char ctr_sdata_kartSpawnOrderArray[8] asm("sdata_static+1840");
extern char ctr_retail_s_crystal1[12] asm("rdata+5808");
extern char ctr_retail_s_fruitdisp[12] asm("rdata+5820");
extern char ctr_retail_s_timebox1[12] asm("rdata+5832");
extern char ctr_sdata_s_token[] asm("sdata_static+1364");
extern char ctr_sdata_s_relic1[] asm("sdata_static+1372");
extern char ctr_sdata_s_key1[] asm("sdata_static+1380");
extern char ctr_sdata_s_trophy1[] asm("sdata_static+1388");
extern char ctr_sdata_s_big1[] asm("sdata_static+1396");
extern char ctr_sdata_s_hudc[] asm("sdata_static+1404");
extern char ctr_sdata_s_hudt[] asm("sdata_static+1412");
extern char ctr_sdata_s_hudr[] asm("sdata_static+1420");
extern struct PushBuffer ctr_sdata_pushBuffer_DecalMP asm("sdata_static+56748");
extern s32 ctr_lapMinuteUnits[14] asm("sdata_static+56468");
extern s32 ctr_lapCentisecondTens[14] asm("sdata_static+56524");
extern s32 ctr_lapCentisecondUnits[14] asm("sdata_static+56580");
extern s32 ctr_lapSecondTens[14] asm("sdata_static+56636");
extern s32 ctr_lapSecondUnits[14] asm("sdata_static+56692");
// NOTE(aalhendi): These adjacent presets have independent absolute addresses.
// Unspecified extents keep each eight-byte row out of the small-data class.
extern RECT ctr_wumpaHudViewport2P[] asm("sdata_static+1512");
extern RECT ctr_wumpaHudViewport3P4P[] asm("sdata_static+1520");
extern s32 ctr_battleCameraHeights[5] asm("data+1588");
extern s32 ctr_spin360DriverHeights[5] asm("data+1608");
// NOTE(aalhendi): An unspecified extent preserves retail absolute addressing;
// the eight-byte camera name would otherwise be classified as small data.
extern const char ctr_cameraThreadName[] asm("sdata_static+32");
extern u8 ctr_2pAiSets[LOAD_2P_AI_SET_COUNT][LOAD_2P_AI_SET_RACER_COUNT] asm(RETAIL_2P_AI_SETS_ASM_NAME);
extern void *ctr_overlayCallbacks[4] asm(RETAIL_OVERLAY_CALLBACKS_ASM_NAME);
extern u8 ctr_levelBigLodIndex[8] asm("sdata_static+328");
extern struct MetaDataLEV ctr_levelMetadata[0x41] asm(RETAIL_LEVEL_METADATA_ASM_NAME);
extern u8 ctr_primMemSizes1P[28] asm("data+15276");
extern u8 ctr_primMemSizes2P[28] asm("data+15304");
extern u8 ctr_primMemSizes4P[28] asm("data+15332");
extern void *ctr_clipBuffers[4] asm("data+14472");
// NOTE(aalhendi): Scalar views of the existing RGB array avoid array-base
// aliasing reloads in MainInit's three independent retail debug stores.
extern s32 ctr_levelClearRed asm("sdata_static+136");
extern s32 ctr_levelClearGreen asm("sdata_static+140");
extern s32 ctr_levelClearBlue asm("sdata_static+144");
// NOTE(aalhendi): Unspecified label extents retain absolute addressing under G8.
extern char ctr_retail_s_ThreadPool[] asm("rdata+5016");
extern char ctr_retail_s_InstancePool[] asm("rdata+5028");
extern char ctr_retail_s_SmallStackPool[] asm("rdata+5044");
extern char ctr_retail_s_MediumStackPool[] asm("rdata+5060");
extern char ctr_retail_s_LargeStackPool[] asm("rdata+5076");
extern char ctr_retail_s_ParticlePool[] asm("rdata+5092");
extern char ctr_retail_s_OscillatorPool[] asm("rdata+5108");
extern char ctr_retail_s_RainPool[] asm("rdata+5124");
extern char ctr_retail_s_RENDER_BUCKET_INSTANCE[] asm("rdata+5136");
extern char ctr_retail_s_Clip_Buffer[] asm("rdata+5160");
extern char ctr_retail_s_TRACKING[] asm("rdata+5172");
extern char ctr_retail_s_FOLLOWER[] asm("rdata+5184");
extern char ctr_retail_s_STARTTEXT[] asm("rdata+5196");
extern char ctr_retail_s_VlcTable[] asm("rdata+5228");
extern char ctr_sdata_s_ot0[] asm("sdata_static+912");
extern char ctr_sdata_s_ot1[] asm("sdata_static+920");
extern char ctr_sdata_s_PLAYER[] asm("sdata_static+928");
extern char ctr_sdata_s_PLYR[] asm("sdata_static+936");
extern char ctr_sdata_s_ROBOT[] asm("sdata_static+944");
extern char ctr_sdata_s_RBOT[] asm("sdata_static+952");
extern char ctr_sdata_s_STATIC[] asm("sdata_static+960");
extern char ctr_sdata_s_STAT[] asm("sdata_static+968");
extern char ctr_sdata_s_MINE[] asm("sdata_static+976");
extern char ctr_sdata_s_WARPPAD[] asm("sdata_static+984");
extern char ctr_sdata_s_WRPD[] asm("sdata_static+992");
extern char ctr_sdata_s_TRKG[] asm("sdata_static+1000");
extern char ctr_sdata_s_BURST[] asm("sdata_static+1008");
extern char ctr_sdata_s_BRST[] asm("sdata_static+1016");
extern char ctr_sdata_s_BLOWUP[] asm("sdata_static+1024");
extern char ctr_sdata_s_BLWP[] asm("sdata_static+1032");
extern char ctr_sdata_s_TURBO_again[] asm("sdata_static+1040");
extern char ctr_sdata_s_TRBO[] asm("sdata_static+1048");
extern char ctr_sdata_s_SPIDER[] asm("sdata_static+1056");
extern char ctr_sdata_s_SPDR[] asm("sdata_static+1064");
extern char ctr_sdata_s_FLWR[] asm("sdata_static+1072");
extern char ctr_sdata_s_STXT[] asm("sdata_static+1080");
extern char ctr_sdata_s_OTHER[] asm("sdata_static+1088");
extern char ctr_sdata_s_OTHR[] asm("sdata_static+1096");
extern char ctr_sdata_s_AKUAKU[] asm("sdata_static+1104");
extern char ctr_sdata_s_AKUU[] asm("sdata_static+1112");
extern char ctr_sdata_s_CAMERA[] asm("sdata_static+1120");
extern char ctr_sdata_s_CAMR[] asm("sdata_static+1128");
extern char ctr_sdata_s_HUD[] asm("sdata_static+1136");
extern char ctr_sdata_s_THUD[] asm("sdata_static+1140");
extern char ctr_sdata_s_PAUSE[] asm("sdata_static+1148");
extern char ctr_sdata_s_PAUS[] asm("sdata_static+1156");
extern char ctr_levelPrefixNdi[4] asm("sdata_static+340");
extern char ctr_levelPrefixEnding[8] asm("sdata_static+344");
extern char ctr_levelPrefixIntro[8] asm("sdata_static+352");
extern char ctr_levelPrefixScreen[8] asm("sdata_static+360");
extern char ctr_levelPrefixGarage[8] asm(RETAIL_LOAD_PREFIX_GARAGE_ASM_NAME);
extern char ctr_levelPrefixHub[4] asm("sdata_static+376");
extern char ctr_levelPrefixCredit[8] asm("sdata_static+380");
extern char ctr_retail_s_circle[] asm("rdata+4572");
extern char ctr_retail_s_HUB_ALLOC[] asm("rdata+4540");
extern char ctr_retail_s_Patch_Table_Memory[] asm(RETAIL_LOAD_PATCH_MEMORY_ASM_NAME);
extern char ctr_retail_s_clod[] asm("rdata+4588");
extern char ctr_retail_s_dustpuff[] asm("rdata+4604");
extern char ctr_retail_s_smokering[] asm("rdata+4620");
extern char ctr_retail_s_sparkle[] asm("rdata+4636");
extern char ctr_retail_s_lightredoff[] asm("rdata+4652");
extern char ctr_retail_s_lightredon[] asm("rdata+4680");
extern char ctr_retail_s_lightgreenoff[] asm("rdata+4708");
extern char ctr_retail_s_lightgreenon[] asm("rdata+4740");
extern s16 ctr_mainMenuState asm("sdata_static+2576");
extern XAState ctr_xaState asm("sdata_static+1948");
extern struct MetaDataBOSS *ctr_bossWeaponMetaPtr[5] asm(RETAIL_BOSS_WEAPON_META_ASM_NAME);

extern s32 ctr_framesSinceRaceEnded asm("sdata_static+1472");
extern s32 ctr_menuReady asm("sdata_static+1360");
extern s32 ctr_anyPlayerTap asm("sdata_static+2532");
extern struct AdvProgress ctr_advProgress asm("sdata_static+11320");
extern struct RngDeadCoedState ctr_advRng asm("sdata_static+1788");
extern struct GameSave ctr_gameSave asm(RETAIL_GAME_SAVE_ASM_NAME);
extern struct GamepadSystem *ctr_gamepads asm("sdata_static+836");
extern Color ctr_menuHighlight asm("sdata_static+2528");
extern struct Instance *ctr_token asm("sdata_static+2660");
extern u32 ctr_addConfig0 asm(RETAIL_ADD_CONFIG_0_ASM_NAME);
extern u32 ctr_removeConfig0 asm("sdata_static+408");
extern u32 ctr_addConfig8 asm("sdata_static+412");
extern u32 ctr_removeConfig8 asm("sdata_static+416");
extern u32 ctr_doorAccessFlags asm("sdata_static+1980");
extern DriverModelExtraSlot ctr_driverModelExtras[LOAD_DRIVER_MODEL_EXTRA_COUNT] asm("data+12400");
extern struct Model **ctr_playerObjectList asm("sdata_static+2308");
extern struct SongSeq ctr_songSequences[NUM_SFX_CHANNELS] asm("sdata_static+13152");
extern struct Song ctr_songPool[2] asm("sdata_static+36376");
extern u16 ctr_noteFrequency[0x6c] asm("data+9484");
extern u16 ctr_distortConstMusic[0x40] asm("data+9700");
extern u32 ctr_channelUpdateFlags[NUM_SFX_CHANNELS] asm("sdata_static+11520");
extern struct ChannelAttr ctr_channelAttrNew[NUM_SFX_CHANNELS] asm("sdata_static+11616");
extern u8 ctr_volumeLR[0x100] asm("data+9228");
extern u8 ctr_wrongWayDirection asm("sdata_static+2672");
extern s32 ctr_framesDrivingSameDirection asm("sdata_static+2680");
extern s32 ctr_distortConstOtherFX[0x100] asm("data+8204");
extern SpuReverbAttr ctr_howlReverbParams[5] asm("data+7080");
extern struct LinkedList ctr_channelTaken asm("sdata_static+13824");
extern struct LinkedList ctr_channelFree asm("sdata_static+13836");
extern CdlFILE ctr_howlCdFile asm("sdata_static+36624");
extern u8 ctr_audioEnabled asm("sdata_static+240");
extern u16 *ctr_howlBankOffsets asm("sdata_static+2168");
extern struct HowlHeader *ctr_howlHeader asm("sdata_static+2132");
extern struct CseqHeader *ctr_cseqHeader asm("sdata_static+2116");
extern struct SpuAddrEntry *ctr_howlSpuAddrs asm("sdata_static+2160");
extern struct GarageFX ctr_garageSoundPool[8] asm("sdata_static+37752");
extern struct MemcardState ctr_memcardState asm(RETAIL_MEMCARD_STATE_ASM_NAME);
extern char ctr_memcardDirHeader[8] asm("sdata_static+1192");
// NOTE(aalhendi): Link these as plain small-data symbols so GCC emits the
// retail GP-relative event-handle loads before the stack frame is opened.
extern int ctr_memcardSwIOE;
extern int ctr_memcardHwIOE;
extern int ctr_memcardIconCrash[0x40] asm("data+19456");
extern int ctr_memcardIconGhost[0x40] asm("data+19712");
extern struct Bank ctr_audioBanks[8] asm("sdata_static+11456");
// NOTE(aalhendi): The lifecycle namespace resolves this byte and _gp together for GP-relative loads.
extern u8 ctr_audioBankCount;
extern char ctr_howlLoadSampleBlockName[] asm("rdata+4300");


// Consolidated resident extern declarations.
// --- bank-assign-spu-addrs/retail_symbols.h ---
extern u8 ctr_bankLoadStageInitial;

// --- bots-init-difficulty/retail_symbols.h ---
extern struct NavHeader *ctr_botsNavHeaders[3] asm("sdata_static+2944");
extern struct NavFrame *ctr_botsNavFrames[3] asm("sdata_static+2932");
extern struct NavHeader ctr_botsNavFallback asm("sdata_static+2836");
extern u16 ctr_botsNavCount asm("1832($28)");
extern u16 ctr_botsLastPath asm("1796($28)");

extern struct AdvProgress ctr_botsAdvProgress asm("sdata_static+11320");
extern char ctr_botsKartOrder[8] asm("sdata_static+1840");
extern char ctr_botsDriverPaths[8] asm("sdata_static+12");
extern u8 ctr_botsAccelOrder[8] asm("sdata_static+1812");
extern struct LinkedList ctr_botsNavList[3] asm("sdata_static+2956");
extern struct RngDeadCoedState ctr_botsAdvRng asm("sdata_static+1788");

extern const char ctr_botsRobotName[] asm("0x8001000c");

// --- decal-font/retail_symbols.h ---
extern s16 fontIconGroup[FONT_NUM];
extern s16 fontCharWidth[FONT_NUM];
extern s16 fontCharHeight[FONT_NUM];
extern s16 fontPunctWidth[FONT_NUM];
extern u8 fontCharacterIcons[0xE0];
extern s16 fontButtonScale[FONT_NUM];
extern s16 fontButtonWidth[FONT_NUM];
extern s16 fontButtonHeight[FONT_NUM];
extern u8 fontIndentIcons[FONT_NUM * 2];
extern s16 fontIndentDimensions[FONT_NUM * 2];
extern u32 *fontColors[NUM_COLORS];

// NOTE(aalhendi): Retail copies byte-aligned colors into the outgoing arguments.
// This call site also keeps full-word blending and scale arguments.
extern void fontDrawPolyGT4(struct Icon *icon, s32 x, s32 y, struct PrimMem *prim, u32 *ot, Color color0, Color color1, Color color2, Color color3,
                            s32 transparency, s32 scale) asm("DecalHUD_DrawPolyGT4");

// --- gamepad/retail_symbols.h ---
extern u8 gamepadActAlign[8] asm("sdata_static+204");
extern struct GamepadButtonMap gamepadButtonMap[20] asm("data+6920");
extern struct RacingWheelData gamepadWheelData[4] asm("data+14428");

// --- ghost/retail_symbols.h ---
extern struct GhostRecording ghostRecording asm("sdata_static+11400");
extern struct GhostHeader *ghostPlaying;
extern b16 ghostCanSave;
extern b16 ghostTooBig;
extern s16 ghostOverflowTimer;
extern b16 ghostDrawing;
extern struct GhostTape *ghostTapes[2] asm("sdata_static+2016");
extern b16 ghostReplayHuman asm("sdata_static+2540");
extern char ghostName[8] asm("sdata_static+212");
extern char ghostNameStaff[] asm("sdata_static+220");
extern char ghostNameHuman[] asm("sdata_static+228");

// --- howl-audio-state/retail_symbols.h ---
extern AudioState ctr_audioState;
extern struct SongSet ctr_audioAdvHubSongSet asm("sdata_static+252");
extern char ctr_reverbBoss[] asm("sdata_static+260");
extern char ctr_reverbLevel[] asm("data+12148");
extern struct SoundFadeInput ctr_soundFade0 asm("sdata_static+37720");
extern struct SoundFadeInput ctr_soundFade1 asm("sdata_static+37736");
extern s32 ctr_audioDefault0;
extern s32 ctr_audioDefault1;
extern s32 ctr_audioDefault2;
extern s32 ctr_audioDefault3;
extern s32 ctr_audioDefault4;
extern s32 ctr_audioDefault5;
extern s32 ctr_audioDefault6;
extern u8 ctr_audioDefault7;
extern s32 ctr_audioDefault8;
extern s32 ctr_audioXACategory asm("sdata_static+1912");
extern s32 ctr_audioXAPauseFrame asm("sdata_static+1920");
extern s32 ctr_audioXAOffset asm("sdata_static+1932");
extern s16 ctr_audioNTropyXA[] asm("data+12136");
extern s16 ctr_audioNTropyVoiceCount;

// --- howl-channel/retail_symbols.h ---
extern s32 ctr_channelCriticalInitial;
extern u8 ctr_channelAudioInitial;
extern struct ChannelAttr ctr_channelAttrCur[NUM_SFX_CHANNELS] asm("sdata_static+12000");
extern void (*ctr_channelOpcodeFuncs[11])(struct SongSeq *) asm("data+9828");
extern s32 ctr_channelOpcodeOffsets[11] asm("data+9872");

// --- howl-cseq-opcode/retail_symbols.h ---
// NOTE(aalhendi): A plain small-data byte preserves the entry load before the stack frame.
extern u8 ctr_cseqMusicVolumeInitial;

// --- howl-engine/retail_symbols.h ---
extern struct EngineFX *ctr_engineFxMetadata asm("sdata_static+2148");
extern u8 ctr_engineVolumeFx asm("sdata_static+2112");
extern s32 ctr_engineDistortions[] asm("data+7180");
// Retail loads these three defaults regions through separate bases.
extern s32 ctr_engineAudioDefaults[9] asm("sdata_static+2220");
extern s32 ctr_engineDistanceDefaults[2] asm("sdata_static+2228");
extern s32 ctr_enginePanDefaults[2] asm("sdata_static+2236");

// --- howl-garage/retail_symbols.h ---
// NOTE(aalhendi): Symbolic reads retain separate absolute address materialization.
extern u8 ctr_garageSoundIDs[8] asm("sdata_static+276");
extern u32 ctr_garageRngRead asm("sdata_static+236");

// --- howl-level-audio/retail_symbols.h ---
extern struct SoundFadeInput ctr_levelAudioFades[2] asm("sdata_static+37720");
extern u32 ctr_levelAudioRng asm("sdata_static+236");
extern u8 ctr_levelAudioAmbientSounds[0x84] asm("data+12268");
extern s32 ctr_levelAudioInvalidSpawn asm("2244($28)");

// --- howl-load/retail_symbols.h ---
extern u8 ctr_howlLoadAudioEnabledInitial;
extern u8 ctr_howlLoadStageInitial;
extern char ctr_howlLoadSongBuffer[0x800];

// --- howl-settings/retail_symbols.h ---
extern u8 howlEnabled;
extern u8 howlStereo;
extern u8 howlVolumeFX;
extern u8 howlVolumeMusic;
extern u8 howlVolumeVoice;
extern struct LinkedList howlChannels;
extern u32 howlChannelUpdates[NUM_SFX_CHANNELS];
extern struct ChannelAttr howlChannelAttrs[NUM_SFX_CHANNELS];
extern struct SongSeq howlSongSequences[NUM_SFX_CHANNELS];
extern struct Song howlSongs[2];
extern s32 howlSliderPlaying;
extern s32 howlSliderRow;
extern u32 howlSliderSound;

// --- howl-voiceline/retail_symbols.h ---
extern struct ChannelStats ctr_voiceStats[NUM_SFX_CHANNELS] asm("sdata_static+36648");
extern struct ChannelAttr ctr_voiceAttrCur[NUM_SFX_CHANNELS] asm("sdata_static+12000");
extern s32 ctr_voicePlayed[16] asm("sdata_static+37592");
extern s32 ctr_voiceTimes[16] asm("sdata_static+37656");
extern struct LinkedList ctr_voiceFree asm("sdata_static+37432");
extern struct LinkedList ctr_voiceTaken asm("sdata_static+37448");
extern struct VoicelineItem ctr_voicePool[8] asm("sdata_static+37464");
extern u8 ctr_voiceEnabled;
extern s32 ctr_voiceBackup[4] asm("sdata_static+37416");
extern u32 ctr_voiceRng asm("sdata_static+236");
extern u8 ctr_voiceTypes[24] asm("data+12092");
extern s32 ctr_voiceSets[16] asm("data+12028");

// --- load-howl/retail_symbols.h ---
// NOTE(aalhendi): The named initial read aliases the canonical signed chain state.
extern s32 ctr_loadHowlChainStateInitial;

// --- main-entry/retail_symbols.h ---
// NOTE(aalhendi): Retail main imports these resident GP-relative small-data
// slots directly rather than retaining the full sData base in a register.
extern s32 ctr_main_gameState;
extern LoadStage ctr_main_loadStage;
extern s16 ctr_main_levIdToLoad;
extern u32 ctr_main_addBits0;
extern u32 ctr_main_remBits0;
extern u32 ctr_main_addBits8;
extern u32 ctr_main_remBits8;
extern struct GameTracker *ctr_main_gGT;
extern struct GamepadSystem *ctr_main_gGS;
extern void *ctr_main_drawSyncPtr;
extern s32 ctr_main_vlcLoaded;
extern struct BigHeader *ctr_main_bigfile1;
extern char **ctr_main_lngStrings;
extern s16 ctr_main_boolDraw3DAdvMask;
extern s32 ctr_main_boolSoundPaused;

// NOTE(aalhendi): These resident accesses use absolute pages in retail.
// The level-name word view stays an incomplete array of a struct member so
// GCC emits an absolute load without hoisting it across levelID's store.
struct CtrMainLevelNameWord
{
	u32 word;
};

extern struct CtrMainLevelNameWord ctr_main_s_ndi[] asm("sdata_static+512");
extern s16 ctr_main_pause_state asm("sdata_static+202");
extern XAState ctr_main_xa_state asm("sdata_static+1948");
extern u16 ctr_main_frame_counter asm("sdata_static+2564");
extern s16 ctr_main_menu_state asm("sdata_static+2576");

// --- main-load-vlc/retail_symbols.h ---
// NOTE(aalhendi): This unit loads the canonical BIGFILE pointer directly from
// its resident address instead of retaining the entire sData base in a register.
extern struct BigHeader *ctr_mainLoadVlcBigfile asm("sdata_static+304");

// --- memcard-checksum-load/retail_symbols.h ---
// NOTE(aalhendi): Typed aliases name canonical resident storage and define no data.
extern __typeof__(sdata->crc16_checkpoint_byteIndex) ctr_checksumLoadIndex asm("2372($28)");
extern __typeof__(sdata->memcardStatusFlags) ctr_checksumLoadFlags asm("2400($28)");
extern __typeof__(sdata->crc16_checkpoint_status) ctr_checksumLoadCrc asm("2404($28)");

// --- memcard-fileio/retail_symbols.h ---
// NOTE(aalhendi): Typed aliases name canonical resident storage and define no data.
extern __typeof__(sdata->memcard_stage) ctr_fileioStage asm("1176($28)");
extern __typeof__(sdata->memcard_ptrStart) ctr_fileioBuffer asm("1180($28)");
extern __typeof__(sdata->memcard_fd) ctr_fileioFd asm("1184($28)");
extern __typeof__(sdata->memcard_remainingAttempts) ctr_fileioRetries asm("1188($28)");
extern __typeof__(sdata->memcardFileSize) ctr_fileioSize asm("2364($28)");
extern __typeof__(sdata->memcardSlot) ctr_fileioSlot asm("2380($28)");
extern __typeof__(sdata->s_memcardFileCurr) ctr_fileioPath asm("sdata_static+49464");

// --- memcard-transfer/retail_symbols.h ---
// NOTE(aalhendi): Typed aliases name canonical resident storage and define no data.
extern __typeof__(sdata->memcard_stage) ctr_transferStage asm("1176($28)");
extern __typeof__(sdata->memcard_fd) ctr_transferFd asm("1184($28)");
extern __typeof__(sdata->memcardStatusFlags) ctr_transferStatus asm("2400($28)");
extern __typeof__(sdata->memcardIconSize) ctr_transferIconSize asm("2412($28)");
extern __typeof__(sdata->s_memcardFileCurr) ctr_transferPath asm("sdata_static+49464");
extern __typeof__(data.memcardIcon_PsyqHand) ctr_transferIconHand asm("data+19968");

// --- mempack/retail_symbols.h ---
// NOTE(aalhendi): Retail addresses the pool array absolutely and the active pointer
// as an individual small-data global. The latter also preserves GCC's alias analysis.
extern struct Mempack mempackPools[4] asm("sdata_static+49528");
extern struct Mempack *mempackActive;

// --- music/retail_symbols.h ---
extern s32 ctr_musicPlayingInitial;
extern u8 ctr_musicLoadStageInitial;
extern u8 ctr_levelFxBanks[0x20] asm("data+12204");
extern u8 ctr_levelSongBanks[0x20] asm("data+12236");
extern u8 ctr_bossFxBanks[8] asm("sdata_static+268");

// --- other-fx/retail_symbols.h ---
extern struct OtherFX *ctr_otherFxMetadata asm("sdata_static+2156");
extern u8 ctr_otherFxVolume asm("sdata_static+2112");
extern u8 ctr_otherFxVoiceVolume asm("sdata_static+2128");

// --- psx-spu-setters/retail_symbols.h ---
// NOTE(aalhendi): SDK setters and CD initialization own distinct stored register pointers.
extern volatile u16 *psxSpuSdkRegs asm("data+47636");

// --- raceconfig/retail_symbols.h ---
extern b16 raceConfigOptionsLoaded;

// --- raceflag/retail_symbols.h ---
extern s32 raceFlagLoadingStage asm("sdata_static+396");
extern b16 raceFlagCanDraw;
extern MATRIX raceFlagMatrix asm("data+20768");
extern s32 raceFlagWave[5] asm("data+20800");
extern struct TrigTable raceFlagTrig[0x400] asm("data+15360");

// --- rectmenu/retail_symbols.h ---
extern char rectMenuTimeBuffer[32] asm("sdata_static+49912");
extern u32 rectMenuPlayerTap[4] asm("sdata_static+55844");
extern s32 rectMenuPlayerHold[4] asm("sdata_static+55800");
extern s16 rectMenuFontHeight[FONT_NUM] asm("data+6600");
extern s16 rectMenuQuipParams[8] asm("data+20820");
extern s16 rectMenuQuipY[4] asm("data+20828");
extern u32 rectMenuBorderNormal asm("sdata_static+1228");
extern u32 rectMenuBorderAlt asm("sdata_static+1232");
extern Color rectMenuBoxColor0 asm("sdata_static+1268");
extern Color rectMenuBoxColor1 asm("sdata_static+1272");
extern Color rectMenuBoxColor2 asm("sdata_static+1276");
extern struct RngDeadCoedState rectMenuAdvRng asm("sdata_static+1788");
extern Color rectMenuHighlightGreen asm("sdata_static+2524");

// NOTE(aalhendi): The resident callers use these small symbols through $gp;
// their addresses are supplied by the matching target, without new storage.
extern s16 rectMenuFramesRemaining;
extern s32 rectMenuAnyTap;
extern s32 rectMenuAnyHold;
extern struct RectMenu *rectMenuActiveSub;

// NOTE(aalhendi): This wrapper zero-extends the byte transparency and sign-extends
// the short scale into caller-wide arguments; DecalHUD consumes their low bits.
extern void rectMenuDrawGT4(struct Icon *icon, s32 posX, s32 posY, struct PrimMem *primMem, u32 *ot, Color color0, Color color1, Color color2, Color color3,
                            s32 transparency, s32 scale) asm("DecalHUD_DrawPolyGT4");

// --- refresh-card-unknown3/retail_symbols.h ---
// NOTE(aalhendi): Individual resident symbols preserve GCC 2.8.1 GP scheduling.
// These aliases use the shared storage widths; they define no new storage.
extern s16 ctr_refreshCardScreenText asm("1294($28)");

extern s16 ctr_refreshCardStart asm("1292($28)");
extern b16 ctr_refreshCardError asm("2584($28)");
extern b16 ctr_refreshCardDataOutdated asm("2520($28)");
extern s16 ctr_refreshCardAction asm("2572($28)");
extern b16 ctr_refreshCardUnk8008d928 asm("2492($28)");
extern b16 ctr_refreshCardHumanGhost asm("2540($28)");
extern b16 ctr_refreshCardUnk8008d964 asm("2552($28)");
extern b16 ctr_refreshCardUnk8008d95c asm("2544($28)");
extern b16 ctr_refreshCardProfilesChecked asm("2556($28)");
extern u8 ctr_refreshCardSlotsIcon[0x38] asm("data+20568");
extern char ctr_refreshCardFinalName[0x20] asm("sdata_static+49944");

// --- select-profile-all/retail_symbols.h ---
// NOTE(aalhendi): These typed aliases name canonical storage and define no data.
extern void *ctr_selectProfileMemcardBuffer asm("1288($28)");
extern char ctr_selectProfileMessageRectBytes[] asm("sdata_static+1336");
extern struct GhostHeader *ctr_selectProfileGhostTape asm("sdata_static+2024");
extern s32 ctr_selectProfileFreeBytes asm("sdata_static+2368");
extern b16 ctr_selectProfileSaveCup asm("2476($28)");
extern b16 ctr_selectProfileUnk8008d928 asm("2492($28)");
extern b16 ctr_selectProfileDataOutdated asm("2520($28)");
extern b16 ctr_selectProfileUnk8008d95c asm("2544($28)");
extern b16 ctr_selectProfileUnk8008d964 asm("2552($28)");
extern s16 ctr_selectProfileAdvIndex asm("2560($28)");
extern s32 ctr_selectProfileFrameCounter asm("2564($28)");
extern b16 ctr_selectProfileErrorFlag asm("2584($28)");
extern s16 ctr_selectProfileFontHeight[4] asm("data+6600");
extern s32 ctr_selectProfileMessageScreens[10] asm("data+20836");
extern s16 ctr_selectProfileGhostText[4] asm("data+21364");
extern s16 ctr_selectProfileAdvText[6] asm("data+21480");
extern struct RectMenu ctr_selectProfileMenuSubmitName asm("data+21100");
extern struct RectMenu ctr_selectProfileMenuQueueLoadHub asm("data+21144");
extern struct RectMenu ctr_selectProfileMenuOverwriteGhost asm("data+21436");
extern struct RectMenu ctr_selectProfileMenuSaveGame asm("data+20680");

// --- select-profile-support/retail_symbols.h ---
// NOTE(aalhendi): These aliases name existing resident storage. Incomplete
// format-string bounds keep their addresses out of GCC's small-data class.
extern char ctr_selectProfilePaddedFormat[] asm("sdata_static+1304");
extern char ctr_selectProfileIntegerFormat[] asm("sdata_static+1312");
extern s16 ctr_selectProfileSpinRate[4] asm("sdata_static+1296");
extern __typeof__(data.MetaDataLoadSave) ctr_selectProfileLoadSaveMeta asm("data+21188");

extern struct RectMenu ctr_selectProfileMenuGreenLoadSave asm("data+20924");
// NOTE(aalhendi): Incomplete bounds expose address high/low scheduling to GCC;
// canonical storage remains char[16] for the name and s16[4] for the spin offsets.
extern char ctr_selectProfileInstanceName[] asm("rdata+5696");
extern s32 ctr_selectProfileLoadSaveObject asm("2440($28)");
extern struct SelectProfileLoadSaveIcon ctr_selectProfileLoadSaveIcons[12] asm("sdata_static+55860");
extern s16 ctr_selectProfileSpinOffset[] asm("data+21356");
extern struct RectMenu *ctr_selectProfileDesiredMenu asm("2488($28)");
extern s32 ctr_selectProfileRedColor asm("sdata_static+1328");
extern s32 ctr_selectProfileGhostColor asm("sdata_static+1332");
extern Color ctr_selectProfileHighlightNormal asm("sdata_static+2528");
extern Color ctr_selectProfileHighlightGreen asm("sdata_static+2524");
extern s32 ctr_selectProfileGreyColor asm("sdata_static+1316");
extern s32 ctr_selectProfileGreenColor asm("sdata_static+1320");
extern s32 ctr_selectProfilePercentText asm("sdata_static+1324");

// NOTE(aalhendi): Typed names for existing storage; these aliases define no storage.
extern struct RectMenu ctr_selectProfileMenuAdventure asm("data+20968");
extern struct RectMenu ctr_selectProfileMenuGhost asm("data+21012");
extern struct RectMenu ctr_selectProfileMenuWarning asm("data+21056");
extern struct RectMenu ctr_selectProfileMenuOverwrite asm("data+21392");
extern s16 ctr_selectProfileMode asm("2444($28)");
extern s16 ctr_selectProfileActionActive asm("2446($28)");
extern s16 ctr_selectProfileExitToPrevious asm("2448($28)");
extern s16 ctr_selectProfileActionDone asm("2450($28)");
extern s16 ctr_selectProfileOverwritePrompt asm("2452($28)");
extern s16 ctr_selectProfileTimeoutPrompt asm("2454($28)");
extern s16 ctr_selectProfileTimerSaveComplete asm("2456($28)");
extern s16 ctr_selectProfileAction asm("2572($28)");
extern s16 ctr_selectProfileScreenText asm("1294($28)");
// NOTE(aalhendi): Preserve the array shape so GCC retains its address across calls.
extern u32 ctr_selectProfileButtonTap[4] asm("sdata_static+55844");
extern s32 ctr_selectProfileRowBackup asm("sdata_static+2000");

// --- submit-name/retail_symbols.h ---
// NOTE(aalhendi): These aliases name canonical resident storage and define no data.
extern __typeof__(sdata->typeTimer) ctr_submitNameTypeTimer asm("2438($28)");
extern __typeof__(sdata->selectProfileState.submitNameMode) ctr_submitNameMode asm("2458($28)");
extern __typeof__(data.unicodeAscii) ctr_submitNameUnicode asm("data+21492");
extern __typeof__(data.soundIndexArray) ctr_submitNameSoundIndex asm("data+21572");
extern __typeof__(sdata->buttonTapPerPlayer) ctr_submitNameTaps asm("sdata_static+55844");
extern __typeof__(sdata->battleSetup_Color_UI_1) ctr_submitNameEdgeColor asm("sdata_static+1228");
// NOTE(aalhendi): Incomplete bounds preserve the address scheduling of this char[4] field.
extern char ctr_submitNameUnderscore[] asm("sdata_static+1344");
extern __typeof__(sdata->ptrDesiredMenu) ctr_submitNameDesiredMenu asm("2488($28)");
extern __typeof__(data.menuGhostSelection) ctr_submitNameMenuGhost asm("data+21012");
extern __typeof__(data.menuFourAdvProfiles) ctr_submitNameMenuAdventure asm("data+20968");

// --- take-cup-progress/retail_symbols.h ---
extern s16 cupProgressString;
extern b16 cupProgressSave;

// --- timer/retail_symbols.h ---
// NOTE(aalhendi): The counter accumulator is an individual small-data global.
extern s32 timerTotalUnits;

// --- ui-cup-standings/retail_symbols.h ---
// NOTE(aalhendi): This format is the existing nine-byte UI_RaceStart owner,
// not a second string definition in the Cup input/draw unit.
extern char ctr_cupTrackFormat[9] asm("rdata+5896");

extern __typeof__(data.advCupTrackIDs) ctr_data_advCupTrackIDs asm("data+14084");
extern __typeof__(data.ArcadeCups) ctr_data_ArcadeCups asm("data+14248");
extern __typeof__(data.cupPositionPerPlayer) ctr_data_cupPositionPerPlayer asm("data+25508");
extern __typeof__(data.cupPointsPerPosition) ctr_data_cupPointsPerPosition asm("data+25540");

// NOTE(aalhendi): Compatible incomplete aliases name aggregate members, not
// independent small-data objects. The actual native arrays remain four s16s.
extern char ctr_sdata_s_additionInt[] asm("sdata_static+1544");
extern __typeof__(sdata_static.UnlockBitIndex.CupCompletion_curr[0]) ctr_cupCurrentAbsolute[] asm("sdata_static+1548");
extern __typeof__(sdata_static.UnlockBitIndex.CupCompletion_prev[0]) ctr_cupPreviousAbsolute[] asm("sdata_static+1556");
extern __typeof__(sdata_static.UnlockBitIndex.UnlockBattleMap[0]) ctr_cupBattleAbsolute[] asm("sdata_static+1564");

// --- ui-draw-num/retail_symbols.h ---
// NOTE(aalhendi): GCC -G8 keeps scalar loads symbolic; assembler -G0 expands
// them as absolute LUI/LW pairs instead of GP-relative accesses.
extern char uiNumX[] asm("sdata_static+1468");
extern char uiNumInt[] asm("sdata_static+1444");
extern char uiNumLong[] asm("sdata_static+1460");
extern u32 *uiNumColors[NUM_COLORS] asm("data+5072");

// NOTE(aalhendi): This caller copies packed colors and passes full-word scale/blending arguments.
extern void uiNumDrawPolyGT4(struct Icon *icon, s32 x, s32 y, struct PrimMem *prim, u32 *ot, Color color0, Color color1, Color color2, Color color3,
                             s32 transparency, s32 scale) asm("DecalHUD_DrawPolyGT4");

// --- ui-map/retail_symbols.h ---
extern u32 *uiMapColors[NUM_COLORS] asm("data+5072");
extern SVec2 uiMapArrowPos[3] asm("data+23160");
extern s32 uiMapArrowColors[2][3] asm("data+23172");

// --- vehicle/retail_symbols.h ---
// NOTE(aalhendi): Share address expressions between C bindings and scheduled assembly.

// NOTE(aalhendi): Retail Vehicle code addresses the game-tracker pointer as
// an individual symbol even though the native layout groups it in sData.
extern struct MetaPhys veh_metaPhys[65] asm("data+32876");
extern CtrPackedU32 veh_bakedGteMathWords[BAKED_GTE_MATRIX_COUNT * 2] asm(VEH_BAKED_GTE_MATH_ASM_NAME);
extern CtrPackedU32 veh_trigApprox[0x400] asm(VEH_TRIG_APPROX_ASM_NAME);
extern struct RngDeadCoedState veh_advRng asm("sdata_static+1788");
extern u8 veh_kartSpawnOrder[8] asm("sdata_static+1840");
extern char veh_itemSetRace1[0x14] asm("data+37324");
extern char veh_itemSetRace2[0x34] asm("data+37344");
extern char veh_itemSetRace3[0x14] asm("data+37396");
extern char veh_itemSetRace4[0x14] asm("data+37416");
extern char veh_itemSetBossRace[0x14] asm("data+37436");
extern char veh_itemSetBattleDefault[0x14] asm("data+37456");
extern struct Model *veh_modelMaskHints3D asm("sdata_static+388");
extern s32 veh_XAMaxSampleValInArr asm("sdata_static+1928");
extern s32 veh_xaState asm("sdata_static+1948");
extern u8 veh_maskThreadAlive __attribute__((section(".sdata")));
extern u8 veh_talkMaskDead __attribute__((section(".sdata")));
extern char veh_talkMaskHead[] asm("sdata_static+1780");
extern char veh_playerThreadName[] asm("sdata_static+1704");
extern char veh_turbo1Name[] asm("sdata_static+1712");
extern char veh_turbo2Name[] asm("sdata_static+1720");
extern SVec3 veh_botCrashNavRotArg asm("veh_botCrashNavRotArg") __attribute__((section(".data")));
extern Vec3 veh_physCrashForward asm("veh_physCrashForward");
extern MATRIX veh_physCrashMatrix asm("veh_physCrashMatrix");
extern char veh_pickupDoctorName[] asm("sdata_static+1728");
extern char veh_pickupBombName[] asm("sdata_static+1736");
extern char veh_pickupNitroName[] asm("sdata_static+1752");
extern char veh_pickupTntName[] asm("sdata_static+1760");
extern char veh_pickupBeakerName[] asm("sdata_static+1768");
extern char veh_pickupShieldName[] asm("sdata_static+1744");
extern char veh_pickupShieldDarkName[] asm("rdata+6524");
extern char veh_pickupHighlightName[] asm("rdata+6536");
extern void *const veh_pickupShootNowJumpTable[] asm("rdata+6648");

// NOTE(aalhendi): These aliases preserve retail call sites where a value was
// already staged in an argument register or the fifth stack-argument slot.
extern void veh_convertVecToSpeedThreeArgs(struct Driver *driver, Vec3 *velocity, int unusedThirdArg) asm("VehPhysCrash_ConvertVecToSpeed");
extern int veh_mapToRangeFourArgs(int value, int inputMin, int inputMax, int outputMin) asm("VehCalc_MapToRange");
extern void veh_emitterJogCon1() asm("GAMEPAD_JogCon1");
extern void veh_emitterJogCon2() asm("GAMEPAD_JogCon2");

#endif
