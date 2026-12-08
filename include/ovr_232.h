#ifndef CTR_NATIVE_OVR_232_H
#define CTR_NATIVE_OVR_232_H


struct MaskHint
{
	struct MaskHint *self; // why?
	s16 scale;

	// end of struct
};

enum AdventureHubCounts
{
	AH_BOSS_KEY_COUNT = 4,
	AH_HUB_TRACK_COUNT = 4,
	AH_WOOD_DOOR_KEY_COUNT = 4,
};


enum AHHintMenuConstants
{
	AH_HINTMENU_ARROW_COUNT = 5,
	AH_HINTMENU_ARROW_SPACING = 0x32,
	AH_HINTMENU_ARROW_START_X = 0x95,
	AH_HINTMENU_ARROW_Y_OFFSET = 4,
	AH_HINTMENU_VISIBLE_ROWS = 5,
	AH_HINTMENU_SCROLL_MARGIN = AH_HINTMENU_VISIBLE_ROWS - 1,
	AH_HINTMENU_VIEW_COOLDOWN_FRAMES = 30,
	AH_HINTMENU_HISTORY_CAPACITY = 64,
	AH_HINTMENU_HINT_LNG_FIRST = LNG_GREETINGS,
	AH_HINTMENU_INPUT_VIEW_EXIT = BTN_CROSS_one | BTN_CIRCLE | BTN_SQUARE_one | BTN_TRIANGLE,
	AH_HINTMENU_INPUT_NAV = BTN_UP | BTN_DOWN | BTN_CROSS_one | BTN_CIRCLE | BTN_SQUARE_one | BTN_TRIANGLE,
	AH_HINTMENU_INPUT_CONFIRM = BTN_CROSS_one | BTN_CIRCLE,
	AH_HINTMENU_INPUT_BACK = BTN_TRIANGLE | BTN_SQUARE_one,
	AH_HINTMENU_INPUT_CLOSE = BTN_START | BTN_SQUARE_one | BTN_TRIANGLE,
};


enum AHMaskHintState
{
	AH_MASKHINT_STATE_IDLE = 0,
	AH_MASKHINT_STATE_REPEAT_PROMPT = 5,
};

enum AHMaskHintConstants
{
	AH_MASKHINT_SHORT_SPAWN_FRAMES = 20,
	AH_MASKHINT_LONG_SPAWN_FRAMES = CTR_SECONDS_TO_FRAMES(3),
	AH_MASKHINT_CAMERA_DELAY_FRAMES = CTR_SECONDS_TO_FRAMES(2),
	AH_MASKHINT_INTERRUPT_DONE_DELAY_FRAMES = CTR_SECONDS_TO_FRAMES(1),
	AH_MASKHINT_MAX_START_SPEED = 0x31,
	AH_MASKHINT_FULL_BLEND = FP_ONE,
	AH_MASKHINT_SPAWN_RING_FRAMES = 20,
	AH_MASKHINT_SPAWN_SPIRAL_RADIUS = 50,
	AH_MASKHINT_SPAWN_PARTICLES = 3,
	AH_MASKHINT_LEAVE_PARTICLES = 0x18,
	AH_MASKHINT_VANISH_PARTICLES = 20,
	AH_MASKHINT_SFX_SPAWN = 0x100,
	AH_MASKHINT_SFX_VANISH = 0x101,
};


enum BossGarageDoorDirectionID
{
	BOSS_GARAGE_DOOR_CLOSING = -1,
	BOSS_GARAGE_DOOR_STOPPED = 0,
	BOSS_GARAGE_DOOR_OPENING = 1,
};

typedef s32 BossGarageDoorDirection;

CTR_STATIC_ASSERT(sizeof(BossGarageDoorDirection) == 0x4);

struct BossGarageDoor
{
	BossGarageDoorDirection direction;

	// so you can't spam open/close
	int cooldown;

