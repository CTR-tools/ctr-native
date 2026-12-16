#include <common.h>
#include <custom-characters/character_resources.h>
#include <game/Podium.h>
#include <game/custom-characters/character_podium.h>
#include <platform/custom-tracks/native_track_library.h>
#include <platform/custom-tracks/native_track_preview.h>
#include <platform/native_cd.h>
#include <platform/native_audio.h>
#include <custom-tracks/track_map_view.h>

void (*mainMenuInit[])() = {MM_JumpTo_Title_FirstTime, MM_JumpTo_Characters, MM_JumpTo_TrackSelect, MM_JumpTo_BattleSetup, CS_Garage_Init, MM_JumpTo_Scrapbook};

// Fraction of the solo time limit a co-op crystal challenge is given.
static const float LOAD_CRYSTAL_CHALLENGE_2P_TIME_FACTOR = 0.6f;

enum
{
	LOAD_NATIVE_NDBOX_INTRO_SONG_SYNC_TIME = 0x11c0,
};

// Both missing HUD digits are consecutive in the NTSC-U Gem Stone Valley LEV.
// Read just their sectors, not the hub geometry or its VRAM.
static void LOAD_RankDigits(struct GameTracker *gGT, struct BigHeader *bigfile)
{
	enum
	{
		DIGITS_LEV_START = 0x5e000,
		DIGITS_SECTORS = 2,
		// LEV pointers are relative to the payload after the four-byte file header.
		DIGITS_PAYLOAD_OFFSET = DIGITS_LEV_START - sizeof(u32),
	};
	static const struct
	{
		const char *name;
		int id;
		int offset;
	} digits[] = {{"big0", STATIC_BIG0, 0x89c}, {"big9", STATIC_BIG9, 0x634}};
	static const int pointerOffsets[] = {
	    offsetof(struct Model, headers),
	    sizeof(struct Model) + offsetof(struct ModelHeader, ptrCommandList),
	    sizeof(struct Model) + offsetof(struct ModelHeader, ptrFrameData),
	    sizeof(struct Model) + offsetof(struct ModelHeader, ptrTexLayout),
	    sizeof(struct Model) + offsetof(struct ModelHeader, ptrColors),
	};
	u32 sectors[DIGITS_SECTORS * LOAD_CD_DATA_SECTOR_SIZE / sizeof(u32)];
	const int index = LOAD_GetBigfileIndex(GEM_STONE_VALLEY, LOAD_LEVEL_LOD_1P, LVI_LEV);
	if (bigfile == NULL || index >= bigfile->numEntry)
	{
		return;
	}
	const struct BigEntry *entry = BIG_GETENTRY(bigfile) + index;
	CdlLOC base;
	CdIntToPos(bigfile->cdpos, &base);
	if (entry->offset < 0 || entry->size < DIGITS_LEV_START + (int)sizeof(sectors) ||
	    !NativeCD_ReadSectorsAt(&base, (u32)entry->offset + DIGITS_LEV_START / LOAD_CD_DATA_SECTOR_SIZE, DIGITS_SECTORS, sectors))
	{
		return;
	}
	int pointers[len(digits)][len(pointerOffsets)];
	char *raw = (char *)sectors;
	for (int i = 0; i < (int)len(digits); i++)
	{
		struct Model *model = (struct Model *)(raw + digits[i].offset);
		const int headerOffset = digits[i].offset + sizeof(*model);
		struct ModelHeader *header = (struct ModelHeader *)(raw + headerOffset);
		if (model->id != digits[i].id || model->numHeaders != 1 || (u32)model->headers != DIGITS_PAYLOAD_OFFSET + (u32)headerOffset ||
		    strncmp(model->name, digits[i].name, sizeof(model->name)) != 0 || header->numAnimations != 0 ||
		    header->unk3 != 0 || header->ptrAnimations != NULL || header->animtex != NULL)
		{
			return;
		}
		for (int p = 0; p < (int)len(pointers[i]); p++)
		{
			pointers[i][p] = digits[i].offset + pointerOffsets[p];
			u32 *value = &sectors[pointers[i][p] / sizeof(u32)];
			const u32 offset = *value - DIGITS_PAYLOAD_OFFSET;
			if (offset < (u32)headerOffset || offset >= sizeof(sectors) || offset % sizeof(u32) != 0)
			{
				return;
			}
			*value = offset;
		}
	}
	char *models = MEMPACK_AllocMem(sizeof(sectors), NULL);
	if (models == NULL)
	{
		return;
	}
	memcpy(models, sectors, sizeof(sectors));
	for (int i = 0; i < (int)len(digits); i++)
	{
		LOAD_RunPtrMap(models, pointers[i], len(pointers[i]));
		gGT->modelPtr[digits[i].id] = (struct Model *)(models + digits[i].offset);
	}
}

