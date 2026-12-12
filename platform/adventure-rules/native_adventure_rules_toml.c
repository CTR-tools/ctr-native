#include <platform/adventure-rules/native_adventure_rules_toml.h>

#include <track_identity.h>
#include <tomlc17.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define LEN(array) (sizeof(array) / sizeof((array)[0]))

static const char *const s_kindNames[] = {"trophy-race", "ctr-challenge", "relic-race", "boss", "crystal-arena", "gem-cup", "final-boss"};
static const char *const s_colorNames[] = {"red", "green", "blue", "yellow", "purple"};
static const char *const s_rewardNames[] = {
    [ADV_REWARD_KIND_NONE] = "none",
    [ADV_REWARD_KIND_TROPHY] = "trophy",
    [ADV_REWARD_KIND_TOKEN_RED] = "red-token",
    [ADV_REWARD_KIND_TOKEN_GREEN] = "green-token",
    [ADV_REWARD_KIND_TOKEN_BLUE] = "blue-token",
    [ADV_REWARD_KIND_TOKEN_YELLOW] = "yellow-token",
    [ADV_REWARD_KIND_TOKEN_PURPLE] = "purple-token",
    [ADV_REWARD_KIND_RELIC_SAPPHIRE] = "sapphire-relic",
    [ADV_REWARD_KIND_RELIC_GOLD] = "gold-relic",
    [ADV_REWARD_KIND_RELIC_PLATINUM] = "platinum-relic",
    [ADV_REWARD_KIND_KEY] = "key",
    [ADV_REWARD_KIND_GEM_RED] = "red-gem",
    [ADV_REWARD_KIND_GEM_GREEN] = "green-gem",
    [ADV_REWARD_KIND_GEM_BLUE] = "blue-gem",
    [ADV_REWARD_KIND_GEM_YELLOW] = "yellow-gem",
    [ADV_REWARD_KIND_GEM_PURPLE] = "purple-gem",
    [ADV_REWARD_KIND_FINALE] = "finale",
};
static const char *const s_counterNames[] = {"trophies", "hub-trophies", "relics", "gold-relics", "platinum-relics", "keys", "gems", "tokens", "token-color", "event-won"};
static const char *const s_doorNames[] = {"beach-to-gem-stone-valley", "gem-stone-valley-to-cups", "beach-to-glacier-park",
                                          "lost-ruins-to-glacier-park", "glacier-park-to-citadel-city"};

CTR_STATIC_ASSERT(LEN(s_kindNames) == ADV_EVENT_KIND_COUNT);
CTR_STATIC_ASSERT(LEN(s_colorNames) == ADV_RULES_TOKEN_COLOR_COUNT);
CTR_STATIC_ASSERT(LEN(s_rewardNames) == ADV_REWARD_KIND_COUNT);
CTR_STATIC_ASSERT(LEN(s_counterNames) == ADV_COUNTER_COUNT);
CTR_STATIC_ASSERT(LEN(s_doorNames) == ADV_RULES_DOOR_COUNT);

// ---- Decoding ----

struct Decoder
{
	struct NativeAdventureRulesTomlError *error;
	struct AdventureRules *rules;
	const struct NativeTrackRegistry *tracks;
	// The level each portal plays, by hub and portal, or -1 for the track of its own number.
	int16_t destinations[ADV_RULES_HUB_LOOKUP_COUNT][ADV_RULES_PORTAL_LOOKUP_COUNT];
};

static bool Fail(struct Decoder *decoder, const toml_datum_t *at, const char *format, ...)
{
	if (decoder->error != NULL && decoder->error->message[0] == '\0')
	{
		va_list args;
		va_start(args, format);
		vsnprintf(decoder->error->message, sizeof(decoder->error->message), format, args);
		va_end(args);
		decoder->error->line = at != NULL ? at->lineno : 0;
	}
	return false;
}