	struct Instance *garageTopInst;

	SVec3 rot;
	s16 _pad_rot;

	// 0x14 bytes large
};

CTR_STATIC_ASSERT(sizeof(struct BossGarageDoor) == 0x14);

#if 0
struct AdvPause {

};
#endif

enum WoodDoorCamFlags
{
	WdCam_None = 0,
	WdCam_FlyingOut = 1,
	WdCam_FullyOut = 2,
	WdCam_FlyingIn = 4,
	WdCam_CutscenePlaying = 0x10
};

typedef s16 WoodDoorCamFlagSet;

CTR_STATIC_ASSERT(sizeof(WoodDoorCamFlagSet) == 0x2);

enum AdventureHubDoorID
{
	AH_DOOR_BEACH_TO_GLACIER_PARK = 4,
	AH_DOOR_BEACH_TO_GEMSTONE_VALLEY = 5,
};

typedef s16 AdventureHubDoorID;

CTR_STATIC_ASSERT(sizeof(AdventureHubDoorID) == 0x2);

struct WoodDoor
{
	struct Instance *otherDoor;
	struct Instance *keyInst[AH_WOOD_DOOR_KEY_COUNT];

	// 0x14 (5)
	SVec3 doorRot;
	s16 _pad_doorRot;

	// 0x1c (7)
	WoodDoorCamFlagSet camFlags;
	s16 camTimer_unused;

	// 0x20 (8)
	int hudFlags;

	// 0x24 (9)
	s16 frameCount_unused;
	s16 frameCount_doorOpenAnim;

	// 0x28 (10)
	SVec3 keyRot;
	s16 _pad_keyRot;

	// 0x30 (12)
	s16 keyOrbit;
	s16 keyShrinkFrame;

	// 0x34
	AdventureHubDoorID doorID;
	s16 padding_0x36;

	// 0x38 bytes large
};

CTR_STATIC_ASSERT(sizeof(struct WoodDoor) == 0x38);

enum WarpPadInstanceSet
{
	// instances that appear
	// when warppad is closed
	WPIS_CLOSED_ITEM = 0,
	WPIS_CLOSED_X,
	WPIS_CLOSED_1S,
	WPIS_CLOSED_10S,

	// istances that appear
	// when warppad is open
	WPIS_OPEN_BEAM,
	WPIS_OPEN_RING1,
	WPIS_OPEN_RING2,
	WPIS_OPEN_PRIZE1,
	WPIS_OPEN_PRIZE2,
	WPIS_OPEN_PRIZE3,

	WPIS_NUM_INSTANCES
};

enum AdventureHubItemTypeID
{
	// Boss-garage and marker values are data IDs. Route values select lock behavior,
	// not a unique source/destination pair.
	AH_HUB_ITEM_RIPPER_ROO_GARAGE = 0,
	AH_HUB_ITEM_PAPU_PAPU_GARAGE,
	AH_HUB_ITEM_KOMODO_JOE_GARAGE,
	AH_HUB_ITEM_PINSTRIPE_GARAGE,
	AH_HUB_ITEM_OXIDE_WARPPAD,
	AH_HUB_ITEM_SAVE_LOAD_MARKER = 100,
	AH_HUB_ITEM_ROUTE_KEY1_IF_BEACH = -1,
	AH_HUB_ITEM_ROUTE_OPEN_A = -2,
	AH_HUB_ITEM_ROUTE_OPEN_B = -3,
	AH_HUB_ITEM_ROUTE_KEY2 = -4,
	AH_HUB_ITEM_ROUTE_KEY3 = -5,
};

typedef s16 AdventureHubItemType;

enum AdventureHubItemList
{
	AH_HUB_ITEM_LIST_END_POS_X = -1,
};

CTR_STATIC_ASSERT(sizeof(AdventureHubItemType) == 0x2);

struct HubItem
{
	// 0x0
	s16 posX;
	s16 posY;

