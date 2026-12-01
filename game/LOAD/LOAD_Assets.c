#include <common.h>
#include <custom-characters/character_resources.h>

// The AI roster and the extended-multiplayer grid follow the shared race-field
// rules, so the loader and the driver spawner cannot disagree on the field size.
#include <race_field.h>
#include "LOAD_Roster.h"
#include "LOAD_CharacterDetail.h"
#include <game/custom-characters/character_records.h>

#if defined(CTR_INTERNAL)
#include <platform/native_checkpoint.h>
#include <platform/config/native_config.h>
#endif

// The Purple Gem Cup fields the bosses of four of its tracks instead of a normal AI
// lineup, in this order.
static const s16 LOAD_PurpleGemCupBosses[LOAD_2P_AI_SET_RACER_COUNT] = {
	RIPPER_ROO,
	PAPU_PAPU,
	KOMODO_JOE,
	PINSTRIPE,
};

static b32 LOAD_IsRandomBotSelectionEnabled(void)
{
	int mode = g_config.botSelectionMode;
	return mode == BOT_SELECTION_RANDOM_UNLOCKED || mode == BOT_SELECTION_RANDOM_ALL;
}

static void LOAD_ShuffleRoster(struct LOAD_Roster *roster)
{
	for (int i = roster->count - 1; i > 0; i--)
	{
		int swapIndex = (u32)RngDeadCoed(&sdata->advRng) % (i + 1);
		struct LOAD_RosterEntry entry = roster->entries[i];
		roster->entries[i] = roster->entries[swapIndex];
		roster->entries[swapIndex] = entry;
	}
}

// The hub keeps the Adventure co-op partner in driver slot 1 while the tracker
// still counts a single player, so the human drivers are not always the players
// of the current game.
// A Time Trial against the human ghost keeps its custom character, as driver 1.
static bool LOAD_RacesHumanGhost(void)
{
	return (sdata->gGT->gameMode1 & TIME_TRIAL) != 0 && sdata->boolReplayHumanGhost && sdata->ptrGhostTapePlaying != NULL;
}

static int LOAD_HumanDriverSlotCount(void)
{
	struct GameTracker *gGT = sdata->gGT;

	if ((gGT->gameMode1 & ADVENTURE_ARENA) != 0 && sdata->advMultiplayer.numPlayers > 1)
	{
		return sdata->advMultiplayer.numPlayers;
	}

	return gGT->numPlyrCurrGame;
}

// A boss race is one racer per player plus the boss, so the boss drives in the
// first driver slot past the players. Retail only ever plays a boss race solo,
// where that is the second slot, so a solo race keeps the boss where it always was.
int LOAD_AdventureBossDriverSlot(void)
{
	int playerCount = LOAD_HumanDriverSlotCount();

	if (playerCount > ADV_MULTIPLAYER_DEFAULT_PLAYERS)
	{
		return playerCount;
	}

	return LOAD_ADVENTURE_BOSS_DRIVER_SLOT_SOLO;
}

// Only a co-op boss race changes who occupies the AI driver slots; a solo boss
// race keeps the layout it has always had.
static b32 LOAD_IsAdventureCoopBossRace(void)
{
	return (sdata->gGT->gameMode1 & ADVENTURE_BOSS) != 0 &&
	       LOAD_AdventureBossDriverSlot() > LOAD_ADVENTURE_BOSS_DRIVER_SLOT_SOLO;
}

// The extended multiplayer option fills every grid slot with a racer, in Arcade
// and in Adventure alike. MainInit_Drivers spawns one driver per racer the roster
// names, so this is the single definition of what the option means for the
// current race: whoever writes character IDs and whoever counts AI slots have to
// agree on it, or the extra slots spawn drivers on IDs nobody assigned.
b32 LOAD_UsesExtendedMultiplayerGrid(void)
{
	struct GameTracker *gGT = sdata->gGT;

	return RaceField_UsesExtendedGrid(gGT->gameMode1, gGT->cup.cupID, g_config.extendedMultiplayer);
}

