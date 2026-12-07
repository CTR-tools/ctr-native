#ifndef CTR_NATIVE_REGIONSEXE_H
#define CTR_NATIVE_REGIONSEXE_H


enum
{
	MATRIX_ND_BAKED_MATRIX_OFFSET = 0x8,
};

struct MatrixND
{
	s16 m[3][3];
	s16 extraShort;
	int t[3];
};

// NOTE(aalhendi): Retail stores vehicle animation source values in the same
// 0x20-byte words later consumed as overlapping matrices.
typedef struct CTR_MAY_ALIAS MatrixNDAuthored
{
	SVec3Slot bakedOffset;
	SVec3Slot authoredRot;
	SVec3Slot authoredScale;
	s32 authoredPad[2];
} MatrixNDAuthored;

typedef struct CTR_MAY_ALIAS MatrixNDOverlapMatrix
{
	s16 m[3][3];
	Vec3 t;
} MatrixNDOverlapMatrix;

CTR_STATIC_ASSERT(sizeof(MatrixNDOverlapMatrix) == sizeof(MATRIX));

static inline MatrixNDOverlapMatrix *MatrixND_GetOverlapMatrix(struct MatrixND *matrix)
{
	return (MatrixNDOverlapMatrix *)((u8 *)matrix + MATRIX_ND_BAKED_MATRIX_OFFSET);
}

static inline MatrixNDAuthored *MatrixND_GetAuthored(struct MatrixND *matrix)
{
	return (MatrixNDAuthored *)matrix;
}

struct BakedGteMatrixTable
{
	struct MatrixND *physEntry;
	s32 numEntries;
};

enum
{
	BAKED_GTE_MATRIX_NONE = 0,
	BAKED_GTE_MATRIX_WHEELIE_START = 1,
	BAKED_GTE_MATRIX_WHEELIE_HOLD = 2,
	BAKED_GTE_MATRIX_WHEELIE_RECOVER = 3,
	BAKED_GTE_MATRIX_CRASH_FALL = 4,
	BAKED_GTE_MATRIX_SQUISH_RECOVER = 5,
	BAKED_GTE_MATRIX_BLASTED = 6,
	BAKED_GTE_MATRIX_JUMP_BASE = 7,
	BAKED_GTE_MATRIX_JUMP_OXIDE = BAKED_GTE_MATRIX_JUMP_BASE,
	BAKED_GTE_MATRIX_COUNT = 0x14,
};

CTR_STATIC_ASSERT(sizeof(struct MatrixND) == 0x20);
CTR_STATIC_ASSERT(sizeof(MatrixNDAuthored) == 0x20);
CTR_STATIC_ASSERT(offsetof(MatrixNDAuthored, bakedOffset) == 0x0);
CTR_STATIC_ASSERT(offsetof(MatrixNDAuthored, authoredRot) == 0x8);
CTR_STATIC_ASSERT(offsetof(MatrixNDAuthored, authoredScale) == 0x10);
CTR_STATIC_ASSERT(MATRIX_ND_BAKED_MATRIX_OFFSET == offsetof(MatrixNDAuthored, authoredRot));

typedef union DriverModelExtraSlot
{
	void *fileBase;
	struct Model *model;
} DriverModelExtraSlot;

CTR_STATIC_ASSERT(sizeof(DriverModelExtraSlot) == sizeof(void *));
CTR_STATIC_ASSERT(offsetof(DriverModelExtraSlot, fileBase) == 0x0);
CTR_STATIC_ASSERT(offsetof(DriverModelExtraSlot, model) == 0x0);

enum
{
	SCRUB_FLAG_APPLY_IMPACT = 0x1,
	SCRUB_FLAG_SLAM_ON_HARD_IMPACT = 0x2,
	SCRUB_FLAG_SKIP_WALL_RUB_TIMER = 0x4,
	SCRUB_FLAG_KEEP_RESERVES = 0x8,
};
typedef u32 ScrubFlags;

enum
{
	TERRAIN_FLAG_RAISE_GROUND_OFFSET = 0x1,
	TERRAIN_FLAG_ACCEL_WHILE_REVERSE_SLIDING = 0x4,
	TERRAIN_FLAG_FORCE_SKIDMARKS = 0x8,
	TERRAIN_FLAG_SKIP_TURN_ASSIST = 0x10,
	TERRAIN_FLAG_ONESHOT_GROUND_SOUND = 0x20,
	TERRAIN_FLAG_LANDING_SPARKS = 0x40,
	TERRAIN_FLAG_MUD_PHYSICS = 0x80,
	TERRAIN_FLAG_SIDESLIP_FRICTION = 0x100,
};
typedef u32 TerrainFlags;

enum
{
	TERRAIN_BOT_FLAG_DECEL_TO_TARGET_SPEED = 0x80,
};
typedef u16 TerrainBotFlags;

union TerrainBotData
{
	u16 raw[4];
	struct
	{
		u16 unk_0x34_0;
		TerrainBotFlags speedFlags;
		s16 targetSpeedScale;
		s16 accelerationScale;
	} fields;
};

struct Scrub
{
	// see FUN_80020c58

	// 0x0
	char *name;

	// 0x4
	ScrubFlags flags;

	// 0x8
	int speedLimit;

	// 0xC
	// given to trig table
	int impactAngle;

	// last valid index is 6, so 7 elements
};

struct Terrain
{
	// 0
	char *name;

	// 4
	TerrainFlags flags;

