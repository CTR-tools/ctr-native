#ifndef CTR_MATCHING_OVERLAY_230_RETAIL_SYMBOLS_H
#define CTR_MATCHING_OVERLAY_230_RETAIL_SYMBOLS_H

#include "../../retail_bindings.h"

#define MM_GAME_TRACKER_PAGE_VALUE    0x80090000U
#define MM_GAME_TRACKER_PAGE_UPPER_ASM "0x8009"
#define MM_GAME_TRACKER_PAGE_OFFSET   -11604
#define MM_GAME_TRACKER_PAGE_OFFSET_ASM "-11604"
#define MM_OVERLAY_PAGE_VALUE 0x800b0000U
#define MM_OVERLAY_PAGE_UPPER_ASM "0x800b"
#define MM_REQUEST_LEVEL              mm_mainRaceTrackRequestLoad
#define MM_TITLE_INTRO_FRAME_ASM_NAME                     "mm_titleIntroFrame"
#define MM_TITLE_INTRO_FRAME_PAGE_OFFSET 0x5a14
#define MM_ARCADE_TRACKS_ASM_NAME                         "mm_arcadeTracks"
#define MM_ARCADE_TRACKS_PAGE_OFFSET   0x53b0
#define MM_COLOR_POINTERS_ASM_NAME                        "g_ptrColor"
#define MM_FRAME_COUNTER_ASM_NAME                         "frameCounter"
#define MM_FRAME_COUNTER_PAGE_OFFSET   -9872
#define MM_CHARACTER_METADATA_PAGE_VALUE  0x80080000U
#define MM_CHARACTER_METADATA_PAGE_OFFSET 0x6d84
#define MM_CHARACTER_SELECT_DESIRED_IDS_ASM_NAME          "mm_characterSelectDesiredIDs"
#define MM_ACTIVE_CHARACTER_SELECT_WINDOW_POS_ASM_NAME    "mm_activeCharacterSelectWindowPos"
#define MM_CHARACTER_SELECT_TRANSITION_META_ASM_NAME      "mm_characterSelectTransitionMeta"
#define MM_CHARACTER_SELECT_TRANSITION_POINTER_PAGE_VALUE 0x800b0000U
#define MM_CHARACTER_SELECT_CURRENT_IDS_ASM_NAME          "mm_characterSelectCurrentIDs"
#define MM_CHARACTER_SELECT_DRIVER_POS_ASM_NAME           "mm_characterSelectDriverPos"
#define MM_CHARACTER_SELECT_DRIVER_POS_PAGE_OFFSET 0x5360
#define MM_CHARACTER_SELECT_DRIVER_ROT_ASM_NAME           "mm_characterSelectDriverRot"
#define MM_CHARACTER_SELECT_DRIVER_ROT_PAGE_OFFSET 0x5368
#define MM_CHARACTER_SELECT_MOVE_DIR_ASM_NAME             "mm_characterSelectMoveDir"
#define MM_CHARACTER_SELECT_ANGLE_ASM_NAME                "mm_characterSelectAngle"
#define MM_CUP_DIFFICULTY_STRING_INDEX_ASM_NAME           "mm_cupDifficultyStringIndex"
#define MM_LANGUAGE_STRINGS_PAGE_OFFSET -0x2788
#define MM_CHARACTER_SELECT_FALLBACK_1_REPEAT mm_characterSelectFallback1Repeat
#define MM_CHARACTER_SELECT_FALLBACK_2_REPEAT mm_characterSelectFallback2Repeat
#define MM_VIDEO_STR_SRC_RECT_ASM_NAME                    "videoSTR_src_vramRect"
#define MM_VIDEO_STR_SRC_RECT_PAGE_OFFSET -10112
#define MM_VIDEO_ST_CD_INTERRUPT (*(u32 *)0x8009ebf8)
#define MM_VIDEO_ST_CD_INTERRUPT_ASM_NAME "0x8009ebf8"
#define MM_VIDEO_ST_CD_INTERRUPT_PAGE_OFFSET -5128
#define MM_VIDEO_LOOP_START_BACKLOC_ASM_NAME              "mm_videoLoopStartBackloc"
#define MM_VIDEO_LOOP_START_BACKLOC_PAGE_OFFSET 26540
#define MM_VIDEO_LOOP_WRAP_PENDING_ASM_NAME               "mm_videoLoopWrapPending"
#define MM_VIDEO_LOOP_WRAP_PENDING_PAGE_OFFSET 26548
#define MM_VIDEO_DECODE_STATE_ASM_NAME                    "mm_videoDecodeState"
#define MM_VIDEO_DECODE_STATE_PAGE_OFFSET 26566
#define MM_VIDEO_VLC_BUFFER_INDEX_ASM_NAME                "mm_videoVlcBufferIndex"
#define MM_VIDEO_VLC_BUFFER_INDEX_PAGE_OFFSET 26568
#define MM_VIDEO_SECTOR_FRAME_COUNT_ASM_NAME              "mm_videoSectorFrameCount"
#define MM_VIDEO_SECTOR_FRAME_COUNT_PAGE_OFFSET 26584
#define MM_VIDEO_IN_BUFFERS_ASM_NAME                      "mm_videoInBuffers"
#define MM_VIDEO_IN_BUFFERS_PAGE_OFFSET 26620
#define MM_VIDEO_RING_BUFFER mm_videoRingBuffer
#define MM_VIDEO_CD_LOCATION_3_ASM_NAME                   "mm_videoCdLocation3"
#define MM_VIDEO_CD_LOCATION_3_PAGE_OFFSET 26668
#define MM_VIDEO_ALLOC_MEM MEMPACK_AllocMem
#define MM_RECTMENU_DRAW_POLY_GT4 RECTMENU_DrawPolyGT4
#define MM_TRACK_LAP_BOX_OPEN_PAGE_OFFSET 0x59ac
#define MM_TRACK_LAP_BOX_OPEN_PAGE_OFFSET_ASM "22956"
#define MM_TRACK_TRANSITION_STATE_PAGE_OFFSET 0x59ae
#define MM_TRACK_TRANSITION_FRAME_ASM_NAME                "mm_trackTransitionFrame"
#define MM_TRACK_TRANSITION_FRAME_PAGE_OFFSET 0x59b2
#define MM_TRACK_CURRENT_TRACK_ASM_NAME                   "mm_trackCurrentTrack"
#define MM_BATTLE_TRACKS_PAGE_OFFSET 0x54d0
#define MM_TRACK_CHANGE_FRAMES_ASM_NAME                   "mm_trackChangeFrames"
#define MM_TRACK_CHANGE_FRAMES_PAGE_OFFSET 0x59a4
#define MM_TRACK_CHANGE_DIRECTION_ASM_NAME                "mm_trackChangeDirection"
#define MM_TRACK_TRANSITION_START_AFTER_EXIT_PAGE_OFFSET 0x59b0
#define MM_TRACK_TRANSITIONS_ASM_NAME                     "mm_trackTransitions"
#define MM_TRACK_TRANSITIONS_PAGE_OFFSET 0x5540
#define MM_TRACK_TRANSITIONS_PAGE_OFFSET_ASM "0x5540"
#define MM_TRACK_PREVIEW_Y mm_trackPreviewY
#define MM_TIME_TRIAL_STAR_FLAGS_ASM_NAME                 "mm_timeTrialStarFlags"
#define MM_TRACK_DRAW_MAP_OFFSET_ASM_NAME                 "mm_trackDrawMapOffset"
#define MM_CUP_TRANSITIONS_ASM_NAME                       "mm_cupTransitions"
#define MM_CUP_STAR_COLORS_ASM_NAME                       "mm_cupStarColors"
#define MM_CUP_STAR_WIN_BITS_ASM_NAME                     "mm_cupStarWinBits"
#define MM_BATTLE_WEAPON_ITEMS_ASM_NAME                   "mm_battleWeaponItems"
#define MM_BATTLE_EXPAND_MENU_ASM_NAME "battleSetupExpandMenu"
#define MM_BATTLE_ROW_HIGHLIGHTED_UPDATE                  mm_battleRowHighlightedUpdate
#define MM_BATTLE_ROW_HIGHLIGHTED_ASM_NAME "battleSetupRowHighlighted"
#define MM_BATTLE_ROW_HIGHLIGHTED_PAGE_OFFSET -11214
#define MM_BATTLE_WEAPON_HIGHLIGHTED_PAGE_OFFSET -11212
#define MM_HIGHSCORE_TRANSITION_STATE_ASM_NAME            "mm_highScoreTransitionState"
#define MM_HIGHSCORE_TRANSITION_ROW_FRAME_ASM_NAME        "mm_highScoreTransitionRowFrame"
#define MM_HIGHSCORE_TRANSITION_ROW_FRAME_PAGE_OFFSET 0x59ce
#define MM_HIGHSCORE_ICON_COLOR_ASM_NAME                  "mm_highScoreIconColor"
#define MM_HIGHSCORE_TRANSITIONS_ASM_NAME                 "mm_highScoreTransitions"
#define MM_HIGHSCORE_GHOST_STAR_COLORS_ASM_NAME           "mm_highScoreGhostStarColors"
#define MM_HIGHSCORE_GHOST_STAR_FLAGS_ASM_NAME            "mm_highScoreGhostStarFlags"
#define MM_ALLOC_HIGH_MEM MEMPACK_AllocHighMem
#define MM_LEVEL_METADATA_ASM_NAME                        "metaDataLEV"
#define MM_LEVEL_METADATA_PAGE_VALUE 0x80080000U
#define MM_LEVEL_METADATA_PAGE_UPPER_ASM "0x8008"
#define MM_LEVEL_METADATA_PAGE_OFFSET_ASM "0x3a80"
#define MM_ARCADE_CUPS_ASM_NAME                           "ArcadeCups"
#define MM_MENU_ROW_HIGHLIGHT_NORMAL_PAGE_OFFSET -0x26b4
#define MM_DECALHUD_DRAW_POLY_GT4 mm_decalHudDrawPolyGT4
#define MM_DECALHUD_ARROW_2D mm_decalHudArrow2D
#define MM_DRAW_CLEAR_BOX CTR_Box_DrawClearBox
#define MM_DRAW_SOLID_BOX_WITH_PRIM_MEM CTR_Box_DrawSolidBox
#define MM_DRAW_LINE_WIDE_FLAGS mm_drawLineWideFlags

