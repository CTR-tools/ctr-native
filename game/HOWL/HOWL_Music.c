#include <common.h>
#include <game/adventure-rules/AdventureSession.h>
#include <platform/custom-tracks/native_track_library.h>
#include <stdio.h>

enum { MUSIC_PREVIEW_MENU = -1, MUSIC_PREVIEW_CUSTOM = -2 };
static int s_musicPreviewActive, s_musicPreviewLoading, s_musicPreviewWanted = MUSIC_PREVIEW_MENU;
static int s_musicPreviewCurrent = MUSIC_PREVIEW_MENU;
static char s_musicPreviewWantedPath[1024], s_musicPreviewCurrentPath[1024];
static struct NativeTrackRegistry *s_musicPreviewWantedRegistry, *s_musicPreviewCurrentRegistry;

void Music_SetIntro(void)
{
	struct Bank thisBank;
	// NOTE(aalhendi): Retail prepares the bank ID before clearing the one-byte loading state.
	register int bankID CTR_PSX_REGISTER("$4") = 33;

	*(u8 *)&sdata->audioDefaults[7] = 0;
	CTR_PSX_MEMORY_BARRIER();

	Bank_Load(bankID, &thisBank);

	while (Bank_AssignSpuAddrs() == 0)
	{
	}

	howl_SetSong(HOWL_SONG_ND_CRATE);

	while (howl_LoadSong() == 0)
	{
	}
}

void Music_LoadBanks(void)
{
	CustomSca_Reset();
	u32 bankID;
	struct Bank thisBank;
	struct GameTracker *gGT = sdata->gGT;
	int level = gGT->levelID;
	if (s_musicPreviewActive && s_musicPreviewCurrent != MUSIC_PREVIEW_MENU)
	{
		level = s_musicPreviewCurrent == MUSIC_PREVIEW_CUSTOM ? CRASH_COVE : s_musicPreviewCurrent;
	}
	const struct NativeTrackMetadata *customTrack = NativeTrackRegistry_Get(NativeTrackLibrary_Current(), level);
	int retailMusic = customTrack != NULL ? NativeTrackLibrary_Music(customTrack) : -1;
	if (customTrack != NULL)
	{
		level = retailMusic >= 0 ? retailMusic : CRASH_COVE;
	}
	u8 *arr = (u8 *)&sdata->audioDefaults[7];

	if (!s_musicPreviewActive)
	{
		Bank_StartDriverVoices(level < GEM_STONE_VALLEY ? MainInit_ConfiguredDriverCount(gGT) : 0);
	}

	Audio_SetReverbMode(
	    // Level ID
	    level);

	if (level == INTRO_RACE_TODAY)
	{
		Bank_DestroyAll();
		bankID = 0x22;
	}

	else if (level == NAUGHTY_DOG_CRATE)
	{
		Bank_DestroyAll();
		bankID = 0x21;
	}

	else
	{
		if (arr[0] == 0)
		{
			Bank_DestroyAll();

			Bank_Load(0, &thisBank);

			arr[0] = 1;
		}

		else
		{
			Bank_DestroyUntilIndex(0);
		}

		// loading state of song (one byte)
		arr[1] = 0;
		return;
	}

	arr[0] = 0;

	Bank_Load(bankID, &thisBank);

	// loading state of song (one byte)
	arr[1] = 3;
}

// A bank for each player. An original boss speaks from the boss bank; anyone else in their place
// needs their own, and drives right after the players.
static int Music_CharacterBankCount(const struct GameTracker *gGT)
{
	const bool needsBoss = IS_BOSS_RACE(gGT->gameMode1) && AdventureRules_OriginalBoss(AdventureSession_Boss(gGT->bossID)) == ADV_BOSS_NONE;
	return gGT->numPlyrCurrGame + (needsBoss ? 1 : 0);
}

