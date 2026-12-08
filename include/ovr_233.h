#ifndef CTR_NATIVE_OVR_233_H
#define CTR_NATIVE_OVR_233_H

enum
{
	CS_CAMERA_PAN = 0,
	CS_WAIT_INPUT = 1,
	CS_FADE_OUT = 2,
	CS_LOADING = 3,
	CS_FADE_IN = 4,
	CS_WAIT_END = 5,
};
typedef s32 CutscenePhase;

CTR_STATIC_ASSERT(sizeof(CutscenePhase) == 0x4);

struct CsThreadInitData
{
	SVec3Slot podiumPos;

	SVec3Slot characterPos;

	SVec3Slot rot;

	SVec3Slot derivedRot;
};

CTR_STATIC_ASSERT(sizeof(struct CsThreadInitData) == 0x20);
CTR_STATIC_ASSERT(offsetof(struct CsThreadInitData, podiumPos) == 0x0);
CTR_STATIC_ASSERT(offsetof(struct CsThreadInitData, characterPos) == 0x8);
CTR_STATIC_ASSERT(offsetof(struct CsThreadInitData, rot) == 0x10);
CTR_STATIC_ASSERT(offsetof(struct CsThreadInitData, derivedRot) == 0x18);

struct CsPodiumCameraThreadObj
{
	s16 pathFrame32;
	u16 pad_02;
};

CTR_STATIC_ASSERT(offsetof(struct CsPodiumCameraThreadObj, pathFrame32) == 0x0);
CTR_STATIC_ASSERT(sizeof(struct CsPodiumCameraThreadObj) == 0x4);

struct Prize
{
	// 0x0
	SVec3 posStart;
	s16 _pad_posStart;

	// 0x8
	SVec3 rot;
	s16 _pad_rot;

	// 0x10
	SVec3 targetScreenPos;
	s16 _pad_targetScreenPos;

	// 0x18
	s16 specLightVerticalStart;
	s16 specLightHorizontalStart;
	s16 specLightVerticalEnd;
	s16 specLightHorizontalEnd;

	// 0x20
	s16 specLightPhase;
	s16 orbitRadius;
	s16 heightOffset;

	// 0x26
	s16 flyToHudFramesLeft;

	// 0x28
	s16 flyToHudFramesTotal;

	// 0x2a
	s16 bounceFrameIndex;

	// 0x2c -- size of struct
};

CTR_STATIC_ASSERT(offsetof(struct Prize, posStart) == 0x0);
CTR_STATIC_ASSERT(offsetof(struct Prize, rot) == 0x8);
CTR_STATIC_ASSERT(offsetof(struct Prize, targetScreenPos) == 0x10);
CTR_STATIC_ASSERT(offsetof(struct Prize, specLightVerticalStart) == 0x18);
CTR_STATIC_ASSERT(offsetof(struct Prize, specLightPhase) == 0x20);
CTR_STATIC_ASSERT(offsetof(struct Prize, flyToHudFramesLeft) == 0x26);
CTR_STATIC_ASSERT(offsetof(struct Prize, bounceFrameIndex) == 0x2a);
CTR_STATIC_ASSERT(sizeof(struct Prize) == 0x2c);

struct CsParticleConfigMeta
{
	u8 iconGroupIndex;
	u8 frameOffset;
	u8 count;
	u8 flags;
};

struct CsParticleConfigSpawn
{
	s8 modelDelta;
	u8 pad[3];
};

struct CsParticleConfig
{
	struct ParticleEmitter *emitter;
	struct CsParticleConfigMeta meta;
	struct CsParticleConfigSpawn spawn;
};

CTR_STATIC_ASSERT(sizeof(struct CsParticleConfigMeta) == 0x4);
CTR_STATIC_ASSERT(sizeof(struct CsParticleConfigSpawn) == 0x4);
CTR_STATIC_ASSERT(sizeof(struct CsParticleConfig) == 0xc);

union CsOpcodeArg
{
	int i;
	u32 u;
	char *ptr;
};