// NOTE(aalhendi): The canonical call grows MM_CupSelect_MenuProc by two
// instructions. This matching-only aggregate reproduces GCC 2.8.1's retail
// outgoing-argument layout; CTR_NATIVE calls RECTMENU_DrawPolyGT4 directly.
struct MMCupSelectDrawTrackArgs
{
	u32 *orderingTable;
	Color color0;
	Color color1;
	Color color2;
	Color color3;
	s32 transparency;
	s32 scale;
};

extern void mm_cupSelectDrawTrack(struct Icon *icon, s32 posX, s32 posY,
	struct PrimMem *primMem, struct MMCupSelectDrawTrackArgs args) asm("RECTMENU_DrawPolyGT4");

#define MM_CUP_SELECT_TRACK_COLOR(color, symbolPage, identity)                                      \
	({                                                                                              \
		CTR_PSX_ADD_SYMBOL_LOW_DISTINCT(color, symbolPage, "mm_cupColor", &MM_CUP_COLOR, identity); \
		CTR_PSX_RELOAD(*color);                                                                     \
		*color;                                                                                     \
	})
#define MM_CUP_SELECT_FIRST_TRACK_COLOR(color, symbolPage, orderingTable)            \
	({                                                                               \
		__asm__("lui %0,%%hi(mm_cupColor)" : "=r"(symbolPage) : "0"(orderingTable)); \
		MM_CUP_SELECT_TRACK_COLOR(color, symbolPage, "cup-color-0");                 \
	})
