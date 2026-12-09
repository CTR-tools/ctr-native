#ifndef CTR_NATIVE_NAMESPACE_MEMCARD_H
#define CTR_NATIVE_NAMESPACE_MEMCARD_H

#include <chaos/chaos_effect.h>

// Modified from original game
enum MC_STAGE
{
	MC_STAGE_IDLE = 0,
	MC_STAGE_GETINFO = 1,
	MC_STAGE_NEWCARD,

	MC_STAGE_LOAD_PART0_START,
	// MC_STAGE_LOAD_PART1_HEADER = 3,
	MC_STAGE_LOAD_PART2_READ,
	MC_STAGE_LOAD_PART3_CHECK,
	MC_STAGE_LOAD_PART4_READ,
	MC_STAGE_LOAD_PART5_CHECK,

	MC_STAGE_SAVE_PART0_START = 9,
	MC_STAGE_SAVE_PART1_ICON,
	MC_STAGE_SAVE_PART2_WRITE,
	MC_STAGE_SAVE_PART3_DONE,

	MC_STAGE_ERASE_FAIL = 13,
	MC_STAGE_ERASE_PASS = 14,

	MC_STAGE_GHOST_FOUND = 15,
};

enum MC_RETURN
{
	MC_RETURN_IOE = 0,
	MC_RETURN_TIMEOUT = 1,
	MC_RETURN_NOCARD = 2,
	MC_RETURN_NEWCARD = 3,
	MC_RETURN_FULL = 4,
	MC_RETURN_UNFORMATTED = 5,
	MC_RETURN_NODATA = 6,
	MC_RETURN_PENDING = 7,
};

enum MEMCARD_LOAD_FLAGS
{
	MEMCARD_LOAD_SYNC_CHECKSUM = 0x2,
};

enum MEMCARD_SAVE_FLAGS
{
	MEMCARD_SAVE_FORCE_BACKUP_COPY = 0x1,
};

enum MEMCARD_STATUS_FLAGS
{
	MEMCARD_STATUS_NO_BACKUP_COPY = 0x4,
	MEMCARD_STATUS_SYNC_CHECKSUM = 0x8,
};

enum MC_RESULT
{
	MC_RESULT_ERROR_NOCARD = 0,
	MC_RESULT_FULL = 1,
	MC_RESULT_ERROR_TIMEOUT = 2,
	MC_RESULT_NEWCARD = 3,
	MC_RESULT_READY_LOAD = 4,
	MC_RESULT_ERROR_NODATA = 5,
	MC_RESULT_ERROR_UNFORMATTED = 6,
	MC_RESULT_READY_SAVE = 7,
	MC_RESULT_PENDING = 8
};

enum MC_ACTION
{
	MC_ACTION_GetInfo = 1,
	MC_ACTION_Save = 2,
	MC_ACTION_Load = 3,
	MC_ACTION_Format = 4,
	MC_ACTION_Erase = 5,
};

enum MC_SCREEN
{
	MC_SCREEN_WARNING_NOCARD = 0,
	MC_SCREEN_WARNING_UNFORMATTED = 1,
	MC_SCREEN_FORMATTING = 2,
	MC_SCREEN_SAVING = 3,
	MC_SCREEN_LOADING = 4,
	MC_SCREEN_CHECKING = 5,
	MC_SCREEN_ERROR_FULL = 6,
	MC_SCREEN_ERROR_TIMEOUT = 7,
	MC_SCREEN_NULL = 8,
	MC_SCREEN_ERROR_NODATA = 9,
};

enum MemcardFileConstants
{
	// Card data bytes per file: the retail profile, this port's extension in the
	// padding retail left over, and the trailing checksum.
	MEMCARD_FILE_DATA_SIZE = 0x1680,
	MEMCARD_FILE_CHECKSUM_SIZE = 2,
};

enum AdvMultiplayerConstants
{
	ADV_MULTIPLAYER_NO_CHARACTER = -1,
	ADV_MULTIPLAYER_DEFAULT_PLAYERS = 1,
	ADV_MULTIPLAYER_NUM_PLAYERS_MAX = 2,
};

enum HighScoreConstants
{
	MEMCARD_HIGH_SCORE_TRACK_COUNT = 0x12,
	MEMCARD_HIGH_SCORE_MODE_COUNT = 2,
	MEMCARD_HIGH_SCORE_ENTRIES_PER_MODE = 6,
	MEMCARD_HIGH_SCORE_NAME_LENGTH = 18,
	MEMCARD_HIGH_SCORE_DEFAULT_TIME = 0x8c640,
};

enum GameProgressConstants
{
	GAME_PROGRESS_UNLOCK_WORD_COUNT = 2,
	GAME_PROGRESS_CUP_COUNT = 4,
	GAME_PROGRESS_CUP_DIFFICULTY_COUNT = 3,
	GAME_PROGRESS_CUP_WIN_COUNT = GAME_PROGRESS_CUP_COUNT * GAME_PROGRESS_CUP_DIFFICULTY_COUNT,
	GAME_PROGRESS_CUP_CURRENT_WIN_FIRST_BIT = 0x0c,
	GAME_PROGRESS_CUP_PREVIOUS_WIN_OFFSET = GAME_PROGRESS_CUP_WIN_COUNT,
	ADV_OXIDE_FINAL_RELIC_COUNT = 18,
	MEMCARD_ADV_PROFILE_COUNT = 4,
	MEMCARD_PROFILE_VERSION = -18,
};