u32 Music_AsyncParseBanks(void)
{
	u8 bVar1;
	u16 index;
	u32 uVar4;
	struct GameTracker *gGT = sdata->gGT;
	struct Bank thisBank;
	int level = gGT->levelID;
	const struct NativeTrackMetadata *customTrack = NativeTrackRegistry_Get(NativeTrackLibrary_Current(), level);
	int retailMusic = customTrack != NULL ? NativeTrackLibrary_Music(customTrack) : -1;
	const struct NativeTrackRegistry *musicRegistry = NativeTrackLibrary_Current();
	int musicLevel = gGT->levelID;
	if (s_musicPreviewActive && s_musicPreviewCurrent != MUSIC_PREVIEW_MENU)
	{
		retailMusic = s_musicPreviewCurrent;
		level = retailMusic == MUSIC_PREVIEW_CUSTOM ? CRASH_COVE : retailMusic;
		musicRegistry = s_musicPreviewCurrentRegistry;
		musicLevel = NATIVE_TRACK_CUSTOM_ID_BASE;
		customTrack = retailMusic == MUSIC_PREVIEW_CUSTOM ? NativeTrackRegistry_Get(musicRegistry, musicLevel) : NULL;
	}
	if (customTrack != NULL)
	{
		level = retailMusic >= 0 ? retailMusic : CRASH_COVE;
	}
	u8 *arr = (u8 *)&sdata->audioDefaults[7];

	if (arr[1] == 5)
	{
		return 1;
	}
	if (arr[1] > 4)
	{
		return 0;
	}

	// loading state of song (one byte)
	switch (arr[1])
	{
	// Load Level FX Bank
	case 0:
		// unsuccessful
		if (Bank_AssignSpuAddrs() == 0)
		{
			goto PARSE_FINISH;
		}

		// If you're in a Boss Race
		if (IS_BOSS_RACE(gGT->gameMode1))
		{
			if (gGT->bossID >= 6)
			{
				break;
			}

			index = sdata->songBankBossID[AdventureSession_BossIdentity(gGT->bossID)];
		}

		// any driving track
		else if (level < INTRO_RACE_TODAY)
		{
			if (sdata->boolAudioEnabled && customTrack != NULL && retailMusic < 0)
			{
				if (CustomSca_LoadBankFrom(&thisBank, musicRegistry, musicLevel))
				{
					break;
				}
				Platform_Log("[CUSTOM MUSIC] No usable track audio; using default audio\n");
			}
			index = data.levBank_FX[level];
		}

		else if (level == MAIN_MENU_LEVEL)
		{
			index = HOWL_BANK_MENU;
		}

		// If you're drawing Any% ending cutscene
		else if (level == OXIDE_ENDING)
		{
			index = 0x23;
		}

		// If you're drawing 100% ending cutscene
		else if (level == OXIDE_TRUE_ENDING)
		{
			index = 0x24;
		}

		// if you're drawing credits
		else if (level == CREDITS_CRASH)
		{
			index = 0x25;
		}

		// go to next stage
		else
		{
			break;
		}

		Bank_Load(index, &thisBank);

		// go to next stage
		break;

	// Finish Song Bank, Start Default8 Bank
	case 1:
		// unsuccessful
		if (Bank_AssignSpuAddrs() == 0)
		{
			goto PARSE_FINISH;
		}
		s_scaServing = 0;

		sdata->bankCount = 0;
		sdata->bankPodiumStage = 0;
		sdata->bankLoad54 = 0;

		// if not driving track, skip
		if (level >= GEM_STONE_VALLEY)
		{
			break;
		}

		uVar4 = gGT->gameMode1;

		if (

		    // If this is a race with 8 drivers

		    (
		        // If you're in Adventure Mode
		        (uVar4 & ADVENTURE_MODE) != 0 &&

		        // Not in any of these...
		        // Boss Race or Adventure Arena
		        // Or Crystal Challenge or Relic Race
		        ((uVar4 & 0x8c100000) == 0) &&

		        // If not purple gem cup
		        (((uVar4 & ADVENTURE_CUP) == 0) || (gGT->cup.cupID != CUP_ID_PURPLE_GEM))

		            ) ||

		    ((uVar4 & ARCADE_MODE) != 0))
		{
			// Load bank with 8 drivers
			Bank_Load(54, &thisBank);
			sdata->bankLoad54 = 1;
		}

		// go to next stage
		break;

	// Finish Default8 Bank, start Character Bank
	case 2:

		if (Bank_AssignSpuAddrs() == 0)
		{
			goto PARSE_FINISH;
		}

		// If you're on any Arcade or Battle map
		if (level < GEM_STONE_VALLEY)
		{
			// If you're not in Adventure Cup
			if (((gGT->gameMode1 & ADVENTURE_MODE) == 0) ||

			    // If you're not in Adventure Cup
			    ((gGT->gameMode1 & ADVENTURE_CUP) == 0) ||

			    // If this is not the purple gem cup
			    (gGT->cup.cupID != CUP_ID_PURPLE_GEM))
			{
				// numPlyrCurrGame
				if (sdata->bankCount < Music_CharacterBankCount(gGT))
				{
					if (
					    // if bank of 8 drivers is loaded
					    (sdata->bankLoad54 != 0) &&

					    // if characterID is part of original 8
					    (data.characterIDs[sdata->bankCount] < PINSTRIPE))
					{
						// skip load bank
						goto LAB_8002e178;
					}

					// load bank for character
					index = data.characterIDs[sdata->bankCount] + 0x37;
					goto LOAD_BANK;
				}
			}

			// if purple gem cup
			else
			{
				// load 5 banks, one for each driver
				if (sdata->bankCount < 5)
				{
					index = data.characterIDs[sdata->bankCount] + 0x37;

				LOAD_BANK:

					Bank_Load(index, &thisBank);

				LAB_8002e178:
					sdata->bankCount = sdata->bankCount + 1;
					goto PARSE_FINISH;
				}
			}
		}

		// if adventure arena
		else if (level < INTRO_RACE_TODAY)
		{
			if (sdata->bankCount == 0)
			{
				if ((sdata->bankLoad54 != 0) ||

				    // characterID is special character
				    (PURA < data.characterIDs[0]))
				{
					goto LAB_8002e178;
				}

				// bank = characterID + 0x37
				index = data.characterIDs[0] + 0x37;

				// load bank
				goto LOAD_BANK;
			}

			// if no podium reward, or all podium banks
			// are loaded, then go to next "case 3:" stage
			if (gGT->podiumRewardID == NOFUNC)
			{
				break; // 0
			}
			if (sdata->bankPodiumStage >= 3)
			{
				break;
			}

			switch (sdata->bankPodiumStage)
			{
			case 0:
				bVar1 = gGT->podium_modelIndex_First;
				break;

			case 1:
				if (gGT->podium_modelIndex_Second == 0)
				{
					goto PODIUM_STAGE_DONE;
				}

				bVar1 = gGT->podium_modelIndex_Second;
				break;

			default:
				if (gGT->podium_modelIndex_Third == 0)
				{
					goto PODIUM_STAGE_DONE;
				}

				bVar1 = gGT->podium_modelIndex_Third;
				break;
			}

			Bank_Load((u16)(bVar1 - 88), &thisBank);

		PODIUM_STAGE_DONE:
			sdata->bankPodiumStage++;
			goto PARSE_FINISH;
		}
		break;

	// Finish Character Bank, Start Level Song Bank
	case 3:

		if (Bank_AssignSpuAddrs() == 0)
		{
			goto PARSE_FINISH;
		}

		// If you're in a Boss Race
		// 0x80000000
		if (IS_BOSS_RACE(gGT->gameMode1))
		{
			if (gGT->bossID >= 6)
			{
				break;
			}

			index = HOWL_SONG_BOSS_RACE;
		}

		// any level you can drive on
		else if (level < INTRO_RACE_TODAY)
		{
			if (CustomSca_SetSong())
			{
				break;
			}
			// Set Song ID depending on track
			index = data.levBank_Song[level];
		}

		else if (level == MAIN_MENU_LEVEL)
		{
			index = HOWL_SONG_MAIN_MENU;
		}

		else if (level == INTRO_RACE_TODAY)
		{
			index = HOWL_SONG_INTRO_RACE;
		}

		else if (level == NAUGHTY_DOG_CRATE)
		{
			index = HOWL_SONG_ND_CRATE;
		}

		// any%
		else if (level == OXIDE_ENDING)
		{
			index = HOWL_SONG_OXIDE_END;
		}

		// 100% ending
		else if (level == OXIDE_TRUE_ENDING)
		{
			index = HOWL_SONG_OXIDE_TRUE;
		}

		else if (level == CREDITS_CRASH)
		{
			index = HOWL_SONG_CREDITS;
		}

		else
		{
			break;
		}

		howl_SetSong(index);
		break;

	// Finish Level Song Bank
	case 4:

		if (howl_LoadSong() == 0 || !Bank_FinishDriverVoices())
		{
			goto PARSE_FINISH;
		}
		if (sdata->chaosSettings.armed && (gGT->gameMode1 & TIME_TRIAL) == 0 &&
		    level < GEM_STONE_VALLEY)
		{
			Bank_EnsureOtherFX(HOWL_SFX_SWISH);
		}

		// go to next stage
		break;

	default:
		return 0;
	}

	// loading state of song (one byte)
	arr[1]++;

PARSE_FINISH:
	// state == 5 is finished.
	// if false, function failed.
	return (arr[1] == 5);
}