static bool OnlyKeys(struct Decoder *decoder, toml_datum_t table, const char *const *allowed, int count)
{
	for (int i = 0; i < table.u.tab.size; i++)
	{
		bool known = false;
		for (int j = 0; j < count && !known; j++)
		{
			known = (int)strlen(allowed[j]) == table.u.tab.len[i] && memcmp(allowed[j], table.u.tab.key[i], (size_t)table.u.tab.len[i]) == 0;
		}
		if (!known)
		{
			return Fail(decoder, &table.u.tab.value[i], "unknown field '%.*s'", table.u.tab.len[i], table.u.tab.key[i]);
		}
	}
	return true;
}

// A missing field leaves `value` at its default and succeeds unless `required`.
static bool ReadInt(struct Decoder *decoder, toml_datum_t table, const char *key, int minimum, int maximum, bool required, int *value)
{
	toml_datum_t field = toml_get(table, key);
	if (field.type == TOML_UNKNOWN)
	{
		return !required || Fail(decoder, &table, "missing '%s'", key);
	}
	if (field.type != TOML_INT64 || field.u.int64 < minimum || field.u.int64 > maximum)
	{
		return Fail(decoder, &field, "'%s' must be a number from %d to %d", key, minimum, maximum);
	}
	*value = (int)field.u.int64;
	return true;
}

static bool ReadName(struct Decoder *decoder, toml_datum_t table, const char *key, const char *const *names, int count, bool required, int *value)
{
	toml_datum_t field = toml_get(table, key);
	if (field.type == TOML_UNKNOWN)
	{
		return !required || Fail(decoder, &table, "missing '%s'", key);
	}
	if (field.type == TOML_STRING)
	{
		for (int i = 0; i < count; i++)
		{
			if ((int)strlen(names[i]) == field.u.str.len && memcmp(names[i], field.u.str.ptr, (size_t)field.u.str.len) == 0)
			{
				*value = i;
				return true;
			}
		}
	}
	return Fail(decoder, &field, "'%s' is not a known name", key);
}

// A hub or portal number, counted from 1 in files and from 0 inside.
static bool ReadCoordinate(struct Decoder *decoder, toml_datum_t table, const char *key, int count, int *value)
{
	const bool read = ReadInt(decoder, table, key, 1, count, true, value);
	*value -= 1;
	return read;
}

// The final challenge stands nowhere in particular, so it has no hub or portal.
static bool ReadLocation(struct Decoder *decoder, toml_datum_t table, int kind, int *hub, int *portal)
{
	if (kind == ADV_EVENT_FINAL_BOSS)
	{
		*hub = ADV_HUB_FINAL;
		*portal = 0;
		return toml_get(table, "hub").type == TOML_UNKNOWN && toml_get(table, "portal").type == TOML_UNKNOWN ? true
		       : Fail(decoder, &table, "the final boss has no hub or portal");
	}
	return ReadCoordinate(decoder, table, "hub", LOAD_ADV_HUB_COUNT, hub) && ReadCoordinate(decoder, table, "portal", ADV_RULES_PORTAL_LOOKUP_COUNT, portal);
}

static bool ReadTable(struct Decoder *decoder, toml_datum_t parent, const char *key, bool required, toml_datum_t *table)
{
	*table = toml_get(parent, key);
	if (table->type == TOML_UNKNOWN)
	{
		return !required || Fail(decoder, &parent, "missing '%s'", key);
	}
	return table->type == TOML_TABLE || Fail(decoder, table, "'%s' must be a table", key);
}

static bool ReadEventReference(struct Decoder *decoder, toml_datum_t reference, int *event)
{
	static const char *const keys[] = {"kind", "hub", "portal"};
	int kind = 0, hub = 0, portal = 0;
	if (reference.type != TOML_TABLE || !OnlyKeys(decoder, reference, keys, (int)LEN(keys)) ||
	    !ReadName(decoder, reference, "kind", s_kindNames, ADV_EVENT_KIND_COUNT, true, &kind) || !ReadLocation(decoder, reference, kind, &hub, &portal))
	{
		return reference.type == TOML_TABLE ? false : Fail(decoder, &reference, "'event' must be a table with kind, hub and portal");
	}
	*event = AdventureRules_FindEvent(decoder->rules, kind, hub, portal);
	return *event >= 0 || Fail(decoder, &reference, "no such event");
}