// Retail ran the Purple Gem Cup solo and wrote the bosses to driver slots 1-4.
// Split-screen puts a human in slot 1, so the bosses take the slots after the humans,
// which is where MainInit_Drivers spawns the cup's AI from.
static void LOAD_SelectPurpleGemCupBosses(void)
{
	for (int bossIndex = 0; bossIndex < LOAD_2P_AI_SET_RACER_COUNT; bossIndex++)
	{
		data.characterIDs[LOAD_HumanDriverSlotCount() + bossIndex] = LOAD_PurpleGemCupBosses[bossIndex];
	}
}

static b32 LOAD_IsCharacterUsedByPlayer(s16 characterID)
{
	for (int playerIndex = 0; playerIndex < LOAD_HumanDriverSlotCount(); playerIndex++)
	{
		if (data.characterIDs[playerIndex] == characterID)
		{
			return true;
		}
	}

	return false;
}

int LOAD_PredictRaceFieldSize(int gameMode1, s32 cupID, int playerCount)
{
	struct LOAD_Roster roster;
	LOAD_RosterPrepareAvailable(&roster, playerCount, LOAD_IsRandomBotSelectionEnabled(),
	                            g_config.botSelectionMode == BOT_SELECTION_RANDOM_UNLOCKED, MM_Characters_IsCharacterUnlocked);
	int racers = RaceField_ConfiguredRacerCount(gameMode1, cupID, playerCount, g_config.extendedMultiplayer,
	                                            g_config.raceKartCount, roster.count);
	LOAD_RosterRelease(&roster);
	return racers;
}

static b32 LOAD_ShouldPreserveRandomBotRoster(void)
{
	struct GameTracker *gGT = sdata->gGT;
	b32 cupRace = (gGT->gameMode1 & ADVENTURE_CUP) != 0 || (gGT->gameMode2 & CUP_ANY_KIND) != 0;

	return cupRace && gGT->cup.trackIndex > 0;
}

// The 1P arcade MPK carries eight driver models: the player plus a fixed
// seven-racer AI set drawn from the base roster. When the player is a base racer
// that set is the other seven base racers, so the pack covers all eight. When
// the player is a boss the set is crash..polar, which leaves LOAD_UNCOVERED_BASE_RACER_ID
// without any model, and a bot drawn from her renders as an invisible ghost.
static b32 LOAD_RacerNeedsStandaloneModel(s16 characterID)
{
	if (characterID >= LOAD_DEFAULT_CHARACTER_COUNT)
	{
		return true;
	}

	return (characterID == LOAD_UNCOVERED_BASE_RACER_ID) && (data.characterIDs[0] >= LOAD_DEFAULT_CHARACTER_COUNT);
}

static int LOAD_SelectRaceBots(int playerCount, int racerCount, int previousCount)
{
	struct LOAD_Roster roster;
	const b32 random = LOAD_IsRandomBotSelectionEnabled();
	const b32 unlockedOnly = g_config.botSelectionMode == BOT_SELECTION_RANDOM_UNLOCKED;
	LOAD_RosterPrepareAvailable(&roster, playerCount, random, unlockedOnly, MM_Characters_IsCharacterUnlocked);
	int next = playerCount;
	// Keep the eligible prefix in later cup rounds so points remain attached to
	// the same racers. A restart reuses the loaded models without selecting again.
	if (random && LOAD_ShouldPreserveRandomBotRoster())
	{
		while (next < racerCount && next < previousCount && LOAD_RosterRetainDriver(&roster, next))
		{
			next++;
		}
	}
	if (random && next < racerCount)
	{
		LOAD_ShuffleRoster(&roster);
	}

	// A random draw races any member of each family; predetermined bots stay retail.
	for (int i = 0; i < roster.count && next < racerCount; i++)
	{
		struct LOAD_RosterEntry entry = roster.entries[i];
		if (random)
		{
			entry = LOAD_RosterMember(&entry, (int)((u32)RngDeadCoed(&sdata->advRng) % (u32)LOAD_RosterMemberCount(&entry)));
		}
		LOAD_RosterSelectDriver(&entry, next++);
	}
	LOAD_RosterRelease(&roster);
	return next;
}

