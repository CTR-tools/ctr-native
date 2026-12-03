#ifndef CTR_NATIVE_NAMESPACE_SELECTPROFILE_H
#define CTR_NATIVE_NAMESPACE_SELECTPROFILE_H

enum SelectProfileMode
{
	SELECT_PROFILE_ACTION_MASK = 0x0f,
	SELECT_PROFILE_ACTION_LOAD = 0x00,
	SELECT_PROFILE_ACTION_SAVE = 0x01,
	SELECT_PROFILE_ACTION_DELETE = 0x02,

	SELECT_PROFILE_SCREEN_MASK = 0xf0,
	SELECT_PROFILE_SCREEN_ADV_NEW = 0x00,
	SELECT_PROFILE_SCREEN_ADV_LOAD = 0x10,
	SELECT_PROFILE_SCREEN_GREEN_LOAD_SAVE = 0x20,
	SELECT_PROFILE_SCREEN_GHOST = 0x30,
	SELECT_PROFILE_SCREEN_SLOT_SELECTED = 0x40,

	SELECT_PROFILE_MODE_ADV_SAVE = SELECT_PROFILE_SCREEN_ADV_NEW | SELECT_PROFILE_ACTION_SAVE,
	SELECT_PROFILE_MODE_GHOST_SAVE = SELECT_PROFILE_SCREEN_GHOST | SELECT_PROFILE_ACTION_SAVE,
	SELECT_PROFILE_MODE_SLOT_SAVE = SELECT_PROFILE_SCREEN_SLOT_SELECTED | SELECT_PROFILE_ACTION_SAVE,
};

enum SelectProfileConstants
{
	SELECT_PROFILE_DRAW_STYLE_GREEN = 0x10,
	SELECT_PROFILE_INPUT_NAV_CONFIRM = 0x4007f,

	SELECT_PROFILE_UI_CENTER_X = 0x100,
	SELECT_PROFILE_UI_CENTER_Y = 0x6c,
	SELECT_PROFILE_UI_DEPTH = 0x100,
	SELECT_PROFILE_UI_SCALE = 0x100,

	SELECT_PROFILE_ADV_SAVE_BYTES = 0x1680,
	SELECT_PROFILE_GHOST_SAVE_BYTES = 0x3e00,
	SELECT_PROFILE_GHOST_SLOT_COUNT = 7,
	SELECT_PROFILE_DEFAULT_GHOST_TIME = 0x8ca00,
};


struct SelectProfileLoadSaveIcon
{
	struct Instance *inst;
	SVec3 rot;
	s16 padding;
};

struct SelectProfileLoadSaveObj
{
	struct Thread *thread;
	struct SelectProfileLoadSaveIcon *icons;
};

CTR_STATIC_ASSERT(sizeof(struct SelectProfileLoadSaveIcon) == 0xc);
CTR_STATIC_ASSERT(sizeof(struct SelectProfileLoadSaveObj) == 0x8);

extern s32 unk_8008d73C_relatedToRowHighlighted CTR_PSX_MATCH_SECTION(".bss");
extern u16 typeTimer;
extern s32 ptrLoadSaveObj;
extern s16 selectProfileMode;
extern s16 selectProfileActionActive;
extern s16 selectProfileExitToPrevious;
extern s16 selectProfileActionDone;
extern s16 selectProfileOverwritePrompt;
extern s16 selectProfileTimeoutPrompt;
extern s16 selectProfileTimerSaveComplete;
extern s16 selectProfileSubmitNameMode;
extern struct SelectProfileLoadSaveIcon LoadSaveData[12];

#endif