static bool ReadClause(struct Decoder *decoder, toml_datum_t clause, struct AdventureRequirement *requirement)
{
	static const char *const keys[] = {"counter", "amount", "hub", "color", "event"};
	int counter = 0, amount = 0, arg = 0;
	if (clause.type != TOML_TABLE || !OnlyKeys(decoder, clause, keys, (int)LEN(keys)) ||
	    !ReadName(decoder, clause, "counter", s_counterNames, ADV_COUNTER_COUNT, true, &counter))
	{
		return clause.type == TOML_TABLE ? false : Fail(decoder, &clause, "a requirement clause must be a table");
	}
	if (counter == ADV_COUNTER_EVENT_WON)
	{
		toml_datum_t reference;
		amount = 1;
		if (!ReadTable(decoder, clause, "event", true, &reference) || !ReadEventReference(decoder, reference, &arg))
		{
			return false;
		}
	}
	else
	{
		if (!ReadInt(decoder, clause, "amount", 0, INT16_MAX, true, &amount))
		{
			return false;
		}
		if (counter == ADV_COUNTER_HUB_TROPHIES && !ReadCoordinate(decoder, clause, "hub", LOAD_ADV_HUB_COUNT, &arg))
		{
			return false;
		}
		if (counter == ADV_COUNTER_TOKEN_COLOR && !ReadName(decoder, clause, "color", s_colorNames, ADV_RULES_TOKEN_COLOR_COUNT, true, &arg))
		{
			return false;
		}
	}
	return AdventureRules_AddClause(requirement, counter, arg, amount) || Fail(decoder, &clause, "a requirement holds at most %d clauses", ADV_RULES_MAX_CLAUSES);
}

static bool ReadRequirement(struct Decoder *decoder, toml_datum_t owner, struct AdventureRequirement *requirement)
{
	toml_datum_t list = toml_get(owner, "requirement");
	if (list.type == TOML_UNKNOWN)
	{
		return true;
	}
	if (list.type != TOML_ARRAY)
	{
		return Fail(decoder, &list, "'requirement' must be a list of clauses");
	}
	for (int i = 0; i < list.u.arr.size; i++)
	{
		if (!ReadClause(decoder, list.u.arr.elem[i], requirement))
		{
			return false;
		}
	}
	return true;
}

static bool IsString(const toml_datum_t *field)
{
	return field->type == TOML_STRING && (int)strlen(field->u.s) == field->u.str.len;
}

static bool ReadReward(struct Decoder *decoder, toml_datum_t name, uint8_t *reward)
{
	for (int i = 0; IsString(&name) && i < (int)LEN(s_rewardNames); i++)
	{
		if (strcmp(s_rewardNames[i], name.u.s) == 0)
		{
			*reward = (uint8_t)i;
			return true;
		}
	}
	return Fail(decoder, &name, "not a known reward");
}

static bool ReadRewards(struct Decoder *decoder, toml_datum_t event, struct AdventureEvent *out)
{
	toml_datum_t list = toml_get(event, "rewards");
	if (list.type == TOML_UNKNOWN)
	{
		return true;
	}
	if (list.type != TOML_ARRAY || list.u.arr.size > ADV_RULES_MAX_POSITIONS)
	{
		return Fail(decoder, &list, "'rewards' must be a list of at most %d rewards", ADV_RULES_MAX_POSITIONS);
	}
	for (int i = 0; i < list.u.arr.size; i++)
	{
		if (!ReadReward(decoder, list.u.arr.elem[i], &out->positions[i]))
		{
			return false;
		}
	}
	out->positionCount = (uint8_t)list.u.arr.size;
	return true;
}

