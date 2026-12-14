#include <common.h>

const u32 mm_defaultCharacterIDWords[2] = {0x03020100, 0x07060504};
char mm_playerNum4[4] = "4";
char mm_playerNum3[4] = "3";
char mm_playerNum2[4] = "2";
char mm_playerNum1[4] = "1";

static SVec2 mm_characterSelectWindowPos[0xD] = {
    // 1P full menu
    {.x = 0x7F, .y = 0xA},

    // 1P small menu
    {.x = 0x4D, .y = 0x1E},

    // 2P full menu
    {.x = 0xA, .y = 0xA},
    {.x = 0x110, .y = 0xA},

    // 2P small menu
    {.x = 0x1E, .y = 0x1E},
    {.x = 0x100, .y = 0x1E},

    // 3P menu
    {.x = 0x136, .y = 0x4},
    {.x = 0x136, .y = 0x4A},
    {.x = 0x136, .y = 0x90},

    // 4P menu
    {.x = 0x15, .y = 0x1},
    {.x = 0x13F, .y = 0x1},
    {.x = 0x15, .y = 0x95},
    {.x = 0x13F, .y = 0x95},
};
static SVec2 *mm_characterSelectWindowPosByLayout[6] = {
    // full menus, 1p2p3p4p
    &mm_characterSelectWindowPos[0],
    &mm_characterSelectWindowPos[2],
    &mm_characterSelectWindowPos[6],
    &mm_characterSelectWindowPos[9],

    // small menus, 1p2p
    &mm_characterSelectWindowPos[1],
    &mm_characterSelectWindowPos[4],
};
static s16 mm_characterSelectLayoutWindowW[6] = {0xF6, 0xD6, 0xA0, 0xA0, 0x15A, 0xD6};
static s16 mm_characterSelectLayoutWindowH[6] = {0x50, 0x50, 0x40, 0x40, 0x5C, 0x5C};
static s16 mm_characterSelectLayoutDriverPosZ[6] = {0xC8, 0xC8, 0xFa, 0xFa, 0xAA, 0xAA};
static s16 mm_characterSelectLayoutDriverPosY[6] = {0x28, 0x28, 0x28, 0x28, 0x28, 0x28};
static s16 mm_characterSelectLayoutTextY[6] = {0x46, 0x46, 0x36, 0x36, 0x52, 0x52};
static struct CharacterSelectMeta mm_characterSelectMeta1P2PLimited[0xF] = {// Crash
                                                                            {0x80, 0x80, {0, 4, 8, 1}, 0, 0xFFFF},
                                                                            // Cortex
                                                                            {0xC0, 0x80, {1, 5, 0, 2}, 1, 0xFFFF},
                                                                            // Tiny
                                                                            {0x100, 0x80, {2, 6, 1, 3}, 2, 0xFFFF},
                                                                            // Coco
                                                                            {0x140, 0x80, {3, 7, 2, 9}, 3, 0xFFFF},
                                                                            // N. Gin
                                                                            {0x80, 0xA7, {0, 12, 10, 5}, 4, 0xFFFF},
                                                                            // Dingo
                                                                            {0xC0, 0xA7, {1, 13, 4, 6}, 5, 0xFFFF},
                                                                            // Polar
                                                                            {0x100, 0xA7, {2, 14, 5, 7}, 6, 0xFFFF},
                                                                            // Pura
                                                                            {0x140, 0xA7, {3, 14, 6, 11}, 7, 0xFFFF},
                                                                            // N. Tropy
                                                                            {0x40, 0x80, {8, 10, 8, 0}, 12, 0x5},
                                                                            // Pinstripe
                                                                            {0x180, 0x80, {9, 11, 3, 9}, 8, 0xA},
                                                                            // Roo
                                                                            {0x40, 0xA7, {8, 10, 10, 4}, 10, 0x7},
                                                                            // Papu
                                                                            {0x180, 0xA7, {9, 11, 7, 11}, 9, 0x8},
                                                                            // Komodo Joe
                                                                            {0xA0, 0xCE, {4, 12, 12, 13}, 11, 0x9},
                                                                            // Penta
                                                                            {0xE0, 0xCE, {5, 13, 12, 14}, 13, 0x6},
                                                                            // Fake Crash
                                                                            {0x120, 0xCE, {6, 14, 13, 14}, 14, 0xB}};
static struct CharacterSelectMeta mm_characterSelectMeta1P2P[0xF] = {// Crash
                                                                     {0x80, 0x60, {0, 4, 8, 1}, 0, 0xFFFF},
                                                                     // Cortex
                                                                     {0xC0, 0x60, {1, 5, 0, 2}, 1, 0xFFFF},
                                                                     // Tiny
                                                                     {0x100, 0x60, {2, 6, 1, 3}, 2, 0xFFFF},
                                                                     // Coco
                                                                     {0x140, 0x60, {3, 7, 2, 9}, 3, 0xFFFF},
                                                                     // N. Gin
                                                                     {0x80, 0x87, {0, 12, 10, 5}, 4, 0xFFFF},
                                                                     // Dingo
                                                                     {0xC0, 0x87, {1, 13, 4, 6}, 5, 0xFFFF},
                                                                     // Polar
                                                                     {0x100, 0x87, {2, 14, 5, 7}, 6, 0xFFFF},
                                                                     // Pura
                                                                     {0x140, 0x87, {3, 14, 6, 11}, 7, 0xFFFF},
                                                                     // N. Tropy
                                                                     {0x40, 0x60, {8, 10, 8, 0}, 12, 0x5},
                                                                     // Pinstripe
                                                                     {0x180, 0x60, {9, 11, 3, 9}, 8, 0xA},
                                                                     // Roo
                                                                     {0x40, 0x87, {8, 10, 10, 4}, 10, 0x7},
                                                                     // Papu
                                                                     {0x180, 0x87, {9, 11, 7, 11}, 9, 0x8},
                                                                     // Komodo Joe
                                                                     {0xA0, 0xAE, {4, 12, 12, 13}, 11, 0x9},
                                                                     // Penta
                                                                     {0xE0, 0xAE, {5, 13, 12, 14}, 13, 0x6},
                                                                     // Fake Crash
                                                                     {0x120, 0xAE, {6, 14, 13, 14}, 14, 0xB}};
static struct CharacterSelectMeta mm_characterSelectMeta3P[0xF] = {// Crash
                                                                   {0x20, 0x47, {12, 4, 0, 1}, 0, 0xFFFF},
                                                                   // Cortex
                                                                   {0x60, 0x47, {13, 5, 0, 2}, 1, 0xFFFF},
                                                                   // Tiny
                                                                   {0xA0, 0x47, {14, 6, 1, 3}, 2, 0xFFFF},
                                                                   // Coco
                                                                   {0xE0, 0x47, {14, 7, 2, 3}, 3, 0xFFFF},
                                                                   // N. Gin
                                                                   {0x20, 0x6E, {0, 8, 4, 5}, 4, 0xFFFF},
                                                                   // Dingo
                                                                   {0x60, 0x6E, {1, 9, 4, 6}, 5, 0xFFFF},
                                                                   // Polar
                                                                   {0xA0, 0x6E, {2, 10, 5, 7}, 6, 0xFFFF},
                                                                   // Pura
                                                                   {0xE0, 0x6E, {3, 11, 6, 7}, 7, 0xFFFF},
                                                                   // N. Tropy
                                                                   {0x20, 0x95, {4, 8, 8, 9}, 12, 0x5},
                                                                   // Pinstripe
                                                                   {0x60, 0x95, {5, 9, 8, 10}, 8, 0xA},
                                                                   // Roo
                                                                   {0xA0, 0x95, {6, 10, 9, 11}, 10, 0x7},
                                                                   // Papu
                                                                   {0xE0, 0x95, {7, 11, 10, 11}, 9, 0x8},
                                                                   // Komodo Joe
                                                                   {0x40, 0x20, {12, 1, 12, 13}, 11, 0x9},
                                                                   // Penta
                                                                   {0x80, 0x20, {13, 2, 12, 14}, 13, 0x6},
                                                                   // Fake Crash
                                                                   {0xC0, 0x20, {14, 3, 13, 14}, 14, 0xB}};
static struct CharacterSelectMeta mm_characterSelectMeta4P[0xF] = {// Crash
                                                                   {0x80, 0x47, {0, 4, 10, 1}, 0, 0xFFFF},
                                                                   // Cortex
                                                                   {0xC0, 0x47, {14, 5, 0, 2}, 1, 0xFFFF},
                                                                   // Tiny
                                                                   {0x100, 0x47, {14, 6, 1, 3}, 2, 0xFFFF},
                                                                   // Coco
                                                                   {0x140, 0x47, {3, 7, 2, 11}, 3, 0xFFFF},
                                                                   // N. Gin
                                                                   {0x80, 0x6E, {0, 4, 12, 5}, 4, 0xFFFF},
                                                                   // Dingo
                                                                   {0xC0, 0x6E, {1, 8, 4, 6}, 5, 0xFFFF},
                                                                   // Polar
                                                                   {0x100, 0x6E, {2, 9, 5, 7}, 6, 0xFFFF},
                                                                   // Pura
                                                                   {0x140, 0x6E, {3, 7, 6, 13}, 7, 0xFFFF},
                                                                   // N. Tropy
                                                                   {0xC0, 0x95, {5, 8, 8, 9}, 12, 0x5},
                                                                   // Fake Crash
                                                                   {0x100, 0x95, {6, 9, 8, 9}, 14, 0xB},
                                                                   // Roo
                                                                   {0x40, 0x47, {10, 12, 10, 0}, 10, 0x7},
                                                                   // Papu
                                                                   {0x180, 0x47, {11, 13, 3, 11}, 9, 0x8},
                                                                   // Komodo Joe
                                                                   {0x40, 0x6E, {10, 12, 12, 4}, 11, 0x9},
                                                                   // Pinstripe
                                                                   {0x180, 0x6E, {11, 13, 7, 13}, 8, 0xA},
                                                                   // Penta
                                                                   {0xE0, 0x20, {14, 1, 14, 14}, 13, 0x6}};
static struct CharacterSelectMeta *mm_characterSelectMetaByLayout[6] = {&mm_characterSelectMeta1P2P[0],        &mm_characterSelectMeta1P2P[0],
                                                                        &mm_characterSelectMeta3P[0],          &mm_characterSelectMeta4P[0],
                                                                        &mm_characterSelectMeta1P2PLimited[0], &mm_characterSelectMeta1P2PLimited[0]};