struct CsOpcodeMeta
{
	s16 opcode;
	s16 animIndex;
	s16 frameStart;
	s16 frameEnd;
	union CsOpcodeArg arg0; // shorts 4/5
	union CsOpcodeArg arg1; // shorts 6/7
	s16 rotStart;
	s16 rotEnd;
};

typedef int CsOpcodeWord CTR_MAY_ALIAS;
typedef s16 CsOpcodeHalf CTR_MAY_ALIAS;
typedef s16 CsInitMatrixHalf CTR_MAY_ALIAS;

static inline CsOpcodeWord *CsOpcodeMeta_Words(struct CsOpcodeMeta *meta)
{
	return (CsOpcodeWord *)meta;
}

static inline const CsOpcodeWord *CsOpcodeMeta_ConstWords(const struct CsOpcodeMeta *meta)
{
	return (const CsOpcodeWord *)meta;
}

static inline CsOpcodeHalf *CsOpcodeMeta_Halves(struct CsOpcodeMeta *meta)
{
	return (CsOpcodeHalf *)meta;
}

enum CutsceneOpcode
{
	CS_OPCODE_ANIM_ROT_RANGE = 0x00,
	CS_OPCODE_GOTO = 0x01,
	CS_OPCODE_HIDE_INSTANCE_AND_END_THREAD = 0x02,
	CS_OPCODE_SPAWN_CHILD = 0x03,
	CS_OPCODE_BRANCH_IF_RANDOM_LE = 0x04,
	CS_OPCODE_PLAY_CONTEXT_FX = 0x05,
	CS_OPCODE_STOP_FX = 0x06,
	CS_OPCODE_START_MUSIC = 0x07,
	CS_OPCODE_RESTART_MUSIC = 0x08,
	CS_OPCODE_SET_VISIBLE_LOD = 0x09,
	CS_OPCODE_SET_PATH_MOTION = 0x0a,
	CS_OPCODE_SCALE_TO = 0x0b,
	CS_OPCODE_FADE_FROM_BLACK = 0x0c,
	CS_OPCODE_SET_CUTSCENE_FLAGS = 0x0d,
	CS_OPCODE_CLEAR_CUTSCENE_FLAGS = 0x0e,
	CS_OPCODE_RESELECT_LEVEL_SCRIPT = 0x0f,
	CS_OPCODE_REQUEST_LEVEL = 0x10,
	CS_OPCODE_WAIT_SWAP_QUEUE = 0x11,
	CS_OPCODE_PLAY_XA = 0x12,
	CS_OPCODE_WAIT_XA_DONE = 0x13,
	CS_OPCODE_YIELD = 0x14,
	CS_OPCODE_LOAD_LEVEL_STARS = 0x15,
	CS_OPCODE_RACEFLAG_TRANSITION1_IF_OFFSCREEN = 0x16,
	CS_OPCODE_ADVANCE_IF_RACEFLAG_ONSCREEN = 0x17,
	CS_OPCODE_RACEFLAG_TRANSITION2_IF_ONSCREEN = 0x18,
	CS_OPCODE_SET_PARTICLE_ID = 0x19,
	CS_OPCODE_HIDE_INSTANCE = 0x1a,
	CS_OPCODE_SHOW_INSTANCE = 0x1b,
	CS_OPCODE_ADD_INSTANCE_DEPTH_BIAS = 0x1c,
	CS_OPCODE_SET_INSTANCE_FLAGS = 0x1d,
	CS_OPCODE_CLEAR_INSTANCE_FLAGS = 0x1e,
	CS_OPCODE_SET_UNK4_1333 = 0x1f,
	CS_OPCODE_END_BOSS_CUTSCENE = 0x20,
	CS_OPCODE_SET_BOSS_CUTSCENE_INDEX = 0x21,
	CS_OPCODE_SET_CAMERA_DISTANCE = 0x22,
	CS_OPCODE_ADVANCE_IF_CREDITS_TEXT_VALID = 0x23,
	CS_OPCODE_CREDITS_DANCER = 0x24,
	CS_OPCODE_ADVANCE_IF_CREDITS_GHOSTS_READY = 0x25,
	CS_OPCODE_BRANCH_ADV_CHAR_SELECT = 0x26,
	CS_OPCODE_ADVANCE_IF_LEVEL_TIME_REACHED = 0x27,
	CS_OPCODE_SYNC_ANIM_FRAME = 0x28,
	CS_OPCODE_END_CREDITS = 0x29,
	CS_OPCODE_ANIM_SYNC_MARKER = 0x2a,
	CS_OPCODE_ANIM_RANGE = 0x2b,
	CS_OPCODE_SET_GAME_MODE_FLAGS = 0x2c,
	CS_OPCODE_SET_SUBTITLE = 0x2d,
	CS_OPCODE_UI_FADE_TO_BLACK = 0x2e,
	CS_OPCODE_WAIT_UI_FADE = 0x2f,
	CS_OPCODE_SET_AUDIO_VOLUME = 0x30,
};