// A key of the destinations tables: a hub or portal number.
static bool ReadNumberKey(struct Decoder *decoder, toml_datum_t table, int index, int count, int *value)
{
	char *end;
	*value = (int)strtol(table.u.tab.key[index], &end, 10) - 1;
	return (*end == '\0' && *value >= 0 && *value < count) ||
	       Fail(decoder, &table.u.tab.value[index], "'%s' is not a number from 1 to %d", table.u.tab.key[index], count);
}

// [destinations.<hub>] holds one line per portal that plays a track: <portal> = "<identity>".
static bool ReadDestinations(struct Decoder *decoder, toml_datum_t root)
{
	toml_datum_t hubs = toml_get(root, "destinations");
	if (hubs.type != TOML_UNKNOWN && hubs.type != TOML_TABLE)
	{
		return Fail(decoder, &hubs, "'destinations' must be a table of hubs");
	}
	for (int i = 0; i < (hubs.type == TOML_TABLE ? hubs.u.tab.size : 0); i++)
	{
		toml_datum_t portals = hubs.u.tab.value[i];
		int hub = 0;
		if (!ReadNumberKey(decoder, hubs, i, LOAD_ADV_HUB_COUNT, &hub) || (portals.type != TOML_TABLE && !Fail(decoder, &portals, "a hub's destinations must be a table")))
		{
			return false;
		}
		for (int j = 0; j < portals.u.tab.size; j++)
		{
			toml_datum_t field = portals.u.tab.value[j];
			int portal = 0, level = 0;
			if (!ReadNumberKey(decoder, portals, j, ADV_RULES_PORTAL_LOOKUP_COUNT, &portal))
			{
				return false;
			}
			if (!IsString(&field) || !TrackIdentity_Resolve(field.u.s, decoder->tracks, &level))
			{
				return Fail(decoder, &field, "'%s' is not an installed track", IsString(&field) ? field.u.s : "");
			}
			if (!AdventureRules_PortalExists(ADV_EVENT_TROPHY_RACE, hub, portal))
			{
				return Fail(decoder, &field, "no portal plays a track at hub %d, portal %d", hub + 1, portal + 1);
			}
			decoder->destinations[hub][portal] = (int16_t)level;
		}
	}
	return true;
}

static bool ReadEvent(struct Decoder *decoder, toml_datum_t table)
{
	static const char *const keys[] = {"kind", "hub", "portal", "rewards", "requirement"};
	struct AdventureEvent event = {.level = -1};
	int kind = 0, hub = 0, portal = 0;
	if (table.type != TOML_TABLE || !OnlyKeys(decoder, table, keys, (int)LEN(keys)) ||
	    !ReadName(decoder, table, "kind", s_kindNames, ADV_EVENT_KIND_COUNT, true, &kind) || !ReadLocation(decoder, table, kind, &hub, &portal) ||
	    !ReadRewards(decoder, table, &event))
	{
		return table.type == TOML_TABLE ? false : Fail(decoder, &table, "an event must be a table");
	}
	event.kind = (uint8_t)kind;
	event.hub = (int8_t)hub;
	event.portal = (int8_t)portal;
	event.level = decoder->destinations[hub][portal];
	if (event.positionCount > 1 && kind != ADV_EVENT_RELIC_RACE)
	{
		return Fail(decoder, &table, "only relic races have multiple reward positions");
	}
	if (!AdventureRules_Hosts(kind, event.level))
	{
		return Fail(decoder, &table, "missing or incompatible destination for %s", s_kindNames[kind]);
	}
	return AdventureRules_AddEvent(decoder->rules, &event) >= 0 ||
	       Fail(decoder, &table, "too many events, no such portal for a %s, or the portal is taken", s_kindNames[kind]);
}

