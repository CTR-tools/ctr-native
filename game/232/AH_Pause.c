#include <common.h>
#include <game/adventure-rules/AdventureBosses.h>
#include <game/adventure-rules/AdventureSession.h>
#include <text/content_text.h>
#include <widescreen.h>
#include "AH_UI.h"

enum AHPauseIconGroupID
{
	AH_PAUSE_ICON_GROUP_HUD = 4,
	AH_PAUSE_ICON_GROUP_MISC = 5,
};

enum AHPauseHudIconID
{
	AH_PAUSE_HUD_ICON_BOSS_STAR = 0x37,
	AH_PAUSE_HUD_ICON_PAGE_ARROW = 0x38,
};

enum AHPauseLayout
{
	AH_PAUSE_UI_COORD_SCALE = 0x100,

	AH_PAUSE_TITLE_CENTER_X = 0x100,
	AH_PAUSE_TITLE_Y = 0xf,
	AH_PAUSE_TITLE_FRAME_PAD_W = 0x14,
	AH_PAUSE_TITLE_FRAME_MIN_TEXT_W = 0x20b,
	AH_PAUSE_TITLE_FRAME_W = 0x21e,

	AH_PAUSE_ARROW_Y = 0x16,
	AH_PAUSE_ARROW_LEFT_X_OFFSET = 0xec,
	AH_PAUSE_ARROW_RIGHT_X_OFFSET = 0x112,
	AH_PAUSE_ARROW_SCALE = 0x1000,
	AH_PAUSE_ARROW_LEFT_ROT_Y = 0x800,

	AH_PAUSE_HUB_TEXT_X = 0x50,
	AH_PAUSE_HUB_ICON_X = 0x15e,
	AH_PAUSE_HUB_FIRST_TEXT_X = 0x6e,
	AH_PAUSE_HUB_FIRST_ICON_X = 0x16d,
	AH_PAUSE_HUB_FIRST_ROW_BASE = 4,
	AH_PAUSE_LEVEL_SCAN_COUNT = 0x41,
	AH_PAUSE_ROW_STEP_Y = 0x10,
	AH_PAUSE_ROW_TEXT_Y = 0x26,
	AH_PAUSE_ROW_ICON_Y = 0x2f,
	AH_PAUSE_ROW_ICON_STEP_X = 0x1e,

	AH_PAUSE_BOSS_STAR_X_OFFSET = 0x18,
	AH_PAUSE_BOSS_STAR_Y_OFFSET = 0x2a,

	AH_PAUSE_GEM_PAGE_CENTER_INDEX = 2,
	AH_PAUSE_GEM_PAGE_ICON_SPACING_X = 60,
	AH_PAUSE_GEM_PAGE_Y_BASE = 0x6a,
	AH_PAUSE_GEM_PAGE_Y_ALT_SHIFT = 4,

	AH_PAUSE_TOKEN_TOTAL_CENTER_INDEX = 2,
	AH_PAUSE_TOKEN_TOTAL_X_BASE = 0xf0,
	AH_PAUSE_TOKEN_TOTAL_SPACING_X = 60,
	AH_PAUSE_TOKEN_TOTAL_ROW_Y_STEP = 0x28,
	AH_PAUSE_TOKEN_TOTAL_ICON_Y = 0x41,
	AH_PAUSE_TOKEN_TOTAL_NUMBER_X = 0x36,
	AH_PAUSE_TOKEN_TOTAL_NUMBER_Y = 0x3a,
	AH_PAUSE_TOKEN_TOTAL_X_GLYPH_X = 0x24,
	AH_PAUSE_TOKEN_TOTAL_X_GLYPH_Y = 0x3e,

	AH_PAUSE_RELIC_TOTAL_CENTER_INDEX = 1,
	AH_PAUSE_RELIC_TOTAL_X_BASE = 0xf6,
	AH_PAUSE_RELIC_TOTAL_SPACING_X = 90,
	AH_PAUSE_RELIC_TOTAL_Y = 0x49,
	AH_PAUSE_RELIC_TOTAL_NUMBER_X = 0x19,
	AH_PAUSE_RELIC_TOTAL_X_GLYPH_X = 10,
	AH_PAUSE_RELIC_TOTAL_X_GLYPH_Y = 0x4e,

	AH_PAUSE_TOTAL_TEXT_Y = 0x6e,

	AH_PAUSE_OUTER_RECT_CENTER_X = 0x10a,
	AH_PAUSE_OUTER_RECT_Y = 0x20,
	AH_PAUSE_OUTER_RECT_H = 2,
	AH_PAUSE_INNER_RECT_CENTER_X = 0x100,
	AH_PAUSE_INNER_RECT_Y = 10,
	AH_PAUSE_INNER_RECT_H = 0x82,
	AH_PAUSE_INNER_RECT_COLOR = WHITE,
	AH_PAUSE_INNER_RECT_OT_OFFSET = 3,