	// 0x8
	// 0x100 is neutral
	int speedMultiplier;

	// 0xC
	// if 0, driver will slow down until completely stuck
	int slowUntilSpeed;

	// 0x10
	// 0% ice, 100% road
	int counterSteerRatio;

	// 0x14
	// Scales body lean from turn force; 0x100 is neutral.
	int turnLeanScale;

	// 0x18
	struct ParticleEmitter *em_OddFrame;

	// 0x1C
	struct ParticleEmitter *em_EvenFrame;

	// 0x20
	// Scales local-X/Z ground friction; 0x100 is neutral.
	int groundFrictionScale;

	// 0x24
	// Scales turn-angle integration; 0x100 is neutral.
	int turnAngleScale;

	// 0x28
	// Scales rotationSpinRate response; 0x100 is neutral.
	int turnResponseScale;

	// 0x2c - 0x2f - vibration?
	char vibrationData[4];

	// 0x30
	s16 skidSound;

	// 0x32 sound?
	s16 sound;

	// 0x34
	union TerrainBotData bot;

	// 0x3C
	// BOTS-only speed decay scale; 0x100 is neutral.
	s16 botFrictionScale;

	// 0x3E
	s16 padding_0x3e;
};

struct MetaDataLEV
{
	// 0x0
	s16 hubID;
	s16 padding;
	// 0 - gemstone
	// 1 - n sanity
	// 2 - lost ruin
	// 3 - glacier
	// 4 - citadel
	// 0xffff - does not belong

	// 0x4
	// debug name of level
	// "hub1", "hub2", etc
	char *name_Debug;

	// 0x8
	// lng index of level,
	// "Gem Stone Valley", "N Sanity Beach", etc,
	// that is, if it exists for this LEV
	s16 name_LNG;
	s16 padding_0xa;

	// 0xC
	// this is the amount of time you need
	// to beat, to open N Tropy's Ghost
	int timeTrial;

	// 0x10
	// in adventure arena
	s16 numTrophiesToOpen;

	// 0x12
	// 0 - red
	// 1 - green
	// 2 - blue
	// 3 - yellow
	// 4 - purple
	s16 ctrTokenGroupID;

	// 0x14
	// 0x0A - Roo on Roo's Tubes,
	// 0xFF - Nobody (most tracks)
	s16 characterID_Boss;

	// 0x16
	// N Tropy calls it "Speed Champion"
	s16 characterID_Champion;
};

struct MetaDataMODEL
{
	// debug
	char *name;

	// Level Instance Birth
	// callback after converting
	// Lev InstDef to Lev Instance
	void (*LInB)(struct Instance *inst);

	// Level Instance Collision
	// callback after detecting
	// Lev BSP hitbox collision
	int (*LInC)(struct Instance *i, struct Thread *t, struct ScratchpadStruct *sps);
};

enum BossWeaponMetaThrowFlag
{
	BOSS_WEAPON_THROW = 2,
	BOSS_WEAPON_NORMAL = 3,
};

enum BossWeaponMetaType
{
	BOSS_WEAPON_NONE = 0xf,
	BOSS_WEAPON_ENCODED_TNT = 0x64,
	BOSS_WEAPON_ENCODED_BOMB = 0x65,
	BOSS_WEAPON_ENCODED_POTION = 0x66,
};

enum BossWeaponMetaJuiceFlag
{
	BOSS_WEAPON_JUICED = 0x1,
	BOSS_WEAPON_RANDOM_JUICE = 0x2,
};

struct MetaDataBOSS
{
	// 0x0
	// where this section starts
	u8 trackCheckpoint;

	// 2=throw, 3=normal
	u8 throwFlag;

	// May be a direct pickup ID, or 0x64=tnt, 0x65=bomb, 0x66=potion, 0xf=none
	u8 weaponType;
	u8 pathChangeDisabled;

	// 0x4
	u16 weaponCooldown;

	// 0x6
	// (0=no juice) (1=juice) (2=random)
	u16 juiceFlag;
};

// starts at 0x80086d84
struct MetaDataCHAR
{
	// 0
	// "crash", "pen"
	// only used for time trial ghost save data in final game
	char *name_Debug;

	// 4
	// "Crash Bandicoot", "Penta Penguin"
	// for character selection
	s16 name_LNG_long;

	// 6
	// "Crash", "Penguin"
	// for default high scores
	s16 name_LNG_short;

	// 8
	// index in ptrIcons
	s16 iconID;

	// 0xA
	s16 padding_0xa;

	// 0xC
	// Can be 0, 1, 2, or 3; changes engine sound
	int engineID;
};

struct Difficulty
{
	s16 params1[14];
	s16 params2[14];
};
// Last PsyQ function?
// 80080990 FlushCache

struct AdventureCup
{
	s16 lngIndex_CupName;
	// color of gem and token in portals
	s16 color[3];
};

struct RaceWheelConfigOption
{
	s16 lngIndex;
	s16 previewAngle;
	s16 inputValue;
};

struct Data
{
	// 800809a0
	// 18 tracks
	struct Difficulty ArcadeDifficulty[18];

	// 80080d90
	// 6 boss races
	struct Difficulty BossDifficulty[6];

	// 80080ee0
	s16 advDifficulty[0xC];

	// --------------------------

	// Spawn index (0-7) for player index (0-7)
	// for all types of game modes in CTR

	// 80080ef8
	struct
	{
		// 80080ef8 (different with no in-game effect)
		int VS_2P_1;
		int VS_2P_2;