void MusicPreview_Request(int retail, const struct NativeTrackMetadata *track)
{
	if (!sdata->boolAudioEnabled) { return; }
	int wanted = track != NULL ? MUSIC_PREVIEW_CUSTOM : retail;
	const char *path = track != NULL && track->scaPath != NULL ? track->scaPath : "";
	if (wanted == s_musicPreviewWanted && strcmp(path, s_musicPreviewWantedPath) == 0 && s_musicPreviewActive) { return; }
	struct NativeTrackRegistry *registry = NULL;
	if (track != NULL)
	{
		registry = NativeTrackRegistry_Create();
		if (registry == NULL || !NativeTrackRegistry_Add(registry, track, NULL))
		{
			NativeTrackRegistry_Destroy(registry);
			return;
		}
	}
	NativeTrackRegistry_Destroy(s_musicPreviewWantedRegistry);
	s_musicPreviewWantedRegistry = registry;
	s_musicPreviewWanted = wanted;
	snprintf(s_musicPreviewWantedPath, sizeof(s_musicPreviewWantedPath), "%s", path);
	s_musicPreviewActive = 1;
}

void MusicPreview_Restore(void)
{
	if (!s_musicPreviewActive) { return; }
	NativeTrackRegistry_Destroy(s_musicPreviewWantedRegistry);
	s_musicPreviewWantedRegistry = NULL;
	s_musicPreviewWanted = MUSIC_PREVIEW_MENU;
	s_musicPreviewWantedPath[0] = '\0';
}

