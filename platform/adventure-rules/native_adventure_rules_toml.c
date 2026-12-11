#include <platform/adventure-rules/native_adventure_rules_toml.h>

#include <track_identity.h>
#include <tomlc17.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define LEN(array) (sizeof(array) / sizeof((array)[0]))

static const char *const s_hubNames[] = {"gem-stone-valley", "n-sanity-beach", "the-lost-ruins", "glacier-park", "citadel-city", "final"};
static const char *const s_kindNames[] = {"trophy-race", "ctr-challenge", "relic-race", "boss", "crystal-arena", "gem-cup", "final-boss"};
static const char *const s_colorNames[] = {"red", "green", "blue", "yellow", "purple"};
// A reward is written as one name; a token's name carries its color.
static const struct
{
	const char *name;
	uint8_t kind;
	uint8_t color;
} s_rewards[] = {
    {"none", ADV_REWARD_KIND_NONE, 0},          {"trophy", ADV_REWARD_KIND_TROPHY, 0},     {"relic", ADV_REWARD_KIND_RELIC, 0},
    {"key", ADV_REWARD_KIND_KEY, 0},            {"gem", ADV_REWARD_KIND_GEM, 0},           {"finale", ADV_REWARD_KIND_FINALE, 0},
    {"red-token", ADV_REWARD_KIND_TOKEN, 0},    {"green-token", ADV_REWARD_KIND_TOKEN, 1}, {"blue-token", ADV_REWARD_KIND_TOKEN, 2},
    {"yellow-token", ADV_REWARD_KIND_TOKEN, 3}, {"purple-token", ADV_REWARD_KIND_TOKEN, 4},
};
static const char *const s_counterNames[] = {"trophies", "hub-trophies", "relics", "keys", "gems", "tokens", "token-color", "event-won"};
static const char *const s_doorNames[] = {"beach-to-gem-stone-valley", "gem-stone-valley-to-cups", "beach-to-glacier-park",
                                          "lost-ruins-to-glacier-park", "glacier-park-to-citadel-city"};

CTR_STATIC_ASSERT(LEN(s_hubNames) == ADV_RULES_HUB_LOOKUP_COUNT);
CTR_STATIC_ASSERT(LEN(s_kindNames) == ADV_EVENT_KIND_COUNT);
CTR_STATIC_ASSERT(LEN(s_colorNames) == ADV_RULES_TOKEN_COLOR_COUNT);
CTR_STATIC_ASSERT(LEN(s_counterNames) == ADV_COUNTER_COUNT);
CTR_STATIC_ASSERT(LEN(s_doorNames) == ADV_RULES_DOOR_COUNT);

// ---- Decoding ----

struct Decoder
{
	struct NativeAdventureRulesTomlError *error;
	struct AdventureRules *rules;
	const struct NativeTrackRegistry *tracks;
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
	    !ReadName(decoder, reference, "kind", s_kindNames, ADV_EVENT_KIND_COUNT, true, &kind) ||
	    !ReadName(decoder, reference, "hub", s_hubNames, ADV_RULES_HUB_LOOKUP_COUNT, true, &hub) ||
	    !ReadInt(decoder, reference, "portal", 0, ADV_RULES_PORTAL_LOOKUP_COUNT - 1, true, &portal))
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
		if (counter == ADV_COUNTER_HUB_TROPHIES && !ReadName(decoder, clause, "hub", s_hubNames, LOAD_ADV_HUB_COUNT, true, &arg))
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