s16 mm_characterMenuID[0x10] = {
    -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
struct TransitionMeta mm_characterSelectTransition1P2P[0x15] = {
    {0, 0xC8, 6, 0, 0}, {0, 0xC8, 5, 0, 0}, {0, 0xC8, 4, 0, 0}, {0, 0xC8, 3, 0, 0}, {0, 0xC8, 5, 0, 0}, {0, 0xC8, 4, 0, 0}, {0, 0xC8, 3, 0, 0},
    {0, 0xC8, 2, 0, 0}, {0, 0xC8, 7, 0, 0}, {0, 0xC8, 1, 0, 0}, {0, 0xC8, 6, 0, 0}, {0, 0xC8, 0, 0, 0}, {0, 0xC8, 4, 0, 0}, {0, 0xC8, 3, 0, 0},
    {0, 0xC8, 2, 0, 0}, {-512, 0, 0, 0, 0}, {512, 0, 3, 0, 0},  {512, 0, 1, 0, 0},  {512, 0, 7, 0, 0},  {512, 0, 5, 0, 0},  {0, 0, -1, 0, 0},
};
struct TransitionMeta mm_characterSelectTransition3P[0x15] = {
    {-512, 0, 2, 0, 0}, {-512, 0, 3, 0, 0}, {-512, 0, 4, 0, 0}, {-512, 0, 5, 0, 0}, {-512, 0, 1, 0, 0}, {-512, 0, 2, 0, 0}, {-512, 0, 3, 0, 0},
    {-512, 0, 4, 0, 0}, {-512, 0, 0, 0, 0}, {-512, 0, 1, 0, 0}, {-512, 0, 2, 0, 0}, {-512, 0, 3, 0, 0}, {-512, 0, 2, 0, 0}, {-512, 0, 3, 0, 0},
    {-512, 0, 4, 0, 0}, {-512, 0, 0, 0, 0}, {512, 0, 5, 0, 0},  {512, 0, 3, 0, 0},  {512, 0, 1, 0, 0},  {512, 0, 5, 0, 0},  {0, 0, -1, 0, 0},
};
struct TransitionMeta mm_characterSelectTransition4P[0x15] = {
    {-512, 0, 1, 0, 0}, {-512, 0, 2, 0, 0}, {-512, 0, 3, 0, 0}, {-512, 0, 4, 0, 0}, {-512, 0, 2, 0, 0}, {-512, 0, 3, 0, 0}, {-512, 0, 4, 0, 0},
    {-512, 0, 5, 0, 0}, {-512, 0, 3, 0, 0}, {-512, 0, 4, 0, 0}, {-512, 0, 0, 0, 0}, {-512, 0, 5, 0, 0}, {-512, 0, 1, 0, 0}, {-512, 0, 6, 0, 0},
    {-512, 0, 2, 0, 0}, {-512, 0, 0, 0, 0}, {512, 0, 3, 0, 0},  {512, 0, 1, 0, 0},  {512, 0, 7, 0, 0},  {512, 0, 5, 0, 0},  {0, 0, -1, 0, 0},
};
static struct TransitionMeta *mm_characterSelectTransitionByPlayerCount[4] = {&mm_characterSelectTransition1P2P[0], &mm_characterSelectTransition1P2P[0],
                                                                              &mm_characterSelectTransition3P[0], &mm_characterSelectTransition4P[0]};
SVec3 mm_characterSelectDriverPos = {0, 0x28, 0xFA};
SVec3 mm_characterSelectDriverRot = {0x800, 0, 0};
static s16 mm_characterSelectMoveFrames = 4;
static s16 mm_characterSelectSlideDistance = 0x8C;
static char *mm_playerNumberStrings[4] = {mm_playerNum1, mm_playerNum2, mm_playerNum3, mm_playerNum4};
u8 mm_characterSelectFallback1[CHARACTER_SELECT_DIRECTION_COUNT] = {2, 2, 1, 1};
u8 mm_characterSelectFallback2[CHARACTER_SELECT_DIRECTION_COUNT] = {3, 3, 0, 0};
static Color mm_characterSelectOutlineColor = COLOR_CODE_PACKED_INIT(0);
static Color mm_characterSelectNeutralColor = COLOR_CODE_PACKED_INIT(0x808080);
static Color mm_characterSelectChosenColor = COLOR_CODE_PACKED_INIT(0);
static char mm_characterSelectBlueRectColors[0x18] = {0x1b, 0x6a, 0xcb, 0x00, 0x9b, 0xd2, 0xf2, 0x40, 0xb7, 0xe1, 0xed, 0x43,
                                                      0x65, 0x4b, 0x03, 0x46, 0xa6, 0x83, 0x23, 0x50, 0xdf, 0xc8, 0x95, 0x64};
s16 mm_characterSelectWindowHeight;
s16 mm_characterSelectExitsForward;
s16 mm_characterSelectMoveDir[4];
s16 mm_characterSelectDesiredIDs[4];
s16 mm_characterSelectCurrentIDs[4];
s16 mm_characterSelectAngle[4];
SVec2 *mm_activeCharacterSelectWindowPos;
s16 mm_characterSelectLayoutIndex;
struct CharacterSelectMeta *mm_activeCharacterSelectMeta;
s16 mm_characterSelectMenuState = ENTERING_MENU;
s16 mm_characterSelectMoveTimers[4];
b16 mm_characterSelectRosterExpanded;
u16 mm_characterSelectWindowWidth;
s16 mm_characterSelectNameTextY;
struct TransitionMeta *mm_characterSelectTransitionMeta;
s16 mm_characterSelectTransitionFrame;


enum
{
	MM_CHARACTER_SELECT_SCREEN_W = 0x200,
	MM_CHARACTER_SELECT_SCREEN_H = 0xd8,
	MM_CHARACTER_SELECT_DISTANCE_TO_SCREEN = 0x100,
	MM_CHARACTER_SELECT_MODEL_MOVE_FP = 0x1000,
	MM_CHARACTER_SELECT_MODEL_MOVE_FP_SHIFT = 0xc,
	MM_CHARACTER_SELECT_MODEL_MOVE_NEXT = 1,
	MM_CHARACTER_SELECT_MODEL_MOVE_PREV = -1,
	MM_CHARACTER_SELECT_ICON_COUNT = 0xf,
	MM_CHARACTER_SELECT_EXPANSION_ICON_FIRST = 0xc,
	MM_CHARACTER_SELECT_DEFAULT_DRIVER_COUNT = 8,
	MM_CHARACTER_SELECT_MAX_PLAYERS = 4,
	MM_CHARACTER_SELECT_LIMITED_LAYOUT_OFFSET = 4,
	MM_CHARACTER_SELECT_FULL_LAYOUT_COUNT = 2,
	MM_CHARACTER_SELECT_TRANSITION_FRAMES = 0xc,
	MM_CHARACTER_SELECT_TRANSITION_STEP = 8,
	MM_CHARACTER_SELECT_ANGLE_STEP = 0x400,
	MM_CHARACTER_SELECT_ANGLE_OFFSET = 400,
	MM_CHARACTER_SELECT_SPIN_STEP = 0x40,
	MM_CHARACTER_SELECT_LAYOUT_1P = 0,
	MM_CHARACTER_SELECT_LAYOUT_2P = 1,
	MM_CHARACTER_SELECT_LAYOUT_3P = 2,
	MM_CHARACTER_SELECT_LAYOUT_4P = 3,
	MM_CHARACTER_SELECT_LAYOUT_1P_LIMITED = 4,
	MM_CHARACTER_SELECT_LAYOUT_2P_LIMITED = 5,
	MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX = 15,
	MM_CHARACTER_SELECT_DRIVER_WINDOW_TRANSITION_FIRST = 0x10,
	MM_CHARACTER_SELECT_3P_TITLE_X = 0x9c,
	MM_CHARACTER_SELECT_3P_SELECT_Y = 0x14,
	MM_CHARACTER_SELECT_3P_CHARACTER_Y = 0x26,
	MM_CHARACTER_SELECT_4P_TITLE_X = 0xfc,
	MM_CHARACTER_SELECT_4P_SELECT_Y = 8,
	MM_CHARACTER_SELECT_4P_CHARACTER_Y = 0x18,
	MM_CHARACTER_SELECT_LIMITED_TITLE_X = 0xfc,
	MM_CHARACTER_SELECT_LIMITED_TITLE_Y = 10,
	MM_CHARACTER_SELECT_INPUT_DPAD = BTN_RIGHT | BTN_LEFT | BTN_DOWN | BTN_UP,
	MM_CHARACTER_SELECT_INPUT_MENU = BTN_TRIANGLE | BTN_CIRCLE | BTN_SQUARE_one | BTN_CROSS_one,
	MM_CHARACTER_SELECT_INPUT_CONFIRM = BTN_CIRCLE | BTN_CROSS_one,
	MM_CHARACTER_SELECT_INPUT_BACK = BTN_TRIANGLE | BTN_SQUARE_one,
	MM_CHARACTER_SELECT_ICON_DECAL_OFFSET_X = 6,
	MM_CHARACTER_SELECT_ICON_DECAL_OFFSET_Y = 4,
	MM_CHARACTER_SELECT_ICON_RECT_W = 0x34,
	MM_CHARACTER_SELECT_ICON_RECT_H = 0x21,
	MM_CHARACTER_SELECT_CURSOR_LABEL_OFFSET_X = -6,
	MM_CHARACTER_SELECT_CURSOR_LABEL_OFFSET_Y = -3,
	MM_CHARACTER_SELECT_HIGHLIGHT_OFFSET_X = 3,
	MM_CHARACTER_SELECT_HIGHLIGHT_OFFSET_Y = 2,
	MM_CHARACTER_SELECT_HIGHLIGHT_W = 0x2e,
	MM_CHARACTER_SELECT_HIGHLIGHT_H = 0x1d,
	MM_CHARACTER_SELECT_SELECTED_BORDER_COUNT = 2,
	MM_CHARACTER_SELECT_SELECTED_BORDER_INSET_X = 3,
	MM_CHARACTER_SELECT_SELECTED_BORDER_INSET_Y = 2,
	MM_CHARACTER_SELECT_SELECTED_BORDER_SHRINK_W = 6,
	MM_CHARACTER_SELECT_SELECTED_BORDER_SHRINK_H = 4,
	MM_CHARACTER_SELECT_4P_NAME_BOTTOM_OFFSET = -6,
	MM_CHARACTER_SELECT_COLOR_PHASE_FRAME_STEP = 0x100,
	MM_CHARACTER_SELECT_COLOR_PHASE_PLAYER_STEP = 0x400,
	MM_CHARACTER_SELECT_COLOR_TRIG_MASK = 0x3ff,
	MM_CHARACTER_SELECT_COLOR_TRIG_HIGH_HALF_BIT = 0x400,
	MM_CHARACTER_SELECT_COLOR_TRIG_NEGATE_BIT = 0x800,
	MM_CHARACTER_SELECT_COLOR_PULSE_THRESHOLD = 0xc00,
	MM_CHARACTER_SELECT_COLOR_PULSE_SCALE_SHIFT = 7,
	MM_CHARACTER_SELECT_COLOR_PULSE_FP_SHIFT = 0xc,
};

// NOTE(aalhendi): These local seams reproduce the few instructions whose
// register choices GCC 2.8.1 cannot express through C alone. Native builds
// retain the same game-state operations without the PSX scheduling controls.
#if defined(CTR_NATIVE)
#define MM_CHARACTERS_LOAD_OUTLINE_GAME_TRACKER(gameTracker)    ((gameTracker) = (u32)GAME_TRACKER)
#define MM_CHARACTERS_LOAD_OUTER_LOOP_GAME_TRACKER(gameTracker) ((gameTracker) = GAME_TRACKER)
#define MM_CHARACTERS_LOAD_COLLISION_GAME_TRACKER(gameTracker)  ((gameTracker) = GAME_TRACKER)
#define MM_CHARACTERS_CAPTURE_FINAL_COLLISION_PAGE(gameTracker) ((gameTracker) = GAME_TRACKER)
#define MM_CHARACTERS_BEGIN_ICON_COLOR_COPY(characterMetadata)  ((void)(characterMetadata))
#define MM_CHARACTERS_END_ICON_COLOR_COPY()                     ((void)0)
#define MM_CHARACTERS_LOAD_HIGHLIGHT_GAME_TRACKER(gameTracker, transitionY, metadataY) \
	do                                                                                 \
	{                                                                                  \
		(gameTracker) = GAME_TRACKER;                                                  \
		(transitionY) += (metadataY);                                                  \
	} while (0)
#else
#define MM_CHARACTERS_LOAD_OUTLINE_GAME_TRACKER(gameTracker) \
	__asm__("lui $14,%hi("                                   \
	        "g_gameTrackerPtr"                               \
	        ")");                                            \
	__asm__("lw %0,%%lo("                                    \
	        "g_gameTrackerPtr"                               \
	        ")($14)"                                         \
	        : "=r"(gameTracker))
#define MM_CHARACTERS_LOAD_OUTER_LOOP_GAME_TRACKER(gameTracker) \
	__asm__("lui $11,%hi("                                      \
	        "g_gameTrackerPtr"                                  \
	        ")");                                               \
	__asm__("lw %0,%%lo("                                       \
	        "g_gameTrackerPtr"                                  \
	        ")($11)"                                            \
	        : "=r"(gameTracker))
// NOTE(aalhendi): Retail keeps the existing absolute-address pages in $14 and
// $13 across these collision checks; the compiler otherwise rebuilds them.
#define MM_CHARACTERS_LOAD_COLLISION_GAME_TRACKER(gameTracker) \
	__asm__ volatile("move %0,$14\n\tlw %0,%%lo("              \
	                 "g_gameTrackerPtr"                        \
	                 ")(%0)"                                   \
	                 : "=r"(gameTracker)                       \
	                 : "m"(GAME_TRACKER_RELOAD()))
#define MM_CHARACTERS_CAPTURE_FINAL_COLLISION_PAGE(gameTracker) __asm__ volatile("move %0,$13" : "=r"(gameTracker) : "m"(GAME_TRACKER_RELOAD()))
// NOTE(aalhendi): These zero-byte assembler aliases make GCC's generated
// by-value Color copies use retail's $12 scratch register instead of $14.
#define MM_CHARACTERS_BEGIN_ICON_COLOR_COPY(characterMetadata)  __asm__ volatile(".set $14,$12" : : "r"(characterMetadata))
#define MM_CHARACTERS_END_ICON_COLOR_COPY()                     __asm__ volatile(".set $14,$t6")
// NOTE(aalhendi): Combining the load and add preserves retail's instruction
// schedule; the native expansion performs the equivalent C assignments.
#define MM_CHARACTERS_LOAD_HIGHLIGHT_GAME_TRACKER(gameTracker, transitionY, metadataY) \
	__asm__ volatile("lw %0,%%lo("                                                     \
	                 "g_gameTrackerPtr"                                                \
	                 ")($21)\n\taddu %1,%1,%3"                                         \
	                 : "=r"(gameTracker), "=r"(transitionY)                            \
	                 : "1"(transitionY), "r"(metadataY), "m"(GAME_TRACKER))
#endif

void MM_Characters_AnimateColors(u8 *colorData, s16 playerID, s16 flag)
{
	s32 colorAdjustmentValue;
	s32 scaledColorAdjustment;
	register u8 *colorOutput CTR_PSX_REGISTER("$8");
	register u8 *ptrColor CTR_PSX_REGISTER("$7");
	register s32 trigApprox CTR_PSX_REGISTER("$4");
	u32 trigApproximationIndex;

	colorOutput = colorData;

	// access int RGBA as a char array,
	// for editing components of color
	ptrColor = (u8 *)g_ptrColor[playerID + PLAYER_BLUE];

	trigApprox = 0;

	// if player has not selected character yet
	// see MM_Characters_MenuProc
	if (flag == 0)
	{
		trigApprox = (u32)g_trigApprox;
		trigApproximationIndex = (s16)frameCounter * MM_CHARACTER_SELECT_COLOR_PHASE_FRAME_STEP + playerID * MM_CHARACTER_SELECT_COLOR_PHASE_PLAYER_STEP;

		// approximate trigonometry
		trigApprox = (s32)CTR_ReadU32AlignedLE(&((struct TrigTable *)trigApprox)[trigApproximationIndex & MM_CHARACTER_SELECT_COLOR_TRIG_MASK]);

		if ((trigApproximationIndex & MM_CHARACTER_SELECT_COLOR_TRIG_HIGH_HALF_BIT) == 0)
		{
			trigApprox = (s32)((u32)trigApprox << 0x10);
		}
		trigApprox = trigApprox >> 0x10;

		if ((trigApproximationIndex & MM_CHARACTER_SELECT_COLOR_TRIG_NEGATE_BIT) != 0)
		{
			trigApprox = -(int)trigApprox;
		}
	}

	colorAdjustmentValue = 0;
	if (MM_CHARACTER_SELECT_COLOR_PULSE_THRESHOLD < trigApprox)
	{
		scaledColorAdjustment = trigApprox << MM_CHARACTER_SELECT_COLOR_PULSE_SCALE_SHIFT;
		colorAdjustmentValue = scaledColorAdjustment >> MM_CHARACTER_SELECT_COLOR_PULSE_FP_SHIFT;
		CTR_PSX_KEEP_VALUE(trigApprox);
	}

	colorOutput[0] = ptrColor[0] | colorAdjustmentValue;
	colorOutput[1] = ptrColor[1] | colorAdjustmentValue;
	colorOutput[2] = ptrColor[2] | colorAdjustmentValue;
	colorOutput[3] = 0;

	return;
}
s32 MM_Characters_GetNextDriver(s32 direction, s16 characterID)
{
	register s16 nextIcon CTR_PSX_REGISTER("$5");
	s32 characterIndex;
	s32 directionIndex;
	s16 unlocked;

	characterIndex = (s16)characterID;
	directionIndex = (s16)direction;
	nextIcon = *(u8 *)(directionIndex + &mm_activeCharacterSelectMeta[characterIndex].nextIconByDirection[0]);
	unlocked = mm_activeCharacterSelectMeta[(s32)nextIcon].unlockFlags;

	if (
	    // if desired driver is not unlocked by default
	    (unlocked != MM_CHARACTER_UNLOCK_ALWAYS) &&

	    !CHECK_ADV_BIT(gameSave.progress.unlocks, unlocked))
	{
		// set new driver to the driver you already have
		nextIcon = characterID;
	}

	// return new driver
	return nextIcon;
}
b32 MM_Characters_boolIsInvalid(s16 *iconPerPlayer, s16 characterID, s32 player)
{
	register b32 isInvalid CTR_PSX_REGISTER("$8");
	s16 playerToSkip;
	u8 playerCount;
	s16 playerIndex;

	isInvalid = false;
	playerToSkip = (s16)player;
	playerCount = GAME_TRACKER->numPlyrNextGame;

	// loop through players
	for (playerIndex = 0; playerIndex < playerCount; playerIndex++)
	{
		// if driver is taken
		if ((playerIndex != playerToSkip) && (characterID == iconPerPlayer[playerIndex]))
		{
			isInvalid = true;
			break;
		}
	}

	// if driver is not taken
	return isInvalid;
}

// Search for character model by string,
// specific to main menu lev, altered in oxide mod
struct Model *MM_Characters_GetModelByName(const char *name)
{
	struct Model **models;
	struct Model **modelList;
	struct Model *model;
	struct Level *level1 = GAME_TRACKER->level1;

	model = NULL;

	// if LEV is valid
	if (level1 != NULL)
	{
		modelList = level1->ptrModelsPtrArray;

		if (modelList != NULL)
		{
			CTR_PSX_KEEP_VALUE(modelList);
			models = modelList;

			// loop through all models in array
			// of model pointers, until nullptr
			for (model = models[0]; model != NULL; models++, model = models[0])
			{
				if ((CTR_ReadU32AlignedLE(&model->name[0]) == CTR_ReadU32AlignedLE(&name[0])) &&
				    (CTR_ReadU32AlignedLE(&model->name[4]) == CTR_ReadU32AlignedLE(&name[4])) &&
				    (CTR_ReadU32AlignedLE(&model->name[8]) == CTR_ReadU32AlignedLE(&name[8])) &&
				    (CTR_ReadU32AlignedLE(&model->name[12]) == CTR_ReadU32AlignedLE(&name[12])))
				{
					break;
				}
			}
		}
	}

	return model;
}
void MM_Characters_DrawWindows(b32 showDrivers)
{
	struct InstanceWithIDPP
	{
		struct Instance instance;
		struct InstDrawPerPlayer idpp[4];
	};
	register b32 boolShowDrivers CTR_PSX_REGISTER("$22");
	register struct MetaDataCHAR *characterMetadata CTR_PSX_REGISTER("$23");
	register s16 *desiredCharacterIDs CTR_PSX_REGISTER("$21");
	register u32 dataPointer CTR_PSX_REGISTER("$2");
	register u32 transitionOffsetOrPointer CTR_PSX_REGISTER("$3");
	register struct PushBuffer *pb CTR_PSX_REGISTER("$8");
	struct Instance *driverInst;
	struct InstanceWithIDPP *driverWithIDPP;
	register struct GameTracker *loopGameTracker CTR_PSX_REGISTER("$5");
	struct Model *model;
	register SVec2 *windowPos CTR_PSX_REGISTER("$7");
	s16 *currCharacterID;
	s16 *moveTimer;
	SVec3 rot;
	s32 indexOrSlideFactor;
	register s32 playerWindowIndex CTR_PSX_REGISTER("$4");
	register s32 pushBufferOffset CTR_PSX_REGISTER("$5");
	register u32 gameTrackerPage CTR_PSX_REGISTER("$6");
	s16 playerIndex;
	s16 moveFrames;
	s16 nextMoveTimer;

	boolShowDrivers = showDrivers;

	if (boolShowDrivers != 0)
	{
		// enable drawing wheels
		GAME_TRACKER->renderFlags |= RENDER_FLAG_TIRES;
	}

	CTR_PSX_LOAD_SYMBOL_PAGE(gameTrackerPage, "g_gameTrackerPtr");
	playerIndex = 0;
	if (CTR_PSX_PAGE_LVALUE(struct GameTracker *, gameTrackerPage, MM_GAME_TRACKER_PAGE_OFFSET, GAME_TRACKER)->numPlyrNextGame == 0)
	{
		goto LAB_Characters_DrawWindows_End;
	}

	CTR_PSX_LOAD_SYMBOL_PAGE(dataPointer, "MetaDataCharacters");
	CTR_PSX_ADD_SYMBOL_LOW(characterMetadata, dataPointer, "MetaDataCharacters", MetaDataCharacters);
	CTR_PSX_LOAD_SYMBOL_PAGE(dataPointer, "mm_characterSelectDesiredIDs");
	CTR_PSX_ADD_SYMBOL_LOW(desiredCharacterIDs, dataPointer, "mm_characterSelectDesiredIDs", mm_characterSelectDesiredIDs);

LAB_Characters_DrawWindows_Loop:
	playerWindowIndex = playerIndex;
	pushBufferOffset = playerWindowIndex * sizeof(*pb) + offsetof(struct GameTracker, pushBuffer);
	CTR_PSX_LOAD_SYMBOL_PAGE(dataPointer, "mm_activeCharacterSelectWindowPos");
	transitionOffsetOrPointer = playerWindowIndex * sizeof(*windowPos);
	CTR_PSX_LOAD_WORD_FROM_PAGE(windowPos, dataPointer, "mm_activeCharacterSelectWindowPos", mm_activeCharacterSelectWindowPos);
	CTR_PSX_LOAD_SYMBOL_PAGE(dataPointer, "mm_characterSelectTransitionMeta");
	CTR_PSX_LOAD_WORD_FROM_PAGE(dataPointer, dataPointer, "mm_characterSelectTransitionMeta", (u32)mm_characterSelectTransitionMeta);
	CTR_PSX_LOAD_WORD_FROM_PAGE(gameTrackerPage, gameTrackerPage, "g_gameTrackerPtr", (u32)GAME_TRACKER);
	windowPos = (SVec2 *)(transitionOffsetOrPointer + (u32)windowPos);
	transitionOffsetOrPointer += playerWindowIndex;
	transitionOffsetOrPointer <<= 1;
	transitionOffsetOrPointer += dataPointer;
	transitionOffsetOrPointer += MM_CHARACTER_SELECT_DRIVER_WINDOW_TRANSITION_FIRST * sizeof(struct TransitionMeta);
	pb = (struct PushBuffer *)(gameTrackerPage + pushBufferOffset);
	pb->rect.x = windowPos->x + ((struct TransitionMeta *)transitionOffsetOrPointer)->currX;
	pb->rect.y = windowPos->y + ((struct TransitionMeta *)transitionOffsetOrPointer)->currY;
	pb->rect.w = mm_characterSelectWindowWidth;
	pb->rect.h = mm_characterSelectWindowHeight;

	// negative StartX
	if ((s16)pb->rect.x < 0)
	{
		pb->rect.w -= pb->rect.x;
		pb->rect.x = 0;
		if ((s16)pb->rect.w < 0)
		{
			pb->rect.w = 0;
		}
	}

	// negative StartY
	if ((s16)pb->rect.y < 0)
	{
		pb->rect.h -= pb->rect.y;
		pb->rect.y = 0;
		if ((s16)pb->rect.h < 0)
		{
			pb->rect.h = 0;
		}
	}

	{
		register s32 rectPosition CTR_PSX_REGISTER("$4");
		register s32 rectEnd CTR_PSX_REGISTER("$2");
		register s32 rectSize CTR_PSX_REGISTER("$3");

		// startX + sizeX out of bounds
		rectEnd = (s16)pb->rect.x;
		rectSize = (s16)pb->rect.w;
		CTR_PSX_RELOAD(pb->rect.x);
		rectPosition = (u16)pb->rect.x;
		rectEnd += rectSize;
		rectEnd = rectEnd < MM_CHARACTER_SELECT_SCREEN_W + 1;
		CTR_PSX_RELOAD(pb->rect.w);
		rectSize = (u16)pb->rect.w;
		CTR_PSX_OBSERVE_VALUE(rectSize);
		if (rectEnd == 0)
		{
			rectEnd = MM_CHARACTER_SELECT_SCREEN_W;
			rectEnd -= rectPosition;
			pb->rect.w = rectEnd;
			if ((s16)rectEnd < 0)
			{
				rectEnd = MM_CHARACTER_SELECT_SCREEN_W;
				pb->rect.x = rectEnd;
				pb->rect.w = 0;

#ifdef CTR_NATIVE
				// NOTE(aalhendi): Native renderer guard; retail leaves w at zero.
				pb->rect.w = 1;
#endif
			}
		}

		// startY + sizeY out of bounds
		rectEnd = (s16)pb->rect.y;
		rectSize = (s16)pb->rect.h;
		CTR_PSX_RELOAD(pb->rect.y);
		rectPosition = (u16)pb->rect.y;
		rectEnd += rectSize;
		rectEnd = rectEnd < MM_CHARACTER_SELECT_SCREEN_H + 1;
		CTR_PSX_RELOAD(pb->rect.h);
		rectSize = (u16)pb->rect.h;
		CTR_PSX_OBSERVE_VALUE(rectSize);
		if (rectEnd == 0)
		{
			rectEnd = MM_CHARACTER_SELECT_SCREEN_H;
			rectEnd -= rectPosition;
			pb->rect.h = rectEnd;
			if ((s16)rectEnd < 0)
			{
				rectEnd = MM_CHARACTER_SELECT_SCREEN_H;
				pb->rect.y = rectEnd;
				pb->rect.h = 0;

#ifdef CTR_NATIVE
				// NOTE(aalhendi): Native renderer guard; retail leaves h at zero.
				pb->rect.h = 1;
#endif
			}
		}
	}

	// distanceToScreen
	pb->distanceToScreen_CURR = MM_CHARACTER_SELECT_DISTANCE_TO_SCREEN;
	pb->distanceToScreen_PREV = MM_CHARACTER_SELECT_DISTANCE_TO_SCREEN;

	CTR_PSX_CLOBBER("$2");
	CTR_PSX_LOAD_SYMBOL_PAGE(dataPointer, "g_gameTrackerPtr");
	CTR_PSX_CLOBBER("$4");
	playerWindowIndex = playerIndex;
	CTR_PSX_OBSERVE_VALUE(playerWindowIndex);
	CTR_PSX_LOAD_WORD_FROM_PAGE_AFTER(loopGameTracker, dataPointer, "g_gameTrackerPtr", GAME_TRACKER, playerWindowIndex);
	dataPointer = playerWindowIndex * sizeof(loopGameTracker->drivers[0]);
	CTR_PSX_OBSERVE_VALUE(dataPointer);

	// pushBuffer pos and rot to all zero
	pb->pos.x = 0;
	pb->pos.y = 0;
	pb->pos.z = 0;
	pb->rot.x = 0;
	pb->rot.y = 0;
	pb->rot.z = 0;
	CTR_PSX_DEPEND_MEMORY(&pb->rot.z, dataPointer);

	// player -> instance
	dataPointer = (u32)loopGameTracker + dataPointer;
	driverInst = ((struct GameTracker *)dataPointer)->drivers[0]->instSelf;

	// Make Visible
	driverInst->flags &= ~HIDE_MODEL;

	// if driver is off-screen
	if ((loopGameTracker->numPlyrNextGame <= playerWindowIndex) || (boolShowDrivers == 0))
	{
		// invisible
		driverInst->flags |= HIDE_MODEL;
	}

	indexOrSlideFactor = playerIndex;
	driverWithIDPP = (struct InstanceWithIDPP *)driverInst;

	// clear pushBuffer in every InstDrawPerPlayer
	driverWithIDPP->idpp[0].pushBuffer = 0;
	driverWithIDPP->idpp[1].pushBuffer = 0;
	driverWithIDPP->idpp[2].pushBuffer = 0;
	driverWithIDPP->idpp[3].pushBuffer = 0;

	// set pushBuffer in InstDrawPerPlayer,
	// so that each camera can only see one driver
	driverWithIDPP->idpp[indexOrSlideFactor].pushBuffer = pb;

	CTR_PSX_CLOBBER("$2");
	CTR_PSX_LOAD_SYMBOL_PAGE(dataPointer, "mm_characterSelectCurrentIDs");
	CTR_PSX_ADD_SYMBOL_LOW(dataPointer, dataPointer, "mm_characterSelectCurrentIDs", (u32)mm_characterSelectCurrentIDs);
	currCharacterID = (s16 *)(indexOrSlideFactor * sizeof(*currCharacterID) + dataPointer);

	driverInst->animFrame = 0;
	driverInst->animIndex = 0;

	model = MM_Characters_GetModelByName(characterMetadata[(int)*currCharacterID].name_Debug);

	// set modelPtr in Instance
	driverInst->model = model;

	// CameraDC, freecam mode
	GAME_TRACKER->cameraDC[indexOrSlideFactor].cameraMode = CAMERA_MODE_FREECAM;

	// Set position of player
	CTR_PSX_CLOBBER("$3");
	CTR_PSX_LOAD_SYMBOL_PAGE(transitionOffsetOrPointer, "mm_characterSelectDriverPos");
	dataPointer = CTR_PSX_PAGE_LVALUE(s16, transitionOffsetOrPointer, MM_CHARACTER_SELECT_DRIVER_POS_PAGE_OFFSET, mm_characterSelectDriverPos.x);
	CTR_PSX_ADD_SYMBOL_LOW(transitionOffsetOrPointer, transitionOffsetOrPointer, "mm_characterSelectDriverPos", (u32)&mm_characterSelectDriverPos);
	driverInst->matrix.t[0] = dataPointer;
	dataPointer = ((s16 *)transitionOffsetOrPointer)[1];
	driverInst->matrix.t[1] = dataPointer;
	dataPointer = ((s16 *)transitionOffsetOrPointer)[2];
	driverInst->matrix.t[2] = dataPointer;

	moveTimer = &mm_characterSelectMoveTimers[indexOrSlideFactor];

	// if transition between players
	if (*moveTimer != 0)
	{
		register s32 slideProduct CTR_PSX_REGISTER("$9");

		// get timer
		nextMoveTimer = *moveTimer + -1;
		*moveTimer = nextMoveTimer;
		moveFrames = mm_characterSelectMoveFrames;

		// if timer is before midpoint
		if ((int)nextMoveTimer < (int)moveFrames)
		{
			s32 moveFrameScale;

			// make driver fly off screen
			*currCharacterID = desiredCharacterIDs[indexOrSlideFactor];
			moveFrameScale = RaceFlag_MoveModels((int)nextMoveTimer, (int)moveFrames);

			transitionOffsetOrPointer = (s16)mm_characterSelectSlideDistance;
			slideProduct = moveFrameScale * (s32)transitionOffsetOrPointer;
			CTR_PSX_LOAD_SYMBOL_PAGE(dataPointer, "mm_characterSelectMoveDir");
			CTR_PSX_ADD_SYMBOL_LOW(dataPointer, dataPointer, "mm_characterSelectMoveDir", (u32)mm_characterSelectMoveDir);
			dataPointer = (indexOrSlideFactor * (s32)sizeof(s16)) + dataPointer;
			dataPointer = *(s16 *)dataPointer;
			CTR_PSX_OBSERVE_VALUE(slideProduct);
			dataPointer = -(s32)dataPointer;
			CTR_PSX_OBSERVE_VALUE(dataPointer);
			transitionOffsetOrPointer = slideProduct >> MM_CHARACTER_SELECT_MODEL_MOVE_FP_SHIFT;
		}

		// if timer is after midpoint
		else
		{
			register s32 moveFactor CTR_PSX_REGISTER("$4");
			s32 moveFrameScale;

			// make new driver fly on screen
			moveFrameScale = RaceFlag_MoveModels((int)nextMoveTimer - (int)moveFrames, (int)moveFrames);

			moveFactor = MM_CHARACTER_SELECT_MODEL_MOVE_FP;
			transitionOffsetOrPointer = (s16)mm_characterSelectSlideDistance;
			moveFactor -= moveFrameScale;
			slideProduct = moveFactor * (s32)transitionOffsetOrPointer;
			CTR_PSX_LOAD_SYMBOL_PAGE(dataPointer, "mm_characterSelectMoveDir");
			CTR_PSX_ADD_SYMBOL_LOW(dataPointer, dataPointer, "mm_characterSelectMoveDir", (u32)mm_characterSelectMoveDir);
			dataPointer = (indexOrSlideFactor * (s32)sizeof(s16)) + dataPointer;
			CTR_PSX_OBSERVE_VALUE(slideProduct);
			transitionOffsetOrPointer = *(s16 *)dataPointer;
			CTR_PSX_OBSERVE_VALUE(transitionOffsetOrPointer);
			dataPointer = slideProduct >> MM_CHARACTER_SELECT_MODEL_MOVE_FP_SHIFT;
		}

		slideProduct = (s32)dataPointer * (s32)transitionOffsetOrPointer;
		driverInst->matrix.t[0] += slideProduct;
	}

	// If no transition between players
	else
	{
		// compare to character ID
		if (*currCharacterID != g_characterIDs[indexOrSlideFactor])
		{
			*moveTimer = mm_characterSelectMoveFrames * 2;
			desiredCharacterIDs[indexOrSlideFactor] = g_characterIDs[indexOrSlideFactor];
		}
	}

	{
		register s32 rotationY CTR_PSX_REGISTER("$6");
		register MATRIX *driverMatrix CTR_PSX_REGISTER("$4");

		// driver rotation
		CTR_PSX_LOAD_SYMBOL_PAGE(dataPointer, "mm_characterSelectDriverRot");
		CTR_PSX_ADD_SYMBOL_LOW(transitionOffsetOrPointer, dataPointer, "mm_characterSelectDriverRot", (u32)&mm_characterSelectDriverRot);
		dataPointer = CTR_PSX_PAGE_LVALUE(u16, dataPointer, MM_CHARACTER_SELECT_DRIVER_ROT_PAGE_OFFSET, (u16)mm_characterSelectDriverRot.x);
		rotationY = ((u16 *)transitionOffsetOrPointer)[1];
		transitionOffsetOrPointer = ((u16 *)transitionOffsetOrPointer)[2];
		driverMatrix = &driverInst->matrix;
		rot.z = transitionOffsetOrPointer;
		CTR_PSX_LOAD_SYMBOL_PAGE(transitionOffsetOrPointer, "mm_characterSelectAngle");
		CTR_PSX_ADD_SYMBOL_LOW(transitionOffsetOrPointer, transitionOffsetOrPointer, "mm_characterSelectAngle", (u32)mm_characterSelectAngle);
		rot.x = dataPointer;
		rot.y = rotationY;
		dataPointer = ((u16 *)transitionOffsetOrPointer)[playerIndex];
		rotationY += dataPointer;
		rot.y = rotationY;

		ConvertRotToMatrix(driverMatrix, &rot);
	}
	playerIndex++;
	CTR_PSX_LOAD_SYMBOL_PAGE(gameTrackerPage, "g_gameTrackerPtr");
	CTR_PSX_LOAD_WORD_FROM_PAGE(transitionOffsetOrPointer, gameTrackerPage, "g_gameTrackerPtr", (u32)GAME_TRACKER);
	if (playerIndex < ((struct GameTracker *)transitionOffsetOrPointer)->numPlyrNextGame)
	{
		goto LAB_Characters_DrawWindows_Loop;
	}

LAB_Characters_DrawWindows_End:
	return;
}
void MM_Characters_SetMenuLayout(void)
{
	struct GameProgress *progress;
	struct CharacterSelectMeta *meta1P2P;
	u32 *unlockWord;
	b16 expandRoster;
	s16 layoutIndex;
	s16 iconIndex;
	s16 unlocked;

	expandRoster = false;
	iconIndex = MM_CHARACTER_SELECT_EXPANSION_ICON_FIRST;
	progress = &gameSave.progress;
	meta1P2P = mm_characterSelectMeta1P2P;

	layoutIndex = GAME_TRACKER->numPlyrNextGame - 1;

	// By default, draw "Select character" in 3P menu
	mm_characterSelectRosterExpanded = false;

	// Loop through bottom characters,
	// if any are unlocked, use expanded
	for (; iconIndex < MM_CHARACTER_SELECT_ICON_COUNT; iconIndex++)
	{
		unlocked = meta1P2P[iconIndex].unlockFlags;
		unlockWord = (u32 *)((u32)((unlocked >> 5) * sizeof(*unlockWord)) + (u32)progress);

		if ((unlockWord[1] >> (unlocked & 0x1f)) & 1)
		{
			expandRoster = true;
			mm_characterSelectRosterExpanded = true;
		}
	}

	if (
	    // if 1P or 2P
	    (GAME_TRACKER->numPlyrNextGame < MM_CHARACTER_SELECT_FULL_LAYOUT_COUNT + 1) &&

	    // if very few characters are unlocked
	    (!expandRoster))
	{
		// layout [4] and [5] for 1P2P without expansion
		layoutIndex += MM_CHARACTER_SELECT_LIMITED_LAYOUT_OFFSET;
	}

	mm_characterSelectLayoutIndex = layoutIndex;

	mm_activeCharacterSelectWindowPos = mm_characterSelectWindowPosByLayout[layoutIndex];
	mm_activeCharacterSelectMeta = mm_characterSelectMetaByLayout[layoutIndex];

	mm_characterSelectWindowWidth = mm_characterSelectLayoutWindowW[layoutIndex];
	mm_characterSelectWindowHeight = mm_characterSelectLayoutWindowH[layoutIndex];
	mm_characterSelectNameTextY = mm_characterSelectLayoutTextY[layoutIndex];
	mm_characterSelectDriverPos.y = mm_characterSelectLayoutDriverPosY[layoutIndex];
	mm_characterSelectDriverPos.z = mm_characterSelectLayoutDriverPosZ[layoutIndex];

	mm_characterSelectTransitionMeta = mm_characterSelectTransitionByPlayerCount[GAME_TRACKER->numPlyrNextGame - 1];
}
void MM_Characters_BackupIDs(void)
{
	s16 driverIndex;

	for (driverIndex = 0; driverIndex < MM_CHARACTER_SELECT_DEFAULT_DRIVER_COUNT; driverIndex++)
	{
		// make a backup when you leave character selection,
		// backup is restored when you go back to selection
		characterIDs_backup[driverIndex] = g_characterIDs[driverIndex];
	}
	return;
}
void MM_Characters_PreventOverlap(void)
{
	struct PackedCharacterIDs
	{
		s8 values[MM_CHARACTER_SELECT_DEFAULT_DRIVER_COUNT];
	};
	struct PackedCharacterIDs availableDefaultCharacters;
	s8 *defaultCharacter;
	s8 freeCharacter;
	s32 characterID;
	s16 defaultIndex;
	s16 previousPlayer;
	s16 playerIndex;

	// default 0,1,2,3,4,5,6,7
#ifdef CTR_NATIVE
	memcpy(&availableDefaultCharacters, mm_defaultCharacterIDWords, sizeof(availableDefaultCharacters));
#else
	availableDefaultCharacters = *(const struct PackedCharacterIDs *)mm_defaultCharacterIDWords;
#endif

	for (playerIndex = 0; playerIndex < GAME_TRACKER->numPlyrNextGame; playerIndex++)
	{
		// get character ID
		characterID = g_characterIDs[playerIndex];

		// if not a secret character
		if (characterID < MM_CHARACTER_SELECT_DEFAULT_DRIVER_COUNT)
		{
			// character is taken
			availableDefaultCharacters.values[characterID] = -1;
		}
	}

	for (playerIndex = 1; playerIndex < GAME_TRACKER->numPlyrNextGame; playerIndex++)
	{
		for (previousPlayer = 0; previousPlayer < playerIndex; previousPlayer++)
		{
			// if two characters are the same
			if (g_characterIDs[playerIndex] == g_characterIDs[previousPlayer])
			{
				// look for a new character
				for (defaultIndex = 0; defaultIndex < MM_CHARACTER_SELECT_DEFAULT_DRIVER_COUNT; defaultIndex++)
				{
					// get default character
					defaultCharacter = &availableDefaultCharacters.values[defaultIndex];
					freeCharacter = *defaultCharacter;

					// if character is not taken
					if (-1 < freeCharacter)
					{
						// assign free character
						g_characterIDs[playerIndex] = (s16)freeCharacter;

						// character is now taken
						*defaultCharacter = -1;

						break;
					}
				}
			}
		}
	}
	return;
}

void MM_Characters_RestoreIDs(void)
{
	s16 iconIndex;
	s16 playerIndex;
	s16 driverIndex;

	// erase select bits
	characterSelectFlags = 0;
	mm_characterSelectTransitionFrame = MM_CHARACTER_SELECT_TRANSITION_FRAMES;
	mm_characterSelectMenuState = ENTERING_MENU;

	// This uses 80086e84, which controls character IDs
	for (driverIndex = 0; driverIndex < MM_CHARACTER_SELECT_DEFAULT_DRIVER_COUNT; driverIndex++)
	{
		// set character ID to the last ID you entered
		g_characterIDs[driverIndex] = characterIDs_backup[driverIndex];
	}

	MM_Characters_SetMenuLayout();

	for (iconIndex = 0; iconIndex < MM_CHARACTER_SELECT_ICON_COUNT; iconIndex++)
	{
		// would not need this if CSM was sorted
		// by order of character ID

		// Basically sets them to 0, 1, 2, 3, 4... up to 0xE,
		// setting Oxide's manually to 0xF is needed to make his icon appear

		mm_characterMenuID[(s32)mm_activeCharacterSelectMeta[iconIndex].characterID] = iconIndex;
	}

	{
		struct CharacterSelectMeta *activeMeta;
		struct GameTracker *gGT;
		register struct GameTracker *loopGT CTR_PSX_REGISTER("$7");
		register struct GameProgress *progress CTR_PSX_REGISTER("$9");
		register s32 unlockAlways CTR_PSX_REGISTER("$10");
		u32 progressPage;
		s16 *characterIDs;
		s16 unlockPlayerIndex;

		gGT = GAME_TRACKER;
		unlockPlayerIndex = 0;

		if (gGT->numPlyrNextGame != 0)
		{
			characterIDs = g_characterIDs;
			activeMeta = mm_activeCharacterSelectMeta;
			unlockAlways = MM_CHARACTER_UNLOCK_ALWAYS;
			CTR_PSX_LOAD_SYMBOL_PAGE(progressPage, "gameSave");
			CTR_PSX_ADD_SYMBOL_LOW(progress, progressPage, "gameSave", &gameSave.progress);
			CTR_PSX_CLOBBER("$7");
			loopGT = gGT;

			do
			{
				s16 *currID;
				s16 unlocked;

				// Determine if this icon is unlocked (and drawing)
				currID = (s16 *)((u32)(unlockPlayerIndex * sizeof(*currID)) + (u32)characterIDs);
				unlocked = activeMeta[(s32)*currID].unlockFlags;

				if (unlocked != unlockAlways)
				{
					// NOTE(aalhendi): Keep the shared loop increment available to both
					// retail branch delay slots without changing native control flow.
					CTR_PSX_MEMORY_BARRIER();
					if (!((((u32 *)((u32)((unlocked >> 5) * sizeof(u32)) + (u32)progress))[1] >> (unlocked & 0x1f)) & 1))
					{
						// If the character is locked, change it to Crash
						*currID = CRASH_BANDICOOT;
					}
				}
				unlockPlayerIndex++;
			} while (unlockPlayerIndex < loopGT->numPlyrNextGame);
		}
	}

	MM_Characters_PreventOverlap();

	for (playerIndex = 0; playerIndex < GAME_TRACKER->numPlyrNextGame; playerIndex++)
	{
		s16 characterID;

		// set name string ID to the character ID of each player.
		// The string will only draw if both these variables match
		characterID = mm_characterSelectDesiredIDs[playerIndex] = (mm_characterSelectCurrentIDs[playerIndex] = g_characterIDs[playerIndex]);
#ifdef CTR_NATIVE
		(void)characterID;
#endif

		// something to do with transitioning between icons
		mm_characterSelectMoveTimers[playerIndex] = 0;

		// rotation of each driver, 90 degrees difference
		mm_characterSelectAngle[playerIndex] = (playerIndex * MM_CHARACTER_SELECT_ANGLE_STEP) + MM_CHARACTER_SELECT_ANGLE_OFFSET;
	}

	MM_Characters_DrawWindows(0);
	return;
}

void MM_Characters_HideDrivers(void)
{
	s16 playerIndex;

	for (playerIndex = 0; playerIndex < MM_CHARACTER_SELECT_MAX_PLAYERS; playerIndex++)
	{
		PushBuffer_Init(&GAME_TRACKER->pushBuffer[playerIndex], 0, 1);

		GAME_TRACKER->drivers[playerIndex]->instSelf->flags |= HIDE_MODEL;
	}

	return;
}

static inline u8 MM_Characters_ScaleColor(u8 color)
{
	return (u8)((int)((u32)color << 2) / 5);
}

void MM_Characters_MenuProc(struct RectMenu *unused)
{
	s16 iconPerPlayer[4];
	s16 playerIndex;
	register s16 *iconMetaTail CTR_PSX_REGISTER("$16");
	SVec2 *windowPos;
	RECT drawRect;
	s32 iconPosX;
	int navigationPlayerIndex;
	s32 collisionPlayerIndexStart;
	u32 outerGameTrackerPage;
	register struct GameTracker *outerGameTracker CTR_PSX_REGISTER("$2");
	register struct GameTracker *outerLoopGameTracker CTR_PSX_REGISTER("$3");
	struct CharacterSelectMeta *preInputCharacterMeta;


	(void)unused;


	for (playerIndex = 0; playerIndex < MM_CHARACTER_SELECT_MAX_PLAYERS; playerIndex++)
	{
		iconPerPlayer[playerIndex] = mm_characterMenuID[g_characterIDs[playerIndex]];
	}

	switch (mm_characterSelectMenuState)
	{
	case ENTERING_MENU:
		MM_TransitionInOut(mm_characterSelectTransitionMeta, (int)mm_characterSelectTransitionFrame, MM_CHARACTER_SELECT_TRANSITION_STEP);
		MM_Characters_SetMenuLayout();
		MM_Characters_DrawWindows(1);

		if (mm_characterSelectTransitionFrame != 0)
		{
			mm_characterSelectTransitionFrame--;
		}
		else
		{
			mm_characterSelectMenuState = IN_MENU;
		}
		break;

	case IN_MENU:
		MM_Characters_SetMenuLayout();
		MM_Characters_DrawWindows(1);
		break;

	case EXITING_MENU:
		MM_TransitionInOut(mm_characterSelectTransitionMeta, (int)mm_characterSelectTransitionFrame, MM_CHARACTER_SELECT_TRANSITION_STEP);
		MM_Characters_SetMenuLayout();
		MM_Characters_DrawWindows(1);

		// increase frame
		mm_characterSelectTransitionFrame++;

		// if more than 12 frames
		if (mm_characterSelectTransitionFrame > MM_CHARACTER_SELECT_TRANSITION_FRAMES)
		{
			// Make a backup of the characters
			// you selected in character selection screen
			MM_Characters_BackupIDs();

			// if advancing to cup or track selection
			if (mm_characterSelectExitsForward != 0)
			{
				MM_Characters_HideDrivers();

				// if you are in a cup
				if ((GAME_TRACKER->gameMode2 & CUP_ANY_KIND) != 0)
				{
					ptrDesiredMenu = &mm_menuCupSelect;
					MM_CupSelect_Init();
					return;
				}

				// if going to track selection
				ptrDesiredMenu = &mm_menuTrackSelect;
				MM_TrackSelect_Init();
				return;
			}

			// if returning to main menu
			MM_JumpTo_Title_Returning();
			MM_Characters_HideDrivers();
			return;
		}
		break;

	default:
		break;
	}

	switch (mm_characterSelectLayoutIndex)
	{
	case MM_CHARACTER_SELECT_LAYOUT_1P:
	case MM_CHARACTER_SELECT_LAYOUT_2P:
		goto dontDrawSelectCharacter;

	// 3P character selection
	case MM_CHARACTER_SELECT_LAYOUT_3P:

		// If you have a lot of characters unlocked, do not draw SELECT CHARACTER
		if (mm_characterSelectRosterExpanded)
		{
			goto dontDrawSelectCharacter;
		}

		DecalFont_DrawLine(lngStrings[LNG_SELECT_CHARACTER_SELECT],
		                   mm_characterSelectTransitionMeta[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currX + MM_CHARACTER_SELECT_3P_TITLE_X,
		                   mm_characterSelectTransitionMeta[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currY + MM_CHARACTER_SELECT_3P_SELECT_Y, FONT_BIG,
		                   (JUSTIFY_CENTER | ORANGE));
		DecalFont_DrawLine(lngStrings[LNG_CHARACTER],
		                   mm_characterSelectTransitionMeta[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currX + MM_CHARACTER_SELECT_3P_TITLE_X,
		                   mm_characterSelectTransitionMeta[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currY + MM_CHARACTER_SELECT_3P_CHARACTER_Y, FONT_BIG,
		                   (JUSTIFY_CENTER | ORANGE));
		break;

	// 4P character selection
	case MM_CHARACTER_SELECT_LAYOUT_4P:

		// If Fake Crash is unlocked, do not draw "Select Character"
		if (gameSave.progress.unlocks[0] & UNLOCK_FAKE_CRASH)
		{
			goto dontDrawSelectCharacter;
		}

		DecalFont_DrawLine(lngStrings[LNG_SELECT_CHARACTER_SELECT],
		                   mm_characterSelectTransitionMeta[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currX + MM_CHARACTER_SELECT_4P_TITLE_X,
		                   mm_characterSelectTransitionMeta[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currY + MM_CHARACTER_SELECT_4P_SELECT_Y, FONT_CREDITS,
		                   (JUSTIFY_CENTER | ORANGE));
		DecalFont_DrawLine(lngStrings[LNG_CHARACTER],
		                   mm_characterSelectTransitionMeta[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currX + MM_CHARACTER_SELECT_4P_TITLE_X,
		                   mm_characterSelectTransitionMeta[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currY + MM_CHARACTER_SELECT_4P_CHARACTER_Y,
		                   FONT_CREDITS, (JUSTIFY_CENTER | ORANGE));
		break;

	// If you are in 1P or 2P character selection,
	// when you do NOT have a lot of characters selected
	case MM_CHARACTER_SELECT_LAYOUT_1P_LIMITED:
	case MM_CHARACTER_SELECT_LAYOUT_2P_LIMITED:
		DecalFont_DrawLine(lngStrings[LNG_SELECT_CHARACTER],
		                   mm_characterSelectTransitionMeta[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currX + MM_CHARACTER_SELECT_LIMITED_TITLE_X,
		                   mm_characterSelectTransitionMeta[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currY + MM_CHARACTER_SELECT_LIMITED_TITLE_Y, FONT_BIG,
		                   (JUSTIFY_CENTER | ORANGE));
		break;

	default:
		goto dontDrawSelectCharacter;
	}

dontDrawSelectCharacter:
	outerGameTrackerPage = MM_GAME_TRACKER_PAGE_VALUE;
	outerGameTracker = CTR_PSX_PAGE_LVALUE(struct GameTracker *volatile, outerGameTrackerPage, MM_GAME_TRACKER_PAGE_OFFSET, GAME_TRACKER);
	CTR_PSX_OBSERVE_VALUE(outerGameTrackerPage);
	playerIndex = 0;
	if (playerIndex >= outerGameTracker->numPlyrNextGame)
	{
		goto outerPlayerLoopComplete;
	}
	do
	{
		b32 playerSelectedBeforeInput;
		struct TransitionMeta *currentIconTransition;
		struct TransitionMeta *currentIconTransitionBase;
		s32 currentIconTransitionOffset;
		b32 playerSelectedAfterInput;
		const Color *outlineColor;
		u32 outlineGameTrackerPage;
		u32 candidateIcon;
		s32 candidateIconIndex;
		Color playerColor;
		u32 button;
		s16 hitNavigationDeadEnd;
		s16 *navigationIconBase;

		candidateIcon = (u16)iconPerPlayer[playerIndex];
		navigationIconBase = iconPerPlayer;
		MM_Characters_AnimateColors((u8 *)&playerColor, playerIndex, (int)(s16)(characterSelectFlags & (u16)(1 << playerIndex)));

		preInputCharacterMeta = &mm_activeCharacterSelectMeta[(s16)candidateIcon];

		if ((mm_characterSelectMenuState == IN_MENU) &&
		    // If you press the D-Pad, or Cross, Square, Triangle, Circle
		    (((button = buttonTapPerPlayer[playerIndex]) & (MM_CHARACTER_SELECT_INPUT_DPAD | MM_CHARACTER_SELECT_INPUT_MENU)) != 0))
		{
			playerSelectedBeforeInput = (((int)(s16)characterSelectFlags >> playerIndex) & 1U) != 0;

			// if character has not been selected by this player
			if (!playerSelectedBeforeInput)
			{
				s16 otherPlayerIndex;

				// If you pressed any of the D-pad buttons
				if ((button & MM_CHARACTER_SELECT_INPUT_DPAD) != 0)
				{
					b32 deadEndCandidateInUse;
					b32 candidateInUseByOtherPlayer;
					b32 navigationCandidateInvalid;
					register s32 collisionCandidateWord CTR_PSX_REGISTER("$2");
					register struct GameTracker *collisionGameTracker CTR_PSX_REGISTER("$3");
					s32 collisionPlayerCount;
					s32 collisionCandidate;
					register b32 loopCandidateInUse CTR_PSX_REGISTER("$2");
					s16 stepIcon;
					register s32 direction CTR_PSX_REGISTER("$19");
					register s32 inputDirection CTR_PSX_REGISTER("$4");
					s32 alternateIcon;
					u32 previousCandidateIcon;
					s16 *playerIconPtr;
					register u8 *fallbackTable CTR_PSX_REGISTER("$2");

					hitNavigationDeadEnd = 0;

					if ((button & BTN_UP) != 0)
					{
						inputDirection = CHARACTER_SELECT_DIR_UP;
						mm_characterSelectMoveDir[playerIndex] = MM_CHARACTER_SELECT_MODEL_MOVE_PREV;
					}
					else if ((button & BTN_DOWN) != 0)
					{
						inputDirection = CHARACTER_SELECT_DIR_DOWN;
						mm_characterSelectMoveDir[playerIndex] = MM_CHARACTER_SELECT_MODEL_MOVE_NEXT;
					}
					else if ((button & BTN_LEFT) != 0)
					{
						inputDirection = CHARACTER_SELECT_DIR_LEFT;
						mm_characterSelectMoveDir[playerIndex] = MM_CHARACTER_SELECT_MODEL_MOVE_PREV;
					}
					else
					{
						inputDirection = CHARACTER_SELECT_DIR_RIGHT;
						mm_characterSelectMoveDir[playerIndex] = MM_CHARACTER_SELECT_MODEL_MOVE_NEXT;
					}

					collisionPlayerIndexStart = 0;
					direction = inputDirection;
					navigationPlayerIndex = playerIndex;
					playerIconPtr = &iconPerPlayer[navigationPlayerIndex];
					do
					{
						s16 otherPlayerIndex;

						previousCandidateIcon = candidateIcon;
						candidateIcon = MM_Characters_GetNextDriver(direction, previousCandidateIcon);
						alternateIcon = (s16)candidateIcon;

						if (candidateIcon << 16 == previousCandidateIcon << 16)
						{
							hitNavigationDeadEnd = 1;
							stepIcon = (s16)MM_Characters_GetNextDriver(direction, *playerIconPtr);
							candidateIcon = MM_Characters_GetNextDriver(mm_characterSelectFallback1[direction], stepIcon);

							if (((s16)candidateIcon == alternateIcon) || (stepIcon == alternateIcon) || (stepIcon == (s16)candidateIcon) ||
							    ((navigationCandidateInvalid = MM_Characters_boolIsInvalid(navigationIconBase, candidateIcon, navigationPlayerIndex)),
							     ((u32)navigationCandidateInvalid << 16) != 0))
							{
								fallbackTable = MM_CHARACTER_SELECT_FALLBACK_1_REPEAT;
								CTR_PSX_OBSERVE_VALUE(fallbackTable);
								fallbackTable = (u8 *)((u32)direction + (u32)fallbackTable);
								stepIcon = (s16)MM_Characters_GetNextDriver(fallbackTable[0], *playerIconPtr);
								candidateIcon = MM_Characters_GetNextDriver(direction, stepIcon);

								if (((s16)candidateIcon == (s16)previousCandidateIcon) || (stepIcon == (s16)previousCandidateIcon) ||
								    (stepIcon == (s16)candidateIcon) ||
								    ((navigationCandidateInvalid = MM_Characters_boolIsInvalid(navigationIconBase, candidateIcon, navigationPlayerIndex)),
								     ((u32)navigationCandidateInvalid << 16) != 0))
								{
									stepIcon = (s16)MM_Characters_GetNextDriver(direction, *playerIconPtr);
									candidateIcon = MM_Characters_GetNextDriver(mm_characterSelectFallback2[direction], stepIcon);

									if (((s16)candidateIcon == (s16)previousCandidateIcon) || (stepIcon == (s16)previousCandidateIcon) ||
									    (stepIcon == (s16)candidateIcon) ||
									    ((navigationCandidateInvalid = MM_Characters_boolIsInvalid(navigationIconBase, candidateIcon, navigationPlayerIndex)),
									     ((u32)navigationCandidateInvalid << 16) != 0))
									{
										fallbackTable = MM_CHARACTER_SELECT_FALLBACK_2_REPEAT;
										CTR_PSX_OBSERVE_VALUE(fallbackTable);
										fallbackTable = (u8 *)((u32)direction + (u32)fallbackTable);
										stepIcon = (s16)MM_Characters_GetNextDriver(fallbackTable[0], *playerIconPtr);
										candidateIcon = MM_Characters_GetNextDriver(direction, stepIcon);

										if (((s16)candidateIcon == (s16)previousCandidateIcon) || (stepIcon == (s16)previousCandidateIcon) ||
										    (stepIcon == (s16)candidateIcon) ||
										    ((navigationCandidateInvalid =
										          MM_Characters_boolIsInvalid(navigationIconBase, candidateIcon, navigationPlayerIndex)),
										     ((u32)navigationCandidateInvalid << 16) != 0))
										{
											candidateIcon = (u16)*playerIconPtr;
										}
									}
								}
							}
						}

						candidateInUseByOtherPlayer = false;
						otherPlayerIndex = collisionPlayerIndexStart;
						if (GAME_TRACKER_RELOAD()->numPlyrNextGame != 0)
						{
							collisionCandidateWord = candidateIcon << 16;
							CTR_PSX_OBSERVE_VALUE(collisionCandidateWord);
							MM_CHARACTERS_LOAD_COLLISION_GAME_TRACKER(collisionGameTracker);
							collisionCandidate = collisionCandidateWord >> 16;
							collisionPlayerCount = collisionGameTracker->numPlyrNextGame;
						collisionScan:
							if ((otherPlayerIndex != navigationPlayerIndex) && (collisionCandidate == iconPerPlayer[otherPlayerIndex]))
							{
								candidateInUseByOtherPlayer = true;
								goto collisionScanComplete;
							}
							otherPlayerIndex++;
							if (otherPlayerIndex < collisionPlayerCount)
							{
								goto collisionScan;
							}
						}
					collisionScanComplete:

						if (previousCandidateIcon << 0x10 != candidateIcon << 0x10)
						{
							// Play sound
							OtherFX_Play(0, 1);
						}
						if (hitNavigationDeadEnd != 0)
						{
							deadEndCandidateInUse = candidateInUseByOtherPlayer;
							if (!deadEndCandidateInUse)
							{
								candidateInUseByOtherPlayer = false;
								break;
							}

							candidateInUseByOtherPlayer = false;
							candidateIcon = (u16)*playerIconPtr;
						}
						previousCandidateIcon = candidateIcon;
						loopCandidateInUse = candidateInUseByOtherPlayer;
					} while (loopCandidateInUse);
				}
				{
					register struct GameTracker *finalCollisionGameTracker CTR_PSX_REGISTER("$2");
					register s32 finalCollisionPlayerOffset CTR_PSX_REGISTER("$3");
					register s16 *finalCollisionPlayerIcon CTR_PSX_REGISTER("$7");
					s32 finalCollisionPlayerCount;
					s32 finalCollisionPlayerIndex;

					otherPlayerIndex = 0;
					if (GAME_TRACKER_RELOAD()->numPlyrNextGame != 0)
					{
						finalCollisionPlayerIndex = (s16)playerIndex;
						finalCollisionPlayerOffset = finalCollisionPlayerIndex * sizeof(*finalCollisionPlayerIcon);
						CTR_PSX_OBSERVE_VALUE(finalCollisionPlayerOffset);
						MM_CHARACTERS_CAPTURE_FINAL_COLLISION_PAGE(finalCollisionGameTracker);
						finalCollisionPlayerIcon = (s16 *)((u32)navigationIconBase + finalCollisionPlayerOffset);
						finalCollisionGameTracker =
						    CTR_PSX_PAGE_LVALUE(struct GameTracker *volatile, finalCollisionGameTracker, MM_GAME_TRACKER_PAGE_OFFSET, GAME_TRACKER);
						finalCollisionPlayerCount = finalCollisionGameTracker->numPlyrNextGame;
						do
						{
							if ((otherPlayerIndex != finalCollisionPlayerIndex) && ((s16)candidateIcon == iconPerPlayer[otherPlayerIndex]))
							{
								candidateIcon = (u32)(u16)*finalCollisionPlayerIcon;
							}
							otherPlayerIndex++;
						} while (otherPlayerIndex < finalCollisionPlayerCount);
					}
				}

				// If this player pressed Cross or Circle
				if ((buttonTapPerPlayer[playerIndex] & MM_CHARACTER_SELECT_INPUT_CONFIRM) != 0)
				{
					u8 numPlyrNextGame;
					u32 selectedPlayerMask;

					// this player has now selected a character
					characterSelectFlags = characterSelectFlags | (u16)(1 << playerIndex);

					numPlyrNextGame = GAME_TRACKER_RELOAD()->numPlyrNextGame;
					selectedPlayerMask = ((0xffU << numPlyrNextGame) ^ 0xffU) & 0xffU;

					// Play sound
					OtherFX_Play(1, 1);

					// if all players have selected their characters
					if ((u32)(int)(s16)characterSelectFlags == selectedPlayerMask)
					{
						// exit toward cup or track selection
						mm_characterSelectExitsForward = 1;
						mm_characterSelectMenuState = EXITING_MENU;
					}
				}

				if (
				    // if this is the first iteration of the loop
				    (playerIndex == 0) &&

				    // if you press Square or Triangle
				    ((buttonTapPerPlayer[0] & MM_CHARACTER_SELECT_INPUT_BACK) != 0))
				{
					// return to main menu
					mm_characterSelectExitsForward = 0;
					mm_characterSelectMenuState = EXITING_MENU;

					// Play sound
					OtherFX_Play(2, 1);
				}
			}
			else if ((button & MM_CHARACTER_SELECT_INPUT_BACK) != 0)
			{
				// if you press Square or Triangle
				// Play sound
				OtherFX_Play(2, 1);

				// this player has de-selected their character
				characterSelectFlags = characterSelectFlags & ~(u16)(1 << playerIndex);
			}

			// clear input
			buttonTapPerPlayer[playerIndex] = 0;
		}

		candidateIconIndex = (s16)candidateIcon;
		iconPerPlayer[playerIndex] = candidateIcon;

		// transition of each icon
		currentIconTransitionBase = mm_characterSelectTransitionMeta;
		currentIconTransitionOffset = candidateIconIndex * sizeof(*currentIconTransition);
		currentIconTransition = (struct TransitionMeta *)(currentIconTransitionOffset + (u32)currentIconTransitionBase);

		// NOTE(aalhendi): Three observations retain GCC 2.8.1's retail pre-draw schedule.
		CTR_PSX_OBSERVE_VALUE(preInputCharacterMeta);
		CTR_PSX_OBSERVE_VALUE(preInputCharacterMeta);
		CTR_PSX_OBSERVE_VALUE(preInputCharacterMeta);

		drawRect.x = currentIconTransition->currX + preInputCharacterMeta->posX;
		drawRect.y = currentIconTransition->currY + preInputCharacterMeta->posY;
		drawRect.w = MM_CHARACTER_SELECT_ICON_RECT_W;
		drawRect.h = MM_CHARACTER_SELECT_ICON_RECT_H;

		// if player has not selected a character
		playerSelectedAfterInput = (((int)(s16)characterSelectFlags >> playerIndex) & 1U) != 0;

		if (!playerSelectedAfterInput)
		{
			// draw string
			// "1", "2", "3", "4", above the character icon
			DecalFont_DrawLine(mm_playerNumberStrings[playerIndex], currentIconTransition->currX + (u32)preInputCharacterMeta->posX - 6,
			                   currentIconTransition->currY + (u32)preInputCharacterMeta->posY - 3, FONT_BIG, WHITE);
			outlineColor = &playerColor;
		}
		else
		{
			outlineColor = &mm_characterSelectOutlineColor;
		}

		MM_CHARACTERS_LOAD_OUTLINE_GAME_TRACKER(outlineGameTrackerPage);
		RECTMENU_DrawOuterRect_HighLevel(&drawRect, outlineColor, 0, ((struct GameTracker *)outlineGameTrackerPage)->backBuffer->otMem.uiOT);
		playerIndex++;
		MM_CHARACTERS_LOAD_OUTER_LOOP_GAME_TRACKER(outerLoopGameTracker);
	} while (playerIndex < outerLoopGameTracker->numPlyrNextGame);

outerPlayerLoopComplete:
	MM_Characters_PreventOverlap();

	{
		preInputCharacterMeta = mm_activeCharacterSelectMeta;
		iconMetaTail = &preInputCharacterMeta->posY;

		// loop through character icons
		for (playerIndex = 0; playerIndex < MM_CHARACTER_SELECT_ICON_COUNT; playerIndex++, iconMetaTail += 6, preInputCharacterMeta++)
		{
			s16 unlockRequirement;

			unlockRequirement = ((u16 *)iconMetaTail)[4];
			if (
			    // If Icon is unlocked by default,
			    (unlockRequirement == MM_CHARACTER_UNLOCK_ALWAYS) ||

			    // if character is unlocked
			    // from the global unlock bitfield
			    // also the variable written by cheats
			    CHECK_ADV_BIT(gameSave.progress.unlocks, unlockRequirement))
			{
				register struct TransitionMeta *iconTransition CTR_PSX_REGISTER("$3");
				register struct MetaDataCHAR *iconCharacterMetadata CTR_PSX_REGISTER("$4");
				register u32 iconGameTrackerPage CTR_PSX_REGISTER("$7");
				register u32 iconWork CTR_PSX_REGISTER("$2");
				const Color *iconColor;
				s32 iconTransitionIndex;
				s32 iconTransitionByteOffset;
				s16 selectedPlayerIndex;

				iconColor = &mm_characterSelectNeutralColor;

				for (selectedPlayerIndex = 0; selectedPlayerIndex < GAME_TRACKER->numPlyrNextGame; selectedPlayerIndex++)
				{
					if (((s16)playerIndex == iconPerPlayer[selectedPlayerIndex]) &&

					    // if player selected a character
					    ((((int)(s16)characterSelectFlags >> selectedPlayerIndex) & 1U) != 0))
					{
						iconColor = &mm_characterSelectChosenColor;
					}
				}

				iconTransitionIndex = playerIndex;
				iconWork = (s16)iconTransitionIndex;
				iconCharacterMetadata = (struct MetaDataCHAR *)MM_CHARACTER_SELECT_TRANSITION_POINTER_PAGE_VALUE;
				CTR_PSX_FORGET_VALUE(iconCharacterMetadata);
				iconTransitionByteOffset = iconWork * sizeof(*iconTransition);
				CTR_PSX_LOAD_SYMBOL_PAGE_AFTER(iconGameTrackerPage, "g_gameTrackerPtr", iconTransitionByteOffset);
				CTR_PSX_LOAD_WORD_FROM_PAGE(iconWork, iconCharacterMetadata, "mm_characterSelectTransitionMeta", (u32)mm_characterSelectTransitionMeta);
				iconCharacterMetadata = (struct MetaDataCHAR *)MM_CHARACTER_METADATA_PAGE_VALUE;
				CTR_PSX_FORGET_VALUE(iconCharacterMetadata);
#if defined(CTR_NATIVE)
				iconCharacterMetadata = MetaDataCharacters;
#else
				iconCharacterMetadata = (struct MetaDataCHAR *)((u8 *)iconCharacterMetadata + MM_CHARACTER_METADATA_PAGE_OFFSET);
#endif
				MM_CHARACTERS_BEGIN_ICON_COLOR_COPY(iconCharacterMetadata);
				iconTransitionByteOffset += iconWork;
				iconTransition = (struct TransitionMeta *)iconTransitionByteOffset;
				iconPosX = iconTransition->currX + preInputCharacterMeta->posX + MM_CHARACTER_SELECT_ICON_DECAL_OFFSET_X;

				MM_RECTMENU_DRAW_POLY_GT4(
				    CTR_PSX_PAGE_LVALUE(struct GameTracker *, iconGameTrackerPage, MM_GAME_TRACKER_PAGE_OFFSET, GAME_TRACKER)
				        ->ptrIcons[iconCharacterMetadata[iconMetaTail[3]].iconID],
				    iconPosX, iconTransition->currY + iconMetaTail[0] + MM_CHARACTER_SELECT_ICON_DECAL_OFFSET_Y,

				    &CTR_PSX_PAGE_LVALUE(struct GameTracker *, iconGameTrackerPage, MM_GAME_TRACKER_PAGE_OFFSET, GAME_TRACKER)->backBuffer->primMem,
				    CTR_PSX_PAGE_LVALUE(struct GameTracker *, iconGameTrackerPage, MM_GAME_TRACKER_PAGE_OFFSET, GAME_TRACKER)->pushBuffer_UI.ptrOT,

				    *iconColor, *iconColor, *iconColor, *iconColor, TRANS_50_DECAL, FP(1.0));
				MM_CHARACTERS_END_ICON_COLOR_COPY();
			}
		}
	}

	{
		register struct CharacterSelectMeta *characterIDMeta CTR_PSX_REGISTER("$6");
		s16 *characterIDOutput;
		s16 *iconPerPlayerBase;
		s16 *iconPerPlayerAtIndex;
		s32 iconPerPlayerOffset;

		playerIndex = 0;
		characterIDOutput = g_characterIDs;
		iconPerPlayerBase = iconPerPlayer;
		characterIDMeta = mm_activeCharacterSelectMeta;

		for (; playerIndex < MM_CHARACTER_SELECT_MAX_PLAYERS; playerIndex++)
		{
			iconPerPlayerOffset = playerIndex * sizeof(*iconPerPlayerBase);
			iconPerPlayerAtIndex = iconPerPlayerBase;
			iconPerPlayerAtIndex = (s16 *)((u8 *)iconPerPlayerAtIndex + iconPerPlayerOffset);
			characterIDOutput[playerIndex] = characterIDMeta[(int)*iconPerPlayerAtIndex].characterID;
		}
	}

	playerIndex = 0;
	if (GAME_TRACKER->numPlyrNextGame != 0)
	{
		Color animatedColor;
		register Color *animatedColorPtr CTR_PSX_REGISTER("$20");

		animatedColorPtr = &animatedColor;

		do
		{
			s32 menuPlayerIndex;
			s16 playerIcon;
			b32 playerSelected;

			menuPlayerIndex = playerIndex;
			playerIcon = iconPerPlayer[menuPlayerIndex];
			preInputCharacterMeta = &mm_activeCharacterSelectMeta[playerIcon];
			playerSelected = (((int)(s16)characterSelectFlags >> menuPlayerIndex) & 1U) != 0;

			// if player has not selected a character
			if (!playerSelected)
			{
				register struct GameTracker *highlightGameTracker CTR_PSX_REGISTER("$2");
				register RECT *highlightRect CTR_PSX_REGISTER("$4");
				register s32 highlightTransitionY CTR_PSX_REGISTER("$3");
				register s32 highlightMetadataY CTR_PSX_REGISTER("$5");
				u16 selectedPlayerFlag;

				selectedPlayerFlag = (u16)(1 << menuPlayerIndex);
				MM_Characters_AnimateColors((u8 *)animatedColorPtr, menuPlayerIndex,

				                            // flags of which characters are selected
				                            (int)(s16)(characterSelectFlags & selectedPlayerFlag));

				animatedColor.r = MM_Characters_ScaleColor(animatedColor.r);
				animatedColor.g = MM_Characters_ScaleColor(animatedColor.g);
				animatedColor.b = MM_Characters_ScaleColor(animatedColor.b);

				drawRect.x = mm_characterSelectTransitionMeta[playerIcon].currX + preInputCharacterMeta->posX + MM_CHARACTER_SELECT_HIGHLIGHT_OFFSET_X;
				highlightRect = &drawRect;
				CTR_PSX_OBSERVE_VALUE(highlightRect);
				highlightTransitionY = (u16)mm_characterSelectTransitionMeta[playerIcon].currY;
				highlightMetadataY = (u16)preInputCharacterMeta->posY;
				CTR_PSX_OBSERVE_VALUE(highlightTransitionY);
				CTR_PSX_OBSERVE_VALUE(highlightMetadataY);
				drawRect.w = MM_CHARACTER_SELECT_HIGHLIGHT_W;
				drawRect.h = MM_CHARACTER_SELECT_HIGHLIGHT_H;
				MM_CHARACTERS_LOAD_HIGHLIGHT_GAME_TRACKER(highlightGameTracker, highlightTransitionY, highlightMetadataY);
				drawRect.y = highlightTransitionY + MM_CHARACTER_SELECT_HIGHLIGHT_OFFSET_Y;

				// this draws the flashing blue square that appears when you highlight a character in the character select screen
				MM_DRAW_SOLID_BOX_WITH_PRIM_MEM(highlightRect, animatedColorPtr, highlightGameTracker->backBuffer->otMem.uiOT,
				                                &highlightGameTracker->backBuffer->primMem);
			}
			if ((mm_characterSelectMoveTimers[menuPlayerIndex] == 0) && (mm_characterSelectCurrentIDs[menuPlayerIndex] == g_characterIDs[menuPlayerIndex]))
			{
				struct TransitionMeta *driverWindowTransition;
				struct TransitionMeta *transitionBase;
				char **characterNameSlot;
				char **localizedStrings;
				s32 characterNameOffset;
				s32 nameBaseY;
				s32 bottomNameYOffset;
				s32 namePosX;
				s32 namePosY;
				register s32 namePosYWord CTR_PSX_REGISTER("$2");
				s32 signedNameYOffset;
				s32 transitionWordOffset;
				s16 nameYOffset;
				u8 numPlyrNextGame;
				u8 fontType;
				s16 characterSelectWindowWidth;

				// get number of players
				numPlyrNextGame = GAME_TRACKER->numPlyrNextGame;
				nameYOffset = (s16)((((u32)(numPlyrNextGame < 3) ^ 1) << 0x12) >> 0x10);

				// if number of players is 1 or 2
				fontType = FONT_CREDITS;

				// if number of players is 3 or 4
				if (numPlyrNextGame >= 3)
				{
					fontType = FONT_SMALL;
				}

				localizedStrings = lngStrings;
				transitionWordOffset = menuPlayerIndex * (sizeof(*driverWindowTransition) / sizeof(s16));
				characterNameOffset = MetaDataCharacters[preInputCharacterMeta->characterID].name_LNG_long * sizeof(*localizedStrings);
				characterNameSlot = (char **)(characterNameOffset + (u32)localizedStrings);
				transitionBase = mm_characterSelectTransitionMeta;
				characterSelectWindowWidth = mm_characterSelectWindowWidth;
				driverWindowTransition =
				    (struct TransitionMeta *)((s16 *)transitionBase - -transitionWordOffset +
				                              MM_CHARACTER_SELECT_DRIVER_WINDOW_TRANSITION_FIRST * (sizeof(*driverWindowTransition) / sizeof(s16)));
				namePosX =
				    (s16)((u16)driverWindowTransition->currX + (u16)mm_activeCharacterSelectWindowPos[menuPlayerIndex].x + (int)characterSelectWindowWidth / 2);
				nameBaseY = driverWindowTransition->currY + mm_activeCharacterSelectWindowPos[menuPlayerIndex].y;
				signedNameYOffset = (s16)nameYOffset;

				if ((numPlyrNextGame != 4) || (menuPlayerIndex < 2))
				{
					s32 nameTextY;

					nameTextY = mm_characterSelectNameTextY;
					nameYOffset = nameBaseY + nameTextY + signedNameYOffset;
				}
				else
				{
					bottomNameYOffset = signedNameYOffset + MM_CHARACTER_SELECT_4P_NAME_BOTTOM_OFFSET;
					nameYOffset = nameBaseY + bottomNameYOffset;
				}

				namePosYWord = nameYOffset << 16;
				namePosY = namePosYWord >> 16;
				CTR_PSX_OBSERVE_VALUE(namePosY);

				// draw string
				DecalFont_DrawLine(*characterNameSlot, namePosX, namePosY, fontType, (JUSTIFY_CENTER | ORANGE));
			}

			// spin the character
			mm_characterSelectAngle[playerIndex] += MM_CHARACTER_SELECT_SPIN_STEP;
			playerIndex++;
		} while (playerIndex < GAME_TRACKER->numPlyrNextGame);
	}

	// reset
	playerIndex = 0;
	preInputCharacterMeta = mm_activeCharacterSelectMeta;

	// loop through all icons
	for (; playerIndex < MM_CHARACTER_SELECT_ICON_COUNT; playerIndex++, preInputCharacterMeta++)
	{
		RECT iconRect;
		s16 unlockRequirement;

		iconMetaTail = &preInputCharacterMeta->posY;
		unlockRequirement = ((u16 *)iconMetaTail)[4];

		if (
		    // If Icon is unlocked (from array of icons)
		    (unlockRequirement == MM_CHARACTER_UNLOCK_ALWAYS) ||

		    // if character is unlocked
		    // from the global unlock bitfield
		    // also the variable written by cheats
		    CHECK_ADV_BIT(gameSave.progress.unlocks, unlockRequirement))
		{
			iconRect.x = mm_characterSelectTransitionMeta[playerIndex].currX + preInputCharacterMeta->posX;
			iconRect.y = mm_characterSelectTransitionMeta[playerIndex].currY + (s16)iconMetaTail[0];
			iconRect.w = MM_CHARACTER_SELECT_ICON_RECT_W;
			iconRect.h = MM_CHARACTER_SELECT_ICON_RECT_H;

			// Draw 2D Menu rectangle background
			RECTMENU_DrawInnerRect(&iconRect, 0, GAME_TRACKER->backBuffer->otMem.uiOT);
		}
	}

	windowPos = mm_activeCharacterSelectWindowPos;

	for (playerIndex = 0; playerIndex < GAME_TRACKER->numPlyrNextGame; playerIndex++)
	{
		Color animatedColor;
		RECT windowRect;
		s32 menuPlayerIndex;

		menuPlayerIndex = playerIndex;

		// store window width and height in one 4-byte variable
		windowRect.x = mm_characterSelectTransitionMeta[menuPlayerIndex + MM_CHARACTER_SELECT_DRIVER_WINDOW_TRANSITION_FIRST].currX + windowPos->x;
		windowRect.y = mm_characterSelectTransitionMeta[menuPlayerIndex + MM_CHARACTER_SELECT_DRIVER_WINDOW_TRANSITION_FIRST].currY + windowPos->y;
		windowRect.w = mm_characterSelectWindowWidth;
		windowRect.h = mm_characterSelectWindowHeight;

		MM_Characters_AnimateColors((u8 *)&animatedColor, menuPlayerIndex,

		                            // flags of which characters are selected
		                            (((int)(s16)characterSelectFlags >> menuPlayerIndex) ^ 1U) & 1U);

		RECTMENU_DrawOuterRect_HighLevel(&windowRect, &animatedColor, 0, GAME_TRACKER->backBuffer->otMem.uiOT);

		// if player selected a character
		if ((((int)(s16)characterSelectFlags >> menuPlayerIndex) & 1U) != 0)
		{
			RECT r58 = windowRect;
			s16 borderIndex;

			for (borderIndex = 0; borderIndex < MM_CHARACTER_SELECT_SELECTED_BORDER_COUNT; borderIndex++)
			{
				r58.x += MM_CHARACTER_SELECT_SELECTED_BORDER_INSET_X;
				r58.y += MM_CHARACTER_SELECT_SELECTED_BORDER_INSET_Y;
				r58.w -= MM_CHARACTER_SELECT_SELECTED_BORDER_SHRINK_W;
				r58.h -= MM_CHARACTER_SELECT_SELECTED_BORDER_SHRINK_H;

				animatedColor.r = (u8)((int)((u32)animatedColor.r << 2) / 5);
				animatedColor.g = (u8)((int)((u32)animatedColor.g << 2) / 5);
				animatedColor.b = (u8)((int)((u32)animatedColor.b << 2) / 5);

				RECTMENU_DrawOuterRect_HighLevel(&r58, &animatedColor, 0, GAME_TRACKER->backBuffer->otMem.uiOT);
			}
		}
		// Draw 2D Menu rectangle background
		RECTMENU_DrawInnerRect(&windowRect, 9, &GAME_TRACKER->backBuffer->otMem.uiOT[3]);
		windowPos++;

		// not screen-space anymore,
		// this is viewport-space
		windowRect.x = 0;
		windowRect.y = 0;

		RECTMENU_DrawRwdBlueRect(&windowRect, &mm_characterSelectBlueRectColors[0], &GAME_TRACKER->pushBuffer[playerIndex].ptrOT[0x3ff],
		                         &GAME_TRACKER->backBuffer->primMem);
	}
	return;
}

#undef MM_CHARACTERS_LOAD_OUTLINE_GAME_TRACKER
#undef MM_CHARACTERS_LOAD_OUTER_LOOP_GAME_TRACKER
#undef MM_CHARACTERS_LOAD_COLLISION_GAME_TRACKER
#undef MM_CHARACTERS_CAPTURE_FINAL_COLLISION_PAGE
#undef MM_CHARACTERS_BEGIN_ICON_COLOR_COPY
#undef MM_CHARACTERS_END_ICON_COLOR_COPY
#undef MM_CHARACTERS_LOAD_HIGHLIGHT_GAME_TRACKER