		// 80080f00 (default)
		int VS_3P_4P_1;
		int VS_3P_4P_2;

		// 80080f08 (spawn p1 in center of track)
		int time_trial_1;
		int time_trial_2;

		// 80080f10 (default)
		int crystal_challenge_1;
		int crystal_challenge_2;

		// 80080f18 (default)
		int boss_challenge_1;
		int boss_challenge_2;

		// 80080f20 (default)
		int purple_cup_1;
		int purple_cup_2;

		// 80080f28 (default)
		int arcade_1;
		int arcade_2;

	} kartSpawnOrder;

	// 80080F30
	s16 botsThrottle[0xC];

	// 80080F48
	MATRIX identity;

	// 80080F68
	struct ZoomData NearCam4x3; // 1P,3P,4P
	struct ZoomData NearCam8x3; // 2P
	struct ZoomData FarCam4x3;  // 1P,3P,4P
	struct ZoomData FarCam8x3;  // 2P

	// 80080FB0
	// end of race camera
	s16 EndOfRace_Camera_Size[0x12];

	// 80080fd4
	int Spin360_heightOffset_cameraPos[5];

	// 80080fe8 from LookAt
	int Spin360_heightOffset_driverPos[5];

	// 80080FFC
	char s_XA_ENG_XNF[0x10];
	char s_XA_MUSIC[0x14];
	char s_XA_ENG_EXTRA[0x18];
	char s_XA_ENG_GAME[0x18];

	// 80081050

	// Might only be 7, but 8th
	// is always zero, and the
	// 4 bytes of 8th slot is never used
	char *xaLanguagePtrs[8];

	// 80081070
	struct AudioMeta audioMeta[3];

#define NUM_MDM 0xe2

	// 80081088
	struct MetaDataMODEL MetaDataModels[NUM_MDM];

	// 80081B20
	void *ptrRenderedQuadblockDestination_forEachPlayer[4];

	// the quadblock destination is in the 80096404 region

	// 80081B30
	void *ptrRenderedQuadblockDestination_again[4];

	// 80081B40
	// 0x230 bytes of colors
	u32 colors[NUM_COLORS][4];

	// 80081D70
	u32 *ptrColor[NUM_COLORS];

	// 80081dfc
	u16 ghostScrambleData[0x2ae];

	// 80082358
	s16 font_IconGroupID[FONT_NUM];

	// 80082360
	s16 font_charPixWidth[FONT_NUM];

	// 80082368
	s16 font_charPixHeight[FONT_NUM];

	// 80082370
	// punctuation, like period and colon
	s16 font_puncPixWidth[FONT_NUM];

	// 80082378
	// Contains the icon IDs of each ASCII character and reserved kana slots.
	u8 font_characterIconID[0xE0];

	// 80082458
	s16 font_buttonScale[FONT_NUM];

	// 80082460
	// added to character width, when using buttons
	s16 font_buttonPixWidth[FONT_NUM];

	// 80082468
	s16 font_buttonPixHeight[FONT_NUM];

	// 80082470
	char font_indentIconID[FONT_NUM * 2];

	// 80082478
	// 0x8 is debug width, 0xA is debug height, 0xC is small width, 0xE is small height, so on
	s16 font_indentPixDimensions[FONT_NUM * 2];

	// 80082488
	u16 pauseScreenStrip[0x10];

	// 800824a8
	struct GamepadButtonMap gamepadMapBtn[20];

	// 80082548
	SpuReverbAttr reverbParams[5]; // 5*0x14 = 0x64

	// distort = [0, 0xff],
	// one value for each distortion

	// 800825ac
	int distortConst_Engine[0x100];

	// 800829ac
	int distortConst_OtherFX[0x100];

	// 80082dac
	u8 volumeLR[0x100];

	// 80082eac
	// for notes ABCDEFG, and if all
	// are set to the same value, all notes are the same
	u16 noteFrequency[0x6C];

	// 80082f84
	// array of data for Instrument Pitch
	u16 distortConst_Music[0x40];


	// 80083004
	void (*opcodeFunc[0xb])(struct SongSeq *);

	// 80083030
	int opcodeOffset[0xb];

	// 8008305c
	// 0x84-byte entry
	struct
	{
		s16 index[0x16]; // contains 0x13 numbers

		struct
		{
			void *ptr;
			int num;
		} voiceSet[0xb];

	} voiceData[0x10];

	// 8008389c
	int voiceSetPtr[0x10];

	// 800838dc
	u8 voiceID[0x18];


	// 800838f4
	u8 advHubSongSetBytes[0x14];

	// 80083908
	s16 nTropyXA[6];

	// 80083914
	char reverbMode[0x38];

	// 8008394c
	char levBank_FX[0x20];

	// 8008396c
	char levBank_Song[0x20];

	// 8008398c
	u8 levAmbientSound[0x84];

	// 80083a10
	DriverModelExtraSlot driverModelExtras[LOAD_DRIVER_MODEL_EXTRA_COUNT];

	// 80083a1c
	struct Model *podiumModel_firstPlace;
	struct Model *podiumModel_secondPlace;
	struct Model *podiumModel_thirdPlace;
	struct Model *podiumModel_tawna;

	// 80083a2c
	struct Model *podiumModel_unk1;

	// 80083a30
	struct Model *podiumModel_dingoFire;

	// 80083a34
	struct Model *podiumModel_unk2;