// 0x18 (24) bytes each
struct HighScoreEntry
{
	u32 time;
	char name[MEMCARD_HIGH_SCORE_NAME_LENGTH];
	u16 characterID;
};

// 0x124 bytes each
struct HighScoreTrack
{
	// Time Trial, then Relic Race: best lap followed by five best race times.
	// The Relic Race lap entry is initialized but not displayed.
	struct HighScoreEntry scoreEntry[MEMCARD_HIGH_SCORE_MODE_COUNT][MEMCARD_HIGH_SCORE_ENTRIES_PER_MODE];

#define TT_NTROPY_OPEN   0x1
#define TT_NTROPY_BEATEN 0x2
#define TT_NOXIDE_BEATEN 0x4

	u32 timeTrialFlags;
};

struct GameProgress
{
	// FUN_80026bf0 shows a memset on a structure
	// which must be this structure here

	// 8008e6e8
	u32 unknown;

	// 8008e6ec
	// characters, tracks, cups, scrapbook
	u32 unlocks[GAME_PROGRESS_UNLOCK_WORD_COUNT];

	// 8008e6f4 -- 0x1488 bytes large
	struct HighScoreTrack highScoreTracks[MEMCARD_HIGH_SCORE_TRACK_COUNT];
};

#define MEMCARD_BIT_WORD(bitIndex) ((bitIndex) >> 5)
#define MEMCARD_BIT_MASK(bitIndex) (1u << ((bitIndex) & 0x1f))

enum GameProgressUnlockBitIndex
{
	GAME_UNLOCK_BIT_TURBO_TRACK = 1,
	GAME_UNLOCK_BIT_PARKING_LOT = 2,
	GAME_UNLOCK_BIT_NORTH_BOWL = 3,
	GAME_UNLOCK_BIT_LAB_BASEMENT = 4,
	GAME_UNLOCK_BIT_BOSS_CHARACTER_FIRST = 7,
	GAME_UNLOCK_BIT_SCRAPBOOK = 36,
};

enum GameProgressUnlockMask
{
	GAME_UNLOCK_TURBO_TRACK_MASK = MEMCARD_BIT_MASK(GAME_UNLOCK_BIT_TURBO_TRACK),
	GAME_UNLOCK_TRACKS_MASK = MEMCARD_BIT_MASK(GAME_UNLOCK_BIT_TURBO_TRACK) | MEMCARD_BIT_MASK(GAME_UNLOCK_BIT_PARKING_LOT) |
	                          MEMCARD_BIT_MASK(GAME_UNLOCK_BIT_NORTH_BOWL) | MEMCARD_BIT_MASK(GAME_UNLOCK_BIT_LAB_BASEMENT),
};

enum AdvMaskHintId
{
	ADV_MASK_HINT_ID_WELCOME_TO_ARENA = 0,
	ADV_MASK_HINT_ID_USING_WARP_PAD = 1,
	ADV_MASK_HINT_ID_NEED_MORE_TROPHIES = 2,
	ADV_MASK_HINT_ID_NEED_FOUR_TROPHIES_FOR_BOSS = 3,
	ADV_MASK_HINT_ID_NEED_FOUR_KEYS_FOR_OXIDE = 4,
	ADV_MASK_HINT_ID_MUST_HAVE_ONE_BOSS_KEY = 5,
	ADV_MASK_HINT_ID_SAVE_LOAD_SCREEN = 6,
	ADV_MASK_HINT_ID_NEW_WORLD_GREETING = 7,
	ADV_MASK_HINT_ID_TROPHY_AWARDED = 0x0c,
	ADV_MASK_HINT_ID_KEY_AWARDED = 0x0d,
	ADV_MASK_HINT_ID_HANG_TIME_TURBO = 0x0e,
	ADV_MASK_HINT_ID_POWER_SLIDE = 0x0f,
	ADV_MASK_HINT_ID_TURBO_BOOST = 0x10,
	ADV_MASK_HINT_ID_BRAKE_SLIDE = 0x11,
	ADV_MASK_HINT_ID_MUST_HAVE_TWO_BOSS_KEYS = 0x12,
	ADV_MASK_HINT_ID_RELIC_AWARDED = 0x13,
	ADV_MASK_HINT_ID_CTR_TOKEN_AWARDED = 0x14,
	ADV_MASK_HINT_ID_GEM_AWARDED = 0x15,
	ADV_MASK_HINT_ID_WUMPA_FRUIT = 0x16,
	ADV_MASK_HINT_ID_TNT = 0x17,
	ADV_MASK_HINT_ID_MAP_INFORMATION = 0x18,
	ADV_MASK_HINT_ID_COLLECT_EVERY_CRYSTAL = 0x19,
	ADV_MASK_HINT_ID_CTR_TOKEN_CHALLENGE = 0x1a,
	ADV_MASK_HINT_ID_GEM_CUPS_CHALLENGE = 0x1b,
	ADV_MASK_HINT_ID_MUST_GET_10_RELICS = 0x1c,
	ADV_MASK_HINT_ID_RELIC_CHALLENGE = 0x1d,
	ADV_MASK_HINT_UKA_UKA_XA_OFFSET = 0x1f,
};