enum CutsceneGameModeTarget
{
	CS_GAME_MODE_TARGET_GAME_MODE1 = 0,
	CS_GAME_MODE_TARGET_GAME_MODE2 = 1,
	CS_GAME_MODE_TARGET_RENDER_FLAGS_SET = 2,
	CS_GAME_MODE_TARGET_RENDER_FLAGS_CLEAR = 3,
};

enum CsOpcodeMetaFlags
{
	CS_OPCODE_META_HAS_ANIM_INDEX = 0x01,
	CS_OPCODE_META_HAS_FRAME_START = 0x02,
	CS_OPCODE_META_HAS_FRAME_END = 0x04,
	CS_OPCODE_META_HAS_ARG0 = 0x08,
	CS_OPCODE_META_HAS_ARG1 = 0x10,
	CS_OPCODE_META_HAS_ALIGNED_ARG1 = 0x20,
	CS_OPCODE_META_HAS_ROT_START = 0x40,
	CS_OPCODE_META_HAS_ROT_END = 0x80,
};


enum CutsceneObjFlags
{
	CS_FLAG_PATH_MOTION_DISABLED = 0x0001,
	CS_FLAG_RANDOM_ALPHA_SCALE = 0x0002,
	CS_FLAG_SKIP_PARENT_FRAME_TRANSFORM = 0x0004,
	CS_FLAG_WRITE_VERT_SPLIT_LINE = 0x0008,
	CS_FLAG_SKIP_PARENT_ROTATION = 0x0010,
	CS_FLAG_CAMERA_DISTANCE_OVERRIDE = 0x0020,
	CS_FLAG_INTERPOLATE_FRAMES_MS = 0x0040,
	CS_FLAG_ADV_CHAR_SELECT_LOGIC = 0x0080,
	CS_FLAG_ADV_CHAR_SELECT_SELECTED = 0x0100,
	CS_FLAG_XA_SYNC_ANIMATION = 0x0200,
	CS_FLAG_XA_PLAYBACK_STARTED = 0x0400,
	CS_FLAG_SOUND_ONSCREEN_ONLY = 0x1000,
};


struct Ovr233InitMatrixTableEntry;

struct CutsceneObj
{
	// 0x0
	struct IconGroup *ptrIcons;
	// 0x4
	s16 unk4;
	// 0x6
	s16 unk6;

	/* 0x8
	jittery number? color?
	usually has value of 0x2e808080 */
	int unk8;

	// 0xC
	s16 unk_C;
	// 0xE
	s16 unk_E;

	// 0x10
	struct CsOpcodeMeta *metadataMeta;

	// 0x14
	s16 opcodeDuration;

	// 0x16
	// determines time or frame animation
	u16 flags;

	// 1/32-frame animation or path time.
	int animFrame32;

	// Base yaw added after opcode rotation interpolation.
	s16 baseRotY;
	s16 lodIndex;
	SVec3 rot;
	s16 rotPad;
	u16 pathProgress32;

	// 0x2a
	s16 scaleSpeed;
	// 0x2c
	s16 desiredScale;

	struct
	{
		// 0x2e
		SVec2 textPos;

		// 0x32
		// index to subtitle text in LNG
		// -1 to disable
		s16 lngIndex;

		// 0x34
		s16 font;

		// 0x36
		s16 colors;

	} Subtitles;


	// 0x38
	char *currOpcode[2];
	// 0x40
	char *prevOpcode;

