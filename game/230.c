#ifndef MM_GAME_TRACKER_PAGE_VALUE
#define MM_GAME_TRACKER_PAGE_VALUE                        0U
#define MM_GAME_TRACKER_PAGE_UPPER_ASM                    ""
#define MM_GAME_TRACKER_PAGE_OFFSET                       0
#define MM_GAME_TRACKER_PAGE_OFFSET_ASM                   ""
#define MM_OVERLAY_PAGE_VALUE                             0U
#define MM_OVERLAY_PAGE_UPPER_ASM                         ""
#define MM_REQUEST_LEVEL                                  MainRaceTrack_RequestLoad
#define MM_TITLE_INTRO_FRAME_ASM_NAME                     ""
#define MM_TITLE_INTRO_FRAME_PAGE_OFFSET                  0
#define MM_ARCADE_TRACKS_ASM_NAME                         ""
#define MM_ARCADE_TRACKS_PAGE_OFFSET                      0
#define MM_COLOR_POINTERS_ASM_NAME                        ""
#define MM_FRAME_COUNTER_ASM_NAME                         ""
#define MM_FRAME_COUNTER_PAGE_OFFSET                      0
#define MM_CHARACTER_METADATA_PAGE_VALUE                  0U
#define MM_CHARACTER_METADATA_PAGE_OFFSET                 0
#define MM_CHARACTER_SELECT_DESIRED_IDS_ASM_NAME          ""
#define MM_ACTIVE_CHARACTER_SELECT_WINDOW_POS_ASM_NAME    ""
#define MM_CHARACTER_SELECT_TRANSITION_META_ASM_NAME      ""
#define MM_CHARACTER_SELECT_TRANSITION_POINTER_PAGE_VALUE 0U
#define MM_CHARACTER_SELECT_CURRENT_IDS_ASM_NAME          ""
#define MM_CHARACTER_SELECT_DRIVER_POS_ASM_NAME           ""
#define MM_CHARACTER_SELECT_DRIVER_POS_PAGE_OFFSET        0
#define MM_CHARACTER_SELECT_DRIVER_ROT_ASM_NAME           ""
#define MM_CHARACTER_SELECT_DRIVER_ROT_PAGE_OFFSET        0
#define MM_CHARACTER_SELECT_MOVE_DIR_ASM_NAME             ""
#define MM_CHARACTER_SELECT_ANGLE_ASM_NAME                ""
#define MM_CUP_DIFFICULTY_STRING_INDEX_ASM_NAME           ""
#define MM_LANGUAGE_STRINGS_PAGE_OFFSET                   0
#define MM_CHARACTER_SELECT_FALLBACK_1_REPEAT             (mm_characterSelectFallback1)
#define MM_CHARACTER_SELECT_FALLBACK_2_REPEAT             (mm_characterSelectFallback2)
#define MM_VIDEO_STR_SRC_RECT_ASM_NAME                    ""
#define MM_VIDEO_STR_SRC_RECT_PAGE_OFFSET                 0
#define MM_VIDEO_ST_CD_INTERRUPT                          (0U)
#define MM_VIDEO_ST_CD_INTERRUPT_ASM_NAME                 ""
#define MM_VIDEO_ST_CD_INTERRUPT_PAGE_OFFSET              0
#define MM_VIDEO_LOOP_START_BACKLOC                       (V230.loopStartBackloc)
#define MM_VIDEO_LOOP_START_BACKLOC_ASM_NAME              ""
#define MM_VIDEO_LOOP_START_BACKLOC_PAGE_OFFSET           0
#define MM_VIDEO_LOOP_END_BACKLOC                         (V230.loopEndBackloc)
#define MM_VIDEO_LOOP_WRAP_PENDING                        (V230.loopWrapPending)
#define MM_VIDEO_LOOP_WRAP_PENDING_ASM_NAME               ""
#define MM_VIDEO_LOOP_WRAP_PENDING_PAGE_OFFSET            0
#define MM_VIDEO_CD_RETRY_STATE                           (V230.cdRetryState)
#define MM_VIDEO_FINAL_SLICE_INDEX                        (V230.finalSliceIndex)
#define MM_VIDEO_SLICE_INDEX                              (V230.sliceIndex)
#define MM_VIDEO_DCT_MODE                                 (V230.dctMode)
#define MM_VIDEO_DRAW_NEXT_FRAME                          (V230.drawNextFrame)
#define MM_VIDEO_END_OF_STREAM                            (V230.endOfStream)
#define MM_VIDEO_DECODE_STATE                             (V230.decodeState)
#define MM_VIDEO_DECODE_STATE_ASM_NAME                    ""
#define MM_VIDEO_DECODE_STATE_PAGE_OFFSET                 0
#define MM_VIDEO_VLC_BUFFER_INDEX                         (V230.vlcBufferIndex)
#define MM_VIDEO_VLC_BUFFER_INDEX_ASM_NAME                ""
#define MM_VIDEO_VLC_BUFFER_INDEX_PAGE_OFFSET             0
#define MM_VIDEO_DCT_OUT_BUFFER_INDEX                     (V230.dctOutBufferIndex)
#define MM_VIDEO_CD_KICK_STATE                            (V230.cdKickState)
#define MM_VIDEO_STALLED_BACKLOC_FRAME_COUNT              (V230.stalledBacklocFrames)
#define MM_VIDEO_STALL_RECOVERY_FRAME_COUNT               (V230.stallRecoveryFrames)
#define MM_VIDEO_STREAM_FRAME_COUNT                       (V230.streamFrameCount)
#define MM_VIDEO_SECTOR_FRAME_COUNT                       (V230.sectorFrameCount)
#define MM_VIDEO_SECTOR_FRAME_COUNT_ASM_NAME              ""
#define MM_VIDEO_SECTOR_FRAME_COUNT_PAGE_OFFSET           0
#define MM_VIDEO_LAST_SECTOR_FRAME_COUNT                  (V230.lastSectorFrameCount)
#define MM_VIDEO_LAST_BACKLOC                             (V230.lastBackloc)
#define MM_VIDEO_UNUSED_0X38                              (V230.unused_0x38)
#define MM_VIDEO_FLAGS                                    (V230.flags)
#define MM_VIDEO_RING_SECTOR_COUNT                        (V230.ringSectorCount)
#define MM_VIDEO_DCT_OUTPUT_DONE                          (V230.dctOutputDone)
#define MM_VIDEO_VLC_BUFFER_SIZE                          (V230.vlcBufferSize)
#define MM_VIDEO_IN_BUFFERS                               (V230.in_Buf)
#define MM_VIDEO_IN_BUFFERS_ASM_NAME                      ""
#define MM_VIDEO_IN_BUFFERS_PAGE_OFFSET                   0
#define MM_VIDEO_DCT_OUT_SLICE_SIZE                       (V230.dctOutSliceSize)
#define MM_VIDEO_OUT_BUFFERS                              (V230.out_Buf)
#define MM_VIDEO_RING_BUFFER                              (V230.out_Buf[2])
#define MM_VIDEO_SLICE                                    (V230.slice)
#define MM_VIDEO_CD_LOCATION_1                            (V230.cdLocation1)
#define MM_VIDEO_CD_LOCATION_2                            (V230.cdLocation2)
#define MM_VIDEO_CD_LOCATION_3                            (V230.cdLocation3)
#define MM_VIDEO_CD_LOCATION_3_ASM_NAME                   ""
#define MM_VIDEO_CD_LOCATION_3_PAGE_OFFSET                0
#define MM_VIDEO_CD_LOCATION_PTR                          (V230.ptrCdLoc)
#define MM_VIDEO_ALLOC_MEM                                MEMPACK_AllocMem
#define MM_RECTMENU_DRAW_POLY_GT4                         RECTMENU_DrawPolyGT4
#define MM_CUP_SELECT_DRAW_TRACK(icon, posX, posY, primMem, ot, color) \
	RECTMENU_DrawPolyGT4((icon), (posX), (posY), (primMem), (ot), (color), (color), (color), (color), 0, FP(0.5))