enum AdvRewardBitIndex
{
	ADV_REWARD_FIRST_TROPHY = 0x06,
	ADV_REWARD_FIRST_SAPPHIRE_RELIC = 0x16,
	ADV_REWARD_FIRST_GOLD_RELIC = 0x28,
	ADV_REWARD_FIRST_PLATINUM_RELIC = 0x3a,
	ADV_REWARD_FIRST_CTR_TOKEN = 0x4c,
	ADV_REWARD_BOSS_KEY_HUB_ID_BASE = 0x5d,
	ADV_REWARD_FIRST_BOSS_KEY = 0x5e,
	ADV_REWARD_BEAT_OXIDE_FIRST_BOSS = ADV_REWARD_FIRST_BOSS_KEY + 4,
	ADV_REWARD_BEAT_OXIDE_SECOND_BOSS = ADV_REWARD_FIRST_BOSS_KEY + 5,
	ADV_REWARD_DOOR_BEACH_TO_GEMSTONE_VALLEY = 0x64,
	ADV_REWARD_DOOR_GEMSTONE_VALLEY_TO_CUPS = 0x65,
	ADV_REWARD_DOOR_BEACH_TO_GLACIER_PARK = 0x66,
	ADV_REWARD_DOOR_LOST_RUINS_TO_GLACIER_PARK = 0x67,
	ADV_REWARD_DOOR_GLACIER_PARK_TO_CITADEL_CITY = 0x68,
	ADV_REWARD_FIRST_GEM = 0x6a,
	ADV_REWARD_PURPLE_TOKEN_HUB_ID_BASE = 0x6e,
	ADV_REWARD_FIRST_PURPLE_TOKEN = 0x6f,
	ADV_REWARD_BEAT_OXIDE_FIRST = 0x73,
	ADV_REWARD_BEAT_OXIDE_SECOND = 0x74,
	ADV_REWARD_FIRST_HINT = 0x76,
	ADV_REWARD_HINT_WELCOME_TO_ARENA = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_WELCOME_TO_ARENA,
	ADV_REWARD_HINT_USING_WARP_PAD = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_USING_WARP_PAD,
	ADV_REWARD_HINT_NEED_MORE_TROPHIES = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_NEED_MORE_TROPHIES,
	ADV_REWARD_HINT_NEED_FOUR_TROPHIES_FOR_BOSS = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_NEED_FOUR_TROPHIES_FOR_BOSS,
	ADV_REWARD_HINT_NEED_FOUR_KEYS_FOR_OXIDE = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_NEED_FOUR_KEYS_FOR_OXIDE,
	ADV_REWARD_HINT_MUST_HAVE_ONE_BOSS_KEY = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_MUST_HAVE_ONE_BOSS_KEY,
	ADV_REWARD_HINT_SAVE_LOAD_SCREEN = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_SAVE_LOAD_SCREEN,
	ADV_REWARD_HINT_NEW_WORLD_GREETING = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_NEW_WORLD_GREETING,
	ADV_REWARD_HINT_HANG_TIME_TURBO = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_HANG_TIME_TURBO,
	ADV_REWARD_HINT_POWER_SLIDE = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_POWER_SLIDE,
	ADV_REWARD_HINT_TURBO_BOOST = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_TURBO_BOOST,
	ADV_REWARD_HINT_BRAKE_SLIDE = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_BRAKE_SLIDE,
	ADV_REWARD_HINT_MUST_HAVE_TWO_BOSS_KEYS = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_MUST_HAVE_TWO_BOSS_KEYS,
	ADV_REWARD_HINT_WUMPA_FRUIT = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_WUMPA_FRUIT,
	ADV_REWARD_HINT_TNT = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_TNT,
	ADV_REWARD_HINT_MAP_INFORMATION = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_MAP_INFORMATION,
	ADV_REWARD_HINT_COLLECT_EVERY_CRYSTAL = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_COLLECT_EVERY_CRYSTAL,
	ADV_REWARD_HINT_CTR_TOKEN_CHALLENGE = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_CTR_TOKEN_CHALLENGE,
	ADV_REWARD_HINT_GEM_CUPS_CHALLENGE = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_GEM_CUPS_CHALLENGE,
	ADV_REWARD_HINT_MUST_GET_10_RELICS = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_MUST_GET_10_RELICS,
	ADV_REWARD_HINT_RELIC_CHALLENGE = ADV_REWARD_FIRST_HINT + ADV_MASK_HINT_ID_RELIC_CHALLENGE,
};

enum AdvRewardConstants
{
	ADV_REWARD_HUB_COUNT = 4,
	ADV_REWARD_RACE_TRACK_COUNT = 0x10,
	ADV_REWARD_TROPHY_TRACK_COUNT = ADV_REWARD_RACE_TRACK_COUNT,
	ADV_REWARD_CTR_TOKEN_TRACK_COUNT = ADV_REWARD_RACE_TRACK_COUNT,
	ADV_REWARD_RELIC_TRACK_COUNT = 0x12,
	ADV_REWARD_RELIC_TIER_STRIDE = 0x12,
	ADV_REWARD_BOSS_KEY_COUNT = ADV_REWARD_HUB_COUNT,
	ADV_REWARD_PURPLE_TOKEN_COUNT = ADV_REWARD_HUB_COUNT,
	ADV_REWARD_GEM_COUNT = 5,
	ADV_REWARD_OXIDE_BEAT_COUNT = 2,
};