static bool ReadReward(struct Decoder *decoder, toml_datum_t name, struct AdventureReward *reward)
{
	for (int i = 0; IsString(&name) && i < (int)LEN(s_rewards); i++)
	{
		if (strcmp(s_rewards[i].name, name.u.s) == 0)
		{
			reward->kind = s_rewards[i].kind;
			reward->color = s_rewards[i].color;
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

static bool ReadDestination(struct Decoder *decoder, toml_datum_t event, int16_t *level)
{
	toml_datum_t field = toml_get(event, "destination");
	if (field.type == TOML_UNKNOWN)
	{
		return true;
	}
	if (!IsString(&field))
	{
		return Fail(decoder, &field, "'destination' must be a track identity");
	}
	int resolved = 0;
	if (!TrackIdentity_Resolve(field.u.s, decoder->tracks, &resolved))
	{
		return Fail(decoder, &field, "destination '%s' is not an installed track", field.u.s);
	}
	*level = (int16_t)resolved;
	return true;
}

static bool ReadEvent(struct Decoder *decoder, toml_datum_t table)
{
	static const char *const keys[] = {"kind", "hub", "portal", "pad", "destination", "rewards", "requirement"};
	struct AdventureEvent event = {.pad = -1, .level = -1};
	int kind = 0, hub = 0, portal = 0, pad = -1;
	if (table.type != TOML_TABLE || !OnlyKeys(decoder, table, keys, (int)LEN(keys)) ||
	    !ReadName(decoder, table, "kind", s_kindNames, ADV_EVENT_KIND_COUNT, true, &kind) ||
	    !ReadName(decoder, table, "hub", s_hubNames, ADV_RULES_HUB_LOOKUP_COUNT, true, &hub) ||
	    !ReadInt(decoder, table, "portal", 0, ADV_RULES_PORTAL_LOOKUP_COUNT - 1, true, &portal) ||
	    !ReadInt(decoder, table, "pad", -1, ADV_RULES_PAD_COUNT - 1, false, &pad) || !ReadDestination(decoder, table, &event.level) ||
	    !ReadRewards(decoder, table, &event))
	{
		return table.type == TOML_TABLE ? false : Fail(decoder, &table, "an event must be a table");
	}
	event.kind = (uint8_t)kind;
	event.hub = (int8_t)hub;
	event.portal = (int8_t)portal;
	event.pad = (int8_t)pad;
	return AdventureRules_AddEvent(decoder->rules, &event) >= 0 ||
	       Fail(decoder, &table, "too many events, a destination unfit for a %s, or its portal or pad is already taken", s_kindNames[kind]);
}

// Requirements name events, so they are read once every event exists, in file order.
static bool ReadEventRequirements(struct Decoder *decoder, toml_datum_t events)
{
	for (int i = 0; i < events.u.arr.size; i++)
	{
		if (!ReadRequirement(decoder, events.u.arr.elem[i], &decoder->rules->eventRequirement[i]))
		{
			return false;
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
		    !ReadName(decoder, table, "hub", s_hubNames, LOAD_ADV_HUB_COUNT, true, &hub) ||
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
	static const char *const rootKeys[] = {"schemaVersion", "event", "door", "hubAccess"};
	struct Decoder decoder = {.error = error, .rules = rules, .tracks = tracks};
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

static void PutClause(struct Writer *writer, const struct AdventureRules *rules, const struct AdventureClause *clause)
{
	Put(writer, "{ counter = \"%s\"", s_counterNames[clause->counter]);
	if (clause->counter == ADV_COUNTER_EVENT_WON)
	{
		const struct AdventureEvent *event = &rules->events[clause->arg];
		Put(writer, ", event = { kind = \"%s\", hub = \"%s\", portal = %d } }", s_kindNames[event->kind], s_hubNames[event->hub], event->portal);
		return;
	}
	if (clause->counter == ADV_COUNTER_HUB_TROPHIES)
	{
		Put(writer, ", hub = \"%s\"", s_hubNames[clause->arg]);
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

static void PutDestination(struct Writer *writer, int level)
{
	const char *prefix;
	const char *name;
	if (!TrackIdentity_Of(level, writer->tracks, &prefix, &name))
	{
		writer->failed = true;
		return;
	}
	Put(writer, "destination = \"%s", prefix);
	PutEscaped(writer, name);
	Put(writer, "\"\n");
}

static const char *RewardName(const struct AdventureReward *reward)
{
	for (int i = 0; i < (int)LEN(s_rewards); i++)
	{
		if (s_rewards[i].kind == reward->kind && (reward->kind != ADV_REWARD_KIND_TOKEN || s_rewards[i].color == reward->color))
		{
			return s_rewards[i].name;
		}
	}
	return s_rewards[0].name;
}

static void PutEvent(struct Writer *writer, const struct AdventureRules *rules, int index)
{
	const struct AdventureEvent *event = &rules->events[index];
	Put(writer, "\n[[event]]\nkind = \"%s\"\nhub = \"%s\"\nportal = %d\n", s_kindNames[event->kind], s_hubNames[event->hub], event->portal);
	if (event->pad >= 0)
	{
		Put(writer, "pad = %d\n", event->pad);
	}
	if (event->level >= 0)
	{
		PutDestination(writer, event->level);
	}
	if (event->positionCount > 0)
	{
		Put(writer, "rewards = [");
		for (int i = 0; i < event->positionCount; i++)
		{
			Put(writer, "%s\"%s\"", i == 0 ? "" : ", ", RewardName(&event->positions[i]));
		}
		Put(writer, "]\n");
	}
	PutRequirement(writer, rules, &rules->eventRequirement[index]);
}

size_t NativeAdventureRulesToml_Encode(const struct AdventureRules *rules, const struct NativeTrackRegistry *tracks, char *out, size_t capacity)
{
	struct Writer writer = {.out = out, .capacity = capacity, .tracks = tracks};
	Put(&writer, "# Adventure rules. Events are listed with the reward each position grants; a\n"
	             "# requirement is the list of clauses that must all hold.\n"
	             "schemaVersion = %d\n",
	    NATIVE_ADVENTURE_RULES_TOML_VERSION);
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
		Put(&writer, "\n[[hubAccess]]\nhub = \"%s\"\n", s_hubNames[hub]);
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