// Requirements name events, so they are read once every event exists, in file order.
static bool ReadEventRequirements(struct Decoder *decoder, toml_datum_t events)
{
	for (int i = 0; i < events.u.arr.size; i++)
	{
		struct AdventureRequirement parsed = {0};
		toml_datum_t table = events.u.arr.elem[i];
		if (!ReadRequirement(decoder, table, &parsed))
		{
			return false;
		}
		// Older profiles repeated the same activation on both challenges.
		int activation = AdventureRules_Activation(decoder->rules, i);
		struct AdventureRequirement *gate = &decoder->rules->eventRequirement[activation];
		if (gate->clauseCount == 0)
		{
			*gate = parsed;
		}
		else if (parsed.clauseCount && memcmp(gate, &parsed, sizeof(parsed)) != 0)
		{
			return Fail(decoder, &table, "conflicting requirements for one portal activation");
		}
	}
	return true;
}

static bool ReadDoors(struct Decoder *decoder, toml_datum_t root)
{
	static const char *const keys[] = {"door", "requirement"};
	toml_datum_t list = toml_get(root, "door");
	for (int i = 0; i < (list.type == TOML_ARRAY ? list.u.arr.size : 0); i++)
	{
		toml_datum_t table = list.u.arr.elem[i];
		int door = 0;
		if (table.type != TOML_TABLE || !OnlyKeys(decoder, table, keys, (int)LEN(keys)) ||
		    !ReadName(decoder, table, "door", s_doorNames, ADV_RULES_DOOR_COUNT, true, &door) ||
		    !ReadRequirement(decoder, table, &decoder->rules->doors[door].requirement))
		{
			return table.type == TOML_TABLE ? false : Fail(decoder, &table, "a door must be a table");
		}
	}
	return list.type == TOML_UNKNOWN || list.type == TOML_ARRAY || Fail(decoder, &list, "'door' must be a list of tables");
}

static bool ReadHubAccess(struct Decoder *decoder, toml_datum_t root)
{
	static const char *const keys[] = {"hub", "requirement"};
	toml_datum_t list = toml_get(root, "hubAccess");
	for (int i = 0; i < (list.type == TOML_ARRAY ? list.u.arr.size : 0); i++)
	{
		toml_datum_t table = list.u.arr.elem[i];
		int hub = 0;
		if (table.type != TOML_TABLE || !OnlyKeys(decoder, table, keys, (int)LEN(keys)) ||
		    !ReadCoordinate(decoder, table, "hub", LOAD_ADV_HUB_COUNT, &hub) ||
		    !ReadRequirement(decoder, table, &decoder->rules->hubAccess[hub]))
		{
			return table.type == TOML_TABLE ? false : Fail(decoder, &table, "a hub access must be a table");
		}
	}
	return list.type == TOML_UNKNOWN || list.type == TOML_ARRAY || Fail(decoder, &list, "'hubAccess' must be a list of tables");
}

bool NativeAdventureRulesToml_Decode(const char *text, size_t length, const struct NativeTrackRegistry *tracks, struct AdventureRules *rules,
                                     struct NativeAdventureRulesTomlError *error)
{
	static const char *const rootKeys[] = {"schemaVersion", "destinations", "event", "door", "hubAccess"};
	struct Decoder decoder = {.error = error, .rules = rules, .tracks = tracks};
	memset(decoder.destinations, -1, sizeof(decoder.destinations));
	if (error != NULL)
	{
		memset(error, 0, sizeof(*error));
	}
	if (text == NULL || length > NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE)
	{
		return Fail(&decoder, NULL, "the file is missing or too large");
	}
	toml_option_t options = toml_default_option();
	options.check_utf8 = true;
	toml_set_option(options);
	toml_result_t parsed = toml_parse(text, (int)length);
	if (!parsed.ok)
	{
		Fail(&decoder, NULL, "%s", parsed.errmsg);
		toml_free(parsed);
		return false;
	}
	AdventureRules_Clear(rules);
	int version = 0;
	toml_datum_t events = toml_get(parsed.toptab, "event");
	bool ok = OnlyKeys(&decoder, parsed.toptab, rootKeys, (int)LEN(rootKeys)) &&
	          ReadInt(&decoder, parsed.toptab, "schemaVersion", 0, INT16_MAX, true, &version);
	if (ok && version != NATIVE_ADVENTURE_RULES_TOML_VERSION)
	{
		ok = Fail(&decoder, NULL, "schema version %d is not supported", version);
	}
	if (ok && (events.type != TOML_ARRAY || events.u.arr.size == 0))
	{
		ok = Fail(&decoder, NULL, "the adventure has no events");
	}
	ok = ok && ReadDestinations(&decoder, parsed.toptab);
	for (int i = 0; ok && i < events.u.arr.size; i++)
	{
		ok = ReadEvent(&decoder, events.u.arr.elem[i]);
	}
	ok = ok && ReadEventRequirements(&decoder, events) && ReadDoors(&decoder, parsed.toptab) && ReadHubAccess(&decoder, parsed.toptab);
	toml_free(parsed);
	if (ok)
	{
		AdventureRules_RecountPositions(rules);
	}
	return ok;
}