	// 80083a38
	struct Model *podiumModel_podiumStands;

	// 80083a3c
	struct LoadQueueSlot currSlot;

	// 80083a54
	// see FUN_80032700
	u8 characterIDs_2P_AIs[LOAD_2P_AI_SET_COUNT][LOAD_2P_AI_SET_RACER_COUNT];

	// 80083A70
	// funcptrs callback 230,231,232,233
	// 230 = 800319f4
	// 231 = 80031a08
	// 232 = 80031a20
	// 233 = 80031a38
	void *overlayCallbackFuncs[4]; // probably `(void(*)(struct LoadQueueSlot*))[4]`

	// 80083A80
	struct MetaDataLEV metaDataLEV[0x41];

	// 80084098
	// [0] (gemstone) = 0x62 (beat oxide)
	// [1] (n sanity) = 0x5E (ripper roo key)
	// etc
	s16 BeatBossPrize[6];

	// 800840a4
	// 5 cups, 4 tracks each
	int advCupTrackIDs[5 * 4];

	// 800840f4
	// array of track IDs in Adv, in order of trophies
	s16 advHubTrackIDs[16];

	// 80084114
	struct AdventureCup AdvCups[5];

	// 8008413C
	// 0 - ripper roo's challenge
	// 1 - papu's challenge
	// ...
	s16 lng_challenge[6];

	// 80084148
	struct
	{
		// used to draw each string
		// in cup menu, and intro-race cutscene
		s16 lngIndex_CupName;

		struct
		{
			// used to load LEV
			s16 trackID;

			// used to draw in cup menu
			s16 iconID;
		} CupTrack[4];

	} ArcadeCups[4];

	// 0x2C bytes large
	// 80084190
	struct RectMenu menuRacingWheelConfig;

	// 0x800841BC
	struct MenuRow rowsQuit[3];

	// 0x2C bytes large
	// 0x800841D0
	struct RectMenu menuQuit;

	// 800841FC -- 24 bytes (0x18)
	struct RacingWheelData rwd[4];

	// 80084214
	char kartHwlPath[0x14];

	// 80084228
	void *PtrClipBuffer[4];

	// 80084238
	s16 lngIndex_unused_multiplayerDirections[6];

	// 80084244
	s16 lngIndex_gamepadUnplugged[6];

	// 80084250
	// heights that "gamepad unplugged" can be at
	s16 errorPosY[4];

	// 80084258

	// block should be 0x78 bytes

	// 80084258
	struct RaceWheelConfigOption raceConfig_DeadZone[4];

	// 80084270
	struct RaceWheelConfigOption raceConfig_Range[5];
	s16 padding8008428e;

	// 80084290
	// number of options on each page of race wheel config
	u16 raceConfig_unk80084290[14];

	// 800842ac
	u8 raceConfig_colors_arrows[0xc];

	// 800842B8
	u8 raceConfig_colors_blueRect[0x18];

	// 800842D0
	u8 jogConTriangleColors[0xc];

	// 800842DC
	s16 unkNamcoGamepad_800842DC[0x30 / 2];

	// 8008430c
	int gGT_gameMode1_VibPerPlayer[4];

	// 8008431c
	// Controller 1, 2, 1A, 1B, 1C, 1D
	s16 Options_StringIDs_Gamepads[6];

	// 80084328
	// FX, MUSIC, VOICE, 4th for padding
	s16 Options_StringIDs_Audio[4];

	// 0x80084330
	// horizontal bar (blue),
	// vertical bar (white),
	// outer vertical bars (black)
	char Options_VolumeSlider_Colors[0x14];

	// 0x80084344
	struct
	{
		u16 posY;
		u16 sizeY;
	} Options_HighlightBar[9];

	// 0x80084368
	struct MenuRow rowsAdvHub[5];

	// +2 padding
	char padding_advhub[2];

	// 0x80084388 -- 2C
	struct RectMenu menuAdvHub;

	// 0x800843B4
	struct MenuRow rowsAdvRace[5];

	// +2 padding
	char padding_advrace[2];

	// 0x800843D4 -- 2C
	struct RectMenu menuAdvRace;

	// 0x80084400
	struct MenuRow rowsAdvCup[4];

	// 0x80084418 -- 2C
	struct RectMenu menuAdvCup;

	// 0x80084444
	struct MenuRow rowsBattle[8];

	// 0x80084474 -- 2c
	struct RectMenu menuBattle;

	// 0x800844A0
	struct MenuRow rowsArcadeCup[4];

	// 0x800844B8 -- 2c
	struct RectMenu menuArcadeCup;

	// 0x800844E4
	struct MenuRow rowsArcadeRace[7];

	// +2 padding
	char padding_arcaderace[2];

	// 0x80084510
	struct RectMenu menuArcadeRace;

	// 0x8008453C
	struct
	{
		// 0x8008453C
		int nTropyOpen; // 1

		// 0x80084540
		int nOxideOpen; // 2

	} bitIndex_timeTrialFlags_saveData;

	// 0x80084544
	struct
	{
		// 0x80084544
		int nTropyOpen; // 1

		// 0x80084548
		int nOxideOpen; // 2

	} bitIndex_timeTrialFlags_flashingText;

	// 0x8008454C
	// 1P, 2P, 4P
	// LEV 0 - 0x19 (0x1c for alignment)
	u8 primMem_SizePerLEV_1P[0x1c];
	u8 primMem_SizePerLEV_2P[0x1c];
	u8 primMem_SizePerLEV_4P[0x1c];