	AH_PAUSE_LOCKED_ALPHA = 0x1000,
	AH_PAUSE_TOKEN_TOTAL_SCALE = 0x1000,
	AH_PAUSE_NON_HUB_SCALE_SHIFT = 2,

	AH_PAUSE_MODEL_ROT_X_WEIGHT = 0x10,
	AH_PAUSE_MODEL_ROT_Y_WEIGHT = 0x20,
	AH_PAUSE_MODEL_ROT_FRAME_WEIGHT = 0x40,
	AH_PAUSE_MODEL_ROT_MASK = 0xfff,

	AH_PAUSE_INSTANCE_DEPTH = 0x100,
	AH_PAUSE_PAGE_FLIP_FRAMES = 8,
	AH_PAUSE_PAGE_FLIP_SECOND_HALF = 5,
	AH_PAUSE_PAGE_FLIP_X_STEP = 0x80,
};

enum AHPauseColorSlot
{
	AH_PAUSE_ARROW_COLOR_PRIMARY = ORANGE,
	AH_PAUSE_ARROW_COLOR_SECONDARY = RED,
	AH_PAUSE_BOSS_STAR_LOCKED_COLOR = BLACK,
	AH_PAUSE_BOSS_STAR_UNLOCKED_COLOR = PERIWINKLE,
};

enum AHPauseInstanceFlags
{
	AH_PAUSE_INSTANCE_DYNAMIC_FLAGS = HIDE_MODEL | DRAW_TRANSPARENT | USE_SPECULAR_LIGHT | DRAW_BILLBOARD,
};

enum AHPauseMemberFlags
{
	AH_PAUSE_MEMBER_UNLOCKED = 1,
};

enum AHPauseHubScale
{
	// The hub icon table sizes gems for the cup display and the other models for a row,
	// where a trophy or a token has this scale.
	AH_PAUSE_ROW_ICON_SCALE = 0x500,
	AH_PAUSE_SHOWCASE_ICON_SCALE = 0xaf0,
	AH_PAUSE_SECRET_ICON_SCALE = 0x300,
};

static struct AHPauseInstance s_secretIcon = {.modelID = PU_RANDOM_CRATE, .scale = AH_PAUSE_SECRET_ICON_SCALE};

static struct AHPauseInstance *AH_Pause_Icon(int index)
{
	return index == AH_PAUSE_ICON_SECRET ? &s_secretIcon : &AH_PAUSE_ICONS[index];
}

// A custom adventure shows gems in rows; retail only in the cup display.
static s16 AH_Pause_HubIconScale(const struct AHPauseMember *member)
{
	const s32 scale = AH_Pause_Icon(member->iconIndex)->scale;
	const b32 gem = member->iconIndex < AH_PAUSE_ICON_FIRST_GEM + AH_PAUSE_GEM_ICON_COUNT;
	return (s16)(gem && AdventureSession_IsCustom() ? scale * AH_PAUSE_ROW_ICON_SCALE / AH_PAUSE_SHOWCASE_ICON_SCALE : scale);
}

// Any portal of the cups' room can hold a track or a cup in a custom adventure, so the room has a
// page of its own. Retail shows its cups in Gem Stone Valley's.
static struct AHPausePage s_cupRoomPage = {.hubID = -1, .titleLng = LNG_GEM_CUPS_HINT_TITLE, .type = AH_PAUSE_PAGE_CUP_ROOM};

static int AH_Pause_PageCount(void)
{
	return AdventureSession_IsCustom() ? AH_PAUSE_MENU_PAGE_COUNT + 1 : AH_PAUSE_MENU_PAGE_COUNT;
}

static struct AHPausePage *AH_Pause_Page(s32 pageID)
{
	return pageID < AH_PAUSE_MENU_PAGE_COUNT ? &AH_PAUSE_PAGES[pageID] : &s_cupRoomPage;
}

void AH_Pause_Destroy(void)
{
	s16 i;
	struct Thread *t;
	u32 memberAddress;

	// global -> register
	struct PauseObject *ptrPauseObject = AH_PAUSE_OBJECT;

	// check register
	if (ptrPauseObject == 0)
	{
		return;
	}

	// NOTE(aalhendi): Both targets use 32-bit addresses. An integer cursor
	// preserves retail's reverse walk without forming a pointer before the array.
	memberAddress = (u32)&ptrPauseObject->members[AH_PAUSE_MEMBER_COUNT - 1];
	i = 0;
	do
	{
		struct Instance *icon = ((struct AHPauseMember *)memberAddress)->inst;
		if (icon != NULL)
		{
			INSTANCE_Death(icon);
		}
		memberAddress -= sizeof(struct AHPauseMember);
		i++;
	} while (i < AH_PAUSE_MEMBER_COUNT);

	// kill thread
	t = AH_PAUSE_OBJECT->t;
	AH_PAUSE_OBJECT = 0;
	t->flags |= THREAD_FLAG_DEAD;
}

