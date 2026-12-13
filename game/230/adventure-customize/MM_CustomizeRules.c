// The adventure being edited: its requirements, whether it can be completed and what each portal
// plays. Included by MM_AdventureCustomize.c after the state of the screen.

// Every requirement has a number: the doors', then each portal's two.
static int Customize_PortalGate(int hub, int portal, int activation)
{
	return ADV_RULES_DOOR_COUNT + (hub * ADV_RULES_PORTAL_LOOKUP_COUNT + portal) * ADV_ACTIVATION_COUNT + activation;
}

static struct AdventureRequirement *Customize_Gate(struct AdventureRules *rules, int gate)
{
	if (gate < ADV_RULES_DOOR_COUNT)
	{
		return &rules->doors[gate].requirement;
	}
	const int access = gate - ADV_RULES_DOOR_COUNT;
	const int place = access / ADV_ACTIVATION_COUNT;
	return &rules->portals[place / ADV_RULES_PORTAL_LOOKUP_COUNT][place % ADV_RULES_PORTAL_LOOKUP_COUNT].access[access % ADV_ACTIVATION_COUNT];
}

static void Customize_GateName(const struct AdventureRules *rules, int gate, char *text, size_t capacity)
{
	if (gate < ADV_RULES_DOOR_COUNT)
	{
		Customize_DoorName(rules, gate, text, capacity);
		return;
	}
	char title[CUSTOMIZE_TEXT_SIZE];
	const int place = (gate - ADV_RULES_DOOR_COUNT) / ADV_ACTIVATION_COUNT;
	const int hub = place / ADV_RULES_PORTAL_LOOKUP_COUNT;
	snprintf(text, capacity, "%s: %s", Customize_HubName(hub), Customize_PortalName(rules, hub, place % ADV_RULES_PORTAL_LOOKUP_COUNT, title, sizeof(title)));
}

// ================= the edited rules =================

static struct AdventurePortal *Customize_Portal(void)
{
	return &s_customize.rules.portals[s_customize.hub][s_customize.portal];
}

static bool Customize_IsGarage(void)
{
	return s_customize.portal == ADV_RULES_OXIDE_PORTAL;
}

static bool Customize_IsDirty(void)
{
	return memcmp(&s_customize.rules, &s_customize.savedRules, sizeof(s_customize.rules)) != 0;
}

static void Customize_Refresh(void)
{
	struct AdventureValidation validation;
	AdventureValidation_Run(&s_customize.rules, NULL, &validation);
	s_customize.playable = AdventureValidation_IsComplete(&validation);
	const struct AdventureBlock *block = AdventureValidation_BlockToLower(&s_customize.rules, &validation);
	s_customize.explained = block != NULL;
	if (block != NULL)
	{
		s_customize.block = *block;
	}
	memset(&s_customize.everything, 0, sizeof(s_customize.everything));
	AdventureProgress_GrantAll(&s_customize.everything, &s_customize.rules);
}

// The hub of another portal with the same destination, -1 when there is none.
static int Customize_OtherHubOf(int level)
{
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		for (int portal = 0; portal < ADV_RULES_PORTAL_LOOKUP_COUNT; portal++)
		{
			const bool edited = hub == s_customize.hub && portal == s_customize.portal;
			if (!edited && portal != ADV_RULES_OXIDE_PORTAL && s_customize.rules.portals[hub][portal].level == level)
			{
				return hub;
			}
		}
	}
	return -1;
}

// Lowers a copy and lists the clauses that differ.
static void Customize_PrepareFix(void)
{
	s_customize.fixedRules = s_customize.rules;
	s_customize.changeCount = 0;
	if (!AdventureValidation_LowerThresholds(&s_customize.fixedRules))
	{
		s_customize.notice = LNG_EXPANDED_ADVENTURE_CONFIGURATION_BLOCKED;
		return;
	}
	for (int gate = 0; gate < CUSTOMIZE_GATE_COUNT; gate++)
	{
		const struct AdventureRequirement *before = Customize_Gate(&s_customize.rules, gate);
		const struct AdventureRequirement *after = Customize_Gate(&s_customize.fixedRules, gate);
		for (int clause = 0; clause < before->clauseCount; clause++)
		{
			if (memcmp(&before->clauses[clause], &after->clauses[clause], sizeof(before->clauses[clause])) != 0)
			{
				s_customize.changes[s_customize.changeCount++] = (struct CustomizeChange){gate, clause};
			}
		}
	}
	Customize_ShowPage(CUSTOMIZE_PAGE_FIX);
}