	// 0x800845a0
	// trigonometry approximation table (1kb)
	struct TrigTable trigApprox[0x400];

	// 0x800855A0
	int memcardIcon_CrashHead[0x40];

	// 0x800856A0
	int memcardIcon_Ghost[0x40];

	// 0x800857A0
	int memcardIcon_PsyqHand[0x40];

	// 0x800858A0
	struct MetaDataBOSS BossWeaponOxide[7 * 2];

	// 0x80085910
	struct MetaDataBOSS BossWeaponRoo[3 * 2];

	// 0x80085940
	struct MetaDataBOSS BossWeaponPapu[3 * 2];

	// 0x80085970
	struct MetaDataBOSS BossWeaponJoe[3 * 2];

	// 0x800859A0
	struct MetaDataBOSS BossWeaponPinstripe[3 * 2];

	// 0x800859d0
	struct MetaDataBOSS *bossWeaponMetaPtr[5];


	// address 0x800859E4
	// size 0x14
	// BASCUS-94426-SLOTS
	char s_BASCUS_94426_SLOTS[0x14];

	// 0x800859F8
	u8 memcardIcon_HeaderSLOTS[0x38];

	// Question marks are part of strings
	// 80085A30
	char s_BASCUS_94426G_Question[0x14];

	// 0x80085A44
	// size 0x10
	// BASCUS-94426G*
	char s_BASCUS_94426G_Star[0x10];

	// 0x80085A54
	struct MenuRow rowsSaveGame[3];

	// +2 padding (0x14 total) 0x14 = 20, 3*6 +2
	char padding_savegame[2];

	struct RectMenu menuSaveGame;

	// 0x80085A94
	// has internal pointer to 80043b30,
	// which loads a LEV from track selection
	struct RectMenu menuQueueLoadTrack;

	// 80085AC0
	// MATRIX struct at 80085AC0
	MATRIX matrixTitleFlag;

	// 80085AE0
	int checkerFlagVariables[5];

	// 80085AF4
	s16 PlayerCommentBoxParams[8];

	// 80085B04
	// 0 - Warning, No Memory Card (save/load)
	// 1 - Warning, Memory Card Unformatted
	// 2 - Formatting...
	// 3 - Saving to Memory Card...
	// 4 - Loading...
	// 5 - Checking... No Memory Card (new profile)
	// 6 - Warning, not enough room to save ghost (two blocks)
	// 7 - error occured whlie reading memory card
	// 8 - NULL (draw no box)
	// 9 - No Data
	int messageScreens[10]; // or is it (dec) 14?

	// 80085B2C
	// [0] = 0x13C - FINISHED!
	// [1,2,3] = 0xFFFF
	int lngIndex_FinishOrLoser[4];

	// 80085B3C
	struct MenuRow rowsGreenLoadSave[5];

	// +2 padding (0x14 total) 0x14 = 20, 3*6 +2
	char padding_greenloadsave[2];

	// 80085b5c
	// menu for green save/load screen
	struct RectMenu menuGreenLoadSave;


	// 80085b88
	// menu to draw adventure profiles
	struct RectMenu menuFourAdvProfiles;

	// 80085bb4
	// menu for ghosts
	struct RectMenu menuGhostSelection;

	// 80085be0
	// menu for "Warning, no memory card"
	struct RectMenu menuWarning2;

	// 80085c0c
	// menu for "Please Enter Your Name"
	struct RectMenu menuSubmitName; // on-screen keyboard

	// 80085c38
	struct RectMenu menuQueueLoadHub;

	// 0x80085C64
	// appear in save/load screen
	struct
	{
		// 0x0
		s16 modelID;
		s16 scale;

		// 0x4
		// parameter to Vector_SpecLightSpin3D
		SVec3 vec3_specular_inverted;

		// 0xA
		char r;
		char g;
		char b;
		char a;

		// 0xE - size of struct

		// [0] = Relic
		// [1] = Key
		// [2] = Trophy
		// four sets of three,
		// one for each AdvProfile

	} MetaDataLoadSave[3 * 4];

	// 80085D0C
	// used in the same function as
	// MetaDataSaveLoad, but usage is unknown
	s16 spinOffset_LoadSave[4];

	// 80085d14
	s16 lngIndex_LoadSave[4];

	// "overwrite" can be triggered when
	// going to Adventure -> New and trying
	// to save over an existing file

	// 80085D1C
	struct MenuRow rowsOverwrite[3];

	// 80085D30
	struct RectMenu menuOverwriteAdv;

	// 80085D5C
	struct RectMenu menuOverwriteGhost;

	// 80085D88
	s16 lngStringsSaveLoadDelete[6];

	// A.B.C.D... all the way to Z and then numbers,
	// used in high score "Enter Your Name" window
	// 80085D94
	// 26 letters, 10 numbers, period, underscore, arrow, nullptr
	u16 unicodeAscii[40];

	// 80085DE4
	// pointer to sounds for menus
	int soundIndexArray[6];

	// 80085dfc

	// 00 - weaponIcon
	// 01 - lapCount
	// 02 - bigNumber
	// 03 - wumpaModel
	// 04 - wumpaNum
	// 05 - bigNumberSuffix
	// 06 - jumpMeter
	// 07 - ???
	// 08 - driftMeter
	// 09 - speedometer
	// 0A - ???
	// 0B - juicedUp_behindWeapon
	// 0C - juicedUp_behindWumpa
	// 0D - numLives
	// 0E - advhub_numRelic
	// 0F - advhub_numKey
	// 10 - advhub_numTrophy
	// 11 - numCrystal
	// 12 - LetterCTR
	// 13 - timeCrateNum
	// 14 - num elements