int MusicPreview_Busy(void)
{
	return s_musicPreviewActive;
}

void MusicPreview_Update(void)
{
	if (!s_musicPreviewActive) { return; }
	if (s_musicPreviewLoading)
	{
		if (!Music_AsyncParseBanks()) { return; }
		s_musicPreviewLoading = 0;
		if (s_musicPreviewCurrent == s_musicPreviewWanted &&
		    strcmp(s_musicPreviewCurrentPath, s_musicPreviewWantedPath) == 0)
		{
			Music_Adjust(CSEQ_SONG_LEVEL, 0, NULL, 0);
			if (s_musicPreviewCurrent == MUSIC_PREVIEW_MENU)
			{
				s_musicPreviewActive = 0;
				NativeTrackRegistry_Destroy(s_musicPreviewCurrentRegistry);
				s_musicPreviewCurrentRegistry = NULL;
			}
		}
	}
	if (s_musicPreviewCurrent == s_musicPreviewWanted &&
	    strcmp(s_musicPreviewCurrentPath, s_musicPreviewWantedPath) == 0)
	{
		if (s_musicPreviewCurrent == MUSIC_PREVIEW_MENU) { s_musicPreviewActive = 0; }
		return;
	}
	Music_Stop();
	CseqMusic_StopAll();
	NativeTrackRegistry_Destroy(s_musicPreviewCurrentRegistry);
	s_musicPreviewCurrentRegistry = s_musicPreviewWantedRegistry;
	s_musicPreviewWantedRegistry = NULL;
	s_musicPreviewCurrent = s_musicPreviewWanted;
	snprintf(s_musicPreviewCurrentPath, sizeof(s_musicPreviewCurrentPath), "%s", s_musicPreviewWantedPath);
	Music_LoadBanks();
	s_musicPreviewLoading = 1;
}