enum AdvRewardWordMask
{
	ADV_REWARD_BEAT_OXIDE_FIRST_BOSS_MASK = MEMCARD_BIT_MASK(ADV_REWARD_BEAT_OXIDE_FIRST_BOSS),
	ADV_REWARD_BEAT_OXIDE_SECOND_BOSS_MASK = MEMCARD_BIT_MASK(ADV_REWARD_BEAT_OXIDE_SECOND_BOSS),
	ADV_REWARD_BEAT_OXIDE_FIRST_MASK = MEMCARD_BIT_MASK(ADV_REWARD_BEAT_OXIDE_FIRST),
	ADV_REWARD_BEAT_OXIDE_SECOND_MASK = MEMCARD_BIT_MASK(ADV_REWARD_BEAT_OXIDE_SECOND),
	ADV_REWARD_DOOR_BEACH_TO_GEMSTONE_VALLEY_MASK = MEMCARD_BIT_MASK(ADV_REWARD_DOOR_BEACH_TO_GEMSTONE_VALLEY),
	ADV_REWARD_DOOR_GEMSTONE_VALLEY_TO_CUPS_MASK = MEMCARD_BIT_MASK(ADV_REWARD_DOOR_GEMSTONE_VALLEY_TO_CUPS),
	ADV_REWARD_DOOR_BEACH_TO_GLACIER_PARK_MASK = MEMCARD_BIT_MASK(ADV_REWARD_DOOR_BEACH_TO_GLACIER_PARK),
	ADV_REWARD_DOOR_LOST_RUINS_TO_GLACIER_PARK_MASK = MEMCARD_BIT_MASK(ADV_REWARD_DOOR_LOST_RUINS_TO_GLACIER_PARK),
	ADV_REWARD_DOOR_GLACIER_PARK_TO_CITADEL_CITY_MASK = MEMCARD_BIT_MASK(ADV_REWARD_DOOR_GLACIER_PARK_TO_CITADEL_CITY),
	ADV_REWARD_DOORS_TO_GLACIER_PARK_MASK = ADV_REWARD_DOOR_BEACH_TO_GLACIER_PARK_MASK | ADV_REWARD_DOOR_LOST_RUINS_TO_GLACIER_PARK_MASK,
	ADV_REWARD_HINT_WELCOME_TO_ARENA_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_WELCOME_TO_ARENA),
	ADV_REWARD_HINT_USING_WARP_PAD_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_USING_WARP_PAD),
	ADV_REWARD_HINT_NEED_MORE_TROPHIES_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_NEED_MORE_TROPHIES),
	ADV_REWARD_HINT_NEED_FOUR_TROPHIES_FOR_BOSS_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_NEED_FOUR_TROPHIES_FOR_BOSS),
	ADV_REWARD_HINT_NEED_FOUR_KEYS_FOR_OXIDE_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_NEED_FOUR_KEYS_FOR_OXIDE),
	ADV_REWARD_HINT_MUST_HAVE_ONE_BOSS_KEY_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_MUST_HAVE_ONE_BOSS_KEY),
	ADV_REWARD_HINT_SAVE_LOAD_SCREEN_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_SAVE_LOAD_SCREEN),
	ADV_REWARD_HINT_NEW_WORLD_GREETING_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_NEW_WORLD_GREETING),
	ADV_REWARD_HINT_HANG_TIME_TURBO_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_HANG_TIME_TURBO),
	ADV_REWARD_HINT_POWER_SLIDE_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_POWER_SLIDE),
	ADV_REWARD_HINT_TURBO_BOOST_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_TURBO_BOOST),
	ADV_REWARD_HINT_BRAKE_SLIDE_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_BRAKE_SLIDE),
	ADV_REWARD_HINT_MUST_HAVE_TWO_BOSS_KEYS_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_MUST_HAVE_TWO_BOSS_KEYS),
	ADV_REWARD_HINT_WUMPA_FRUIT_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_WUMPA_FRUIT),
	ADV_REWARD_HINT_TNT_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_TNT),
	ADV_REWARD_HINT_MAP_INFORMATION_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_MAP_INFORMATION),
	ADV_REWARD_HINT_COLLECT_EVERY_CRYSTAL_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_COLLECT_EVERY_CRYSTAL),
	ADV_REWARD_HINT_CTR_TOKEN_CHALLENGE_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_CTR_TOKEN_CHALLENGE),
	ADV_REWARD_HINT_GEM_CUPS_CHALLENGE_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_GEM_CUPS_CHALLENGE),
	ADV_REWARD_HINT_MUST_GET_10_RELICS_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_MUST_GET_10_RELICS),
	ADV_REWARD_HINT_RELIC_CHALLENGE_MASK = MEMCARD_BIT_MASK(ADV_REWARD_HINT_RELIC_CHALLENGE),
	ADV_REWARD_OXIDE_FIRST_WIN_FLAGS = ADV_REWARD_BEAT_OXIDE_FIRST_BOSS_MASK | ADV_REWARD_BEAT_OXIDE_FIRST_MASK,
	ADV_REWARD_OXIDE_SECOND_WIN_FLAGS = ADV_REWARD_BEAT_OXIDE_SECOND_BOSS_MASK | ADV_REWARD_BEAT_OXIDE_SECOND_MASK,
};

#define CHECK_MEMCARD_BIT(words, bitIndex)  (((words)[MEMCARD_BIT_WORD(bitIndex)] >> ((bitIndex) & 0x1f)) & 1)
#define UNLOCK_MEMCARD_BIT(words, bitIndex) ((words)[MEMCARD_BIT_WORD(bitIndex)] |= MEMCARD_BIT_MASK(bitIndex))

#define CHECK_ADV_BIT(rewards, bitIndex)    CHECK_MEMCARD_BIT(rewards, bitIndex)
#define UNLOCK_ADV_BIT(rewards, bitIndex)   UNLOCK_MEMCARD_BIT(rewards, bitIndex)