	// NOTE(aalhendi): Garage has four PLAYER threads with one viewport.
	// Keep all seven player layouts in one bank for cross-group traversal.
	struct UiElement2D hudElements[7 * UI_HUD_SLOT_COUNT];

	// 8008625c, array of four pointers,
	// [0] = 1P P1
	// [1] = 2P P1
	// [2] = 4P P1
	// [3] = 4P P1
	struct UiElement2D *hudStructPtr[4];

	// 8008626c
	// 8 XY values
	s16 trackerAnim1[8 * 2];

	// 8008628c
	// 11 XY values, but ND code
	// sets variable to 12 instead of 11,
	// Naughty Dog bug?
	s16 trackerAnim2[0xb * 2];

	// 800862b8
	s16 rankIconsDesired[8];

	// 800862c8
	s16 rankIconsCurr[8];

	// 800862d8
	s16 rankIconsTransitionTimer[8];

	// 800862e8
	s16 trackerTimer[4];

	// 800862f0
	s16 trackerDist[4];

	// 800862f8
	s16 trackerType[4];

	// 0x80086300
	struct MenuRow rowsRetryExit[3];

	// +2 padding

	// 0x80086314
	struct RectMenu menuRetryExit;

	// 0x80086340
	int RelicTime[3 * 18];

	// 0x80086418
	struct
	{
		SVec2 pos[3];

		// Two blink frames, each containing the three packed vertex colors.
		s32 colors[2][3];

	} playerIconAdvMap;

	// 0x8008643C
	// FUN_8005045c
	s16 stringIndexSuffix[8];

	// 0x8008644C
	// FUN_80050654
	s16 battleScoreColor[4][4];

	// 0x8008646C
	Point speedometerBG_vertData[2][14];

	// 0x800864DC
	struct EndRaceQuipData endRaceQuips;

	// 0x80086d2c
	// Red, Green, Blue, Yellow, Purple, NULL
	s16 advCupStringIndex[6];

	// 0x80086d38
	// Wumpa, Crystal, Nitro, Crash, NULL, NULL
	s16 arcadeVsCupStringIndex[6];

	// 0x80086d44
	// characterIDs of all racers
	// in order of cup rank
	// 1st, 2nd, 3rd, etc.
	int cupPositionPerPlayer[8];

	// 0x80086d64
	// 9, 6, 3, 1, 0, 0, 0, 0
	int cupPointsPerPosition[8];

	// 0x80086d84
	// Copy one row into another
	// to make duplicates of icons
	// in character selection screen
	struct MetaDataCHAR MetaDataCharacters[0x10];

	// 0x80086e84
	s16 characterIDs[8];

	// 0x80086e94
	// bakedGteMath[BAKED_GTE_MATRIX_NONE] is blank,
	// all the rest correspond
	struct MatrixND matArr01[0xB];  // BAKED_GTE_MATRIX_WHEELIE_START
	struct MatrixND matArr02[0x1];  // BAKED_GTE_MATRIX_WHEELIE_HOLD
	struct MatrixND matArr03[0x9];  // BAKED_GTE_MATRIX_WHEELIE_RECOVER
	struct MatrixND matArr04[0x10]; // BAKED_GTE_MATRIX_CRASH_FALL
	struct MatrixND matArr05[0xF];  // BAKED_GTE_MATRIX_SQUISH_RECOVER
	struct MatrixND matArr06[0x1B]; // BAKED_GTE_MATRIX_BLASTED

	// jump animations
	struct MatrixND matArr07[0x4]; // Crash Bandicoot jump
	struct MatrixND matArr08[0x4]; // cortex
	struct MatrixND matArr09[0x4]; // tiny
	struct MatrixND matArr0A[0x4];
	struct MatrixND matArr0B[0x4]; // ...
	struct MatrixND matArr0C[0x4];
	struct MatrixND matArr0D[0x4];
	struct MatrixND matArr0E[0x4];
	struct MatrixND matArr0F[0x4];
	struct MatrixND matArr10[0x4];
	struct MatrixND matArr11[0x4];
	struct MatrixND matArr12[0x4];
	struct MatrixND matArr13[0x4]; // N Tropy jump

	// ^^^
	// (0xD) penta uses ripper roo
	// (0xE) fake crash uses crash bandicoot
	// (0xF) oxide uses crash bandicoot

	// 0x80087EF4 - pointer to 0x80086e94
	struct BakedGteMatrixTable bakedGteMath[BAKED_GTE_MATRIX_COUNT];

	// 0x80087f94
	struct Scrub MetaDataScrub[7];

	// 0x80088004
	// MetaDataTerrain offset 0x18
	struct ParticleEmitter emSet_DirtLR[8];
	struct ParticleEmitter emSet_GrassL[10];
	struct ParticleEmitter emSet_GrassR[10];
	struct ParticleEmitter emSet_SnowLR[6];

	// 0x800884CC
	struct Terrain MetaDataTerrain[0x15];

	// 0x80088A0C
	struct MetaPhys metaPhys[65]; // 0x71C bytes total

	// 80089128, nullify to remove Player bubble exhaust underwater in 1P mode
	struct ParticleEmitter emSet_Exhaust_Water[7];