// Where the icon of each event sits in a portal's row.
static const struct
{
	int kind;
	int slot;
} s_pauseRowEvents[] = {
	{ADV_EVENT_TROPHY_RACE, 0},
	{ADV_EVENT_RELIC_RACE, 1},
	{ADV_EVENT_CTR_CHALLENGE, 2},
	{ADV_EVENT_CRYSTAL_ARENA, 1},
	{ADV_EVENT_GEM_CUP, 1},
};

static s16 AH_Pause_RewardIcon(int rewardKind)
{
	switch (rewardKind)
	{
	case ADV_REWARD_KIND_TROPHY: return AH_PAUSE_ICON_TROPHY;
	case ADV_REWARD_KIND_RELIC_SAPPHIRE: return AH_PAUSE_ICON_SAPPHIRE_RELIC;
	case ADV_REWARD_KIND_RELIC_GOLD: return AH_PAUSE_ICON_GOLD_RELIC;
	case ADV_REWARD_KIND_RELIC_PLATINUM: return AH_PAUSE_ICON_PLATINUM_RELIC;
	case ADV_REWARD_KIND_KEY: return AH_PAUSE_ICON_BOSS_KEY;
	default: break;
	}
	if (AdventureRules_GemColor(rewardKind) >= 0)
	{
		return AH_PAUSE_ICON_FIRST_GEM + AdventureRules_GemColor(rewardKind);
	}
	if (AdventureRules_TokenColor(rewardKind) >= 0)
	{
		return AH_PAUSE_ICON_FIRST_TOKEN + AdventureRules_TokenColor(rewardKind);
	}
	return AH_PAUSE_ICON_NONE;
}

static void AH_Pause_MoveIcon(struct AHPauseMember *member, s32 x, s32 y)
{
	Vec3 *translation = (Vec3 *)member->inst->matrix.t;
	translation->x = SelectProfile_UI_ConvertX(x, AH_PAUSE_UI_COORD_SCALE);
	translation->y = SelectProfile_UI_ConvertY(y, AH_PAUSE_UI_COORD_SCALE);
}

// Shows the crate that stands for secret rewards; the next member when it does.
static struct AHPauseMember *AH_Pause_PlaceSecret(struct AHPauseMember *member, s32 x, s32 y)
{
	if (member->inst == NULL || GAME_TRACKER->modelPtr[PU_RANDOM_CRATE] == NULL)
	{
		return member;
	}
	member->iconIndex = AH_PAUSE_ICON_SECRET;
	// In full color, unlike a reward still to earn.
	member->unlockFlags |= AH_PAUSE_MEMBER_UNLOCKED;
	AH_Pause_MoveIcon(member, x, y);
	return member + 1;
}

// Shows the reward at a position of an event, unlocked once that position is collected; the next member when it shows one.
static struct AHPauseMember *AH_Pause_PlaceIcon(struct AHPauseMember *member, int event, int position, s32 x, s32 y)
{
	if (event < 0 || member->inst == NULL)
	{
		return member;
	}
	const struct AdventureEvent *rewards = &AdventureSession_Rules()->events[event];
	member->iconIndex = AH_Pause_RewardIcon(rewards->positions[position]);
	if (member->iconIndex == AH_PAUSE_ICON_NONE)
	{
		return member;
	}
	if (AdventureProgress_IsGranted(AdventureSession_Progress(), event, position))
	{
		member->unlockFlags |= AH_PAUSE_MEMBER_UNLOCKED;
	}
	AH_Pause_MoveIcon(member, x, y);
	return member + 1;
}

static s32 AH_Pause_ColumnX(s32 iconX, int column)
{
	return iconX + Widescreen_ScaleWidth(column * AH_PAUSE_ROW_ICON_STEP_X);
}

// Arenas have a place and a color of their own, which would give a hidden one away.
static b32 AH_Pause_ShowsArena(int pad)
{
	return !AdventureSession_PadHidden(pad) && AdventureSession_PadEvent(ADV_EVENT_CRYSTAL_ARENA, pad) >= 0;
}

// A portal's row: the track it plays and the rewards of the events it hosts. A retail row has one column per event, its
// relic race showing the best relic owned; a custom one lines up every reward, with
// a crate at the end for those still secret.
static struct AHPauseMember *AH_Pause_DrawRow(struct AHPauseMember *member, int pad, s32 baseX, s32 iconX, s32 textX, s32 rowY, int textColor)
{
	const b32 custom = AdventureSession_IsCustom();
	int filled = 0;
	b32 secret = false;