static int LOAD_QueueRaceBotModels(struct BigHeader *bigfile, int playerCount, int racerCount, b32 usesTwoPlayerPack)
{
	s16 standaloneCharacterIDs[RACE_FIELD_CONFIG_MAX_RACERS];
	int standaloneDriverIDs[RACE_FIELD_CONFIG_MAX_RACERS];
	int standaloneCharacterCount = 0;

	for (int i = playerCount; i < racerCount; i++)
	{
		s16 characterID = data.characterIDs[i];
		if (usesTwoPlayerPack || LOAD_RacerNeedsStandaloneModel(characterID))
		{
			bool prepared = false;
			for (int index = 0; index < standaloneCharacterCount; index++)
			{
				if (standaloneCharacterIDs[index] == characterID) { prepared = true; break; }
			}
			if (prepared) { continue; }
			standaloneDriverIDs[standaloneCharacterCount] = i;
			standaloneCharacterIDs[standaloneCharacterCount++] = characterID;
		}
	}

	int modelFileIndex = standaloneCharacterCount > 0 ? LOAD_CharacterModelFile(standaloneDriverIDs[0], sdata->levelLOD) : BI_RACERMODELMED;
	const int queued = LOAD_QueueExtraCharacterModels(bigfile, standaloneCharacterIDs, standaloneCharacterCount, modelFileIndex);
	return queued < standaloneCharacterCount ? standaloneDriverIDs[queued] : racerCount;
}

void LOAD_RunPtrMap(char *origin, int *patchArr, int numPtrs)
{
	int *ptrCurrOffset = patchArr;

	for (ptrCurrOffset = &patchArr[0]; ptrCurrOffset < &patchArr[numPtrs]; ptrCurrOffset++)
	{
		int offset = (*ptrCurrOffset >> 2) << 2;
		*(int *)&origin[offset] = *(int *)&origin[offset] + (int)origin;
#if defined(CTR_INTERNAL)
		NativeCheckpoint_RegisterPointerSlot(&origin[offset]);
#endif
	}
}

static int LOAD_SelectRobots2P(int p1, int p2)
{
	int setIndex;
	u8 *robotSet;
	b32 boolFoundRepeat = false;

	// 8 sets, but only check 7 because the last is the Gem Cups pack (4 bosses).
	for (setIndex = 0; setIndex < LOAD_2P_AI_SET_COUNT; setIndex++)
	{
		robotSet = data.characterIDs_2P_AIs[setIndex];

		boolFoundRepeat = false;
		for (int racerIndex = 0; racerIndex < LOAD_2P_AI_SET_RACER_COUNT; racerIndex++)
		{
			if ((robotSet[racerIndex] == p1) || (robotSet[racerIndex] == p2))
			{
				boolFoundRepeat = true;
				break;
			}
		}

		if (!boolFoundRepeat)
		{
			break;
		}
	}

	if (setIndex >= LOAD_2P_AI_SET_COUNT)
	{
		return -1;
	}

	data.characterIDs[2] = robotSet[0];
	data.characterIDs[3] = robotSet[1];
	data.characterIDs[4] = robotSet[2];
	data.characterIDs[5] = robotSet[3];
	return setIndex;
}

void LOAD_Robots2P(struct BigHeader *bigfile, int p1, int p2, void (*callback)(struct LoadQueueSlot *))
{
	int setIndex = LOAD_SelectRobots2P(p1, p2);
	if (setIndex < 0)
	{
		return;
	}

	LOAD_AppendQueue(bigfile, LT_GETADDR, BI_2PARCADEPACK + setIndex, NULL, callback);
}