#define MM_TRACK_LAP_BOX_OPEN_PAGE_OFFSET                0
#define MM_TRACK_LAP_BOX_OPEN_PAGE_OFFSET_ASM            ""
#define MM_TRACK_TRANSITION_STATE_PAGE_OFFSET            0
#define MM_TRACK_TRANSITION_FRAME_ASM_NAME               ""
#define MM_TRACK_TRANSITION_FRAME_PAGE_OFFSET            0
#define MM_TRACK_CURRENT_TRACK_ASM_NAME                  ""
#define MM_BATTLE_TRACKS_PAGE_OFFSET                     0
#define MM_TRACK_CHANGE_FRAMES_ASM_NAME                  ""
#define MM_TRACK_CHANGE_FRAMES_PAGE_OFFSET               0
#define MM_TRACK_CHANGE_DIRECTION_ASM_NAME               ""
#define MM_TRACK_TRANSITION_START_AFTER_EXIT_PAGE_OFFSET 0
#define MM_TRACK_TRANSITIONS_ASM_NAME                    ""
#define MM_TRACK_TRANSITIONS_PAGE_OFFSET                 0
#define MM_TRACK_TRANSITIONS_PAGE_OFFSET_ASM             ""
#define MM_TRACK_PREVIEW_Y                               (mm_trackTransitions[1].currY)
#define MM_TIME_TRIAL_STAR_FLAGS_ASM_NAME                ""
#define MM_TRACK_DRAW_MAP_OFFSET_ASM_NAME                ""
#define MM_CUP_TRANSITIONS_ASM_NAME                      ""
#define MM_CUP_STAR_COLORS_ASM_NAME                      ""
#define MM_CUP_STAR_WIN_BITS_ASM_NAME                    ""
#define MM_BATTLE_WEAPON_ITEMS_ASM_NAME                  ""
#define MM_BATTLE_EXPAND_MENU_ASM_NAME                   ""
#define MM_BATTLE_ROW_HIGHLIGHTED_UPDATE                 (battleSetupRowHighlighted)
#define MM_BATTLE_ROW_HIGHLIGHTED_ASM_NAME               ""
#define MM_BATTLE_ROW_HIGHLIGHTED_PAGE_OFFSET            0
#define MM_BATTLE_WEAPON_HIGHLIGHTED_PAGE_OFFSET         0
#define MM_HIGHSCORE_TRANSITION_STATE_ASM_NAME           ""
#define MM_HIGHSCORE_TRANSITION_ROW_FRAME_ASM_NAME       ""
#define MM_HIGHSCORE_TRANSITION_ROW_FRAME_PAGE_OFFSET    0
#define MM_HIGHSCORE_ICON_COLOR_ASM_NAME                 ""
#define MM_HIGHSCORE_TRANSITIONS_ASM_NAME                ""
#define MM_HIGHSCORE_GHOST_STAR_COLORS_ASM_NAME          ""
#define MM_HIGHSCORE_GHOST_STAR_FLAGS_ASM_NAME           ""
#define MM_ALLOC_HIGH_MEM                                MEMPACK_AllocHighMem
#define MM_LEVEL_METADATA_ASM_NAME                       ""
#define MM_LEVEL_METADATA_PAGE_VALUE                     0U
#define MM_LEVEL_METADATA_PAGE_UPPER_ASM                 ""
#define MM_LEVEL_METADATA_PAGE_OFFSET_ASM                ""
#define MM_ARCADE_CUPS_ASM_NAME                          ""
#define MM_MENU_ROW_HIGHLIGHT_NORMAL_PAGE_OFFSET         0
#define MM_DECALHUD_DRAW_POLY_GT4(icon, x, y, primMem, ot, c0, c1, c2, c3, transparency, scale)                                                         \
	DecalHUD_DrawPolyGT4((icon), (x), (y), (primMem), (ot), ColorCode_Load(&(c0)), ColorCode_Load(&(c1)), ColorCode_Load(&(c2)), ColorCode_Load(&(c3)), \
	                     (transparency), (scale))
#define MM_DECALHUD_ARROW_2D(icon, posX, posY, primMem, ot, color0, color1, color2, color3, transparency, scale, rotation)                     \
	DecalHUD_Arrow2D((icon), (posX), (posY), (primMem), (ot), ColorCode_Load(&(color0)), ColorCode_Load(&(color1)), ColorCode_Load(&(color2)), \
	                 ColorCode_Load(&(color3)), (transparency), (scale), (rotation))

#define MM_DRAW_CLEAR_BOX               CTR_Box_DrawClearBox
#define MM_DRAW_SOLID_BOX_WITH_PRIM_MEM CTR_Box_DrawSolidBox
#define MM_DRAW_LINE_WIDE_FLAGS         DecalFont_DrawLine
#endif

#include "230/MM_Battle.c"
#include "230/MM_MenuFlow.c"
#include "230/MM_Title.c"
#include "230/MM_CheatCodes.c"
#include "230/MM_Characters.c"
#include "230/MM_TrackSelect.c"
#include "230/MM_CupSelect.c"
#include "230/MM_HighScore.c"
#include "230/MM_Scrapbook.c"
#include "230/MM_Video.c"