enum AdvProgressWord
{
	ADV_PROGRESS_WORD_TROPHY_SAPPHIRE_RELIC = 0,
	ADV_PROGRESS_WORD_SAPPHIRE_GOLD_RELIC = 1,
	ADV_PROGRESS_WORD_PLATINUM_CTR_TOKEN = 2,
	ADV_PROGRESS_WORD_STORY = 3,
	ADV_PROGRESS_WORD_HINT = 4,
	ADV_PROGRESS_WORD_RESERVED = 5,
	ADV_PROGRESS_WORD_COUNT = 6,
};

struct AdvProgress
{
	// 8008fba4
	u32 rewards[ADV_PROGRESS_WORD_COUNT];

	/*
	    // 0x00:
	        0x1: ???
	        0x2: ???
	        0x4: ???
	        0x8: ???
	        0x10: ???
	        0x20: ???
	        0x40: Dingo Canyon Trophy
	        0x80: Dragon Mines Trophy
	        0x100: Blizzard Bluff Trophy
	        0x200: Crash Cove Trophy
	        0x400: Tiger Temple Trophy
	        0x800: Papu Pyramid Trophy
	        0x1000: Roos Tubes Trophy
	        0x2000: Hot Air Skyway Trophy
	        0x4000: Sewer Speedway Trophy
	        0x8000: Mystery Caves Trophy
	        0x10000: Cortex Castle Trophy
	        0x20000: N Gin Labs Trophy
	        0x40000: Polar Pass Trophy
	        0x80000: Oxide Station Trophy
	        0x100000: Coco Park Trophy
	        0x200000: Tiny Arena Trophy
	        0x400000: Dingo Canyon Sapphire Relic
	        0x800000: Dragon Mines Sapphire Relic
	        0x1000000: Blizzard Bluff Sapphire Relic
	        0x2000000: Crash Cove Sapphire Relic
	        0x4000000: Tiger Temple Sapphire Relic
	        0x8000000: Papu Pyramid Sapphire Relic
	        0x10000000: Roo Tubes Sapphire Relic
	        0x20000000: Hot Air Skyway Sapphire Relic
	        0x40000000: Sewer Speedway Sapphire Relic
	        0x80000000: Mystery Caves Sapphire Relic

	    // 0x04:
	        0x1: Cortex Castle Sapphire Relic
	        0x2: N Gin Labs Sapphire Relic
	        0x4: Polar Pass Sapphire Relic
	        0x8: Oxide Station Sapphire Relic
	        0x10: Coco Park Sapphire Relic
	        0x20: Tiny Arena Sapphire Relic
	        0x40: Slide Coliseum Sapphire Relic
	        0x80: Turbo Track Sapphire Relic
	        0x100: Dingo Canyon Gold Relic
	        0x200: Dragon Mines Gold Relic
	        0x400: Blizzard Bluff Gold Relic
	        0x800: Crash Cove Gold Relic
	        0x1000: Tiger Temple Gold Relic
	        0x2000: Papu Pyramid Gold Relic
	        0x4000: Roo Tubes Gold Relic
	        0x8000: Hot Air Skyway Gold Relic
	        0x10000: Sewer Speedway Gold Relic
	        0x20000: Mystery Caves Gold Relic
	        0x40000: Cortex Castle Gold Relic
	        0x80000: N Gin Labs Gold Relic
	        0x100000: Polar Pass Gold Relic
	        0x200000: Oxide Station Gold Relic
	        0x400000: Coco Park Gold Relic
	        0x800000: Tiny Arena Gold Relic
	        0x1000000: Slide Coliseum Gold Relic
	        0x2000000: Turbo Track Gold Relic
	        0x4000000: Dingo Canyon Platinum Relic
	        0x8000000: Dragon Mines Platinum Relic
	        0x10000000: Blizzard Bluff Platinum Relic
	        0x20000000: Crash Cove Platinum Relic
	        0x40000000: Tiger Temple Platinum Relic
	        0x80000000: Papu Pyramid Platinum Relic

	    // 0x08:
	        0x1: Roos Tubes Platinum Relic
	        0x2: Hot Air Skyway Platinum Relic
	        0x4: Sewer Speedway Platinum Relic
	        0x8: Mystery Caves Platinum Relic
	        0x10: Cortex Castle Platinum Relic
	        0x20: N Gin Labs Platinum Relic
	        0x40: Polar Pass Platinum Relic
	        0x80: Oxide Station Platinum Relic
	        0x100: Coco Park Platinum Relic
	        0x200: Tiny Arena Platinum Relic
	        0x400: Slide Coliseum Platinum Relic
	        0x800: Turbo Track Platinum Relic
	        0x1000: Dingo Canyon Yellow CTR Token
	        0x2000: Dragon Mines Blue CTR Token
	        0x4000: Blizzard Bluff Red CTR Token
	        0x8000: Crash Cove Red CTR Token
	        0x10000: Tiger Temple Blue CTR Token
	        0x20000: Papu Pyramid Red CTR Token
	        0x40000: Roo Tubes Green CTR Token
	        0x80000: Hot Air Skyway Yellow CTR Token
	        0x100000: Sewer Speedway Blue CTR Token
	        0x200000: Mystery Caves Red CTR Token
	        0x400000: Cortex Castle Green CTR Token
	        0x800000: N Gin Labs Blue CTR Token
	        0x1000000: Polar Pass Green CTR Token
	        0x2000000: Oxide Station Yellow CTR Token
	        0x4000000: Coco Park Green CTR Token
	        0x8000000: Tiny Arena Yellow CTR Token
	        0x10000000: No known source use
	        0x20000000: No known source use
	        0x40000000: Ripper Roo Key
	        0x80000000: Lost Ruins Key

	    // 0x0C:
	        0x1: Glacier Park Key
	        0x2: Citadel Key
	        0x4: Beat Oxide first challenge boss clear
	        0x8: Beat Oxide second challenge boss clear
	        0x10: Beach to Gemstone Valley door
	        0x20: Gemstone Valley to cups
	        0x40: Beach to Glacier Park
	        0x80: Lost Ruins to Glacier Park
	        0x100: Glacier Park to Citadel City
	        0x200: No known source use
	        0x400: Red Gem
	        0x800: Green Gem
	        0x1000: Blue Gem
	        0x2000: Yellow Gem
	        0x4000: Purple Gem
	        0x8000: N Sanity Beach Purple CTR Token
	        0x10000: Lost Ruins Purple CTR Token
	        0x20000: Glacier Park Purple CTR Token
	        0x40000: Citadel City Purple CTR Token
	        0x80000: Beat Oxide first ending flag
	        0x100000: Beat Oxide second ending flag
	        0x200000: No known source use
	        0x400000: Hint - Welcome to Arena
	        0x800000: Hint - Using a Warp Pad
	        0x1000000: Hint - Need More Trophies
	        0x2000000: Hint - Need Four Trophies for Boss
	        0x4000000: Hint - Need Four Keys for Oxide
	        0x8000000: Hint - Must Have One Boss Key
	        0x10000000: Save / Load Screen
	        0x20000000: New World Greeting (congratulations on opening this new area)
	        0x40000000: No known source use
	        0x80000000: No known source use

	    // 0x10: Hints
	        0x1: No known source use
	        0x2: No known source use
	        0x4: No known source use
	        0x8: No known source use
	        0x10: Hang Time Turbo
	        0x20: Power Slide
	        0x40: Turbo Boost Hint
	        0x80: Brake Slide (Square button)
	        0x100: Must have 2 boss keys
	        0x200: No known source use
	        0x400: No known source use
	        0x800: No known source use
	        0x1000: Wumpa Fruit Hint
	        0x2000: TNT Hint
	        0x4000: Map Information
	        0x8000: Collect Every Crystal in the Arena
	        0x10000: CTR Token Challenge
	        0x20000: Gem Cups Challenge
	        0x40000: Must get 10 relics
	        0x80000: Relic Challenge
	        0x100000: No known source use
	        0x200000: No known source use
	        0x400000: No known source use
	        0x800000: No known source use
	        0x1000000: No known source use
	        0x2000000: No known source use
	        0x4000000: No known source use
	        0x8000000: No known source use
	        0x10000000: No known source use
	        0x20000000: No known source use
	        0x40000000: No known source use
	        0x80000000: No known source use
	*/