void LOAD_Robots1P(int characterID)
{
	int nextCharacterID = 0;

	data.characterIDs[0] = characterID;

	for (int driverID = LOAD_HumanDriverSlotCount(); driverID < LOAD_CHARACTER_ID_COUNT; driverID++)
	{
		while (LOAD_IsCharacterUsedByPlayer(nextCharacterID))
		{
			nextCharacterID++;
		}

		data.characterIDs[driverID] = nextCharacterID++;
	}
}

static void (*const LOAD_DriverMPK_SetPointer)(struct LoadQueueSlot *) = LOAD_QUEUE_CALLBACK_SET_POINTER;

static int LOAD_QueueDriverMPK(struct BigHeader *bigfile, int levelLOD, void (*callback)(struct LoadQueueSlot *))
{
	int i;
	int gameMode1;
	b32 extendedMultiplayerGrid;

	struct GameTracker *gGT = sdata->gGT;
	gameMode1 = gGT->gameMode1;
	extendedMultiplayerGrid = LOAD_UsesExtendedMultiplayerGrid();

	const int players = gGT->numPlyrCurrGame;
	const int previousCount = sdata->loadedRaceFieldSize;
	const b32 configuredGrid = RaceField_UsesConfiguredGrid(gameMode1, gGT->cup.cupID, players, g_config.extendedMultiplayer);
	int racerCount = 0;
	LOAD_ResetExtraCharacterModels();
	LOAD_ResetCharacterModelCache();
	if (configuredGrid)
	{
		racerCount = LOAD_PredictRaceFieldSize(gameMode1, gGT->cup.cupID, players);
		racerCount = LOAD_SelectRaceBots(players, racerCount, previousCount);
	}

	int lastFileIndexMPK;
	if (LOAD_IsAdventureCoopBossRace())
	{
		// A co-op boss race still only runs the players and the boss, so it takes
		// the boss pack a solo race uses instead of an AI roster. This has to be
		// decided before the split-screen branches below, because those hand the
		// AI driver slots to the 2P lineup and would replace the boss.
		// Player 1 keeps the solo boss detail, the partner takes the detail a
		// split-screen racer of their position has everywhere else.
		LOAD_AppendQueue(bigfile, LT_GETADDR, LOAD_CharacterModelFile(0, levelLOD) + data.characterIDs[0], &data.driverModelExtras[0].fileBase,
		                 LOAD_DriverMPK_SetPointer);

		for (i = 1; (i < gGT->numPlyrCurrGame) && (i < LOAD_DRIVER_MODEL_EXTRA_COUNT); i++)
		{
			LOAD_AppendQueue(bigfile, LT_GETADDR, LOAD_CharacterModelFile(i, levelLOD) + data.characterIDs[i], &data.driverModelExtras[i].fileBase,
			                 LOAD_DriverMPK_SetPointer);
		}

		lastFileIndexMPK = BI_TIMETRIALPACK + data.characterIDs[LOAD_AdventureBossDriverSlot()];
		goto QueueLastPack;
	}

	if (RaceField_IsPurpleGemCupRace(gameMode1, gGT->cup.cupID))
	{
		// The cup packs its four bosses into the AI driver slots, so this has to be
		// decided before the split-screen branches below, because those hand those
		// slots to a generic 2P lineup and would replace the bosses.
		// Player 1 keeps the solo cup detail, the partner takes the detail a
		// split-screen racer of their position has everywhere else.
		LOAD_AppendQueue(bigfile, LT_GETADDR, LOAD_CharacterModelFile(0, levelLOD) + data.characterIDs[0], &data.driverModelExtras[0].fileBase,
		                 LOAD_DriverMPK_SetPointer);

		for (i = 1; (i < gGT->numPlyrCurrGame) && (i < LOAD_DRIVER_MODEL_EXTRA_COUNT); i++)
		{
			LOAD_AppendQueue(bigfile, LT_GETADDR, LOAD_CharacterModelFile(i, levelLOD) + data.characterIDs[i], &data.driverModelExtras[i].fileBase,
			                 LOAD_DriverMPK_SetPointer);
		}

		LOAD_SelectPurpleGemCupBosses();

		// pack of four AIs with bosses
		lastFileIndexMPK = BI_2PARCADEPACK + LOAD_PURPLE_GEM_CUP_AI_SET_INDEX;
		goto QueueLastPack;
	}

	if (sdata->highDetailSplitScreenLevel)
	{
		// The 1P arcade pack contains P1 at player quality. Use the standalone
		// slots for P2-P4 instead of redundantly loading P1 again.
		for (i = 1; (i < gGT->numPlyrCurrGame) && (i <= LOAD_DRIVER_MODEL_EXTRA_COUNT); i++)
		{
			LOAD_AppendQueue(bigfile, LT_GETADDR, LOAD_CharacterModelFile(i, levelLOD) + data.characterIDs[i], &data.driverModelExtras[i - 1].fileBase, LOAD_DriverMPK_SetPointer);
		}

		if (!configuredGrid && (players == 2) && (LOAD_SelectRobots2P(data.characterIDs[0], data.characterIDs[1]) < 0))
		{
			return racerCount;
		}

		lastFileIndexMPK = BI_1PARCADEPACK + data.characterIDs[0];
		goto QueueLastPack;
	}

	// 3P/4P
	if ((u32)(levelLOD - LOAD_LEVEL_LOD_3P) < LOAD_LEVEL_LOD_3P4P_COUNT)
	{
		if (extendedMultiplayerGrid)
		{
			// P1 and all AI models come from the arcade pack. The standalone slots
			// provide the remaining human selections at multiplayer LOD.
			for (i = 1; i < gGT->numPlyrCurrGame; i++)
			{
				// low lod CTR model
				LOAD_AppendQueue(bigfile, LT_GETADDR, LOAD_CharacterModelFile(i, levelLOD) + data.characterIDs[i], &data.driverModelExtras[i - 1].fileBase,
				                 LOAD_DriverMPK_SetPointer);
			}

			lastFileIndexMPK = BI_1PARCADEPACK + data.characterIDs[0];
		}
		else
		{
			for (i = 0; i < LOAD_DRIVER_MODEL_EXTRA_COUNT; i++)
			{
				LOAD_AppendQueue(bigfile, LT_GETADDR, LOAD_CharacterModelFile(i, levelLOD) + data.characterIDs[i], &data.driverModelExtras[i].fileBase,
				                 LOAD_DriverMPK_SetPointer);
			}
			// load 4P MPK of fourth player
			lastFileIndexMPK = BI_4PARCADEPACK + data.characterIDs[3];
		}
	}

	else if (levelLOD == LOAD_LEVEL_LOD_1P)
	{
		if ((gameMode1 & (TIME_TRIAL | MAIN_MENU)) == TIME_TRIAL)
		{
			goto LoadHighAndPack;
		}

		if (
		    // adv/cutscene mpk when we just need text from MPK
		    ((gameMode1 & (GAME_CUTSCENE | ADVENTURE_ARENA)) != 0) ||

		    // credits
		    ((gGT->gameMode2 & CREDITS) != 0) ||

		    // adventure character select
		    (gGT->levelID == ADVENTURE_GARAGE))
		{
			lastFileIndexMPK = BI_ADVENTUREPACK + data.characterIDs[0];
			goto QueueLastPack;
		}

		if ((gameMode1 & ADVENTURE_BOSS) != 0)
		{
			goto LoadHighAndPack;
		}

		if (!configuredGrid && ((gameMode1 & (TIME_TRIAL | MAIN_MENU)) != MAIN_MENU))
		{
			LOAD_Robots1P(data.characterIDs[0]);
		}

		// arcade mpk
		lastFileIndexMPK = BI_1PARCADEPACK + data.characterIDs[0];
	}

	else if ((levelLOD == LOAD_LEVEL_LOD_RELIC) || ((gameMode1 & TIME_TRIAL) != 0))
	{
	LoadHighAndPack:
		// Do NOT switch the order to optimize Relic,
		// if HI+IDs[1] and PACK+IDs[0] is loaded,
		// then mask-grab breaks for all characters
		// on Hot Air Skyway (except Crash Bandicoot)

		// Load Player 1 [0]
		LOAD_AppendQueue(bigfile, LT_GETADDR, LOAD_CharacterModelFile(0, levelLOD) + data.characterIDs[0], &data.driverModelExtras[0].fileBase, LOAD_DriverMPK_SetPointer);

		// The relic bundle carries a single level of detail and only ever shipped a
		// model for the first racer, so a co-op relic race has to pull the partner's
		// model in from the standalone multiplayer slots. A time trial only ever has
		// one racer, so this loop is skipped there and its second ID stays the ghost.
		for (i = 1; (i < gGT->numPlyrCurrGame) && (i < LOAD_DRIVER_MODEL_EXTRA_COUNT); i++)
		{
			LOAD_AppendQueue(bigfile, LT_GETADDR, LOAD_CharacterModelFile(i, levelLOD) + data.characterIDs[i], &data.driverModelExtras[i].fileBase, LOAD_DriverMPK_SetPointer);
		}

		// Load boss or ghost [1]
		lastFileIndexMPK = BI_TIMETRIALPACK + data.characterIDs[1];
	}

	// else if (levelLOD == LOAD_LEVEL_LOD_2P)
	else
	{
		if (extendedMultiplayerGrid)
		{
			// P1 and every AI model come from the 1P arcade pack. P2 keeps the
			// normal 2P medium-detail model.
			LOAD_AppendQueue(bigfile, LT_GETADDR, LOAD_CharacterModelFile(1, levelLOD) + data.characterIDs[1], &data.driverModelExtras[0].fileBase,
			                 LOAD_DriverMPK_SetPointer);
			lastFileIndexMPK = BI_1PARCADEPACK + data.characterIDs[0];
			goto QueueLastPack;
		}

		// med models
		for (i = 0; i < LOAD_MED_LOD_DRIVER_MODEL_EXTRA_COUNT; i++)
		{
			// med lod CTR model
			LOAD_AppendQueue(bigfile, LT_GETADDR, LOAD_CharacterModelFile(i, levelLOD) + data.characterIDs[i], &data.driverModelExtras[i].fileBase, LOAD_DriverMPK_SetPointer);
		}

		if (configuredGrid)
		{
			// Use the shared assets without adopting the pack's predefined roster.
			racerCount = LOAD_QueueRaceBotModels(bigfile, players, racerCount, true);
			LOAD_AppendQueue(bigfile, LT_GETADDR, BI_2PARCADEPACK, NULL, callback);
		}
		else
		{
			LOAD_Robots2P(bigfile, data.characterIDs[0], data.characterIDs[1], callback);
		}
		return racerCount;
	}

QueueLastPack:
	if (configuredGrid)
	{
		racerCount = LOAD_QueueRaceBotModels(bigfile, players, racerCount, false);
	}
	LOAD_AppendQueue(bigfile, LT_GETADDR, lastFileIndexMPK, NULL, callback);
	return racerCount;
}

