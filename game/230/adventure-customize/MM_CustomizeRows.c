// The rows of each page and which of them can be used. Included by MM_AdventureCustomize.c after
// the rules being edited.

enum
{
	// The longest page is a requirement: a row for each counter and color, and what it asks for besides.
	CUSTOMIZE_MAX_ROWS = ADV_COUNTER_COUNT + ADV_RULES_TOKEN_COLOR_COUNT + ADV_RULES_MAX_CLAUSES,
};

struct CustomizeRows
{
	struct CustomizeRow rows[CUSTOMIZE_MAX_ROWS];
	int count;
};

static void Customize_AddRow(struct CustomizeRows *list, enum CustomizeRowKind kind, int index, int detail)
{
	if (list->count < CUSTOMIZE_MAX_ROWS)
	{
		list->rows[list->count++] = (struct CustomizeRow){kind, index, detail};
	}
}

static void Customize_HubRows(struct CustomizeRows *list)
{
	for (int portal = 0; portal < ADV_RULES_PORTAL_LOOKUP_COUNT; portal++)
	{
		if (portal == ADV_RULES_OXIDE_PORTAL || AdventureRules_PortalExists(ADV_EVENT_TROPHY_RACE, s_customize.hub, portal))
		{
			Customize_AddRow(list, CUSTOMIZE_ROW_PORTAL, portal, 0);
		}
	}
}

static void Customize_GarageRows(struct CustomizeRows *list)
{
	const bool oxide = s_customize.hub == ADV_HUB_GEM_STONE_VALLEY;
	Customize_AddRow(list, CUSTOMIZE_ROW_BOSS_CHARACTER, 0, 0);
	Customize_AddRow(list, CUSTOMIZE_ROW_BOSS_WEAPONS, 0, 0);
	Customize_AddRow(list, CUSTOMIZE_ROW_DESTINATION, 0, 0);
	// Oxide's garage ends the adventure instead.
	if (!oxide && Customize_Portal()->events[ADV_EVENT_BOSS] >= 0)
	{
		Customize_AddRow(list, CUSTOMIZE_ROW_REWARD, ADV_EVENT_BOSS, 0);
	}
	Customize_AddRow(list, CUSTOMIZE_ROW_ACCESS, ADV_ACTIVATION_MAIN, 0);
	if (oxide)
	{
		Customize_AddRow(list, CUSTOMIZE_ROW_ACCESS, ADV_ACTIVATION_CHALLENGE, 0);
	}
}

static void Customize_PortalRows(struct CustomizeRows *list)
{
	const struct AdventurePortal *portal = Customize_Portal();
	Customize_AddRow(list, CUSTOMIZE_ROW_DESTINATION, 0, 0);
	if (AdventureRules_CupOfLevel(portal->level) >= 0)
	{
		for (int race = 0; race < ADV_RULES_CUP_RACE_COUNT; race++)
		{
			Customize_AddRow(list, CUSTOMIZE_ROW_CUP_TRACK, race, 0);
		}
	}
	static const int kinds[] = {ADV_EVENT_TROPHY_RACE, ADV_EVENT_CTR_CHALLENGE, ADV_EVENT_RELIC_RACE, ADV_EVENT_CRYSTAL_ARENA, ADV_EVENT_GEM_CUP};
	for (int i = 0; i < (int)len(kinds); i++)
	{
		if (!AdventureRules_Hosts(kinds[i], portal->level))
		{
			continue;
		}
		Customize_AddRow(list, CUSTOMIZE_ROW_EVENT, kinds[i], 0);
		const int event = portal->events[kinds[i]];
		for (int position = 0; event >= 0 && position < s_customize.rules.events[event].positionCount; position++)
		{
			Customize_AddRow(list, CUSTOMIZE_ROW_REWARD, kinds[i], position);
		}
	}
	Customize_AddRow(list, CUSTOMIZE_ROW_ACCESS, ADV_ACTIVATION_MAIN, 0);
	if (portal->events[ADV_EVENT_TROPHY_RACE] >= 0 && (portal->events[ADV_EVENT_CTR_CHALLENGE] >= 0 || portal->events[ADV_EVENT_RELIC_RACE] >= 0))
	{
		Customize_AddRow(list, CUSTOMIZE_ROW_ACCESS, ADV_ACTIVATION_CHALLENGE, 0);
	}
}