	// 0x44
	s8 particleID;
	u8 pad_45[2];
	// 0x47
	u8 animIndex;

	// 0x48
	struct Ovr233InitMatrixTableEntry *frameOverrideRoot;

	// 0x4c
	struct CsOpcodeMeta decodedOpcode;
};

#ifndef CTR_NATIVE
CTR_STATIC_ASSERT(sizeof(struct CsOpcodeMeta) == 0x14);
CTR_STATIC_ASSERT(OFFSETOF(struct CutsceneObj, rotPad) == 0x26);
CTR_STATIC_ASSERT(OFFSETOF(struct CutsceneObj, pathProgress32) == 0x28);
CTR_STATIC_ASSERT(OFFSETOF(struct CutsceneObj, particleID) == 0x44);
CTR_STATIC_ASSERT(OFFSETOF(struct CutsceneObj, pad_45) == 0x45);
CTR_STATIC_ASSERT(OFFSETOF(struct CutsceneObj, animIndex) == 0x47);
CTR_STATIC_ASSERT(OFFSETOF(struct CutsceneObj, frameOverrideRoot) == 0x48);
CTR_STATIC_ASSERT(OFFSETOF(struct CutsceneObj, decodedOpcode) == 0x4c);
CTR_STATIC_ASSERT(sizeof(struct CutsceneObj) == 0x60);
#endif

enum BOSS_CUTSCENE_ORDER
{
	// Gemstone
	OXIDE_TROPHIES,
	PINSTRIPE_BEAT,

	// Beach
	ROO_START,
	ROO_BEAT,

	// ruins
	PAPU_START,
	PAPU_BEAT,

	// glacier
	KJOE_START,
	KJOE_BEAT,

	// citadel
	PINSTRIPE_START,

	// 0x9
	OXIDE_RELICS_GEMSTONE,
	OXIDE_RELICS_BEACH,
	OXIDE_RELICS_RUINS,
	OXIDE_RELICS_GLACIER,
	OXIDE_RELICS_CITADEL,

	// 0xE
	BOSS_CUTSCENE_COUNT,
};

enum CsBossModelPart
{
	CS_BOSS_MODEL_HEAD,
	CS_BOSS_MODEL_BODY,
	CS_BOSS_MODEL_COUNT,
};

struct BossCutsceneData
{
	// 0x0
	// Optional texture, then head and body model files.
	s32 fileIDs[1 + CS_BOSS_MODEL_COUNT];

	// Unused, cause it does model->id
	// to get the model index anyway
	int modelIndex_unused;

	// 0x10
	char *opcode;

	// 0x14
	SVec3 camPos;
	s16 _pad_camPos;
	SVec3 camRot;
	s16 _pad_camRot;

	// 0x24
	SVec3 bossPos;
	s16 _pad_bossPos;
	SVec3 bossRot;
	s16 _pad_bossRot;

	// 0x34
};

struct CsInitMatrixEntry
{
	s16 offset[4];
	union
	{
		s16 raw[10];
		u32 words[5];
		struct
		{
			SVec3 rot;
			s16 rotPad;
			SVec3 scale;
			s16 scalePad;
			s16 matrixTail[2];
		} fields;
	} matrix;
	s16 pad[2];
};

static inline const CsInitMatrixHalf *CsInitMatrixEntry_ConstHalves(const struct CsInitMatrixEntry *entry)
{
	return entry->matrix.raw;
}

CTR_STATIC_ASSERT(sizeof(struct CsInitMatrixEntry) == 0x20);

struct Ovr233InitMatrixTableEntry
{
	struct CsInitMatrixEntry *data;
	int count;
};

CTR_STATIC_ASSERT(sizeof(struct Ovr233InitMatrixTableEntry) == 0x8);