int LOAD_DriverMPK(struct BigHeader *bigfile, int levelLOD, void (*callback)(struct LoadQueueSlot *))
{
	int racerCount = LOAD_QueueDriverMPK(bigfile, levelLOD, callback);
	int humans = LOAD_HumanDriverSlotCount();
	LOAD_RosterFinalize(LOAD_RacesHumanGhost() && humans <= CUSTOM_CHARACTER_GHOST_DRIVER ? CUSTOM_CHARACTER_GHOST_DRIVER + 1 : humans, racerCount);
	return sdata->ptrMPK;
}

#include <platform/text/native_language_disc.h>
#include <platform/text/native_text_runtime.h>

struct LngFile
{
	int numStrings;
	int offsetToPtrArr;
	char strings[1];
};

static u8 *s_languageEnglishRaw;
static u32 s_languageEnglishSize;
static int s_languageRetailDiscActive;

int LOAD_RetailDiscActive(void) { return s_languageRetailDiscActive; }

const char *LOAD_LanguageSelfName(int slot)
{
	if (slot == NATIVE_LANGUAGE_ENGLISH)
	{
		return NativeLanguageDisc_TextString(s_languageEnglishRaw, s_languageEnglishSize, LNG_ENGLISH);
	}
	return NativeLanguageDisc_SelfName(slot);
}