	// 8008FBBC
	char name[18]; // 0x12

	// 8FBCE
	s16 characterID;

	// 8FBD0
	s16 unk;

	// 8FBD2
	s16 HubLevYouSavedOn;

	// 8FBD4
	// Count up to 10 times player lost
	// Including Crystal Challenge
	s8 timesLostRacePerLev[0x12];

	// 8fbe6
	// Count up to 10 times player lost
	s8 timesLostCupRace[5];

	// 8FBEB
	// Count up to 10 times player lost
	s8 timesLostBossRace[6];

	// 8FBF1
	// NOTE(aalhendi): Retail preserves these serialized bytes; their meaning is unknown.
	u8 reservedTail[3];

	// 0x50 -- size of struct
};

// 0x34 bytes large
struct GhostProfile
{
	// ghostProfile_current
	// 8009ABCC - 8009AC00

	// 0x0
	char profile_name[0x15];

	// 0x15
	char SubmitName_name[0x11];

	// 0x26
	s16 alwaysOne;

	// 0x28
	s16 trackID;

	// 0x2A
	s16 characterID;

	// 0x2C
	u16 memcardProfileIndex;

	// 0x2E
	u16 padding_2e;

	// 0x30
	int trackTime;

	// 0x34 -- size of struct
};

enum { MEMCARD_GHOST_PROFILE_COUNT = 7 };

enum GameOptionsVolume
{
	GAME_OPTIONS_VOLUME_FX,
	GAME_OPTIONS_VOLUME_MUSIC,
	GAME_OPTIONS_VOLUME_VOICE,
	GAME_OPTIONS_VOLUME_COUNT,
};

// 8008FB7C
struct GameOptions
{
	// 8008fb7c
	s16 volumes[GAME_OPTIONS_VOLUME_COUNT];

	// 8008fb82  24 bytes total (0x18)
	struct RacingWheelData rwd[4];

	// 8008fb9A -- 2-byte padding


	// 8008fb9c
	u32 gameMode1_vibrationFlags;

	// 8008fba0: mono/stereo; retail writes only the low halfword.
	b16 audioMode;
	s16 _pad_audioMode;
};

// Progress and options are transferred together; adventure profiles are separate.
struct GameSave
{
	struct GameProgress progress;
	struct GameOptions options;
};

struct MemcardProfile
{
	// 0x0
	s16 header[2];

	// 0x4
	struct AdvProgress advProgress[MEMCARD_ADV_PROFILE_COUNT];

	// 0x144
	struct GameSave gameSave;

	// 0x1600 - size of profile
};

// Co-op Adventure settings. The same shape is the live copy in sData and the
// per-profile copy in the card extension.
struct AdvMultiplayerSettings
{
	s16 numPlayers;
	s16 characterID2;
};