static void LOAD_NativeAudio_SetStateAfterBankReload(u32 state)
{
	int isSameLatchedState = sdata->audioState == (s16)state;
	int isStoppedSong0State = (state == AUDIO_STOP_ALL) || (state == AUDIO_ADV_HUB) || (state == AUDIO_GARAGE_ENTRY);

	if ((sdata->cseqBoolPlay == 0) && isSameLatchedState && isStoppedSong0State)
	{
		// NOTE(aalhendi): Native can arrive here after LOAD_TenStages
		// stopped song-0 CSEQ music for a bank reload while the retail
		// audio-state latch still matches. Re-enter the same CSEQ state
		// so post-load menu/hub music is started again.
		Voiceline_EmptyFunc();
		Audio_SetState(state);
		sdata->audioState = (s16)state;
		return;
	}

	Audio_SetState_Safe(state);
}

// Retail dance file of each podium rank, or -1 when the rank loads none.
static void LOAD_PodiumRankFiles(const struct GameTracker *gGT, int variant, int *files)
{
	for (int rank = 0; rank < PODIUM_RANK_COUNT; rank++)
	{
		int modelID = Podium_RankModelID(gGT, rank);
		// Oxide has no winning dance.
		bool loads = modelID != 0 && (rank != PODIUM_RANK_FIRST || modelID != STATIC_OXIDEDANCE);
		int first = Podium_RankCelebrates(gGT, rank) ? BI_DANCEMODELWIN : BI_DANCEMODELLOSE;
		files[rank] = loads ? first + variant + (modelID - STATIC_CRASHDANCE) * LOAD_PODIUM_MODEL_FILE_STRIDE : -1;
	}
}

// Loads custom podium models synchronously. A rank whose model cannot load keeps its retail file.
static void LOAD_PodiumCustomModels(const struct GameTracker *gGT, int variant, struct Model **models)
{
	for (int rank = 0; rank < PODIUM_RANK_COUNT; rank++)
	{
		int modelID = Podium_RankModelID(gGT, rank);
		sdata->customPodiumShowsKart[rank] = false;
		if (modelID == 0) { continue; }
		bool pose;
		const char *path = CustomCharacter_PodiumModelPath(rank, Podium_RankCelebrates(gGT, rank), variant, &pose);
		models[rank] = LOAD_ReadCustomPodiumModel(path, modelID, !pose);
		sdata->customPodiumShowsKart[rank] = models[rank] != NULL && !pose;
	}
}

// A preview capture is never heard, so it keeps the boot banks too.
bool LOAD_KeepsSoundBanks(int levelID)
{
	return levelID == ADVENTURE_GARAGE || levelID == NAUGHTY_DOG_CRATE || NativeTrackPreview_CaptureDirectory() != NULL;
}