	for (size_t i = 0; i < sizeof(s_pauseRowEvents) / sizeof(s_pauseRowEvents[0]); i++)
	{
		const int kind = s_pauseRowEvents[i].kind;
		const int event = AdventureSession_PadEvent(kind, pad);
		if (event < 0)
		{
			continue;
		}
		const int best = !custom && kind == ADV_EVENT_RELIC_RACE ? AdventureSession_RelicBest(pad) : 0;
		const int first = best > 0 ? best : 0;
		for (int shown = 0; shown < AdventureSession_ShownPositions(event); shown++)
		{
			if (AdventureSession_RewardHidden(event, first + shown))
			{
				secret = true;
				continue;
			}
			const int column = custom ? filled : s_pauseRowEvents[i].slot;
			struct AHPauseMember *next = AH_Pause_PlaceIcon(member, event, first + shown, AH_Pause_ColumnX(baseX + iconX, column), rowY + AH_PAUSE_ROW_ICON_Y);
			filled += next != member;
			member = next;
		}
	}
	if (secret)
	{
		member = AH_Pause_PlaceSecret(member, AH_Pause_ColumnX(baseX + iconX, filled), rowY + AH_PAUSE_ROW_ICON_Y);
	}
	DecalFont_DrawLine(AH_WarpPad_Title(pad), baseX + textX, rowY + AH_PAUSE_ROW_TEXT_Y, FONT_BIG, textColor);
	return member;
}