	// 0x4
	s16 angle;

	// 0x6
	AdventureHubItemType iconType;

	// 0x8 -- size
};

CTR_STATIC_ASSERT(sizeof(struct HubItem) == 0x8);
CTR_STATIC_ASSERT(OFFSETOF(struct HubItem, posX) == 0x0);
CTR_STATIC_ASSERT(OFFSETOF(struct HubItem, posY) == 0x2);
CTR_STATIC_ASSERT(OFFSETOF(struct HubItem, angle) == 0x4);
CTR_STATIC_ASSERT(OFFSETOF(struct HubItem, iconType) == 0x6);

enum AHWarpPadVisualState
{
	AH_WP_VISUAL_LOCKED = 0,
	AH_WP_VISUAL_TROPHY_OPEN,
	AH_WP_VISUAL_COMPLETE,
	AH_WP_VISUAL_RELIC_TOKEN_OPEN,
	AH_WP_VISUAL_COLOR_CYCLE_OPEN,
	AH_WP_VISUAL_COUNT,
};


enum AHPausePageType
{
	AH_PAUSE_PAGE_HUB = 0,
	AH_PAUSE_PAGE_TOKEN_TOTALS,
	AH_PAUSE_PAGE_RELIC_TOTALS,
};

enum AHPauseIconIndex
{
	AH_PAUSE_ICON_NONE = -1,
	AH_PAUSE_ICON_FIRST_GEM = 0,
	AH_PAUSE_ICON_BOSS_KEY = 5,
	AH_PAUSE_ICON_SAPPHIRE_RELIC = 6,
	AH_PAUSE_ICON_GOLD_RELIC = 7,
	AH_PAUSE_ICON_PLATINUM_RELIC = 8,
	AH_PAUSE_ICON_FIRST_TOKEN = 9,
	AH_PAUSE_ICON_TROPHY = 14,
};

enum AHPauseConstants
{
	AH_PAUSE_MENU_PAGE_COUNT = 7,
	AH_PAUSE_MEMBER_COUNT = 0xe,
	AH_PAUSE_ICON_COUNT = 15,
	AH_PAUSE_GEM_ICON_COUNT = 5,
	AH_PAUSE_TOKEN_ICON_COUNT = 5,
	AH_PAUSE_PURPLE_TOKEN_INDEX = 4,
	AH_PAUSE_RELIC_ICON_COUNT = 3,
	AH_PAUSE_CTR_TOKEN_TRACK_COUNT = 0x10,
	AH_PAUSE_RELIC_TRACK_COUNT = 0x12,
	AH_PAUSE_PURPLE_TOKEN_COUNT = 4,
};

struct AHPauseMember
{
	// 0x0
	s16 iconIndex;
	s16 unlockFlags;

	// 0x4
	SVec3 rot;
	s16 _pad_rot;

	// 0xC
	struct Instance *inst;

	// 0x10 -- size
};

struct PauseObject
{
	// 0x0
	struct AHPauseMember members[AH_PAUSE_MEMBER_COUNT];

	// 0xE0
	struct Thread *t;

	// 0xe4 -- size
};

CTR_STATIC_ASSERT(sizeof(struct AHPauseMember) == 0x10);
CTR_STATIC_ASSERT(offsetof(struct AHPauseMember, iconIndex) == 0x0);
CTR_STATIC_ASSERT(offsetof(struct AHPauseMember, unlockFlags) == 0x2);
CTR_STATIC_ASSERT(offsetof(struct AHPauseMember, rot) == 0x4);
CTR_STATIC_ASSERT(offsetof(struct AHPauseMember, inst) == 0xc);
CTR_STATIC_ASSERT(sizeof(struct PauseObject) == 0xe4);
CTR_STATIC_ASSERT(offsetof(struct PauseObject, members) == 0x0);
CTR_STATIC_ASSERT(offsetof(struct PauseObject, t) == 0xe0);