// ---- Encoding ----

struct Writer
{
	char *out;
	size_t capacity;
	size_t length;
	const struct NativeTrackRegistry *tracks;
	// A destination without an identity cannot be written.
	bool failed;
};

static void Put(struct Writer *writer, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	size_t room = writer->length < writer->capacity ? writer->capacity - writer->length : 0;
	int written = vsnprintf(writer->out != NULL ? writer->out + writer->length : NULL, room, format, args);
	va_end(args);
	if (written > 0)
	{
		writer->length += (size_t)written;
	}
}

// Where an event stands; the final challenge has no place to name.
static void PutLocation(struct Writer *writer, const struct AdventureEvent *event, const char *separator)
{
	if (event->kind != ADV_EVENT_FINAL_BOSS)
	{
		Put(writer, "hub = %d%sportal = %d", event->hub + 1, separator, event->portal + 1);
	}
}

static void PutClause(struct Writer *writer, const struct AdventureRules *rules, const struct AdventureClause *clause)
{
	Put(writer, "{ counter = \"%s\"", s_counterNames[clause->counter]);
	if (clause->counter == ADV_COUNTER_EVENT_WON)
	{
		const struct AdventureEvent *event = &rules->events[clause->arg];
		Put(writer, ", event = { kind = \"%s\"%s", s_kindNames[event->kind], event->kind == ADV_EVENT_FINAL_BOSS ? "" : ", ");
		PutLocation(writer, event, ", ");
		Put(writer, " } }");
		return;
	}
	if (clause->counter == ADV_COUNTER_HUB_TROPHIES)
	{
		Put(writer, ", hub = %d", clause->arg + 1);
	}
	else if (clause->counter == ADV_COUNTER_TOKEN_COLOR)
	{
		Put(writer, ", color = \"%s\"", s_colorNames[clause->arg]);
	}
	Put(writer, ", amount = %d }", clause->amount);
}

static void PutRequirement(struct Writer *writer, const struct AdventureRules *rules, const struct AdventureRequirement *requirement)
{
	if (requirement->clauseCount == 0)
	{
		return;
	}
	Put(writer, "requirement = [");
	for (int i = 0; i < requirement->clauseCount; i++)
	{
		Put(writer, i == 0 ? "\n  " : ",\n  ");
		PutClause(writer, rules, &requirement->clauses[i]);
	}
	Put(writer, "\n]\n");
}

// The inside of a TOML basic string; track identities come from user files.
static void PutEscaped(struct Writer *writer, const char *text)
{
	for (; *text != '\0'; text++)
	{
		unsigned char c = (unsigned char)*text;
		if (c == '"' || c == '\\')
		{
			Put(writer, "\\%c", c);
		}
		else if (c < ' ' || c == 0x7f)
		{
			Put(writer, "\\u%04X", c);
		}
		else
		{
			Put(writer, "%c", c);
		}
	}
}