// What makes an effect activate.
enum ChaosTrigger
{
	CHAOS_TRIGGER_RANDOM = 0,
	CHAOS_TRIGGER_PICKUP = 1,
	CHAOS_TRIGGER_INTERVAL = 2,
	CHAOS_TRIGGER_EXTERNAL = 3,
	CHAOS_TRIGGER_COUNT,
};

enum ChaosDistribution
{
	CHAOS_DISTRIBUTION_SHARED,
	CHAOS_DISTRIBUTION_PER_PLAYER,
	CHAOS_DISTRIBUTION_COUNT,
};

enum
{
	CHAOS_DURATION_DEFAULT_SECONDS = 10,
	CHAOS_TRIGGER_INTERVAL_DEFAULT_SECONDS = 10,
	CHAOS_COOLDOWN_DEFAULT_SECONDS = 40,
};

// Live settings only. Disk encoding is independent of this growable array.
// All-zero settings are unarmed; new files select every implemented effect.
struct ChaosSettings
{
	u16 durationSeconds;              // how long one activation lasts
	u16 triggerIntervalSeconds;       // cadence for Random and Interval
	u8 trigger;                       // enum ChaosTrigger
	u8 enabledCount;                  // how many entries below are on
	bool effects[CHAOS_EFFECT_COUNT]; // one entry per effect, in enum order
	bool armed;
	u8 distribution;                  // enum ChaosDistribution
	u8 cooldownSeconds;               // zero disables cooldowns
	bool disabledPlayers[CHAOS_MAX_HUMAN_PLAYERS]; // zero keeps everyone enabled
};

enum ChaosSaveConstants
{
	CHAOS_SAVE_EFFECT_BYTES = 16,
	CHAOS_SAVE_EFFECT_CAPACITY = CHAOS_SAVE_EFFECT_BYTES * 8,
	// V2 keeps the slot size by assigning V1's unused tail to byte-sized options.
	CHAOS_SAVE_V2_EFFECT_BYTES = CHAOS_SAVE_EFFECT_BYTES - 1 - CHAOS_MAX_HUMAN_PLAYERS,
	CHAOS_SAVE_V2_EFFECT_CAPACITY = CHAOS_SAVE_V2_EFFECT_BYTES * 8,
	// V3 gives up one more bitset byte to the cooldown.
	CHAOS_SAVE_V3_EFFECT_BYTES = CHAOS_SAVE_V2_EFFECT_BYTES - 1,
	CHAOS_SAVE_V3_EFFECT_CAPACITY = CHAOS_SAVE_V3_EFFECT_BYTES * 8,
	// Low byte identifies Chaos ('C'); high byte is the format version.
	CHAOS_SAVE_FORMAT_V1 = 0x0143,
	CHAOS_SAVE_FORMAT_V2 = 0x0243,
	CHAOS_SAVE_FORMAT_V3 = 0x0343,
};

// Fixed 24-byte disk entry. V2 and V3 interpret the tail as options.
struct ChaosSettingsSaved
{
	u16 durationSeconds;
	u16 triggerIntervalSeconds;
	u8 trigger;
	u8 armed;
	union
	{
		u8 effectBits[CHAOS_SAVE_EFFECT_BYTES];
		struct
		{
			u8 effectBits[CHAOS_SAVE_V2_EFFECT_BYTES];
			u8 distribution;
			u8 disabledPlayers[CHAOS_MAX_HUMAN_PLAYERS];
		} v2;
		// Written format; the player options keep their V2 offsets.
		struct
		{
			u8 effectBits[CHAOS_SAVE_V3_EFFECT_BYTES];
			u8 cooldownSeconds;
			u8 distribution;
			u8 disabledPlayers[CHAOS_MAX_HUMAN_PLAYERS];
		} v3;
	};
	u16 format;
};

// Per-slot co-op, Chaos and difficulty settings in the retail padding.
// Zeroed entries load as solo, Regular and Normal.
struct MemcardExtension
{
	struct AdvMultiplayerSettings adventure[MEMCARD_ADV_PROFILE_COUNT];
	struct ChaosSettingsSaved chaos[MEMCARD_ADV_PROFILE_COUNT];
	u8 difficulty[MEMCARD_ADV_PROFILE_COUNT];
	// Tagged engine choices: high nibble 0xa, low nibble class plus one.
	u8 engines[MEMCARD_ADV_PROFILE_COUNT][2];
};

// The whole SLOTS file payload: the retail profile followed by this port's
// extension. header[1] keeps advertising the retail profile size, so retail and
// older builds still accept the card.
struct MemcardData
{
	struct MemcardProfile profile;
	struct MemcardExtension extension;
};