struct AHPausePage
{
	// can be -1 if not hub page
	s16 hubID;

	// can be -1 for hubs, which then get name from MetaDataLev
	s16 titleLng;

	// enum AHPausePageType, stored as s16 to match retail layout
	s16 type;

	s16 characterID_Boss;
};

struct AHPauseInstance
{
	// 0x0
	s16 modelID;
	s16 scale;

	// 0x4
	u32 color;

	// 0x8
	u32 instFlags;

	// 0xC
	SVec3 lightDir;
	s16 _pad_lightDir;
};

CTR_STATIC_ASSERT(sizeof(struct AHPausePage) == 0x8);
CTR_STATIC_ASSERT(offsetof(struct AHPausePage, hubID) == 0x0);
CTR_STATIC_ASSERT(offsetof(struct AHPausePage, titleLng) == 0x2);
CTR_STATIC_ASSERT(offsetof(struct AHPausePage, type) == 0x4);
CTR_STATIC_ASSERT(offsetof(struct AHPausePage, characterID_Boss) == 0x6);
CTR_STATIC_ASSERT(sizeof(struct AHPauseInstance) == 0x14);
CTR_STATIC_ASSERT(offsetof(struct AHPauseInstance, modelID) == 0x0);
CTR_STATIC_ASSERT(offsetof(struct AHPauseInstance, scale) == 0x2);
CTR_STATIC_ASSERT(offsetof(struct AHPauseInstance, color) == 0x4);
CTR_STATIC_ASSERT(offsetof(struct AHPauseInstance, instFlags) == 0x8);
CTR_STATIC_ASSERT(offsetof(struct AHPauseInstance, lightDir) == 0xc);

struct WarpPad
{
	// 0x0
	// NOTE(aalhendi): These views share the ten retail instance slots. Creation
	// walks each visual group; animation and destruction use the complete array.
	union
	{
		struct Instance *inst[WPIS_NUM_INSTANCES];
		struct
		{
			struct Instance *closed[4];
			struct Instance *beam;
			struct Instance *rings[2];
			struct Instance *prizes[3];
		} visuals;
	} slots;

	// 0x28
	SVec3 spinRot_Prize;
	s16 _pad_spinRot_Prize;

	// 0x30
	SVec3Slot spinRot_Wisp[2];

	// 0x40
	SVec3 spinRot_Beam;
	s16 _pad_spinRot_Beam;

	// 0x48
	SVec3 spinRot_Rewards;
	s16 _pad_spinRot_Rewards;

	// 0x50
	SVec3 lightDirGem;
	s16 _pad_lightDirGem;

	// 0x58
	SVec3 lightDirRelic;
	s16 _pad_lightDirRelic;

	// 0x60
	SVec3 lightDirToken;
	s16 _pad_lightDirToken;

	// 0x68
	s16 digit10s;

	// 0x6a
	s16 digit1s;

	// 0x6c (1b*4)
	s16 levelID;

	// 0x6e
	// 0/3    1/3     2/3
	// 0x0    0x555   0xAAA
	u16 thirds[3];

	// 0x74
	s16 boolEnteredWarppad;

	// 0x76
	s16 framesWarping;

	// 0x78 -- size
};

enum AHSaveObjFlags
{
	AH_SAVEOBJ_FLAG_NONE = 0,
	AH_SAVEOBJ_FLAG_INTERACTION_ACTIVE = 1,
	AH_SAVEOBJ_FLAG_MENU_SHOWN = 2,
	AH_SAVEOBJ_FLAG_HUD_RESTORED = 4,
};

typedef u16 AHSaveObjFlagSet;