void Music_SetDefaults(void)
{
	// no music playing
	sdata->cseqBoolPlay = false;
	sdata->cseqHighestIndex = -1;
	sdata->cseqTempo = 0;
	// NOTE(aalhendi): Retail leaves the return delay slot empty after these stores.
	CTR_PSX_MEMORY_BARRIER();
}

// param_1 - SongID (playing)
// param_2 - deltaBPM
// param_3 - 8008d068 for AdvHub
// param_4 - songSetActiveBits
void Music_Adjust(u32 songID, int newTempo, struct SongSet *set, u32 songSetActiveBits)
{
	songID &= 0xffff;

	// if cseq music can play
	if (sdata->cseqBoolPlay != 0)
	{
		if (sdata->cseqHighestIndex == songID)
		{
			// if tempo has changed
			if (sdata->cseqTempo != newTempo)
			{
				CseqMusic_ChangeTempo(sdata->cseqHighestIndex, newTempo);
				sdata->cseqTempo = newTempo;
			}
		}
		else
		{
			CseqMusic_Stop(sdata->cseqHighestIndex);
		}
	}

	// if new SongID
	if (sdata->cseqHighestIndex != songID)
	{
		//  (loopAtEnd)
		CseqMusic_Start(songID, newTempo, set, songSetActiveBits, 1);

		sdata->cseqBoolPlay = true;

		// set active SongID and tempo
		sdata->cseqHighestIndex = songID;
		sdata->cseqTempo = newTempo;
	}
}

// happens during "FINAL LAP!"
void Music_LowerVolume(void)
{
	u32 setVolume;

	if (sdata->cseqBoolPlay != 0)
	{
		// 50% volume
		setVolume = 150;

		if ((u32)(sdata->cseqHighestIndex - 1) >= 2)
		{
			// 25% volume
			setVolume = 90;
		}

		CseqMusic_ChangeVolume(sdata->cseqHighestIndex & 0xffff, setVolume, 8);
	}
}

// after "FINAL LAP!" is done
void Music_RaiseVolume(void)
{
	u32 setVolume;

	if (sdata->cseqBoolPlay != 0)
	{
		// 100% volume
		setVolume = 255;

		if ((u32)(sdata->cseqHighestIndex - 1) >= 2)
		{
			// 75% volume
			setVolume = 190;
		}

		CseqMusic_ChangeVolume(sdata->cseqHighestIndex & 0xffff, setVolume, 8);
	}
}

void Music_Restart(void)
{
	// if cseq music is playing
	if (sdata->cseqBoolPlay != 0)
	{
		CseqMusic_Restart(sdata->cseqHighestIndex, 8);
	}
}

void Music_Stop(void)
{
	// quit if no music is playing
	if (sdata->cseqBoolPlay == 0)
	{
		return;
	}

	CseqMusic_Stop(sdata->cseqHighestIndex & 0xffff);

	sdata->cseqBoolPlay = 0;
	sdata->cseqHighestIndex = -1;
}

void Music_Start(u32 songID)
{
	sdata->cseqBoolPlay = true;

	// set highest song index
	sdata->cseqHighestIndex = songID & 0xffff;
	// NOTE(aalhendi): Keep the final store before retail's empty return delay slot.
	CTR_PSX_MEMORY_BARRIER();
}

void Music_End(void)
{
	sdata->cseqBoolPlay = false;

	// no songs are playing
	sdata->cseqHighestIndex = -1;
	// NOTE(aalhendi): Keep the final store before retail's empty return delay slot.
	CTR_PSX_MEMORY_BARRIER();
}

u32 Music_GetHighestSongPlayIndex(void)
{
	// 0xffff - no cseq music
	// 0x0000 - song[0] (level music)
	// 0x0001 - song[1] (game aku)

	// "could" be 2 from [2] (menu aku),
	// but the game never sets it

	return sdata->cseqHighestIndex;
}