extern int cs_VertSplitLine;
extern int cs_boolLoadNextSwap;
extern int cs_boolStartToSkip;
extern int cs_bossCutsceneIndex;
extern b16 cs_CutsceneManipulatesAudio;
extern struct ParticleEmitter cs_particleEmitterData[63];
extern struct CsParticleConfig cs_particleConfigs[8];
extern char cs_csOpcodeMetaPrefix[0x34];
extern char cs_bossOpcodeData[0x2b4];
extern char cs_script_tawnaNormal[0x28];
extern char cs_script_tawnaCredits[0x164c];
extern char cs_script_default[0x18];
extern char cs_script_dingofire[0x38];
extern char *cs_danceFirstScripts[0x10];
extern char cs_danceOtherOpcodeData[0x12d4];
extern char *cs_danceOtherScripts[0x10];
extern char cs_introModelOpcodeData[0x3b0];
extern char *cs_introModelScripts[0x10];
extern char cs_introCutsceneOpcodeData[0x11c];
extern char *cs_introCutsceneOpcodes[9];
extern char cs_introEndingOpcodeData[0x50];
extern char cs_creditsCutsceneOpcodeData[0x1dc];
extern char *cs_creditsCutsceneOpcodes[20];
extern char cs_creditsOpcodeData[0x40];
extern char cs_boxAndAdvCharSelectOpcodeData[0x10c4];
extern char *cs_boxModelScripts[0x2b];
extern char *cs_advCharSelectSelectOpcodes[8];
extern char *cs_advCharSelectDeselectOpcodes[8];
extern char *cs_boxAndAdvCharSelectExtraOpcodes[2];
extern struct CsInitMatrixEntry cs_cs_initMatrixData[190];
extern struct Ovr233InitMatrixTableEntry cs_cs_initMatrixTable[4];
extern char cs_cs_initMatrixBool;
extern Color cs_introClearBoxColor;
extern RECT cs_introClearBoxRect;
extern SVec3 cs_creditsDancerRotOffset;
extern struct BossCutsceneData cs_bossCS[0xE];
extern int cs_isCutsceneOver;
extern int cs_podiumCameraFrame;
extern s16 cs_volumeBackup[3];
extern int cs_podiumPrizeDropReady;
extern int cs_cutsceneState;
extern struct Model *cs_bossModels[CS_BOSS_MODEL_COUNT];

extern struct RectMenu cs_menuGarage;
extern s16 cs_garageCharacters[8];
extern s16 cs_garageStatLengths[3];
extern s16 cs_garageUnusedFrames;
extern s16 cs_garageMoveFrame;
extern s16 cs_garageZoomIn;
extern s16 cs_garageZoomOut;
extern s16 cs_garageDelay;
extern s16 cs_garageSelected;

extern struct Thread *cs_creditsThread;
extern struct Thread *cs_dancerThread;
extern struct Instance *cs_dancer;
extern s16 cs_creditsStringCount;
extern char **cs_creditsStrings;
extern s16 cs_creditsAllBlue;

#define CS_BIGFILE_HEADER      (ptrBigfileCdPos_2)
#define CS_LOAD_IN_PROGRESS    (load_inProgress)
#define CS_QUEUE_READY         (queueReady)
#define CS_QUEUE_LENGTH        (g_loadQueueLength)

#define CS_BOSS_HEAD_MODEL     (cs_bossModels[CS_BOSS_MODEL_HEAD])
#define CS_BOSS_BODY_MODEL     (cs_bossModels[CS_BOSS_MODEL_BODY])

#define CS_FX_VOLUME_BACKUP    (cs_volumeBackup[HOWL_VOLUME_TYPE_FX])
#define CS_MUSIC_VOLUME_BACKUP (cs_volumeBackup[HOWL_VOLUME_TYPE_MUSIC])
#define CS_VOICE_VOLUME_BACKUP (cs_volumeBackup[HOWL_VOLUME_TYPE_VOICE])

struct CreditsLevHeader
{
	int size;
	s16 numStrings;
	s16 unused_06;

	// char* ptrStrings[0];
};

#define CREDITSHEADER_GETSTRINGS(x) ((u32)x + sizeof(struct CreditsLevHeader))

#ifndef CTR_NATIVE
CTR_STATIC_ASSERT(OFFSETOF(struct CreditsLevHeader, numStrings) == 0x4);
CTR_STATIC_ASSERT(sizeof(struct CreditsLevHeader) == 0x8);
#endif

enum CreditsConstants
{
	CS_CREDITS_GHOST_COUNT = 5,
};