void AH_Pause_Draw(s32 pageID, s32 inputPosX)
{
	// NOTE(aalhendi): Keep the title/arrow working coordinate separate from the
	// saved short used by the sliding page and its reward instances.
	register s32 posX CTR_PSX_REGISTER("$18") = inputPosX;
	s16 i;
	struct AHPauseMember *member;
	s16 savedPosX = posX;
	struct AHPausePage *page = AH_Pause_Page((s16)pageID);
	s16 lngIndex = page->titleLng;

	s32 titleX = posX + AH_PAUSE_TITLE_CENTER_X;
	if (page->titleLng < 0)
		lngIndex = AH_LEVEL_METADATA[page->hubID].name_LNG;
	DecalFont_DrawLine(GAME_LANGUAGE_STRINGS[lngIndex], titleX, AH_PAUSE_TITLE_Y, FONT_BIG, JUSTIFY_CENTER | ORANGE);
	{
		s32 colorIndex = AH_PAUSE_ARROW_COLOR_PRIMARY;
		s16 titleWidth;
		s32 titleHalfWidth;
		if ((AH_FRAME_COUNTER & 4) == 0)
			colorIndex = AH_PAUSE_ARROW_COLOR_SECONDARY;
		titleWidth = DecalFont_GetLineWidth(GAME_LANGUAGE_STRINGS[lngIndex], FONT_BIG);
		titleHalfWidth = titleWidth / 2;
		posX = (s16)posX;
		AH_DECALHUD_ARROW_2D((ICONGROUP_GETICONS(GAME_TRACKER->iconGroup[AH_PAUSE_ICON_GROUP_HUD]))[AH_PAUSE_HUD_ICON_PAGE_ARROW],
		                     posX - titleHalfWidth + AH_PAUSE_ARROW_LEFT_X_OFFSET, AH_PAUSE_ARROW_Y, &GAME_TRACKER->backBuffer->primMem,
		                     GAME_TRACKER->pushBuffer_UI.ptrOT, ((Color *)AH_COLOR_POINTERS[colorIndex])[0], ((Color *)AH_COLOR_POINTERS[colorIndex])[1],
		                     ((Color *)AH_COLOR_POINTERS[colorIndex])[2], ((Color *)AH_COLOR_POINTERS[colorIndex])[3], 0, AH_PAUSE_ARROW_SCALE,
		                     AH_PAUSE_ARROW_LEFT_ROT_Y);
		AH_DECALHUD_ARROW_2D((ICONGROUP_GETICONS(GAME_TRACKER->iconGroup[AH_PAUSE_ICON_GROUP_HUD]))[AH_PAUSE_HUD_ICON_PAGE_ARROW],
		                     titleHalfWidth + posX + AH_PAUSE_ARROW_RIGHT_X_OFFSET, AH_PAUSE_ARROW_Y, &GAME_TRACKER->backBuffer->primMem,
		                     GAME_TRACKER->pushBuffer_UI.ptrOT, ((Color *)AH_COLOR_POINTERS[colorIndex])[0], ((Color *)AH_COLOR_POINTERS[colorIndex])[1],
		                     ((Color *)AH_COLOR_POINTERS[colorIndex])[2], ((Color *)AH_COLOR_POINTERS[colorIndex])[3], 0, AH_PAUSE_ARROW_SCALE, 0);
	}
	member = AH_PAUSE_OBJECT->members;
	for (i = 0; i < AH_PAUSE_MEMBER_COUNT; i++, member++)
	{
		member->iconIndex = AH_PAUSE_ICON_NONE;
		member->unlockFlags &= ~AH_PAUSE_MEMBER_UNLOCKED;
	}
	member = AH_PAUSE_OBJECT->members;
	switch (page->type)
	{
	case AH_PAUSE_PAGE_HUB:
	{
		const s16 hubID = page->hubID - GEM_STONE_VALLEY;
		const s16 iconX = hubID == 0 ? AH_PAUSE_HUB_FIRST_ICON_X : AH_PAUSE_HUB_ICON_X;
		const s16 textX = hubID == 0 ? AH_PAUSE_HUB_FIRST_TEXT_X : AH_PAUSE_HUB_TEXT_X;
		s16 rowY = hubID == 0 ? AH_PAUSE_HUB_FIRST_ROW_BASE : 0;
		s16 trackID;
		for (trackID = 0; trackID < AH_PAUSE_LEVEL_SCAN_COUNT; trackID++)
		{
			if (AH_LEVEL_METADATA[trackID].hubID == hubID && !AH_Pause_ShowsArena(trackID))
			{
				member = AH_Pause_DrawRow(member, trackID, savedPosX, iconX, textX, rowY, 0);
				rowY += AH_PAUSE_ROW_STEP_Y;
			}
		}
		char boss[ADVENTURE_BOSS_NAME_BYTES];
		ContentText_Fit(boss, sizeof(boss), AdventureBosses_Name(&AdventureSession_Rules()->bosses[hubID]), iconX - textX, FONT_BIG);
		DecalFont_DrawLine(boss, savedPosX + textX, rowY + AH_PAUSE_ROW_TEXT_Y, FONT_BIG, WHITE);
		if (hubID != 0)
		{
			const int event = AdventureSession_BossEvent(page->hubID);
			const s32 x = AH_Pause_ColumnX(savedPosX + iconX, 1);
			member = AdventureSession_RewardHidden(event, 0) ? AH_Pause_PlaceSecret(member, x, rowY + AH_PAUSE_ROW_ICON_Y)
			                                                : AH_Pause_PlaceIcon(member, event, 0, x, rowY + AH_PAUSE_ROW_ICON_Y);
		}
		else
		{
			s16 colorIndex = AH_PAUSE_BOSS_STAR_LOCKED_COLOR;
			if (AdventureSession_Won(AdventureSession_BossEvent(page->hubID)))
				colorIndex = AH_PAUSE_BOSS_STAR_UNLOCKED_COLOR;
			AH_DECALHUD_DRAW_POLY_GT4((ICONGROUP_GETICONS(GAME_TRACKER->iconGroup[AH_PAUSE_ICON_GROUP_MISC]))[AH_PAUSE_HUD_ICON_BOSS_STAR],
			                          savedPosX + iconX + AH_PAUSE_BOSS_STAR_X_OFFSET, rowY + AH_PAUSE_BOSS_STAR_Y_OFFSET, &GAME_TRACKER->backBuffer->primMem,
			                          GAME_TRACKER->pushBuffer_UI.ptrOT, ((Color *)AH_COLOR_POINTERS[colorIndex])[0],
			                          ((Color *)AH_COLOR_POINTERS[colorIndex])[1], ((Color *)AH_COLOR_POINTERS[colorIndex])[2],
			                          ((Color *)AH_COLOR_POINTERS[colorIndex])[3], 0, AH_PAUSE_ARROW_SCALE);
		}
		for (trackID = 0; trackID < AH_PAUSE_LEVEL_SCAN_COUNT; trackID++)
		{
			if (AH_LEVEL_METADATA[trackID].hubID == hubID && AH_Pause_ShowsArena(trackID))
			{
				rowY += AH_PAUSE_ROW_STEP_Y;
				member = AH_Pause_DrawRow(member, trackID, savedPosX, iconX, textX, rowY, PERIWINKLE);
			}
		}
		if (hubID == 0 && !AdventureSession_IsCustom())
		{
			for (i = 0; i < AH_PAUSE_GEM_ICON_COUNT; i++)
			{
				member = AH_Pause_PlaceIcon(member, AdventureSession_PadEvent(ADV_EVENT_GEM_CUP, AdventureRules_CupLevel(i)), 0,
				                            savedPosX + AH_PAUSE_TITLE_CENTER_X + Widescreen_ScaleWidth((i - AH_PAUSE_GEM_PAGE_CENTER_INDEX) * AH_PAUSE_GEM_PAGE_ICON_SPACING_X),
				                            ((i & 1) << AH_PAUSE_GEM_PAGE_Y_ALT_SHIFT) | AH_PAUSE_GEM_PAGE_Y_BASE);
			}
		}
		break;
	}
	case AH_PAUSE_PAGE_CUP_ROOM:
		for (i = 0; i < ADV_REWARD_GEM_COUNT; i++)
		{
			const int pad = AdventureRules_CupLevel(i);
			const int textColor = AH_Pause_ShowsArena(pad) ? PERIWINKLE : 0;
			member = AH_Pause_DrawRow(member, pad, savedPosX, AH_PAUSE_HUB_ICON_X, AH_PAUSE_HUB_TEXT_X, (s16)(i * AH_PAUSE_ROW_STEP_Y), textColor);
		}
		break;
	case AH_PAUSE_PAGE_TOKEN_TOTALS:
	{
		const struct AdventureRewardTotals *totals = &AdventureSession_Progress()->totals;
		for (i = 0; i < AH_PAUSE_TOKEN_ICON_COUNT; i++, member++)
		{
			Vec3 *translation;
			s16 instPosX = savedPosX + AH_PAUSE_TOKEN_TOTAL_X_BASE + Widescreen_ScaleWidth((i - AH_PAUSE_TOKEN_TOTAL_CENTER_INDEX) * AH_PAUSE_TOKEN_TOTAL_SPACING_X);
			s32 instPosY = (i & 1) * AH_PAUSE_TOKEN_TOTAL_ROW_Y_STEP;
			member->iconIndex = AH_PAUSE_ICON_FIRST_TOKEN + i;
			member->unlockFlags |= AH_PAUSE_MEMBER_UNLOCKED;
			translation = (Vec3 *)member->inst->matrix.t;
			translation->x = SelectProfile_UI_ConvertX(instPosX, AH_PAUSE_UI_COORD_SCALE);
			translation->y = SelectProfile_UI_ConvertY(instPosY + AH_PAUSE_TOKEN_TOTAL_ICON_Y, AH_PAUSE_UI_COORD_SCALE);
			SelectProfile_PrintInteger(AdventureRewardTotals_TokensOfColor(totals, i), (s16)(instPosX + Widescreen_ScaleWidth(AH_PAUSE_TOKEN_TOTAL_NUMBER_X)), instPosY + AH_PAUSE_TOKEN_TOTAL_NUMBER_Y, 0, 0);
			DecalFont_DrawLine(AH_PAUSE_X_GLYPH, instPosX + Widescreen_ScaleWidth(AH_PAUSE_TOKEN_TOTAL_X_GLYPH_X), instPosY + AH_PAUSE_TOKEN_TOTAL_X_GLYPH_Y, FONT_SMALL, 0);
		}
		break;
	}
	case AH_PAUSE_PAGE_RELIC_TOTALS:
	{
		int totals[ADV_RULES_RELIC_GRADE_COUNT];
		int total = 0;
		char totalString[100];
		AdventureSession_RelicCounts(totals);
		for (i = 0; i < ADV_RULES_RELIC_GRADE_COUNT; i++, member++)
		{
			Vec3 *translation;
			s16 instPosX = savedPosX + AH_PAUSE_RELIC_TOTAL_X_BASE + Widescreen_ScaleWidth((i - AH_PAUSE_RELIC_TOTAL_CENTER_INDEX) * AH_PAUSE_RELIC_TOTAL_SPACING_X);
			member->iconIndex = AH_PAUSE_ICON_SAPPHIRE_RELIC + i;
			member->unlockFlags |= AH_PAUSE_MEMBER_UNLOCKED;
			translation = (Vec3 *)member->inst->matrix.t;
			translation->x = SelectProfile_UI_ConvertX(instPosX, AH_PAUSE_UI_COORD_SCALE);
			translation->y = SelectProfile_UI_ConvertY(AH_PAUSE_RELIC_TOTAL_Y, AH_PAUSE_UI_COORD_SCALE);
			total += totals[i];
			SelectProfile_PrintInteger(totals[i], (s16)(instPosX + Widescreen_ScaleWidth(AH_PAUSE_RELIC_TOTAL_NUMBER_X)), AH_PAUSE_RELIC_TOTAL_Y, 0, 0);
			DecalFont_DrawLine(AH_PAUSE_X_GLYPH, instPosX + Widescreen_ScaleWidth(AH_PAUSE_RELIC_TOTAL_X_GLYPH_X), AH_PAUSE_RELIC_TOTAL_X_GLYPH_Y, FONT_SMALL, 0);
		}
		sprintf(totalString, AH_PAUSE_TOTAL_FORMAT, GAME_LANGUAGE_STRINGS[LNG_TOTAL], total);
		DecalFont_DrawLine(totalString, savedPosX + AH_PAUSE_TITLE_CENTER_X, AH_PAUSE_TOTAL_TEXT_Y, FONT_BIG, JUSTIFY_CENTER | ORANGE);
		break;
	}
	}
	{
		s32 width = DecalFont_GetLineWidth(GAME_LANGUAGE_STRINGS[lngIndex], FONT_BIG);
		s32 halfWidth;
		RECT r;
		if ((s16)width < AH_PAUSE_TITLE_FRAME_MIN_TEXT_W)
			width = AH_PAUSE_TITLE_FRAME_W;
		else
			width += AH_PAUSE_TITLE_FRAME_PAD_W;
		halfWidth = (s16)width / 2;
		r.x = AH_PAUSE_OUTER_RECT_CENTER_X - halfWidth;
		r.y = AH_PAUSE_OUTER_RECT_Y;
		r.w = width - AH_PAUSE_TITLE_FRAME_PAD_W;
		r.h = AH_PAUSE_OUTER_RECT_H;
		AH_DrawMenuEdge(&r, GAME_TRACKER->backBuffer->otMem.uiOT);
		r.x = AH_PAUSE_INNER_RECT_CENTER_X - halfWidth;
		r.y = AH_PAUSE_INNER_RECT_Y;
		r.w = width;
		r.h = AH_PAUSE_INNER_RECT_H;
		RECTMENU_DrawInnerRect(&r, AH_PAUSE_INNER_RECT_COLOR, &GAME_TRACKER->backBuffer->otMem.uiOT[AH_PAUSE_INNER_RECT_OT_OFFSET]);
	}
	member = AH_PAUSE_OBJECT->members;
	for (i = 0; i < AH_PAUSE_MEMBER_COUNT; i++, member++)
	{
		s16 index = member->iconIndex;
		struct Instance *inst = member->inst;
		if (inst == NULL)
		{
			continue;
		}
		if (index >= 0)
		{
			struct AHPauseInstance *info = AH_Pause_Icon(index);
			s16 scale;
			register s32 lockedAlpha CTR_PSX_REGISTER("$2");
			inst->flags &= ~AH_PAUSE_INSTANCE_DYNAMIC_FLAGS;
			inst->flags |= info->instFlags;
			if (member->unlockFlags & AH_PAUSE_MEMBER_UNLOCKED)
			{
				inst->alphaScale = 0;
				inst->colorRGBA = INST_PackColorRGB(((u8 *)&info->color)[0], ((u8 *)&info->color)[1], ((u8 *)&info->color)[2]);
			}
			else
			{
				// NOTE(aalhendi): The locked path rereads the flags and reuses the
				// branch's temporary for alpha; do not fold it into the earlier mask.
				lockedAlpha = AH_PAUSE_LOCKED_ALPHA;
				CTR_PSX_DEPEND_MEMORY(&inst->flags, lockedAlpha);
				inst->flags &= ~AH_PAUSE_INSTANCE_DYNAMIC_FLAGS;
				inst->colorRGBA = 0;
				inst->alphaScale = lockedAlpha;
			}
			if (page->type != AH_PAUSE_PAGE_TOKEN_TOTALS)
			{
				if (page->type == AH_PAUSE_PAGE_HUB || page->type == AH_PAUSE_PAGE_CUP_ROOM)
					scale = AH_Pause_HubIconScale(member);
				else
					scale = info->scale * (1 << AH_PAUSE_NON_HUB_SCALE_SHIFT);
			}
			else
				scale = AH_PAUSE_TOKEN_TOTAL_SCALE;
			inst->scale.z = scale;
			inst->scale.y = scale;
			inst->scale.x = scale;
			inst->model = GAME_TRACKER->modelPtr[info->modelID];
			ConvertRotToMatrix(&inst->matrix, &member->rot);
			if ((inst->flags & (DRAW_BILLBOARD | DRAW_TRANSPARENT | USE_SPECULAR_LIGHT)) == USE_SPECULAR_LIGHT)
			{
				SVec3 direction;
				// Lighting receives a snapshot, not the mutable icon-table entry.
				direction.x = info->lightDir.x;
				direction.y = info->lightDir.y;
				direction.z = info->lightDir.z;
				Vector_SpecLightSpin2D(inst, &member->rot, &direction);
			}
			else
				inst->colorRGBA = 0;
		}
		else
			inst->flags |= HIDE_MODEL;
		// NOTE(aalhendi): Retail stores the wrapping 16-bit angle, not a 12-bit mask.
		member->rot.y = (u32)member->inst->matrix.t[0] * AH_PAUSE_MODEL_ROT_X_WEIGHT + (u32)member->inst->matrix.t[1] * AH_PAUSE_MODEL_ROT_Y_WEIGHT +
		                (s16)AH_FRAME_COUNTER * AH_PAUSE_MODEL_ROT_FRAME_WEIGHT;
	}
}