static void LOAD_InstallLanguageTable(void)
{
	struct LngFile *file = sdata->lngFile;
	char **strings = (char **)((u8 *)file + file->offsetToPtrArr);
	for (int i = 0; i < file->numStrings; i++)
	{
		strings[i] = (char *)((u32)strings[i] + (u32)file);
	}
	sdata->numLngStrings = file->numStrings;
	sdata->lngStrings = strings;
}

// param_1 - Pointer to "cd position of bigfile"
// param_2 - language index - 0 ja, 1 en, 2 en2, 3 fr, 4 de, 5 it, 6 es, 7 ne
int LOAD_LangFile(int bigfilePtr, int lang)
{
	struct LngFile *lngFile;
	struct BigHeader *bigfile = (struct BigHeader *)bigfilePtr;
	u32 size;

	if (bigfile == NULL || lang < 0 || lang >= 8 || BI_LANGUAGEFILE + lang >= bigfile->numEntry)
	{
		return 0;
	}
	struct BigEntry *entries = BIG_GETENTRY(bigfile);
	int fileSize = entries[BI_LANGUAGEFILE + lang].size;
	if (fileSize <= 0 || fileSize > sdata->langBufferSize)
	{
		return 0;
	}
	u32 allocation = ((u32)fileSize + LOAD_CD_DATA_SECTOR_ROUND_MASK) & ~(u32)LOAD_CD_DATA_SECTOR_ROUND_MASK;
	void *readBuffer = malloc(allocation);
	if (readBuffer == NULL)
	{
		return 0;
	}
	lngFile = LOAD_ReadFile_ex(bigfile, LT_SETADDR, BI_LANGUAGEFILE + lang, readBuffer, &size, NULL);
	if (lngFile == NULL || size != (u32)fileSize)
	{
		free(readBuffer);
		return 0;
	}
	if (lang == 1 && s_languageEnglishRaw == NULL)
	{
		s_languageEnglishRaw = malloc(size);
		if (s_languageEnglishRaw != NULL)
		{
			memcpy(s_languageEnglishRaw, readBuffer, size);
			s_languageEnglishSize = size;
		}
	}
	if (sdata->lngFile == 0)
	{
		sdata->lngFile = MEMPACK_AllocMem(sdata->langBufferSize, NULL /* "lang buffer" */);
	}
	if (sdata->lngFile == NULL)
	{
		free(readBuffer);
		return 0;
	}
	memcpy(sdata->lngFile, readBuffer, size);
	free(readBuffer);
	LOAD_InstallLanguageTable();
	return 1;
}