struct CreditsObj
{
	// 800b94bc (000)
	struct Model *creditGhostModel[CS_CREDITS_GHOST_COUNT]; // duplicates

	// 800b94d0 (014)
	struct Instance *creditGhostInst[CS_CREDITS_GHOST_COUNT];

	// 800b94e4 (028)
	struct ModelHeader creditGhostHeaders[CS_CREDITS_GHOST_COUNT][2];

	// 800b9764 (2a8)
	struct Model creditGhostModelCopies[CS_CREDITS_GHOST_COUNT];

	// 800b97dc (320)
	s16 countdown;

	// 800b97de (322)
	s16 unused_322;

	// 800b97e0 (324)
	int unused_324;

	// 800b97e4 (328)
	struct Instance *creditDanceInst; // base for copies

	// 800b97e8 (32c)
	s16 creditsPosY;

	// 800b97ea (32e)
	s16 unused_32e;

	// 800b97ec (330)
	char *creditsTopString;

	// 800b97f0 (334)
	char *epilogueTopString;

	// 800b97f4 (338)
	char *epilogueNextString;

	// 800b97f8 (33c)
	s16 epilogueFramesLeft;

	// 800b97fa (33e)
	s16 epiloguePosX_unused; // unused
};

#ifndef CTR_NATIVE
CTR_STATIC_ASSERT(OFFSETOF(struct CreditsObj, countdown) == 0x320);
CTR_STATIC_ASSERT(OFFSETOF(struct CreditsObj, creditsPosY) == 0x32c);
CTR_STATIC_ASSERT(OFFSETOF(struct CreditsObj, creditsTopString) == 0x330);
CTR_STATIC_ASSERT(sizeof(struct CreditsObj) == 0x340);
#endif

#define OVR233_CREDITS_OBJ_ASSERT(ELEMENT, OFFSET, SIZE)                 \
	CTR_STATIC_ASSERT(OFFSETOF(struct CreditsObj, ELEMENT) == (OFFSET)); \
	CTR_STATIC_ASSERT(sizeof(((struct CreditsObj *)0)->ELEMENT) == (SIZE))

OVR233_CREDITS_OBJ_ASSERT(creditGhostModel, 0x0, 0x14);
OVR233_CREDITS_OBJ_ASSERT(creditGhostInst, 0x14, 0x14);
OVR233_CREDITS_OBJ_ASSERT(creditGhostHeaders, 0x28, 0x280);
OVR233_CREDITS_OBJ_ASSERT(creditGhostModelCopies, 0x2a8, 0x78);
OVR233_CREDITS_OBJ_ASSERT(countdown, 0x320, 0x2);
OVR233_CREDITS_OBJ_ASSERT(unused_324, 0x324, 0x4);
OVR233_CREDITS_OBJ_ASSERT(creditDanceInst, 0x328, 0x4);
OVR233_CREDITS_OBJ_ASSERT(creditsPosY, 0x32c, 0x2);
OVR233_CREDITS_OBJ_ASSERT(creditsTopString, 0x330, 0x4);
OVR233_CREDITS_OBJ_ASSERT(epilogueTopString, 0x334, 0x4);
OVR233_CREDITS_OBJ_ASSERT(epilogueNextString, 0x338, 0x4);
OVR233_CREDITS_OBJ_ASSERT(epilogueFramesLeft, 0x33c, 0x2);
OVR233_CREDITS_OBJ_ASSERT(epiloguePosX_unused, 0x33e, 0x2);
CTR_STATIC_ASSERT(sizeof(struct CreditsObj) == 0x340);

#undef OVR233_CREDITS_OBJ_ASSERT

extern struct CreditsObj cs_creditsObj;

extern const Color csGarageWhite;

#ifndef CS_DECALHUD_ARROW_2D
#define CS_DECALHUD_ARROW_2D(icon, x, y, prim, ot, c0, c1, c2, c3, transparency, scale, rotation)                                                \
	DecalHUD_Arrow2D((icon), (x), (y), (prim), (ot), ColorCode_Load(&(c0)), ColorCode_Load(&(c1)), ColorCode_Load(&(c2)), ColorCode_Load(&(c3)), \
	                 (transparency), (scale), (rotation))
#endif

#endif
