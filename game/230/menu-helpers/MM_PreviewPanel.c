#ifndef CTR_MM_PREVIEW_PANEL_C
#define CTR_MM_PREVIEW_PANEL_C

#include "MM_FullScreenMenu.c"

// The list sits centred above a preview window at the bottom of the screen.
// Character model pages and the track preview page share this layout.
enum
{
	PREVIEW_PANEL_WIDTH = 0xf6,
	PREVIEW_PANEL_HEIGHT = 0x68,
	PREVIEW_PANEL_BOTTOM_GAP = 8,
	PREVIEW_PANEL_LIST_CENTER_Y = (SCREEN_HEIGHT - PREVIEW_PANEL_HEIGHT - PREVIEW_PANEL_BOTTOM_GAP) / 2,
};

static inline RECT PreviewPanel_Window(void)
{
	return (RECT){(SCREEN_WIDTH - PREVIEW_PANEL_WIDTH) / 2, SCREEN_HEIGHT - PREVIEW_PANEL_HEIGHT - PREVIEW_PANEL_BOTTOM_GAP,
	              PREVIEW_PANEL_WIDTH, PREVIEW_PANEL_HEIGHT};
}

static inline void PreviewPanel_DrawList(const char *title, const struct FullScreenMenu_Scroll *scroll, int numRows, int selected,
    FullScreenMenu_DrawRow drawRow, const void *context, struct GameTracker *gGT, uint32_t *ot)
{
	FullScreenMenu_SetCenterY(PREVIEW_PANEL_LIST_CENTER_Y);
	FullScreenMenu_DrawScreen(title, 0, scroll, numRows, selected, drawRow, context, gGT, ot);
	FullScreenMenu_SetCenterY(FULLSCREEN_MENU_CENTER_Y);
}

#endif