// Installs a validated European table or restores the cached base English table.
enum
{
	LOAD_LANGUAGE_US_STRING_COUNT = LNG_RETAIL_STRING_COUNT,
	LOAD_LANGUAGE_PAL_REQUIRED_COUNT = LOAD_LANGUAGE_US_STRING_COUNT + 3,
};

int LOAD_ApplyLanguage(int slot)
{
	if (slot == 1)
	{
		s_languageRetailDiscActive = 0;
		if (s_languageEnglishRaw == NULL || sdata->lngFile == NULL)
		{
			return LOAD_LangFile((int)sdata->ptrBigfile1, slot);
		}
		memcpy(sdata->lngFile, s_languageEnglishRaw, s_languageEnglishSize);
		LOAD_InstallLanguageTable();
		return 1;
	}

	u8 *bytes;
	u32 size;
	if (sdata->lngFile == NULL)
	{
		return 0;
	}
	if (!NativeLanguageDisc_ReadText(slot, &bytes, &size))
	{
		return NativeTextRuntime_HasText(slot) && LOAD_ApplyLanguage(NATIVE_LANGUAGE_ENGLISH);
	}
	struct LngFile *source = (struct LngFile *)bytes;
	if (size > (u32)sdata->langBufferSize || source->numStrings < LOAD_LANGUAGE_PAL_REQUIRED_COUNT)
	{
		free(bytes);
		return NativeTextRuntime_HasText(slot) && LOAD_ApplyLanguage(NATIVE_LANGUAGE_ENGLISH);
	}
	memcpy(sdata->lngFile, bytes, size);
	free(bytes);
	struct LngFile *loaded = sdata->lngFile;
	char **strings = (char **)((u8 *)loaded + loaded->offsetToPtrArr);
	for (int i = 0; i < LOAD_LANGUAGE_US_STRING_COUNT; i++)
	{
		strings[i] = (char *)((u32)strings[NativeLanguageDisc_PalIndex(i)] + (u32)loaded);
	}
	sdata->numLngStrings = LOAD_LANGUAGE_US_STRING_COUNT;
	sdata->lngStrings = strings;
	s_languageRetailDiscActive = 1;
	return 1;
}