void AH_Pause_Update(void)
{
	s32 tap;
	s32 pageID;
	s32 posX;

	if (AH_PAUSE_OBJECT == 0)
	{
		struct Thread *t;
		struct PauseObject *ptrPauseObject;

		AH_PAUSE_TIMER = 0;
		GAME_TRACKER->advPausePage = AH_PAUSE_CURRENT_PAGE = GAME_TRACKER->levelID - GEM_STONE_VALLEY;

		// 0 = size
		// 0 = no relation to param4
		// 0x300 = SmallStackPool
		// 0xd = "other" thread bucket
		t = PROC_BirthWithObject(SIZE_RELATIVE_POOL_BUCKET(0, NONE, SMALL, OTHER), 0, AH_PAUSE_THREAD_NAME, 0);

		ptrPauseObject = &AH_PAUSE_STORAGE;
		AH_PAUSE_OBJECT = ptrPauseObject;
		ptrPauseObject->t = t;

		{
			s16 i;
			struct AHPauseMember *member = ptrPauseObject->members;
			// The retail pool only has room for the retail rows.
			const int memberCount = AdventureSession_IsCustom() ? AH_PAUSE_MEMBER_COUNT : AH_PAUSE_RETAIL_MEMBER_COUNT;
			for (i = 0; i < AH_PAUSE_MEMBER_COUNT; i++, member++)
			{
				struct InstDrawPerPlayer *idpp;
				struct Instance *inst = i < memberCount ? INSTANCE_Birth3D(GAME_TRACKER->modelPtr[STATIC_GEM], AH_PAUSE_INSTANCE_NAME, t) : NULL;

				member->inst = inst;
				member->iconIndex = AH_PAUSE_ICON_NONE;
				if (inst == NULL)
				{
					continue;
				}

				inst->flags |= (USE_SPECULAR_LIGHT | SCREENSPACE_INSTANCE | HIDE_MODEL);

				idpp = INST_GETIDPP(inst);

				idpp[0].pushBuffer = &GAME_TRACKER->pushBuffer_UI;
				{
					s16 j;
					for (j = 1; j < GAME_TRACKER->numPlyrCurrGame; j++)
					{
						u32 offset = j * sizeof(struct InstDrawPerPlayer);
						((struct InstDrawPerPlayer *)((u32)inst + offset + sizeof(struct Instance)))->pushBuffer = 0;
					}
				}

				member->rot.x = member->rot.y = member->rot.z = 0;

				CTR_MatrixSetRotIdentity(&inst->matrix);
				inst->matrix.t[2] = AH_PAUSE_INSTANCE_DEPTH;
			}
		}
	}

	tap = AH_PAUSE_BUTTON_TAP;

	if ((tap & (BTN_RIGHT | BTN_LEFT)) != 0)
	{
		if ((tap & BTN_LEFT) != 0)
		{
			AH_PAUSE_DIRECTION = -1;
			GAME_TRACKER->advPausePage += -1;

			if (GAME_TRACKER->advPausePage < 0)
			{
				GAME_TRACKER->advPausePage = AH_Pause_PageCount() - 1;
			}
		}

		// Right input
		else
		{
			if (!(tap & BTN_RIGHT))
			{
				goto noInput;
			}
			AH_PAUSE_DIRECTION = 1;
			GAME_TRACKER->advPausePage += 1;

			if ((u16)GAME_TRACKER->advPausePage >= AH_Pause_PageCount())
			{
				GAME_TRACKER->advPausePage = 0;
			}
		}

		OtherFX_Play(0, 1);
	}

noInput:
	// page is flipping
	if (AH_PAUSE_TIMER > 0)
	{
		AH_PAUSE_TIMER--;
	}
	// page is not flipping, flip desired
	else if (GAME_TRACKER->advPausePage != AH_PAUSE_CURRENT_PAGE)
	{
		AH_PAUSE_PREVIOUS_PAGE = AH_PAUSE_CURRENT_PAGE;

		AH_PAUSE_TIMER = AH_PAUSE_PAGE_FLIP_FRAMES;

		AH_PAUSE_CURRENT_PAGE = GAME_TRACKER->advPausePage;
		AH_PAUSE_FLIP_DIRECTION = AH_PAUSE_DIRECTION;
	}


	pageID = AH_PAUSE_TIMER;
	if (pageID >= AH_PAUSE_PAGE_FLIP_SECOND_HALF)
	{
		s32 remaining = AH_PAUSE_PAGE_FLIP_FRAMES - pageID;
		posX = remaining * CTR_MipsSll(AH_PAUSE_DIRECTION, 7);
		// NOTE(aalhendi): Keep the page read after the slide product without
		// forcing an early read of the MIPS multiply result.
		CTR_PSX_OBSERVE_MEMORY(AH_PAUSE_PREVIOUS_PAGE);
		pageID = AH_PAUSE_PREVIOUS_PAGE;
	}
	else
	{
		// NOTE(aalhendi): Retain the signed divide and its input lifetime.
		// Combining this into timer * -128 changes the retail instruction sequence.
		s32 shifted = CTR_MipsSll(pageID, 9);
		register s32 offset CTR_PSX_REGISTER("$5") = -shifted;
		CTR_PSX_ORDER_VALUES(offset, shifted);
		pageID = AH_PAUSE_CURRENT_PAGE;
		posX = (offset / 4) * AH_PAUSE_DIRECTION;
	}

	AH_Pause_Draw(pageID, (s16)posX);
}
