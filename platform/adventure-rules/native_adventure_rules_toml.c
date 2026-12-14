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
static const char *const s_characterNames[] = {
    [CRASH_BANDICOOT] = "crash-bandicoot", [NEO_CORTEX] = "neo-cortex", [TINY_TIGER] = "tiny-tiger",       [COCO_BANDICOOT] = "coco-bandicoot",
    [N_GIN] = "n-gin",                     [DINGODILE] = "dingodile",   [POLAR] = "polar",                 [PURA] = "pura",
    [PINSTRIPE] = "pinstripe",             [PAPU_PAPU] = "papu-papu",   [RIPPER_ROO] = "ripper-roo",       [KOMODO_JOE] = "komodo-joe",
    [N_TROPY] = "n-tropy",                 [PENTA_PENGUIN] = "penta-penguin", [FAKE_CRASH] = "fake-crash", [NITROS_OXIDE] = "nitros-oxide",
};

CTR_STATIC_ASSERT(LEN(s_kindNames) == ADV_EVENT_KIND_COUNT);
CTR_STATIC_ASSERT(LEN(s_colorNames) == ADV_RULES_TOKEN_COLOR_COUNT);
CTR_STATIC_ASSERT(LEN(s_rewardNames) == ADV_REWARD_KIND_COUNT);
CTR_STATIC_ASSERT(LEN(s_counterNames) == ADV_COUNTER_COUNT);
CTR_STATIC_ASSERT(LEN(s_doorNames) == ADV_RULES_DOOR_COUNT);
CTR_STATIC_ASSERT(LEN(s_characterNames) == NITROS_OXIDE + 1);

// ---- Decoding ----