// A portal always has something to play.
static bool Customize_IsOnlyEvent(int kind)
{
	const struct AdventurePortal *portal = Customize_Portal();
	int active = 0;
	for (int i = 0; i < ADV_EVENT_KIND_COUNT; i++)
	{
		active += portal->events[i] >= 0;
	}
	return portal->events[kind] >= 0 && active == 1;
}

static void Customize_ToggleEvent(int kind)
{
	const struct AdventurePortal *portal = Customize_Portal();
	if (portal->events[kind] >= 0)
	{
		AdventureRules_RemoveEvent(&s_customize.rules, portal->events[kind]);
	}
	else
	{
		AdventureRules_OfferEvent(&s_customize.rules, kind, s_customize.hub, s_customize.portal, AdventureSession_TokenColor(portal->level));
	}
}

// ================= the list of levels =================

static int16_t *Customize_EditedLevel(void)
{
	struct AdventurePortal *portal = Customize_Portal();
	return s_customize.cupRace == CUSTOMIZE_NO_CUP_RACE ? &portal->level
	                                                   : &s_customize.rules.cupTracks[AdventureRules_CupOfLevel(portal->level)][s_customize.cupRace];
}

// Only a portal can lead to an arena or a cup; garages and cups race on tracks.
static bool Customize_ChoosesDestination(void)
{
	return s_customize.cupRace == CUSTOMIZE_NO_CUP_RACE && !Customize_IsGarage();
}

static void Customize_ListLevel(int level)
{
	if (level == *Customize_EditedLevel())
	{
		s_customize.rowOfPage[CUSTOMIZE_PAGE_LEVELS] = (s16)s_customize.levelCount;
	}
	s_customize.levels[s_customize.levelCount++] = (int16_t)level;
}

static void Customize_ListLevels(const struct NativeTrackRegistry *registry, int customCount)
{
	for (int level = 0; level < NITRO_COURT; level++)
	{
		Customize_ListLevel(level);
	}
	if (Customize_ChoosesDestination())
	{
		for (int hub = ADV_HUB_N_SANITY_BEACH; hub <= ADV_HUB_CITADEL_CITY; hub++)
		{
			Customize_ListLevel(AdventureSession_RetailRules()->portals[hub][ADV_RULES_ARENA_PORTAL].level);
		}
		for (int cup = 0; cup < ADV_REWARD_GEM_COUNT; cup++)
		{
			Customize_ListLevel(AdventureRules_CupLevel(cup));
		}
	}
	for (int level = NATIVE_TRACK_CUSTOM_ID_BASE; level < NATIVE_TRACK_CUSTOM_ID_BASE + customCount; level++)
	{
		const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(registry, level);
		// Every event but the relic race has opponents.
		if (NativeTrackLibrary_IsOffered(track, NATIVE_TRACK_DETECTED_ARCADE))
		{
			Customize_ListLevel(level);
		}
	}
}

static void Customize_CloseLevels(void)
{
	free(s_customize.levels);
	s_customize.levels = NULL;
	s_customize.levelCount = 0;
}

static void Customize_OpenLevels(int cupRace)
{
	const struct NativeTrackRegistry *registry = NativeTrackLibrary_Current();
	const int customCount = (int)NativeTrackRegistry_Count(registry);
	Customize_CloseLevels();
	s_customize.levels = malloc((ADV_RULES_PAD_COUNT + customCount) * sizeof(*s_customize.levels));
	if (s_customize.levels == NULL)
	{
		return;
	}
	s_customize.cupRace = cupRace;
	Customize_ShowPage(CUSTOMIZE_PAGE_LEVELS);
	Customize_ListLevels(registry, customCount);
}

static void Customize_ChooseLevel(int level)
{
	int16_t *edited = Customize_EditedLevel();
	if (level != *edited && Customize_ChoosesDestination())
	{
		AdventureRules_SetDestination(&s_customize.rules, s_customize.hub, s_customize.portal, level, AdventureSession_TokenColor(level));
	}
	else
	{
		*edited = (int16_t)level;
	}
	Customize_Refresh();
	Customize_CloseLevels();
	s_customize.page = CUSTOMIZE_PAGE_PORTAL;
}