int LOAD_GetBigfileIndex(u32 levelID, int lod, int fileIndexInGroup)
{
	if (levelID < NITRO_COURT)
	{
		return BI_ARCADETRACKS + levelID * LOAD_TRACK_FILES_PER_LOD_GROUP + sdata->levBigLodIndex[lod - 1] + fileIndexInGroup;
	}

	if ((u32)(levelID - NITRO_COURT) < LOAD_BATTLE_TRACK_COUNT)
	{
		return BI_BATTLETRACKS + (levelID - NITRO_COURT) * LOAD_TRACK_FILES_PER_LOD_GROUP + sdata->levBigLodIndex[lod - 1] + fileIndexInGroup;
	}

	if ((u32)(levelID - INTRO_RACE_TODAY) < LOAD_INTRO_CUTSCENE_COUNT)
	{
		return BI_CUTSCENES_INTRO + (levelID - INTRO_RACE_TODAY) * LOAD_CUTSCENE_FILES_PER_LEVEL + fileIndexInGroup;
	}

	if ((u32)(levelID - OXIDE_ENDING) < LOAD_OUTRO_CUTSCENE_COUNT)
	{
		return BI_CUTSCENES_OUTRO + (levelID - OXIDE_ENDING) * LOAD_OUTRO_FILES_PER_LEVEL + fileIndexInGroup;
	}

	if (levelID == ADVENTURE_GARAGE)
	{
		return BI_MAINMENUFILE + LOAD_MAIN_MENU_GARAGE_FILE_OFFSET + fileIndexInGroup;
	}

	if (levelID == NAUGHTY_DOG_CRATE)
	{
		return BI_NDBOX + fileIndexInGroup;
	}

	if ((u32)(levelID - CREDITS_CRASH) < LOAD_CREDIT_LEVEL_COUNT)
	{
		return BI_CREDITS + (levelID - CREDITS_CRASH) * LOAD_CUTSCENE_FILES_PER_LEVEL + fileIndexInGroup;
	}

	if (levelID == MAIN_MENU_LEVEL)
	{
		return BI_MAINMENUFILE + fileIndexInGroup;
	}

	if (levelID == SCRAPBOOK)
	{
		return BI_SCRAPBOOK + fileIndexInGroup;
	}

	return BI_ADVENTUREHUB + (levelID - GEM_STONE_VALLEY) * LOAD_CUTSCENE_FILES_PER_LEVEL + fileIndexInGroup;
}
