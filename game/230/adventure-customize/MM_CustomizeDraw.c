// Draws the Customize screen. Included by MM_AdventureCustomize.c after the rows.

enum
{
	CUSTOMIZE_VALUE_GAP = 10,
	CUSTOMIZE_FIX_LINES = 2,
	CUSTOMIZE_PROMPT_LINES = 2,
	CUSTOMIZE_PROMPT_LINE_HEIGHT = 10,
	CUSTOMIZE_PROMPT_MARGIN = 4,
};

// A label and its value, which share the row: the value scrolls in what the label leaves.
static void Customize_DrawCells(const char *label, bool enabled, const char *value, int valueColor, int y, bool selected, uint32_t *ot)
{
	char text[CUSTOMIZE_TEXT_SIZE];
	const u32 frame = selected ? (u32)GAME_TRACKER->timer : 0;
	const int width = FULLSCREEN_MENU_VALUE_X - FULLSCREEN_MENU_LABEL_X;
	snprintf(text, sizeof(text), "%s", label);
	ContentText_Scroll(text, width, FONT_SMALL, frame);
	const int left = width - DecalFont_GetLineWidth(text, FONT_SMALL) - CUSTOMIZE_VALUE_GAP;
	FullScreenMenu_DrawRowLabelEnabled(text, enabled, y, ot);
	if (value[0] != '\0' && left > 0)
	{
		snprintf(text, sizeof(text), "%s", value);
		ContentText_Scroll(text, left, FONT_SMALL, frame);
		FullScreenMenu_DrawValueTextColored(text, y, valueColor, ot);
	}
}

static int Customize_AccessLabel(int activation)
{
	if (activation == ADV_ACTIVATION_MAIN)
	{
		return LNG_EXPANDED_ADVENTURE_RANDOMIZE_REQUIREMENTS;
	}
	return Customize_IsGarage() ? LNG_N_OXIDES_FINAL_CHALLENGE : LNG_EXPANDED_ADVENTURE_CHALLENGE_REQUIREMENTS;
}

static void Customize_RowLabel(const struct CustomizeRow *row, char *text, size_t capacity)
{
	char title[CUSTOMIZE_TEXT_SIZE];
	const char *label = "";
	switch (row->kind)
	{
	case CUSTOMIZE_ROW_HUB: label = Customize_HubName(row->index); break;
	case CUSTOMIZE_ROW_GATES: label = LANG_GetString(LNG_EXPANDED_ADVENTURE_RANDOMIZE_REQUIREMENTS_GATES); break;
	case CUSTOMIZE_ROW_ONE_LAP_CUPS: label = LANG_GetString(LNG_EXPANDED_ADVENTURE_ONE_LAP_CUPS); break;
	case CUSTOMIZE_ROW_FIX: label = LANG_GetString(LNG_EXPANDED_ADVENTURE_FIX_REQUIREMENTS); break;
	case CUSTOMIZE_ROW_APPLY: label = LANG_GetString(LNG_EXPANDED_ADVENTURE_RANDOMIZE_APPLY); break;
	case CUSTOMIZE_ROW_PORTAL: label = Customize_PortalName(&s_customize.rules, s_customize.hub, row->index, title, sizeof(title)); break;
	case CUSTOMIZE_ROW_GATE: Customize_DoorName(&s_customize.rules, row->index, text, capacity); return;
	case CUSTOMIZE_ROW_DESTINATION: label = LANG_GetString(Customize_IsGarage() ? LNG_TRACK : LNG_EXPANDED_ADVENTURE_DESTINATION); break;
	case CUSTOMIZE_ROW_CUP_TRACK: snprintf(text, capacity, "%s %d", LANG_GetString(LNG_TRACK), row->index + 1); return;
	case CUSTOMIZE_ROW_EVENT: label = Customize_EventName(row->index, Customize_Portal()->level); break;
	case CUSTOMIZE_ROW_REWARD:
	{
		const int name = row->index == ADV_EVENT_RELIC_RACE ? s_customizeGrades[row->detail] : LNG_EXPANDED_ADVENTURE_REWARD;
		// Set in below the event it belongs to; a garage has only one.
		snprintf(text, capacity, "%s%s", row->index == ADV_EVENT_BOSS ? "" : "  ", LANG_GetString(name));
		return;
	}
	case CUSTOMIZE_ROW_ACCESS: label = LANG_GetString(Customize_AccessLabel(row->index)); break;
	case CUSTOMIZE_ROW_BOSS_CHARACTER: label = LANG_GetString(LNG_CHARACTER); break;
	case CUSTOMIZE_ROW_BOSS_WEAPONS: label = LANG_GetString(LNG_EXPANDED_ADVENTURE_RANDOMIZE_BOSS_WEAPONS); break;
	case CUSTOMIZE_ROW_CLAUSE: Customize_CounterName(&s_customize.rules, row->index, row->detail, text, capacity); return;
	}
	snprintf(text, capacity, "%s", label);
}