CTR_STATIC_ASSERT(sizeof(struct HighScoreEntry) == 0x18);
CTR_STATIC_ASSERT(sizeof(struct HighScoreTrack) == 0x124);
CTR_STATIC_ASSERT((u16)MEMCARD_PROFILE_VERSION == 0xffee);
CTR_STATIC_ASSERT(CTR_OFFSET_OF_ARRAY(struct GameProgress, unlocks, 0) == 0x4);
CTR_STATIC_ASSERT(CTR_OFFSET_OF_ARRAY(struct GameProgress, unlocks, 1) == 0x8);
CTR_STATIC_ASSERT(OFFSETOF(struct GameProgress, highScoreTracks) == 0xc);
CTR_STATIC_ASSERT(sizeof(struct GameProgress) == 0x1494);
CTR_STATIC_ASSERT(CTR_OFFSET_OF_ARRAY(struct AdvProgress, rewards, 2) == 0x8);
CTR_STATIC_ASSERT(CTR_OFFSET_OF_ARRAY(struct AdvProgress, rewards, 3) == 0xc);
CTR_STATIC_ASSERT(CTR_OFFSET_OF_ARRAY(struct AdvProgress, rewards, 4) == 0x10);
CTR_STATIC_ASSERT(CTR_OFFSET_OF_ARRAY(struct AdvProgress, rewards, 5) == 0x14);
CTR_STATIC_ASSERT(OFFSETOF(struct AdvProgress, name) == 0x18);
CTR_STATIC_ASSERT(OFFSETOF(struct AdvProgress, timesLostRacePerLev) == 0x30);
CTR_STATIC_ASSERT(OFFSETOF(struct AdvProgress, timesLostCupRace) ==
                  OFFSETOF(struct AdvProgress, timesLostRacePerLev) + sizeof(((struct AdvProgress *)0)->timesLostRacePerLev));
CTR_STATIC_ASSERT(OFFSETOF(struct AdvProgress, timesLostBossRace) ==
                  OFFSETOF(struct AdvProgress, timesLostCupRace) + sizeof(((struct AdvProgress *)0)->timesLostCupRace));
CTR_STATIC_ASSERT(CTR_OFFSET_OF_ARRAY(struct AdvProgress, timesLostBossRace, 5) == 0x4c);
CTR_STATIC_ASSERT(OFFSETOF(struct AdvProgress, reservedTail) == 0x4d);
CTR_STATIC_ASSERT(OFFSETOF(struct AdvProgress, reservedTail) ==
                  OFFSETOF(struct AdvProgress, timesLostBossRace) + sizeof(((struct AdvProgress *)0)->timesLostBossRace));
CTR_STATIC_ASSERT(OFFSETOF(struct AdvProgress, reservedTail) + sizeof(((struct AdvProgress *)0)->reservedTail) == sizeof(struct AdvProgress));
CTR_STATIC_ASSERT(OFFSETOF(struct MemcardProfile, advProgress) == 0x4);
CTR_STATIC_ASSERT(OFFSETOF(struct MemcardProfile, gameSave) == 0x144);
CTR_STATIC_ASSERT(sizeof(struct MemcardProfile) == 0x1600);
CTR_STATIC_ASSERT(sizeof(struct AdvProgress) == 0x50);
// Only the disk shape is pinned; catalogue growth leaves the slot stride alone.
CTR_STATIC_ASSERT((int)CHAOS_EFFECT_COUNT <= (int)CHAOS_SAVE_V3_EFFECT_CAPACITY);
CTR_STATIC_ASSERT(OFFSETOF(struct ChaosSettingsSaved, durationSeconds) == 0x0);
CTR_STATIC_ASSERT(OFFSETOF(struct ChaosSettingsSaved, triggerIntervalSeconds) == 0x2);
CTR_STATIC_ASSERT(OFFSETOF(struct ChaosSettingsSaved, trigger) == 0x4);
CTR_STATIC_ASSERT(OFFSETOF(struct ChaosSettingsSaved, armed) == 0x5);
CTR_STATIC_ASSERT(OFFSETOF(struct ChaosSettingsSaved, effectBits) == 0x6);
CTR_STATIC_ASSERT(OFFSETOF(struct ChaosSettingsSaved, v2.distribution) == 0x11);
CTR_STATIC_ASSERT(OFFSETOF(struct ChaosSettingsSaved, v2.disabledPlayers) == 0x12);
CTR_STATIC_ASSERT(OFFSETOF(struct ChaosSettingsSaved, v3.cooldownSeconds) == 0x10);
CTR_STATIC_ASSERT(OFFSETOF(struct ChaosSettingsSaved, v3.distribution) == 0x11);
CTR_STATIC_ASSERT(OFFSETOF(struct ChaosSettingsSaved, v3.disabledPlayers) == 0x12);
CTR_STATIC_ASSERT(OFFSETOF(struct ChaosSettingsSaved, format) == 0x16);
CTR_STATIC_ASSERT(sizeof(struct ChaosSettingsSaved) == 0x18);
CTR_STATIC_ASSERT(OFFSETOF(struct MemcardExtension, chaos) == 0x10);
CTR_STATIC_ASSERT(CTR_OFFSET_OF_ARRAY(struct MemcardExtension, chaos, 1) == 0x28);
CTR_STATIC_ASSERT(sizeof(struct MemcardExtension) == 0x7c);
CTR_STATIC_ASSERT(OFFSETOF(struct MemcardData, extension) == sizeof(struct MemcardProfile));
CTR_STATIC_ASSERT(sizeof(struct MemcardData) == 0x167c);
CTR_STATIC_ASSERT(sizeof(struct MemcardData) <= (MEMCARD_FILE_DATA_SIZE - MEMCARD_FILE_CHECKSUM_SIZE));
CTR_STATIC_ASSERT(sizeof(struct GhostProfile) == 0x34);
CTR_STATIC_ASSERT(OFFSETOF(struct GameOptions, rwd) == 0x6);
CTR_STATIC_ASSERT(OFFSETOF(struct GameOptions, audioMode) == 0x24);
CTR_STATIC_ASSERT(sizeof(struct GameOptions) == 0x28);
CTR_STATIC_ASSERT(OFFSETOF(struct GameSave, options) == 0x1494);

#endif