#define MM_CUP_SELECT_TRACK_TRANSPARENCY(color, symbolPage) \
	({ __asm__("" : "+r"(symbolPage), "+m"(*color)); 0; })
#define MM_CUP_SELECT_DRAW_TRACK(icon, posX, posY, primMem, ot, colorValue)                      \
	do                                                                                           \
	{                                                                                            \
		register u32 cupColorPage CTR_PSX_REGISTER("$2");                                      \
		register Color *cupColor CTR_PSX_REGISTER("$8");                                      \
		mm_cupSelectDrawTrack(                                                                   \
		    (icon), (posX), (posY), (primMem),                                                   \
		    (struct MMCupSelectDrawTrackArgs){                                                   \
		        (ot),                                                                            \
		        MM_CUP_SELECT_FIRST_TRACK_COLOR(cupColor, cupColorPage, (ot)),                    \
		        MM_CUP_SELECT_TRACK_COLOR(cupColor, cupColorPage, "cup-color-1"),                \
		        MM_CUP_SELECT_TRACK_COLOR(cupColor, cupColorPage, "cup-color-2"),                \
		        MM_CUP_SELECT_TRACK_COLOR(cupColor, cupColorPage, "cup-color-3"),                \
		        MM_CUP_SELECT_TRACK_TRANSPARENCY(cupColor, cupColorPage), FP(0.5)});              \
	} while (0)

extern void mm_mainRaceTrackRequestLoad(s32 levelID) asm("MainRaceTrack_RequestLoad");
// NOTE(aalhendi): Distinct C identities at the same retail addresses preserve
// the repeated address materializations in MM_Characters_MenuProc.
extern u8 mm_characterSelectFallback1Repeat[CHARACTER_SELECT_DIRECTION_COUNT] asm("mm_characterSelectFallback1");
extern u8 mm_characterSelectFallback2Repeat[CHARACTER_SELECT_DIRECTION_COUNT] asm("mm_characterSelectFallback2");
extern u32 *mm_videoRingBuffer asm("mm_videoOutBuffers+8");
extern u16 mm_trackPreviewY asm("mm_trackTransitions+18");
extern s16 mm_battleRowHighlightedUpdate asm("battleSetupRowHighlighted");
// NOTE(aalhendi): These retail call sites prepare full-width scalar arguments.
// The callee consumes their low 16 bits; this alias prevents caller-side
// truncation without changing DecalFont_DrawLine's canonical declaration.
extern void mm_drawLineWideFlags(char *text, s32 posX, s32 posY, s32 fontType,
                                 s32 flags) asm("DecalFont_DrawLine");
extern void mm_decalHudDrawPolyGT4(struct Icon *icon, s32 posX, s32 posY,
                                  struct PrimMem *primMem, u32 *ot,
                                  Color color0, Color color1, Color color2, Color color3,
                                  s32 transparency, s32 scale) asm("DecalHUD_DrawPolyGT4");
extern void mm_decalHudArrow2D(struct Icon *icon, s32 posX, s32 posY,
                              struct PrimMem *primMem, u32 *ot,
                              Color color0, Color color1, Color color2, Color color3,
                              s32 transparency, s32 scale, u16 rotation) asm("DecalHUD_Arrow2D");

#endif