enum AHSaveObjConstants
{
	AH_SAVEOBJ_SCANLINE_START_FRAME = 0xf,
	AH_SAVEOBJ_INTERACTION_DIST_SQ = 0x8ffff,
	AH_SAVEOBJ_ENTRY_SPEED_MAX = 0x80,
	AH_SAVEOBJ_EXIT_SPEED_MAX = 0x101,
	AH_SAVEOBJ_CAMERA_FORWARD_OFFSET = 0x19,
	AH_SAVEOBJ_SCAN_SFX_ID = 0x99,
	AH_SAVEOBJ_SCAN_SFX_NEAR_DIST = 300,
	AH_SAVEOBJ_SCAN_SFX_FAR_DIST = 6000,
	AH_SAVEOBJ_SCAN_DEPTH_BIAS = 0xf8,
};

struct SaveObj
{
	// 0x0
	struct Instance *inst;
	// 0x4
	AHSaveObjFlagSet flags;
	// 0x6
	s16 scanlineFrame;
	// 0x8
	// Retail writes a word here and restores the low byte.
	u32 hudFlagBackup;

	// 0xc bytes large
};

CTR_STATIC_ASSERT(sizeof(AHSaveObjFlagSet) == 0x2);
CTR_STATIC_ASSERT(sizeof(struct SaveObj) == 0xc);

enum AHMaskHintOffsetSlot
{
	AH_MASKHINT_OFFSET_DEFAULT = 0,
	AH_MASKHINT_OFFSET_WARPPAD_INTERRUPT = 1,
	AH_MASKHINT_OFFSET_COUNT = 2,
};

struct AHMaskHintOffsets
{
	// 0x0
	SVec3 pos[AH_MASKHINT_OFFSET_COUNT];

	// 0xc
	SVec3 rot[AH_MASKHINT_OFFSET_COUNT];
};

CTR_STATIC_ASSERT(sizeof(struct AHMaskHintOffsets) == 0x18);
CTR_STATIC_ASSERT(offsetof(struct AHMaskHintOffsets, pos) == 0x0);
CTR_STATIC_ASSERT(offsetof(struct AHMaskHintOffsets, rot) == 0xc);

extern struct RectMenu ah_menuTokenRelic;
extern s16 ah_keysNeededByHub[5];
extern s16 ah_warpNearestLevelID;
extern s16 ah_mapPriorityArrowDrawn;
extern s16 ah_pausePageDir;
extern s16 ah_pausePageTimer;
extern s16 ah_pausePagePrev;
extern s16 ah_pausePageCurr;
extern s16 ah_pausePageDir_dup;
extern struct PauseObject *ah_ptrPauseObject;
extern struct PauseObject ah_pauseObject;
extern struct RectMenu ah_menuHintMenu;
extern s16 ah_maskCooldown;
extern s16 ah_hintMenuLngIndex[22];
extern b16 ah_hintMenu_boolViewHint;
extern s16 ah_hintMenu_scrollIndex;
extern SVec3 ah_maskOffsetPos;
extern SVec3 ah_maskOffsetRot;
extern int ah_maskFrameCurr;
extern s16 ah_maskHintID;
extern int ah_maskAngle;
extern SVec3 ah_maskCamPosStart;
extern SVec3 ah_maskCamRotStart;
extern s16 ah_maskWarppadDelayFrames;
extern s16 ah_maskWarppadBoolInterrupt;
extern u8 ah_audioBackup[4];
extern s32 ah_maskSpawnFrame;

#define AH_BOSS_RACE_LEVELS       OXIDE_STATION, ROO_TUBES, PAPU_PYRAMID, DRAGON_MINES, HOT_AIR_SKYWAY
#define AH_BOSS_CHARACTER_IDS     4, 0, 1, 2, 3
#define AH_DOOR_KEY_SHRINK_SCALES 0x1333, 0x1599, 0x1666, 0x14cc, 0x1000, 0xb33, 0x800, 0x666, 0x4cc, 0x333, 0x199

#define AH_HINT_MODEL       modelMaskHints3D
#define AH_LOAD_IN_PROGRESS load_inProgress

#endif