static void Customize_RequirementRows(struct CustomizeRows *list)
{
	static const int counters[] = {ADV_COUNTER_TROPHIES, ADV_COUNTER_KEYS, ADV_COUNTER_RELICS, ADV_COUNTER_GOLD_RELICS, ADV_COUNTER_PLATINUM_RELICS, ADV_COUNTER_GEMS};
	for (int i = 0; i < (int)len(counters); i++)
	{
		Customize_AddRow(list, CUSTOMIZE_ROW_CLAUSE, counters[i], 0);
	}
	for (int color = 0; color < ADV_RULES_TOKEN_COLOR_COUNT; color++)
	{
		Customize_AddRow(list, CUSTOMIZE_ROW_CLAUSE, ADV_COUNTER_TOKEN_COLOR, color);
	}
	// What only a file can ask for shows while it does.
	const struct AdventureRequirement *gate = Customize_Gate(&s_customize.rules, s_customize.gate);
	for (int i = 0; i < gate->clauseCount; i++)
	{
		const struct AdventureClause *clause = &gate->clauses[i];
		if (clause->counter == ADV_COUNTER_HUB_TROPHIES || clause->counter == ADV_COUNTER_TOKENS || clause->counter == ADV_COUNTER_EVENT_WON)
		{
			Customize_AddRow(list, CUSTOMIZE_ROW_CLAUSE, clause->counter, clause->arg);
		}
	}
}

// The rows of every page but the list of levels, the fix and the question, which have their own.
static struct CustomizeRows Customize_Rows(void)
{
	struct CustomizeRows list = {0};
	switch (s_customize.page)
	{
	case CUSTOMIZE_PAGE_MAIN:
		for (int i = 0; i < LOAD_ADV_HUB_COUNT; i++)
		{
			Customize_AddRow(&list, CUSTOMIZE_ROW_HUB, (i + ADV_HUB_N_SANITY_BEACH) % LOAD_ADV_HUB_COUNT, 0);
		}
		Customize_AddRow(&list, CUSTOMIZE_ROW_GATES, 0, 0);
		Customize_AddRow(&list, CUSTOMIZE_ROW_ONE_LAP_CUPS, 0, 0);
		Customize_AddRow(&list, CUSTOMIZE_ROW_FIX, 0, 0);
		Customize_AddRow(&list, CUSTOMIZE_ROW_APPLY, 0, 0);
		break;
	case CUSTOMIZE_PAGE_HUB: Customize_HubRows(&list); break;
	case CUSTOMIZE_PAGE_PORTAL:
		if (Customize_IsGarage())
		{
			Customize_GarageRows(&list);
		}
		else
		{
			Customize_PortalRows(&list);
		}
		break;
	case CUSTOMIZE_PAGE_GATES:
		for (int door = 0; door < ADV_RULES_DOOR_COUNT; door++)
		{
			Customize_AddRow(&list, CUSTOMIZE_ROW_GATE, door, 0);
		}
		break;
	case CUSTOMIZE_PAGE_REQUIREMENT: Customize_RequirementRows(&list); break;
	case CUSTOMIZE_PAGE_LEVELS:
	case CUSTOMIZE_PAGE_FIX:
	case CUSTOMIZE_PAGE_DISCARD:
	case CUSTOMIZE_PAGE_COUNT: break;
	}
	return list;
}

static int Customize_RowCount(const struct CustomizeRows *list)
{
	switch (s_customize.page)
	{
	case CUSTOMIZE_PAGE_LEVELS: return s_customize.levelCount;
	case CUSTOMIZE_PAGE_FIX: return s_customize.changeCount + 1;
	case CUSTOMIZE_PAGE_DISCARD: return CUSTOMIZE_DISCARD_COUNT;
	default: return list->count;
	}
}

// The most a gate can ask for: all there is to collect, or what it already asks for.
static int Customize_MostOf(const struct CustomizeRow *row, int amount)
{
	const struct AdventureClause clause = {.counter = (uint8_t)row->index, .arg = (int8_t)row->detail};
	const int most = AdventureValidation_ClauseHave(&s_customize.everything, &clause);
	return most > amount ? most : amount;
}

static bool Customize_Enabled(const struct CustomizeRow *row)
{
	switch (row->kind)
	{
	case CUSTOMIZE_ROW_EVENT: return !Customize_IsOnlyEvent(row->index);
	case CUSTOMIZE_ROW_FIX: return !s_customize.playable;
	case CUSTOMIZE_ROW_APPLY: return s_customize.playable && Customize_IsDirty();
	case CUSTOMIZE_ROW_CLAUSE:
	{
		struct AdventureRequirement trial = *Customize_Gate(&s_customize.rules, s_customize.gate);
		return AdventureRules_Amount(&trial, row->index, row->detail) > 0 ||
		       (Customize_MostOf(row, 0) > 0 && AdventureRules_SetAmount(&trial, row->index, row->detail, 1));
	}
	default: return true;
	}
}