struct Decoder
{
	struct NativeAdventureRulesError *error;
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

// The parser puts the line in front of its message.
static bool FailToParse(struct Decoder *decoder, const char *message)
{
	int line = 0;
	int prefix = 0;
	if (sscanf(message, "(line %d) %n", &line, &prefix) != 1)
	{
		prefix = 0;
	}
	return Fail(decoder, &(toml_datum_t){.lineno = line}, "%s", message + prefix);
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

// A missing field is false.
static bool ReadFlag(struct Decoder *decoder, toml_datum_t table, const char *key, bool *value)
{
	const toml_datum_t field = toml_get(table, key);
	if (field.type != TOML_UNKNOWN && field.type != TOML_BOOLEAN)
	{
		return Fail(decoder, &field, "'%s' must be true or false", key);
	}
	*value = field.type == TOML_BOOLEAN && field.u.boolean;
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

// The rematch always belongs to Oxide's garage.
static bool ReadLocation(struct Decoder *decoder, toml_datum_t table, int kind, int *hub, int *portal)
{
	if (kind == ADV_EVENT_FINAL_BOSS)
	{
		*hub = ADV_HUB_GEM_STONE_VALLEY;
		*portal = ADV_RULES_OXIDE_PORTAL;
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

static bool ReadRequirement(struct Decoder *decoder, toml_datum_t owner, const char *key, struct AdventureRequirement *requirement)
{
	toml_datum_t list = toml_get(owner, key);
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
	// A position always gives something, so "none" has no name.
	for (int i = ADV_REWARD_KIND_TROPHY; IsString(&name) && i < (int)LEN(s_rewardNames); i++)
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

// Who waits in a garage; the hub's original boss unless named. A custom character is not looked
// for here: one that is not installed leaves its place to "boss".
static bool ReadBoss(struct Decoder *decoder, toml_datum_t table, struct AdventureBoss *boss)
{
	int character = boss->character;
	int armed = AdventureRules_BossCharacter(boss->weapons);
	if (!ReadName(decoder, table, "boss", s_characterNames, LEN(s_characterNames), false, &character) ||
	    !ReadName(decoder, table, "weapons", s_characterNames, LEN(s_characterNames), false, &armed))
	{
		return false;
	}
	const int weapons = AdventureRules_OriginalBoss(&(struct AdventureBoss){.character = (uint8_t)armed});
	if (weapons == ADV_BOSS_NONE)
	{
		return Fail(decoder, &table, "'%s' has no boss weapons", s_characterNames[armed]);
	}
	*boss = (struct AdventureBoss){.character = (uint8_t)character, .weapons = (uint8_t)weapons};
	const toml_datum_t custom = toml_get(table, "custom-boss");
	if (custom.type == TOML_UNKNOWN)
	{
		return true;
	}
	if (!IsString(&custom) || custom.u.str.len == 0 || custom.u.str.len >= (int)sizeof(boss->custom))
	{
		return Fail(decoder, &custom, "'custom-boss' must name a character");
	}
	memcpy(boss->custom, custom.u.s, (size_t)custom.u.str.len);
	return true;
}

static bool ReadTrack(struct Decoder *decoder, toml_datum_t track, int16_t *out)
{
	int level;
	if (!IsString(&track) || !TrackIdentity_Resolve(track.u.s, decoder->tracks, &level))
	{
		const size_t prefix = strlen(TRACK_IDENTITY_CUSTOM_PREFIX);
		if (decoder->error != NULL && IsString(&track) && strncmp(track.u.s, TRACK_IDENTITY_CUSTOM_PREFIX, prefix) == 0)
		{
			snprintf(decoder->error->missingTrack, sizeof(decoder->error->missingTrack), "%s", track.u.s + prefix);
		}
		return Fail(decoder, &track, "invalid track '%s'", IsString(&track) ? track.u.s : "");
	}
	*out = (int16_t)level;
	return true;
}

static bool ReadDestination(struct Decoder *decoder, toml_datum_t table, int16_t *level)
{
	toml_datum_t track = toml_get(table, "track");
	return track.type == TOML_UNKNOWN || ReadTrack(decoder, track, level);
}

static bool ReadCupTracks(struct Decoder *decoder, toml_datum_t table, int16_t tracks[ADV_RULES_CUP_RACE_COUNT])
{
	toml_datum_t list = toml_get(table, "tracks");
	if (list.type != TOML_ARRAY || list.u.arr.size != ADV_RULES_CUP_RACE_COUNT)
	{
		return Fail(decoder, &table, "'tracks' must be a list of %d tracks", ADV_RULES_CUP_RACE_COUNT);
	}
	for (int race = 0; race < ADV_RULES_CUP_RACE_COUNT; race++)
	{
		if (!ReadTrack(decoder, list.u.arr.elem[race], &tracks[race]))
		{
			return false;
		}
		if (!AdventureRules_Hosts(ADV_EVENT_TROPHY_RACE, tracks[race]))
		{
			return Fail(decoder, &list.u.arr.elem[race], "a gem cup cannot race on '%s'", list.u.arr.elem[race].u.s);
		}
	}
	return true;
}

// What a portal plays, and who waits there when it is a garage.
static bool ReadPortalContents(struct Decoder *decoder, toml_datum_t table, int hub, int id)
{
	static const char *const trackKeys[] = {"hub", "id", "track", "main", "challenge"};
	static const char *const cupKeys[] = {"hub", "id", "cup", "tracks", "main", "challenge"};
	static const char *const garageKeys[] = {"hub", "id", "track", "boss", "custom-boss", "weapons", "main", "challenge"};
	struct AdventureRules *rules = decoder->rules;
	int16_t *level = &rules->portals[hub][id].level;
	if (AdventureRules_PortalExists(ADV_EVENT_BOSS, hub, id))
	{
		return OnlyKeys(decoder, table, garageKeys, (int)LEN(garageKeys)) && ReadDestination(decoder, table, level) &&
		       ReadBoss(decoder, table, &rules->bosses[hub]);
	}
	if (!AdventureRules_PortalExists(ADV_EVENT_TROPHY_RACE, hub, id))
	{
		return Fail(decoder, &table, "unknown portal");
	}
	if (toml_get(table, "cup").type == TOML_UNKNOWN)
	{
		return OnlyKeys(decoder, table, trackKeys, (int)LEN(trackKeys)) && ReadDestination(decoder, table, level);
	}
	int cup = 0;
	if (!OnlyKeys(decoder, table, cupKeys, (int)LEN(cupKeys)) || !ReadName(decoder, table, "cup", s_colorNames, ADV_REWARD_GEM_COUNT, true, &cup))
	{
		return false;
	}
	*level = (int16_t)AdventureRules_CupLevel(cup);
	return ReadCupTracks(decoder, table, rules->cupTracks[cup]);
}

// Read portals after the events, so either activation can reference any event.
static bool ReadPortals(struct Decoder *decoder, toml_datum_t root)
{
	bool seen[LOAD_ADV_HUB_COUNT][ADV_RULES_PORTAL_LOOKUP_COUNT] = {0};
	toml_datum_t list = toml_get(root, "portal");
	if (list.type != TOML_UNKNOWN && list.type != TOML_ARRAY)
	{
		return Fail(decoder, &list, "'portal' must be a list of tables");
	}
	for (int i = 0; list.type == TOML_ARRAY && i < list.u.arr.size; i++)
	{
		toml_datum_t table = list.u.arr.elem[i];
		int hub = 0, id = 0;
		if (table.type != TOML_TABLE || !ReadCoordinate(decoder, table, "hub", LOAD_ADV_HUB_COUNT, &hub) ||
		    !ReadCoordinate(decoder, table, "id", ADV_RULES_PORTAL_LOOKUP_COUNT, &id))
		{
			return table.type == TOML_TABLE ? false : Fail(decoder, &table, "a portal must be a table");
		}
		if (seen[hub][id])
		{
			return Fail(decoder, &table, "duplicate portal");
		}
		seen[hub][id] = true;
		struct AdventurePortal *portal = &decoder->rules->portals[hub][id];
		if (!ReadPortalContents(decoder, table, hub, id) || !ReadRequirement(decoder, table, "main", &portal->access[ADV_ACTIVATION_MAIN]) ||
		    !ReadRequirement(decoder, table, "challenge", &portal->access[ADV_ACTIVATION_CHALLENGE]))
		{
			return false;
		}
	}
	return true;
}

static bool ReadEvent(struct Decoder *decoder, toml_datum_t table)
{
	static const char *const keys[] = {"kind", "hub", "portal", "rewards"};
	struct AdventureEvent event = {0};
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
	if (event.positionCount > 1 && kind != ADV_EVENT_RELIC_RACE)
	{
		return Fail(decoder, &table, "only relic races have multiple reward positions");
	}
	return AdventureRules_AddEvent(decoder->rules, &event) >= 0 ||
	       Fail(decoder, &table, "too many events, no such portal for a %s, or the portal is taken", s_kindNames[kind]);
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
		    !ReadRequirement(decoder, table, "requirement", &decoder->rules->doors[door].requirement))
		{
			return table.type == TOML_TABLE ? false : Fail(decoder, &table, "a door must be a table");
		}
	}
	return list.type == TOML_UNKNOWN || list.type == TOML_ARRAY || Fail(decoder, &list, "'door' must be a list of tables");
}

// A missing detail is fine.
static bool ReadDetail(struct Decoder *decoder, toml_datum_t root, const char *key, char *out)
{
	const toml_datum_t field = toml_get(root, key);
	if (field.type == TOML_UNKNOWN)
	{
		return true;
	}
	if (!IsString(&field) || field.u.str.len >= NATIVE_ADVENTURE_TEXT_SIZE)
	{
		return Fail(decoder, &field, "'%s' must be a text of at most %d bytes", key, NATIVE_ADVENTURE_TEXT_SIZE - 1);
	}
	memcpy(out, field.u.s, (size_t)field.u.str.len + 1);
	return true;
}

bool NativeAdventureRulesToml_Decode(const char *text, size_t length, const struct NativeTrackRegistry *tracks, struct AdventureRules *rules,
                                     struct NativeAdventureDetails *details, struct NativeAdventureRulesError *error)
{
	static const char *const rootKeys[] = {"name", "author", "schemaVersion", "one-lap-cups", "portal", "event", "door"};
	struct Decoder decoder = {.error = error, .rules = rules, .tracks = tracks};
	memset(details, 0, sizeof(*details));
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
		FailToParse(&decoder, parsed.errmsg);
		toml_free(parsed);
		return false;
	}
	AdventureRules_Clear(rules);
	int version = 0;
	toml_datum_t events = toml_get(parsed.toptab, "event");
	bool ok = ReadDetail(&decoder, parsed.toptab, "name", details->name) && ReadDetail(&decoder, parsed.toptab, "author", details->author) &&
	          OnlyKeys(&decoder, parsed.toptab, rootKeys, (int)LEN(rootKeys)) &&
	          ReadInt(&decoder, parsed.toptab, "schemaVersion", 0, INT16_MAX, true, &version) &&
	          ReadFlag(&decoder, parsed.toptab, "one-lap-cups", &rules->oneLapCups);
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
	ok = ok && ReadPortals(&decoder, parsed.toptab) && ReadDoors(&decoder, parsed.toptab);
	for (int i = 0; ok && i < rules->eventCount; i++)
	{
		const struct AdventureEvent *event = &rules->events[i];
		if (!AdventureRules_Hosts(event->kind, rules->portals[event->hub][event->portal].level))
		{
			ok = Fail(&decoder, &events.u.arr.elem[i], "missing or incompatible destination for %s", s_kindNames[event->kind]);
		}
	}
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

static void PutRequirement(struct Writer *writer, const struct AdventureRules *rules, const char *key, const struct AdventureRequirement *requirement)
{
	if (requirement->clauseCount == 0)
	{
		return;
	}
	Put(writer, "%s = [", key);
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

static void PutTrack(struct Writer *writer, int level)
{
	const char *prefix;
	const char *name;
	if (!TrackIdentity_Of(level, writer->tracks, &prefix, &name))
	{
		writer->failed = true;
		return;
	}
	Put(writer, "\"%s", prefix);
	PutEscaped(writer, name);
	Put(writer, "\"");
}

static void PutDestination(struct Writer *writer, const struct AdventureRules *rules, int level)
{
	const int cup = AdventureRules_CupOfLevel(level);
	if (cup < 0)
	{
		Put(writer, "track = ");
		PutTrack(writer, level);
		Put(writer, "\n");
		return;
	}
	Put(writer, "cup = \"%s\"\ntracks = [", s_colorNames[cup]);
	for (int race = 0; race < ADV_RULES_CUP_RACE_COUNT; race++)
	{
		Put(writer, race == 0 ? "" : ", ");
		PutTrack(writer, rules->cupTracks[cup][race]);
	}
	Put(writer, "]\n");
}

static void PutBoss(struct Writer *writer, const struct AdventureBoss *boss)
{
	Put(writer, "boss = \"%s\"\n", s_characterNames[boss->character]);
	if (boss->custom[0] != '\0')
	{
		Put(writer, "custom-boss = \"");
		PutEscaped(writer, boss->custom);
		Put(writer, "\"\n");
	}
	Put(writer, "weapons = \"%s\"\n", s_characterNames[AdventureRules_BossCharacter(boss->weapons)]);
}

static void PutPortals(struct Writer *writer, const struct AdventureRules *rules)
{
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		for (int id = 0; id < ADV_RULES_PORTAL_LOOKUP_COUNT; id++)
		{
			const struct AdventurePortal *portal = &rules->portals[hub][id];
			const struct AdventureRequirement *mainGate = &portal->access[ADV_ACTIVATION_MAIN];
			const struct AdventureRequirement *challenge = &portal->access[ADV_ACTIVATION_CHALLENGE];
			if (portal->level < 0 && !mainGate->clauseCount && !challenge->clauseCount)
			{
				continue;
			}
			Put(writer, "\n[[portal]]\nhub = %d\nid = %d\n", hub + 1, id + 1);
			if (portal->level >= 0)
			{
				PutDestination(writer, rules, portal->level);
			}
			if (AdventureRules_PortalExists(ADV_EVENT_BOSS, hub, id))
			{
				PutBoss(writer, &rules->bosses[hub]);
			}
			PutRequirement(writer, rules, "main", mainGate);
			PutRequirement(writer, rules, "challenge", challenge);
		}
	}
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
			Put(writer, "%s\"%s\"", i == 0 ? "" : ", ", s_rewardNames[event->positions[i]]);
		}
		Put(writer, "]\n");
	}
}

static void PutDetail(struct Writer *writer, const char *key, const char *text)
{
	if (text[0] != '\0')
	{
		Put(writer, "%s = \"", key);
		PutEscaped(writer, text);
		Put(writer, "\"\n");
	}
}

size_t NativeAdventureRulesToml_EncodeDetails(const struct NativeAdventureDetails *details, char *out, size_t capacity)
{
	struct Writer writer = {.out = out, .capacity = capacity};
	PutDetail(&writer, "name", details->name);
	PutDetail(&writer, "author", details->author);
	return writer.length;
}

size_t NativeAdventureRulesToml_Encode(const struct AdventureRules *rules, const struct NativeTrackRegistry *tracks, char *out, size_t capacity)
{
	struct Writer writer = {.out = out, .capacity = capacity, .tracks = tracks};
	Put(&writer, "# Hubs and portals are numbered from 1. Each event lists its rewards.\n"
	             "# CTR and relic races share the challenge gate. A trophy race opens first when present.\n"
	             "schemaVersion = %d\n",
	    NATIVE_ADVENTURE_RULES_TOML_VERSION);
	if (rules->oneLapCups)
	{
		Put(&writer, "one-lap-cups = true\n");
	}
	PutPortals(&writer, rules);
	for (int i = 0; i < rules->eventCount; i++)
	{
		PutEvent(&writer, rules, i);
	}
	for (int door = 0; door < ADV_RULES_DOOR_COUNT; door++)
	{
		Put(&writer, "\n[[door]]\ndoor = \"%s\"\n", s_doorNames[door]);
		PutRequirement(&writer, rules, "requirement", &rules->doors[door].requirement);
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