static void Customize_RowValue(const struct CustomizeRow *row, char *text, size_t capacity)
{
	char title[CUSTOMIZE_TEXT_SIZE];
	const struct AdventurePortal *portal = Customize_Portal();
	const struct AdventureBoss *boss = &s_customize.rules.bosses[s_customize.hub];
	const char *value = "";
	switch (row->kind)
	{
	case CUSTOMIZE_ROW_PORTAL:
		if (row->index == ADV_RULES_OXIDE_PORTAL)
		{
			value = Customize_LevelName(s_customize.rules.portals[s_customize.hub][row->index].level, title, sizeof(title));
		}
		break;
	case CUSTOMIZE_ROW_ONE_LAP_CUPS: value = LANG_GetString(s_customize.rules.oneLapCups ? LNG_EXPANDED_ON : LNG_EXPANDED_OFF); break;
	case CUSTOMIZE_ROW_DESTINATION: value = Customize_LevelName(portal->level, title, sizeof(title)); break;
	case CUSTOMIZE_ROW_CUP_TRACK:
		value = Customize_LevelName(s_customize.rules.cupTracks[AdventureRules_CupOfLevel(portal->level)][row->index], title, sizeof(title));
		break;
	case CUSTOMIZE_ROW_EVENT: value = LANG_GetString(portal->events[row->index] >= 0 ? LNG_EXPANDED_ON : LNG_EXPANDED_OFF); break;
	case CUSTOMIZE_ROW_REWARD: Customize_RewardName(&s_customizeOne, s_customize.rules.events[portal->events[row->index]].positions[row->detail], text, capacity); return;
	case CUSTOMIZE_ROW_ACCESS: Customize_RequirementText(&s_customize.rules, &portal->access[row->index], text, capacity); return;
	case CUSTOMIZE_ROW_BOSS_CHARACTER: AdventureBosses_FullName(boss, text, capacity); return;
	case CUSTOMIZE_ROW_BOSS_WEAPONS: value = Customize_WeaponsName(boss->weapons); break;
	case CUSTOMIZE_ROW_CLAUSE:
		snprintf(text, capacity, "%d", AdventureRules_Amount(Customize_Gate(&s_customize.rules, s_customize.gate), row->index, row->detail));
		return;
	default: break;
	}
	snprintf(text, capacity, "%s", value);
}

static void Customize_DrawRow(const void *context, int index, int y, bool selected, uint32_t *ot)
{
	const struct CustomizeRow *row = &((const struct CustomizeRows *)context)->rows[index];
	char label[CUSTOMIZE_TEXT_SIZE] = "";
	char value[CUSTOMIZE_TEXT_SIZE] = "";
	Customize_RowLabel(row, label, sizeof(label));
	Customize_RowValue(row, value, sizeof(value));
	Customize_DrawCells(label, Customize_Enabled(row), value, WHITE, y, selected, ot);
}

// Levels another portal already leads to name its hub.
static void Customize_DrawLevel(const void *context, int index, int y, bool selected, uint32_t *ot)
{
	(void)context;
	char title[CUSTOMIZE_TEXT_SIZE];
	const int level = s_customize.levels[index];
	const int other = Customize_ChoosesDestination() ? Customize_OtherHubOf(level) : -1;
	Customize_DrawCells(Customize_LevelName(level, title, sizeof(title)), true, other >= 0 ? Customize_HubName(other) : "", GRAY, y, selected, ot);
}