	// 80089224
	struct ParticleEmitter emSet_Exhaust_High[8];

	// 80089344, nullify to remove Player exhaust in 2P mode
	struct ParticleEmitter emSet_Exhaust_Med[8];

	// 80089464, nullify to remove AI exhaust, or players in 3P+4P mode
	struct ParticleEmitter emSet_Exhaust_Low[8];

	// 80089584, nullify to remove Ground sparks
	struct ParticleEmitter emSet_GroundSparks[9];

	// 800896c8, nullify to remove Wall sparks
	struct ParticleEmitter emSet_WallSparks[9];

	// 8008980c, nullify to remove Mud splashes
	struct ParticleEmitter emSet_MudSplash[0xA];

	// 80089974, nullify to remove smoke particles while burned (tiger temple, mystery caves)
	struct ParticleEmitter emSet_BurnSmoke[8];

	// 80089a94, nullify to remove "falling" particles, when you splash in water or something
	struct ParticleEmitter emSet_Falling[6];

	// refer to chart
	// https://media.discordapp.net/attachments/637616020177289236/982513721354092564/unknown.png?width=602&height=431

	// 80089b6c, Itemset 1 for Races
	char RNG_itemSetRace1[0x14];

	// 80089b80, Itemset 2 for Races
	char RNG_itemSetRace2[0x34];

	// 80089bb4, Itemset 3 for Races
	char RNG_itemSetRace3[0x14];

	// 80089bc8, Itemset 4 for Races
	char RNG_itemSetRace4[0x14];

	// 80089bdc, Itemset for Boss races
	char RNG_itemSetBossrace[0x14];

	// 80089bf0, Itemset for Battle Mode
	char RNG_itemSetBattleDefault[0x14];

	// 80089c04, nullify to remove warpball particles
	struct ParticleEmitter emSet_Warpball[0xB];

	// 80089eb0 and 8008a018 are unidentified effects.

	// 80089d90, nullify to remove maskgrab particles (similar to "drop", not the same)
	struct ParticleEmitter emSet_Maskgrab[0x1C];

	// 8008a180, nullify to remove warppad dustpuff particles
	struct ParticleEmitter emSet_Warppad[0x8];

	// 8008a2a0
	// int placeholder_lastByte;

	// 8008a2a0 -- confetti data
	// 8008a344 -- 8 jmp pointers for normal tire drawing
	// 8008a364 -- 8 jmp pointers for reflected tire drawing
	// 8008a384 -- 0x80 bytes, tire sprite index for each rotation angle
	// 8008a404 -- int last rotation?
	// 8008a408 -- 8 jmp pointers for RenderListInit
	// 8008a428 -- 7 jmp pointers for RenderBucket
	// 8008a444 -- 7 jmp pointers for RenderBucket
	// 8008a474 -- 3 funcPtrs for RenderBucket

	// ==== End of ND ====
	// ==== Start PSYQ ====

	// From here to end is probably all psyq data
	// 8008a480 -- count 0 to 0x200
	// 8008ac84 -- mostly-empty data
	// 8008ad7c -- funcPtr to Printf
	// 8008b000 to 8008c000 -- $sp for psyq libs
	// 8008c050 -- check if booted before
	// 8008c054 -- pointer to first overlay
	// 8008c05c -- pointer to first exe function
	// 8008cf6b -- end of Data
};

CTR_STATIC_ASSERT(offsetof(struct Data, podiumModel_firstPlace) == offsetof(struct Data, driverModelExtras) + sizeof(((struct Data *)0)->driverModelExtras));
CTR_STATIC_ASSERT(offsetof(struct Data, currSlot) == offsetof(struct Data, driverModelExtras) + 11 * sizeof(void *));
CTR_STATIC_ASSERT(sizeof(((struct Data *)0)->characterIDs_2P_AIs) == 0x1c);
CTR_STATIC_ASSERT(offsetof(struct Data, bakedGteMath) == 0x7554);
CTR_STATIC_ASSERT(offsetof(struct Data, endRaceQuips) == 0x5b3c);
CTR_STATIC_ASSERT(offsetof(struct Data, advCupStringIndex) == 0x638c);
CTR_STATIC_ASSERT(sizeof(((struct Data *)0)->bakedGteMath) == BAKED_GTE_MATRIX_COUNT * 8);

// NOTE(aalhendi): Grouping the resident block keeps its far-page base and
// field offsets shared by native and PSX instead of duplicating raw addresses.
struct MemcardState
{
	// NOTE(aalhendi): Bit 0 copies frame 2 into frame 1.
	s32 memcardUnk1;
	// NOTE(aalhendi): MC_RESULT and MC_ACTION state.
	s16 desired_memcardResult;
	s16 frame1_memcardAction;
	s16 frame1_memcardSlot;
	s16 frame2_memcardAction;
	s16 frame2_memcardSlot;
	s16 frame3_memcardAction;
	s16 frame3_memcardSlot;
	s16 frame4_memcardAction;
	s16 frame4_memcardSlot;
	s16 padding8009aa46;
	char *ghostProfile_fileName;
	char *ghostProfile_fileIconHeader;
	// NOTE(aalhendi): Destination for ghost load; source for ghost save.
	struct GhostHeader *ghostProfile_ptrGhostHeader;
	s16 ghostProfile_size3E00;
	// NOTE(aalhendi): Set for one frame, then reset to -1.
	s16 ghostProfile_rowSelect;
	s16 ghostProfile_indexSave;
	s16 ghostProfile_indexLoad;
	s16 numGhostProfilesSaved;
	s16 padding_8009aa5e;
	struct GhostProfile ghostProfile_memcard[7];
	struct GhostProfile ghostProfile_current;
};

