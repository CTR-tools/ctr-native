#ifndef CTR_CONTENT_MENU_C
#define CTR_CONTENT_MENU_C

#include <custom-content/content_limits.h>
#include <platform/text/native_text_edit.h>
#include <text/content_text.h>
#include "MM_FullScreenMenu.c"

static inline int ContentMenu_BeginTextEdit(const char *value, size_t capacity)
{
	int editing = NativeTextEdit_BeginForGame(value != NULL ? value : "", capacity);
	if (editing) { NativeTextEdit_LimitCharacters(CONTENT_METADATA_TEXT_CHARACTERS); }
	return editing;
}

// Closing the editor clears its buffer. Only accepted text reaches the caller.
static inline bool ContentMenu_PollTextEdit(bool *editing, char *value, size_t capacity)
{
	const enum NativeTextEditResult result = NativeTextEdit_Result();
	if (result == NATIVE_TEXT_EDIT_ACTIVE) { return false; }
	if (result == NATIVE_TEXT_EDIT_ACCEPTED) { snprintf(value, capacity, "%s", NativeTextEdit_Value()); }
	NativeTextEdit_Close();
	*editing = false;
	return result == NATIVE_TEXT_EDIT_ACCEPTED;
}

static inline void ContentMenu_DrawMetadata(const char *label, const char *value, int x, int width, int y, u32 *ot)
{
	char text[512], safe[512];
	snprintf(text, sizeof(text), "%.*s: %.*s", (int)sizeof(text) / 2 - 2, label,
	         (int)sizeof(text) / 2 - 1, value != NULL && value[0] != '\0' ? value : LANG_GetString(LNG_EXPANDED_TRACKS_UNKNOWN));
	ContentText_Fit(safe, sizeof(safe), text, width, FONT_SMALL);
	DecalFont_DrawLineOT(safe, x, y, FONT_SMALL, WHITE, ot);
}

enum { CONTENT_MENU_NOTICE_BYTES = 320, CONTENT_MENU_NOTICE_WIDTH = 390 };

// One line at the bottom of the screen, which scrolls when it is too long.
static inline void ContentMenu_DrawNotice(const char *notice, u32 *ot)
{
	char text[CONTENT_MENU_NOTICE_BYTES];
	snprintf(text, sizeof(text), "%s", notice);
	ContentText_Scroll(text, CONTENT_MENU_NOTICE_WIDTH, FONT_SMALL, (u32)sdata->gGT->timer);
	FullScreenMenu_DrawPrompt(text, ot);
}

static inline void ContentMenu_DrawValue(const char *value, int y, u32 *ot)
{
	char safe[256];
	ContentText_Fit(safe, sizeof(safe), value, FULLSCREEN_MENU_CONTENT_W / 2, FONT_SMALL);
	FullScreenMenu_DrawValueText(safe, y, ot);
}

// A value the player can type over: `editing` is the text typed so far, or NULL.
static inline void ContentMenu_DrawTextValue(const char *value, const char *editing, int y, u32 *ot)
{
	if (editing == NULL)
	{
		ContentMenu_DrawValue(value, y, ot);
		return;
	}
	char safe[256];
	ContentText_Copy(safe, sizeof(safe), editing);
	FullScreenMenu_DrawEditableValue(safe, FULLSCREEN_MENU_CONTENT_W / 2, y, ot);
}

#endif