// Two lines for each change: where it is, then the requirement before on the left and after on the
// right. The last item confirms them all.
static void Customize_DrawChange(const void *context, int line, int y, bool selected, uint32_t *ot)
{
	(void)context;
	char before[CUSTOMIZE_TEXT_SIZE] = "";
	char after[CUSTOMIZE_TEXT_SIZE] = "";
	const int item = line / CUSTOMIZE_FIX_LINES;
	const bool placeLine = line % CUSTOMIZE_FIX_LINES == 0;
	if (item == s_customize.changeCount)
	{
		if (placeLine)
		{
			FullScreenMenu_DrawRowLabel(LANG_GetString(LNG_EXPANDED_CONFIRM), y, ot);
		}
		return;
	}
	const struct CustomizeChange *change = &s_customize.changes[item];
	if (placeLine)
	{
		Customize_GateName(&s_customize.rules, change->gate, before, sizeof(before));
		Customize_DrawCells(before, true, "", WHITE, y, selected, ot);
		return;
	}
	Customize_ClauseText(&s_customize.rules, &Customize_Gate(&s_customize.rules, change->gate)->clauses[change->clause], before, sizeof(before));
	Customize_ClauseText(&s_customize.rules, &Customize_Gate(&s_customize.fixedRules, change->gate)->clauses[change->clause], after, sizeof(after));
	DecalFont_DrawLineOT(before, FULLSCREEN_MENU_LABEL_X, y, FONT_SMALL, GRAY, ot);
	FullScreenMenu_DrawValueText(after, y, ot);
}

// Why the adventure cannot be completed: the gate in the way, and what it lacks.
static void Customize_DrawBlock(uint32_t *ot)
{
	const struct AdventureBlock *block = &s_customize.block;
	const struct AdventureEvent *event = &s_customize.rules.events[block->event];
	const struct AdventurePortal *portal = &s_customize.rules.portals[event->hub][event->portal];
	const int activation = (int)(AdventureRules_Access(&s_customize.rules, block->event) - portal->access);
	char lines[CUSTOMIZE_PROMPT_LINES][CUSTOMIZE_TEXT_SIZE];
	char item[CUSTOMIZE_TEXT_SIZE] = "";
	char needed[CUSTOMIZE_NUMBER_SIZE];
	char available[CUSTOMIZE_NUMBER_SIZE];
	Customize_GateName(&s_customize.rules, block->door >= 0 ? block->door : Customize_PortalGate(event->hub, event->portal, activation), lines[0], sizeof(lines[0]));
	Customize_CounterName(&s_customize.rules, block->clause.counter, block->clause.arg, item, sizeof(item));
	snprintf(needed, sizeof(needed), "%d", block->clause.amount);
	snprintf(available, sizeof(available), "%d", AdventureValidation_LoweredAmount(block));
	const struct TextFormatValue values[] = {{"item", item}, {"needed", needed}, {"available", available}};
	TextFormat_Apply(lines[1], sizeof(lines[1]), LANG_GetString(LNG_EXPANDED_ADVENTURE_MISSING), values, len(values));

	const int top = SCREEN_HEIGHT - CUSTOMIZE_PROMPT_LINES * CUSTOMIZE_PROMPT_LINE_HEIGHT - CUSTOMIZE_PROMPT_MARGIN;
	for (int line = 0; line < CUSTOMIZE_PROMPT_LINES; line++)
	{
		ContentText_Scroll(lines[line], FULLSCREEN_MENU_CONTENT_W, FONT_SMALL, (u32)GAME_TRACKER->timer);
		DecalFont_DrawLineOT(lines[line], FULLSCREEN_MENU_TITLE_X, top + line * CUSTOMIZE_PROMPT_LINE_HEIGHT, FONT_SMALL, JUSTIFY_CENTER | ORANGE, ot);
	}
	RECT rect = {-10, top - CUSTOMIZE_PROMPT_MARGIN, 0x214, CUSTOMIZE_PROMPT_LINES * CUSTOMIZE_PROMPT_LINE_HEIGHT + 2 * CUSTOMIZE_PROMPT_MARGIN};
	RECTMENU_DrawInnerRect(&rect, 4, ot);
}