static void PutDestination(struct Writer *writer, int portal, int level)
{
	const char *prefix;
	const char *name;
	if (!TrackIdentity_Of(level, writer->tracks, &prefix, &name))
	{
		writer->failed = true;
		return;
	}
	Put(writer, "%d = \"%s", portal + 1, prefix);
	PutEscaped(writer, name);
	Put(writer, "\"\n");
}

// The level a portal plays, taken from whichever of its events says so; -1 when none does.
static int PortalLevel(const struct AdventureRules *rules, int hub, int portal)
{
	for (int kind = 0; kind < ADV_EVENT_KIND_COUNT; kind++)
	{
		int event = AdventureRules_FindEvent(rules, kind, hub, portal);
		if (event >= 0 && rules->events[event].level >= 0)
		{
			return rules->events[event].level;
		}
	}
	return -1;
}

static void PutDestinations(struct Writer *writer, const struct AdventureRules *rules)
{
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		bool named = false;
		for (int portal = 0; portal < ADV_RULES_PORTAL_LOOKUP_COUNT; portal++)
		{
			const int level = PortalLevel(rules, hub, portal);
			if (level >= 0)
			{
				if (!named)
				{
					Put(writer, "\n[destinations.%d]\n", hub + 1);
					named = true;
				}
				PutDestination(writer, portal, level);
			}
		}
	}
}

static const char *RewardName(uint8_t reward)
{
	return reward < LEN(s_rewardNames) ? s_rewardNames[reward] : s_rewardNames[ADV_REWARD_KIND_NONE];
}

static void PutEvent(struct Writer *writer, const struct AdventureRules *rules, int index)
{
	const struct AdventureEvent *event = &rules->events[index];
	Put(writer, "\n[[event]]\nkind = \"%s\"\n", s_kindNames[event->kind]);
	PutLocation(writer, event, "\n");
	if (event->kind != ADV_EVENT_FINAL_BOSS)
	{
		Put(writer, "\n");
	}
	if (event->positionCount > 0)
	{
		Put(writer, "rewards = [");
		for (int i = 0; i < event->positionCount; i++)
		{
			Put(writer, "%s\"%s\"", i == 0 ? "" : ", ", RewardName(event->positions[i]));
		}
		Put(writer, "]\n");
	}
	PutRequirement(writer, rules, &rules->eventRequirement[index]);
}

size_t NativeAdventureRulesToml_Encode(const struct AdventureRules *rules, const struct NativeTrackRegistry *tracks, char *out, size_t capacity)
{
	struct Writer writer = {.out = out, .capacity = capacity, .tracks = tracks};
	Put(&writer, "# Hubs and portals are numbered from 1. Each event lists its rewards.\n"
	             "# CTR and relic races share one portal activation. Its requirement appears once.\n"
	             "schemaVersion = %d\n",
	    NATIVE_ADVENTURE_RULES_TOML_VERSION);
	PutDestinations(&writer, rules);
	for (int i = 0; i < rules->eventCount; i++)
	{
		PutEvent(&writer, rules, i);
	}
	for (int door = 0; door < ADV_RULES_DOOR_COUNT; door++)
	{
		Put(&writer, "\n[[door]]\ndoor = \"%s\"\n", s_doorNames[door]);
		PutRequirement(&writer, rules, &rules->doors[door].requirement);
	}
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		Put(&writer, "\n[[hubAccess]]\nhub = %d\n", hub + 1);
		PutRequirement(&writer, rules, &rules->hubAccess[hub]);
	}
	if (out != NULL && capacity > 0 && writer.length >= capacity)
	{
		out[capacity - 1] = '\0';
	}
	return writer.failed ? 0 : writer.length;
}

uint32_t NativeAdventureRulesToml_Digest(const char *text, size_t length)
{
	uint32_t hash = 2166136261u;
	for (size_t i = 0; i < length; i++)
	{
		hash = (hash ^ (uint8_t)text[i]) * 16777619u;
	}
	return hash;
}