CTR_STATIC_ASSERT(sizeof(struct MemcardState) == 0x1d0);
CTR_STATIC_ASSERT(offsetof(struct MemcardState, numGhostProfilesSaved) == 0x2c);
CTR_STATIC_ASSERT(offsetof(struct MemcardState, ghostProfile_memcard) == 0x30);

// .text
// ram:800123e0-ram:8008099f
// assembly code

// ".data"
// ram:800809a0-ram:8008cf6b
// hand-initialized global objects
extern struct Data data;

// BSS is not a part of the EXE file,
// it is allocated into RAM at startup
// 0x8008d668 - 0x8009f6fc
extern struct BSS bss;

CTR_STATIC_ASSERT(sizeof(struct MetaDataCHAR) == 0x10);
CTR_STATIC_ASSERT(offsetof(struct MetaDataCHAR, iconID) == 0x8);
CTR_STATIC_ASSERT(sizeof(((struct MetaDataCHAR *)0)->iconID) == 0x2);
CTR_STATIC_ASSERT(offsetof(struct MetaDataCHAR, engineID) == 0xc);

// OVR1
// 8009f6fc - 800a0cb8

// OVR2
// 800a0cb8 - 800ab9f0

// OVR3
// 800ab9f0 - 800ba9f0

// MEMPACK
// 800ba9f0 - 801ff800

// SP
// 801ff800 - 80200000

CTR_STATIC_ASSERT(sizeof(struct Terrain) == 0x40);
CTR_STATIC_ASSERT(offsetof(struct Terrain, speedMultiplier) == 0x8);
CTR_STATIC_ASSERT(offsetof(struct Terrain, slowUntilSpeed) == 0xc);
CTR_STATIC_ASSERT(offsetof(struct Terrain, counterSteerRatio) == 0x10);
CTR_STATIC_ASSERT(offsetof(struct Terrain, turnLeanScale) == 0x14);
CTR_STATIC_ASSERT(offsetof(struct Terrain, groundFrictionScale) == 0x20);
CTR_STATIC_ASSERT(offsetof(struct Terrain, turnAngleScale) == 0x24);
CTR_STATIC_ASSERT(offsetof(struct Terrain, turnResponseScale) == 0x28);
CTR_STATIC_ASSERT(offsetof(struct Terrain, skidSound) == 0x30);
CTR_STATIC_ASSERT(offsetof(struct Terrain, bot.fields.speedFlags) == 0x36);
CTR_STATIC_ASSERT(offsetof(struct Terrain, bot.fields.targetSpeedScale) == 0x38);
CTR_STATIC_ASSERT(offsetof(struct Terrain, bot.fields.accelerationScale) == 0x3a);
CTR_STATIC_ASSERT(offsetof(struct Terrain, botFrictionScale) == 0x3c);
CTR_STATIC_ASSERT(offsetof(struct Terrain, padding_0x3e) == 0x3e);
CTR_STATIC_ASSERT(sizeof(((struct Terrain *)0)->bot.fields.speedFlags) == 0x2);
CTR_STATIC_ASSERT(sizeof(((struct Terrain *)0)->bot.fields.targetSpeedScale) == 0x2);
CTR_STATIC_ASSERT(sizeof(((struct Terrain *)0)->bot.fields.accelerationScale) == 0x2);
CTR_STATIC_ASSERT(sizeof(((struct Terrain *)0)->botFrictionScale) == 0x2);
CTR_STATIC_ASSERT(sizeof(struct Scrub) == 0x10);
CTR_STATIC_ASSERT(sizeof(ScrubFlags) == 0x4);
CTR_STATIC_ASSERT(sizeof(TerrainFlags) == 0x4);
CTR_STATIC_ASSERT(sizeof(TerrainBotFlags) == 0x2);
CTR_STATIC_ASSERT(offsetof(struct Scrub, flags) == 0x4);
CTR_STATIC_ASSERT(offsetof(struct Scrub, speedLimit) == 0x8);
CTR_STATIC_ASSERT(offsetof(struct Scrub, impactAngle) == 0xC);
CTR_STATIC_ASSERT(sizeof(struct MetaDataLEV) == 0x18);
CTR_STATIC_ASSERT(sizeof(struct MetaDataMODEL) == 0xC);

#define OFFSETOF_DATA(ELEMENT)            ((u32)0x800809a0 + OFFSETOF(struct Data, ELEMENT))

// NOTE(aalhendi): The retail memcard assembly uses $gp-relative operands.
// Keep their displacements tied to the shared layouts, including the icon's
// data-relative address, so a layout edit cannot silently change their meaning.
#define CTR_MEMCARD_ICON_HAND_DATA_OFFSET 0x4e00

CTR_STATIC_ASSERT(offsetof(struct Data, memcardIcon_PsyqHand) == CTR_MEMCARD_ICON_HAND_DATA_OFFSET);

CTR_STATIC_ASSERT(OFFSETOF_DATA(rowsQuit) == 0x800841BC);
CTR_STATIC_ASSERT(OFFSETOF_DATA(menuQuit) == 0x800841D0);
CTR_STATIC_ASSERT(OFFSETOF_DATA(playerIconAdvMap) == 0x80086418);

#endif