static void Customize_DrawDuplicate(uint32_t *ot)
{
	const int other = Customize_OtherHubOf(Customize_Portal()->level);
	if (other < 0)
	{
		return;
	}
	char text[CUSTOMIZE_TEXT_SIZE];
	const struct TextFormatValue values[] = {{"hub", Customize_HubName(other)}};
	TextFormat_Apply(text, sizeof(text), LANG_GetString(LNG_EXPANDED_ADVENTURE_ALSO_IN), values, len(values));
	FullScreenMenu_DrawPrompt(text, ot);
}

static void Customize_DrawPagePrompt(uint32_t *ot)
{
	if (s_customize.notice != 0)
	{
		FullScreenMenu_DrawPrompt(LANG_GetString(s_customize.notice), ot);
	}
	else if (s_customize.page == CUSTOMIZE_PAGE_MAIN && s_customize.explained)
	{
		Customize_DrawBlock(ot);
	}
	else if (s_customize.page == CUSTOMIZE_PAGE_MAIN && !s_customize.playable)
	{
		FullScreenMenu_DrawPrompt(LANG_GetString(LNG_EXPANDED_ADVENTURE_CONFIGURATION_BLOCKED), ot);
	}
	else if (s_customize.page == CUSTOMIZE_PAGE_PORTAL && !Customize_IsGarage())
	{
		Customize_DrawDuplicate(ot);
	}
}

static void Customize_PageTitle(char *text, size_t capacity)
{
	char title[CUSTOMIZE_TEXT_SIZE];
	const char *name = LANG_GetString(LNG_EXPANDED_ADVENTURE_CUSTOMIZE);
	switch (s_customize.page)
	{
	case CUSTOMIZE_PAGE_HUB: name = Customize_HubName(s_customize.hub); break;
	case CUSTOMIZE_PAGE_PORTAL: name = Customize_PortalName(&s_customize.rules, s_customize.hub, s_customize.portal, title, sizeof(title)); break;
	case CUSTOMIZE_PAGE_LEVELS: name = LANG_GetString(Customize_ChoosesDestination() ? LNG_EXPANDED_ADVENTURE_DESTINATION : LNG_TRACK); break;
	case CUSTOMIZE_PAGE_GATES: name = LANG_GetString(LNG_EXPANDED_ADVENTURE_RANDOMIZE_REQUIREMENTS_GATES); break;
	case CUSTOMIZE_PAGE_REQUIREMENT: name = LANG_GetString(LNG_EXPANDED_ADVENTURE_RANDOMIZE_REQUIREMENTS); break;
	case CUSTOMIZE_PAGE_FIX: name = LANG_GetString(LNG_EXPANDED_ADVENTURE_FIX_REQUIREMENTS); break;
	default: break;
	}
	snprintf(text, capacity, "%s", name);
	ContentText_Scroll(text, FULLSCREEN_MENU_CONTENT_W - 2 * FULLSCREEN_MENU_ROW_PADDING, FONT_BIG, (u32)GAME_TRACKER->timer);
}

static void Customize_DrawPage(const struct CustomizeRows *list, const struct FullScreenMenu_Scroll *scroll, int count, int row)
{
	struct GameTracker *gGT = sdata->gGT;
	uint32_t *ot = gGT->backBuffer->otMem.uiOT;
	if (s_customize.page == CUSTOMIZE_PAGE_DISCARD)
	{
		const char *const labels[CUSTOMIZE_DISCARD_COUNT] = {LANG_GetString(LNG_EXPANDED_TRACKS_NO), LANG_GetString(LNG_EXPANDED_TRACKS_YES)};
		FullScreenMenu_DrawSectionScreen(LANG_GetString(LNG_EXPANDED_CUPS_DISCARD), labels, scroll, count, row, SCREEN_WIDTH / 2, gGT, ot);
		return;
	}
	char title[CUSTOMIZE_TEXT_SIZE];
	Customize_DrawPagePrompt(ot);
	Customize_PageTitle(title, sizeof(title));
	if (s_customize.page == CUSTOMIZE_PAGE_FIX)
	{
		FullScreenMenu_DrawGroupedScreen(title, CUSTOMIZE_FIX_LINES, count, row, Customize_DrawChange, NULL, gGT, ot);
		return;
	}
	FullScreenMenu_DrawScreen(title, 0, scroll, count, row, s_customize.page == CUSTOMIZE_PAGE_LEVELS ? Customize_DrawLevel : Customize_DrawRow, list, gGT, ot);
}