int LOAD_TenStages(struct GameTracker *gGT, int loadingStage, struct BigHeader *bigfile)
{
	int levelID;
	int ovrRegion1;
	int ovrRegion3;

	// if game is loading
	if (sdata->load_inProgress != 0)
	{
		return loadingStage;
	}

	levelID = gGT->levelID;

	// Used in stage 0, 4, 5, 6.
	const bool boolPlayMusicDuringLoading = LOAD_KeepsSoundBanks(levelID);

	switch (loadingStage)
	{
	case 0:
	{
		Chaos_Reset();
		memset(sdata->chaosCharacterModels, 0, sizeof(sdata->chaosCharacterModels));
		memset(&sdata->chaosIdentityTargets, 0, sizeof(sdata->chaosIdentityTargets));
		if (!boolPlayMusicDuringLoading)
		{
			Cutscene_VolumeBackup();
		}
		CDSYS_XAPauseRequest();

		// if first boot (SCEA + Copyright + ND Box)
		if (sdata->boolFirstBoot != 0)
		{
			u32 vramSize;

			sdata->boolFirstBoot = 0;

			// Load Intro TIM for Copyright Page from VRAM file
		        if (!g_config.skipIntro) {
		          LOAD_VramFile(bigfile, LOAD_FIRST_BOOT_COPYRIGHT_TIM_BIGFILE_INDEX, NULL, &vramSize, -1);
		          MainInit_VRAMDisplay();
		        }

			// NOTE(aalhendi): SCEA is already held by XA playback in MainMain. The copyright
			// TIM has no XA, so keep it visible until the intro CSEQ reaches
			// the point retail normally reaches while loading the ND crate.
			// Present every wait tick so both host swapchain images are
			// overwritten with copyright instead of briefly revealing SCEA.
			while (((sdata->songPool[0].flags & 3) == 1) && (sdata->songPool[0].timeSpentPlaying < LOAD_NATIVE_NDBOX_INTRO_SONG_SYNC_TIME))
			{
				VSync(0);
				Platform_PresentVRAMDisplay();
			}

			gGT->db[0].drawEnv.isbg = 0;
			gGT->db[1].drawEnv.isbg = 0;
		}

		// if not first boot (dont do this for ND Box)
		else
		{
			// change active allocation system to #1
			// used for whole game (except adventure arena)
			MEMPACK_SwapPacks(LOAD_MAIN_PACK_INDEX);

			sdata->levelID = MainInit_StringToLevID(gGT->levelName);

			// erase all memory loaded after first boot
			LOAD_ResetModels();
			MEMPACK_PopToState(sdata->bookmarkID);
		}

		gGT->level1 = 0;
		gGT->level2 = 0;
		gGT->numPlyrCurrGame = gGT->numPlyrNextGame;
		if (NativeTrackRegistry_Get(NativeTrackLibrary_Current(), levelID) != NULL)
		{
			/* The debug name controls level classification, not the UI title. */
			strcpy(gGT->levelName, "custom");
		}
		else
		{
			strcpy(gGT->levelName, data.metaDataLEV[levelID].name_Debug);
		}

		// pop back here for every load, after first load,
		// this permanently reserves LNG, bigfile header, etc
		sdata->bookmarkID = MEMPACK_PushState();

		// Reset HUD
		gGT->hudFlags &= HUD_FLAG_LOAD_RESET_MASK;

		// disable all rendering except loading screen
		// no overlay transition (advhub),  use normal spawn
		gGT->renderFlags &= RENDER_FLAG_CHECKERED_FLAG;
		gGT->overlayTransition = 0;
		gGT->Debug_ToggleNormalSpawn = 1;
		gGT->visMem1 = 0;
		gGT->visMem2 = 0;

		// Required for Scrapbook "Press Start",
		// may also be required for other edge-cases
		DrawSync(0);

		// ========== Start of flags ===============


		// disable certain game mode flags
		gGT->gameMode1 &= ~(GAME_CUTSCENE | END_OF_RACE | ADVENTURE_ARENA | MAIN_MENU);
		gGT->gameMode2 &= ~(LEV_SWAP | CREDITS | NO_LEV_INSTANCE);

		if ((strncmp(gGT->levelName, sdata->s_ndi, LOAD_LEVEL_PREFIX_NDI_LENGTH) == 0) ||
		    (strncmp(gGT->levelName, sdata->s_ending, LOAD_LEVEL_PREFIX_ENDING_LENGTH) == 0))
		{
			gGT->gameMode1 |= GAME_CUTSCENE;
		}
		else if (strncmp(gGT->levelName, sdata->s_intro, LOAD_LEVEL_PREFIX_INTRO_LENGTH) == 0)
		{
			gGT->gameMode1 |= GAME_CUTSCENE;
			gGT->gameMode2 |= LEV_SWAP;
		}
		else if ((strncmp(gGT->levelName, sdata->s_screen, LOAD_LEVEL_PREFIX_SCREEN_LENGTH) == 0) ||
		         (strncmp(gGT->levelName, sdata->s_garage, LOAD_LEVEL_PREFIX_GARAGE_LENGTH) == 0))
		{
			gGT->gameMode1 |= MAIN_MENU;
			gGT->numPlyrNextGame = gGT->numPlyrCurrGame;
			gGT->numPlyrCurrGame = 4;

			if (strncmp(gGT->levelName, sdata->s_garage, LOAD_LEVEL_PREFIX_GARAGE_LENGTH) == 0)
			{
				gGT->numPlyrCurrGame = 1;
				sdata->mainMenuState = MAIN_MENU_ADVENTURE;
			}
		}
		else if (strncmp(gGT->levelName, sdata->s_hub, LOAD_LEVEL_PREFIX_HUB_LENGTH) == 0)
		{
			gGT->numPlyrNextGame = 1;
			gGT->numPlyrCurrGame = 1;
			gGT->gameMode1 |= ADVENTURE_ARENA;
			gGT->gameMode2 |= LEV_SWAP;
		}
		else if (strncmp(gGT->levelName, sdata->s_credit, LOAD_LEVEL_PREFIX_CREDIT_LENGTH) == 0)
		{
			gGT->numPlyrNextGame = 1;
			gGT->numPlyrCurrGame = 1;
			gGT->gameMode1 |= GAME_CUTSCENE;
			gGT->gameMode2 |= (LEV_SWAP | CREDITS);
		}


		// ========== End of setting numPlyr ================
		if ((gGT->gameMode1 & ADVENTURE_MODE) != 0 &&
		    (gGT->gameMode1 & (ADVENTURE_ARENA | MAIN_MENU | GAME_CUTSCENE)) == 0)
		{
			gGT->numPlyrCurrGame = sdata->advMultiplayer.numPlayers;
			gGT->numPlyrNextGame = gGT->numPlyrCurrGame;
		}

		// A co-op crystal challenge shares one clock, so two racers only get
		// part of the time a solo attempt is given.
		if ((gGT->gameMode1 & CRYSTAL_CHALLENGE) != 0 && gGT->numPlyrCurrGame > 1)
		{
			gGT->originalEventTime = (int)(gGT->originalEventTime * LOAD_CRYSTAL_CHALLENGE_2P_TIME_FACTOR);
		}

		// ========== Set LevelLOD variables ================


		// main menu or adv garage
		if ((gGT->gameMode1 & MAIN_MENU) != 0)
		{
			sdata->levelLOD = LOAD_LEVEL_LOD_1P;
		}
		// if relic, or time trial
		else if ((gGT->gameMode1 & (TIME_TRIAL | RELIC_RACE)) != 0)
		{
			sdata->levelLOD = LOAD_LEVEL_LOD_RELIC;
		}
		else
		{
			sdata->levelLOD = gGT->numPlyrCurrGame;
		}

		sdata->highDetailSplitScreenLevel = (gGT->numPlyrCurrGame > 1) &&
		    ((g_config.disableSplitScreenLod && gGT->levelID < GEM_STONE_VALLEY) ||
		     NativeTrackRegistry_Get(NativeTrackLibrary_Current(), gGT->levelID) != NULL);

		// Retail ships no split-screen relic bundle, and its multiplayer track
		// bundles leave out the C-T-R letters.
		sdata->fullDetailSplitScreenLevel = (gGT->numPlyrCurrGame > 1) &&
		    (sdata->highDetailSplitScreenLevel || (gGT->gameMode1 & RELIC_RACE) != 0 || (gGT->gameMode2 & TOKEN_RACE) != 0);

		gGT->hudFlags |= HUD_FLAG_INIT_UI_INSTANCES;


		// ========== End of LevelLOD ================
		// ========== Alloc Prim + OT ================


		// OG game
		MainInit_PrimMem(gGT);
		MainInit_OTMem(gGT);

		if (((gGT->gameMode1 & (GAME_CUTSCENE | ADVENTURE_ARENA)) != 0) || ((gGT->gameMode2 & CREDITS) != 0))
		{
			MainInit_JitPoolsNew(gGT);
			return loadingStage + 1;
		}

		break;
	}
	case 1:
	{
		// if XA has not paused since CDSYS_XAPauseRequest in stage #0,
		// then quit the function and try again next frame
		if (sdata->XA_State == XA_FADING)
		{
			return loadingStage;
		}

		if ((gGT->gameMode1 & CRYSTAL_CHALLENGE) != 0)
		{
			ovrRegion1 = 0;
		}
		else if ((gGT->gameMode1 & TIME_TRIAL) != 0)
		{
			ovrRegion1 = 3;
		}
		else if ((gGT->gameMode1 & RELIC_RACE) != 0)
		{
			ovrRegion1 = 2;
		}
		else if ((gGT->gameMode1 & ARCADE_MODE) != 0)
		{
			ovrRegion1 = 1;
		}
		else if ((gGT->gameMode1 & ADVENTURE_MODE) != 0)
		{
			ovrRegion1 = 1;
		}
		else
		{
			ovrRegion1 = 4;

			if ((gGT->gameMode2 & CUP_ANY_KIND) != 0)
			{
				break;
			}
		}

		LOAD_OvrEndRace(ovrRegion1);
		break;
	}
	case 2:
	{
		LOAD_OvrLOD(gGT->numPlyrCurrGame);
		break;
	}
	case 3:
	{
		if ((levelID != ADVENTURE_GARAGE) && ((gGT->gameMode1 & MAIN_MENU) != 0))
		{
			ovrRegion3 = 0;
		}
		else if ((gGT->gameMode1 & ADVENTURE_ARENA) != 0)
		{
			ovrRegion3 = 3;

			if (gGT->podiumRewardID == NOFUNC)
			{
				ovrRegion3 = 2;
			}
		}
		else if ((gGT->podiumRewardID != NOFUNC) || ((gGT->gameMode1 & GAME_CUTSCENE) != 0) || ((gGT->gameMode2 & CREDITS) != 0) ||
		         (levelID == ADVENTURE_GARAGE))
		{
			ovrRegion3 = 3;
		}
		else
		{
			ovrRegion3 = 1;

			if (gGT->overlayIndex_Threads == OVERLAY_INDEX_RACING_OR_BATTLE)
			{
				break;
			}
		}

		LOAD_OvrThreads(ovrRegion3);
		break;
	}
	case 4:
	{
		if (!boolPlayMusicDuringLoading)
		{
			Music_Restart();
		}

		// If in main menu (character selection, track selection, any part of it)
		if ((gGT->gameMode1 & MAIN_MENU) != 0)
		{
			if ((u32)sdata->mainMenuState < len(mainMenuInit))
			{
				mainMenuInit[sdata->mainMenuState]();
			}
		}

		// Needed, or else Post-Boss Outro
		// will break the character animations
		sdata->ptrMPK = 0;

		// Clear driver extras
		for (int i = 0; i < LOAD_DRIVER_MODEL_EXTRA_COUNT; i++)
		{
			data.driverModelExtras[i].fileBase = NULL;
		}

		// NOTE(aalhendi): Retail gates stage advancement until the driver MPK callback sets ptrMPK.
		sdata->load_inProgress = 1;
		LOAD_DriverMPK(bigfile, sdata->levelLOD, LOAD_Callback_DriverModels);
		break;
	}
	case 5:
	{
		// clear and reset
		LibraryOfModels_Clear(gGT);

		sdata->PLYROBJECTLIST = (struct Model **)((u8 *)sdata->ptrMPK + sizeof(u32));
		if (sdata->ptrMPK == 0)
		{
			sdata->PLYROBJECTLIST = 0;
		}

		LOAD_GlobalModelPtrs_MPK();
		DecalGlobal_Clear(gGT);

		gGT->mpkIcons = 0;
		if (sdata->ptrMPK != 0)
		{
			gGT->mpkIcons = *(int *)sdata->ptrMPK;

			if (gGT->mpkIcons != 0)
			{
				DecalGlobal_Store(gGT, (struct LevTexLookup *)gGT->mpkIcons);
			}
		}

		if (!boolPlayMusicDuringLoading)
		{
			Music_Stop();
			CseqMusic_StopAll();
			Music_LoadBanks();
		}

		break;
	}
	case 6:
	{
		if (!boolPlayMusicDuringLoading)
		{
			int banksReady = Music_AsyncParseBanks();

			if (banksReady == 0)
			{
				// quit and restart stage 6 next frame
				return loadingStage;
			}

			Cutscene_VolumeRestore();
		}

		for (int i = 0; i < LOAD_DRIVER_MODEL_EXTRA_COUNT; i++)
		{
			if (data.driverModelExtras[i].fileBase != NULL)
			{
				data.driverModelExtras[i].model = (struct Model *)((u8 *)data.driverModelExtras[i].fileBase + LOAD_MODEL_FILE_HEADER_BYTES);
			}
		}

		LOAD_FinalizeExtraCharacterModels();
		Chaos_LoadCharacterModels(gGT, bigfile);

		// == banks are done parsing ===

		// If this world is made of multiple LEVs
		if ((gGT->gameMode2 & LEV_SWAP) != 0)
		{
			// Cutscene Packs
			int firstSubpackSize = LOAD_CUTSCENE_FIRST_PACK_BYTES;
			int secondSubpackSize = LOAD_CUTSCENE_SECOND_PACK_BYTES;

			// If you're in Adventure Arena
			if ((gGT->gameMode1 & ADVENTURE_ARENA) != 0)
			{
				// Adv Arena Packs
				firstSubpackSize = LOAD_ADV_ARENA_FIRST_PACK_BYTES;
				secondSubpackSize = LOAD_ADV_ARENA_SECOND_PACK_BYTES;
				LOAD_FinalizeCharacterModels();
			}

			// Allocate room for LEV swapping
			u8 *hubAlloc = MEMPACK_AllocMem(firstSubpackSize + secondSubpackSize, NULL); // "HUB ALLOC"
			sdata->ptrHubAlloc = hubAlloc;

			// Change active allocation system to #2
			// pack = [hubAlloc, hubAlloc+size1]
			MEMPACK_SwapPacks(LOAD_FIRST_SUBPACK_INDEX);
			MEMPACK_NewPack(hubAlloc, firstSubpackSize);

			// Change active allocation system to #3
			// pack = [hubAlloc+size1, hubAlloc+size1+size2]
			MEMPACK_SwapPacks(LOAD_SECOND_SUBPACK_INDEX);
			MEMPACK_NewPack(hubAlloc + firstSubpackSize, secondSubpackSize);

			s16 activeSubpackIndex;

			// Intro cutscene with oxide spaceship and all racers
			if ((gGT->gameMode1 & ADVENTURE_ARENA) == 0)
			{
				// Always start with pool 1
				activeSubpackIndex = LOAD_FIRST_SUBPACK_INDEX;
			}

			// If you're in Adventure Arena
			else
			{
				// Get 1 or 2, depending on map
				activeSubpackIndex = LOAD_GetAdvPackIndex();

				// Then swap:
				// Turn 1 into 2
				// Turn 2 into 1
				activeSubpackIndex = LOAD_HUB_MEMPACK_PAIR_INDEX_SUM - activeSubpackIndex;
			}

			// keep track of subpack levels
			gGT->activeMempackIndex = activeSubpackIndex;
			gGT->levID_in_each_mempack[activeSubpackIndex] = gGT->levelID;
			gGT->levID_in_each_mempack[LOAD_HUB_MEMPACK_PAIR_INDEX_SUM - activeSubpackIndex] = LOAD_NO_LEVEL_IN_MEMPACK;

			// the rest of memory will load pointer maps,
			// loaded at HighMem in main pack, end of RAM,
			// so the pointer maps dont bloat subpacks
			MEMPACK_SwapPacks(LOAD_MAIN_PACK_INDEX);

			sdata->PatchMem_Size = MEMPACK_GetFreeBytes();
			sdata->PatchMem_Ptr = MEMPACK_AllocHighMem(sdata->PatchMem_Size, NULL); // "Patch Table Memory"

			// For Oxide-Intro and Credits, set active pack
			MEMPACK_SwapPacks(gGT->activeMempackIndex);
		}

		// NOTE(aalhendi): Retail sets the load gate before queueing level files.
		sdata->load_inProgress = 1;
		// Keep the multiplayer MPK/driver LOD selection above, but use the 1P
		// visual bundle when a split-screen game needs a full-detail LEV.
		// The relic and time trial bundles carry the time crates, the shortcut
		// triggers and the rest of the relic-only level content. The arcade bundles
		// do not, so a full-detail split-screen request must not swap one out here.
		int visualLevelLOD = sdata->levelLOD;
		if (sdata->fullDetailSplitScreenLevel && (gGT->gameMode1 & (RELIC_RACE | TIME_TRIAL)) == 0)
		{
			visualLevelLOD = LOAD_LEVEL_LOD_1P;
		}

		if (NativeTrackRegistry_Get(NativeTrackLibrary_Current(), gGT->levelID) != NULL)
		{
			LOAD_AppendQueue(NULL, LT_NATIVE_TRACK_VRM, gGT->levelID, NULL, NULL);
			LOAD_AppendQueue(NULL, LT_NATIVE_TRACK_LEV, gGT->levelID, NULL, LOAD_Callback_LEV);
		}
		else
		{
			LOAD_AppendQueue(bigfile, LT_VRAM, LOAD_GetBigfileIndex(gGT->levelID, visualLevelLOD, LVI_VRAM), NULL, NULL);
			LOAD_AppendQueue(bigfile, LT_GETADDR, LOAD_GetBigfileIndex(gGT->levelID, visualLevelLOD, LVI_LEV), NULL, LOAD_Callback_LEV);
		}

		if (((u32)(levelID - GEM_STONE_VALLEY) < LOAD_PTR_MAP_ADV_LEVEL_COUNT) || ((u32)(levelID - CREDITS_CRASH) < LOAD_PTR_MAP_CREDIT_LEVEL_COUNT))
		{
			// add PTR file to loading queue
			LOAD_AppendQueue(bigfile, LT_SETADDR, LOAD_GetBigfileIndex(gGT->levelID, visualLevelLOD, LVI_PTR), sdata->PatchMem_Ptr, LOAD_Callback_PatchMem);
		}
		break;
	}
	case 7:
	{
		const bool usesDriverModels = (gGT->gameMode1 & (GAME_CUTSCENE | ADVENTURE_ARENA)) == 0 && (gGT->gameMode2 & CREDITS) == 0;
		// Custom models are built beside the game, so the loading flag keeps moving.
		if (usesDriverModels)
		{
			LOAD_StartCharacterModelBuilds();
			if (g_config.loadingScreen != LOADING_SCREEN_FADE && LOAD_CharacterModelBuildsRunning())
			{
				return loadingStage;
			}
			LOAD_FinishCharacterModelBuilds();
		}

		// get level pointer
		struct Level *lev = sdata->ptrLevelFile;

		gGT->level1 = lev;
		gGT->visMem1 = lev->visMem;

		if (lev != 0)
		{
			DecalGlobal_Store(gGT, lev->levTexLookup);
		}

		DebugFont_Init(gGT);
		UI_CustomMap_Load(gGT->levelID);

		// if level is not nullptr
		if (lev != 0)
		{
			LibraryOfModels_Store(gGT, lev->numModels, lev->ptrModelsPtrArray);
			if (sdata->loadedRaceFieldSize > RACE_FIELD_FULL_GRID_RACERS)
			{
				LOAD_RankDigits(gGT, bigfile);
			}
			if ((gGT->gameMode1 & BATTLE_MODE) != 0)
			{
				LOAD_BorrowArenaIcons(gGT, bigfile);
			}
			if ((gGT->gameMode1 & ADVENTURE_ARENA) != 0)
			{
				LOAD_PrepareBorrowedModels(bigfile);
				LOAD_StoreHubModels(gGT, lev);
			}

			gGT->ptrCircle = (u32)DecalGlobal_FindInLEV(lev, rdata.s_circle);
			gGT->ptrClod = (u32)DecalGlobal_FindInLEV(lev, rdata.s_clod);
			gGT->ptrDustpuff = (u32)DecalGlobal_FindInLEV(lev, rdata.s_dustpuff);
			gGT->ptrSmoking = (u32)DecalGlobal_FindInLEV(lev, rdata.s_smokering); // "Smoke Ring"
			gGT->ptrSparkle = (u32)DecalGlobal_FindInLEV(lev, rdata.s_sparkle);
		}

		// if linked list of icons exists
		if (gGT->mpkIcons != 0)
		{
			struct Icon *mpkIconList = (struct Icon *)*(u32 *)(gGT->mpkIcons + 4);

			gGT->trafficLights.all[0] = DecalGlobal_FindInMPK(mpkIconList, rdata.s_lightredoff);
			gGT->trafficLights.all[1] = DecalGlobal_FindInMPK(mpkIconList, rdata.s_lightredon);
			gGT->trafficLights.all[2] = DecalGlobal_FindInMPK(mpkIconList, rdata.s_lightgreenoff);
			gGT->trafficLights.all[3] = DecalGlobal_FindInMPK(mpkIconList, rdata.s_lightgreenon);
		}

		gGT->gameMode1_prevFrame = 1;

		if (usesDriverModels)
		{
			LOAD_FinalizeCharacterIcons();
			Chaos_LoadCustomCharacterModels(gGT);
			MainInit_JitPoolsNew(gGT);
			return loadingStage + 1;
		}

		// podium reward
		if (gGT->podiumRewardID == NOFUNC)
		{
			break;
		}

		// === Assume PodiumReward Active ===

		// Set Pack of the hub you're NOT on
		MEMPACK_SwapPacks(LOAD_HUB_MEMPACK_PAIR_INDEX_SUM - gGT->activeMempackIndex);

		// Load model+vrm files on the VRAM page
		// that does NOT overwrite the hub VRAM
		int podiumFileVariant = LOAD_GetAdvPackIndex() - 1;

		struct Model **podiumModels = &data.podiumModel_firstPlace;
		for (int i = LOAD_PODIUM_LAST_MODEL_SLOT; i >= 0; i--)
		{
			podiumModels[i] = NULL;
		}

		// NOTE(aalhendi): Retail gates stage advancement until
		// LOAD_Callback_Podiums runs after the final podium file.
		sdata->load_inProgress = 1;

		// VRAM for podium and all related models
		LOAD_AppendQueue(bigfile, LT_VRAM, BI_PODIUMVRMS + podiumFileVariant, NULL, NULL);

		struct Model **ptrModelPtrArr = podiumModels;
		void (*setPtrCb)(struct LoadQueueSlot *) = LOAD_QUEUE_CALLBACK_SET_POINTER;

		// Retail dance files by rank; custom characters replace theirs when the model fits.
		int rankFiles[PODIUM_RANK_COUNT];
		LOAD_PodiumRankFiles(gGT, podiumFileVariant, rankFiles);
		int tawnaFile = BI_DANCETAWNAGIRL + podiumFileVariant + (gGT->podium_modelIndex_tawna - STATIC_TAWNA1) * LOAD_PODIUM_MODEL_FILE_STRIDE;
		LOAD_PodiumCustomModels(gGT, podiumFileVariant, ptrModelPtrArr);
		for (int rank = 0; rank < PODIUM_RANK_COUNT; rank++)
		{
			if (rankFiles[rank] >= 0 && ptrModelPtrArr[rank] == NULL)
			{
				LOAD_AppendQueue(bigfile, LT_GETADDR, rankFiles[rank], &ptrModelPtrArr[rank], setPtrCb);
			}
		}

		// add TAWNA to loading queue
		LOAD_AppendQueue(bigfile, LT_GETADDR, tawnaFile, (void *)&data.podiumModel_tawna, setPtrCb);

		// if 0x7e+5 (dingo)
		if (gGT->podium_modelIndex_First == STATIC_DINGODANCE)
		{
			// add "DingoFire" to loading queue
			LOAD_AppendQueue(bigfile, LT_GETADDR, BI_DINGOFIRE + podiumFileVariant, (void *)&data.podiumModel_dingoFire, setPtrCb);
		}

		// add Podium
		LOAD_AppendQueue(bigfile, LT_GETADDR, BI_PODIUM + podiumFileVariant, NULL, LOAD_Callback_Podiums);

		// Disable LEV instances on Adv Hub, for podium scene
		gGT->gameMode2 = gGT->gameMode2 | NO_LEV_INSTANCE;
		break;
	}
	case 8:
	{
		// If going to the podium
		if (((gGT->gameMode1 & ADVENTURE_ARENA) != 0) && (gGT->podiumRewardID != NOFUNC) // 0
		)
		{
			struct Model **modelPtrArr = &data.podiumModel_firstPlace;

			for (int i = 0; i < LOAD_PODIUM_MODEL_SLOT_COUNT; i++)
			{
				struct Model *m = modelPtrArr[i];

				if (m == 0)
				{
					continue;
				}

				if (i < LOAD_PODIUM_MODELS_WITH_FILE_HEADER)
				{
					m = (struct Model *)((u8 *)m + LOAD_MODEL_FILE_HEADER_BYTES);
					modelPtrArr[i] = m;
				}

				if (m->id == -1)
				{
					continue;
				}

				gGT->modelPtr[m->id] = m;
			}

			MEMPACK_SwapPacks(gGT->activeMempackIndex);
		}

		// Level ID
		int currentLevelID = gGT->levelID;
		int audioState;

		// Main Menu
		if (currentLevelID == MAIN_MENU_LEVEL)
		{
			audioState = AUDIO_GARAGE_ENTRY;
		LAB_800346b0:
			LOAD_NativeAudio_SetStateAfterBankReload(audioState);
			return loadingStage + 1;
		}

		// One of the maps on Adventure Arena
		if ((u32)(currentLevelID - GEM_STONE_VALLEY) < LOAD_ADV_HUB_COUNT)
		{
			audioState = AUDIO_ADV_HUB_WAIT;

			// podium reward
			if (gGT->podiumRewardID == NOFUNC) // 0
			{
				audioState = AUDIO_ADV_HUB;
			}
			goto LAB_800346b0;
		}

		// oxide intro
		if (currentLevelID == INTRO_RACE_TODAY)
		{
			audioState = LOAD_POSTLOAD_AUDIO_OXIDE_INTRO;
			goto LAB_800346b0;
		}

		// credits
		if (currentLevelID == CREDITS_CRASH)
		{
			audioState = AUDIO_STOP_ALL;
			goto LAB_800346b0;
		}

		// Naughty Dog Box
		if (currentLevelID == NAUGHTY_DOG_CRATE)
		{
			audioState = LOAD_POSTLOAD_AUDIO_NDBOX;
			goto LAB_800346b0;
		}

		// stop/pause cseq music
		audioState = AUDIO_LOADING;

		if ((u32)(currentLevelID - OXIDE_ENDING) < LOAD_OUTRO_CUTSCENE_COUNT)
		{
			goto LAB_800346b0;
		}
		break;
	}
	case 9:
	{
		// Let voice reads overlap level files and model builds until the final audio gate.
		if (sdata->XA_State == XA_STARTING || !NativeAudio_FinishCharacterVoices(g_config.loadingScreen == LOADING_SCREEN_FADE))
		{
			return loadingStage;
		}

		// MAIN_MENU is used for main menu, scrapbook, and adventure garage.
		if (((gGT->gameMode1 & MAIN_MENU) != 0) && (gGT->levelID != ADVENTURE_GARAGE))
		{
			// disable rendering everything, draw loading screen and instances
			gGT->renderFlags = (gGT->renderFlags & RENDER_FLAG_CHECKERED_FLAG) | RENDER_FLAG_RENDER_BUCKET;

			if (RaceFlag_IsFullyOffScreen())
			{
				RaceFlag_BeginTransition(1);
			}
		}

		else if ((gGT->gameMode2 & CREDITS) != 0)
		{
			// disable rendering everything, draw loading screen and instances
			gGT->renderFlags = (gGT->renderFlags & RENDER_FLAG_CHECKERED_FLAG) | RENDER_FLAG_RENDER_BUCKET;
		}

		// Normal level
		else
		{
			// enable all flags except loading screen
			gGT->renderFlags |= RENDER_FLAG_ALL_EXCEPT_CHECKERED_FLAG_MASK;
		}

		gGT->hudFlags |= HUD_FLAG_INTRO_RACE_TITLE_BARS;
		gGT->framesInThisLEV = 0;
		gGT->msInThisLEV = 0;

		ElimBG_Deactivate(gGT);

		// signify end of load
		return -2;
	}
	default:
		return loadingStage;
	}

	loadingStage++;
	return loadingStage;
}
