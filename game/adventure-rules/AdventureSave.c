#include "AdventureSave.h"
#include <string.h>

void AdventureSave_FromProgress(struct AdventureSaveRecord *record, const struct AdventureProgress *progress)
{
	memset(record, 0, sizeof(*record));
	memcpy(record->granted, progress->granted, sizeof(record->granted));
	memcpy(record->doorOpened, progress->doorOpened, sizeof(record->doorOpened));
	memcpy(record->secrets, progress->secrets, sizeof(record->secrets));
	memcpy(record->arenaLosses, progress->arenaLosses, sizeof(record->arenaLosses));
}

void AdventureSave_ToProgress(const struct AdventureSaveRecord *record, const struct AdventureRules *rules, struct AdventureProgress *progress)
{
	memset(progress, 0, sizeof(*progress));
	for (int event = 0; event < rules->eventCount; event++)
	{
		for (int position = 0; position < ADV_RULES_MAX_POSITIONS; position++)
		{
			if (record->granted[event][position])
			{
				AdventureProgress_Grant(progress, rules, event, position);
			}
		}
	}
	for (int door = 0; door < ADV_RULES_DOOR_COUNT; door++)
	{
		if (record->doorOpened[door])
		{
			AdventureProgress_OpenDoor(progress, door);
		}
	}
	memcpy(progress->secrets, record->secrets, sizeof(progress->secrets));
	memcpy(progress->arenaLosses, record->arenaLosses, sizeof(progress->arenaLosses));
}

int AdventureSave_EncodedSize(int version)
{
	switch (version)
	{
	case ADV_SAVE_VERSION_REWARDS: return ADV_SAVE_REWARDS_ENCODED_SIZE;
	case ADV_SAVE_VERSION_SECRETS:
	case ADV_SAVE_VERSION_LOSSES: return ADV_SAVE_LOSSES_ENCODED_SIZE;
	case ADV_SAVE_VERSION: return ADV_SAVE_ENCODED_SIZE;
	default: return 0;
	}
}

static uint8_t *AdventureSave_PutText(uint8_t *cursor, const char *text)
{
	memset(cursor, 0, NATIVE_ADVENTURE_TEXT_SIZE);
	memcpy(cursor, text, strlen(text));
	return cursor + NATIVE_ADVENTURE_TEXT_SIZE;
}

void AdventureSave_Encode(const struct AdventureSaveRecord *record, uint8_t out[ADV_SAVE_ENCODED_SIZE])
{
	uint8_t *cursor = out;
	*cursor++ = ADV_SAVE_VERSION;
	for (int byte = 0; byte < 4; byte++)
	{
		*cursor++ = (uint8_t)(record->rulesDigest >> (8 * byte));
	}
	*cursor++ = (uint8_t)record->summary.trophies;
	*cursor++ = (uint8_t)record->summary.keys;
	*cursor++ = (uint8_t)record->summary.relics;
	*cursor++ = (uint8_t)record->summary.percent;
	for (int event = 0; event < ADV_RULES_MAX_EVENTS; event++)
	{
		for (int position = 0; position < ADV_RULES_MAX_POSITIONS; position++)
		{
			*cursor++ = record->granted[event][position] ? 1 : 0;
		}
	}
	for (int door = 0; door < ADV_RULES_DOOR_COUNT; door++)
	{
		*cursor++ = record->doorOpened[door] ? 1 : 0;
	}
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		for (int portal = 0; portal < ADV_RULES_PORTAL_LOOKUP_COUNT; portal++)
		{
			const struct AdventureSecrets *secrets = &record->secrets[hub][portal];
			const int losses = portal == ADV_RULES_ARENA_PORTAL ? record->arenaLosses[hub] : 0;
			*cursor++ = (uint8_t)((losses << ADV_SAVE_LOSS_SHIFT) | (secrets->destination ? ADV_SAVE_SECRET_DESTINATION : 0) |
			                      (secrets->rewards ? ADV_SAVE_SECRET_REWARDS : 0));
		}
	}
	*cursor++ = record->origin.randomized ? 1 : 0;
	cursor = AdventureSave_PutText(cursor, record->origin.details.name);
	AdventureSave_PutText(cursor, record->origin.details.author);
}

static bool AdventureSave_ReadFlag(const uint8_t **cursor, bool *flag)
{
	uint8_t value = *(*cursor)++;
	*flag = value == 1;
	return value <= 1;
}

static bool AdventureSave_ReadText(const uint8_t **cursor, char text[NATIVE_ADVENTURE_TEXT_SIZE])
{
	memcpy(text, *cursor, NATIVE_ADVENTURE_TEXT_SIZE);
	*cursor += NATIVE_ADVENTURE_TEXT_SIZE;
	return memchr(text, '\0', NATIVE_ADVENTURE_TEXT_SIZE) != NULL;
}

bool AdventureSave_Decode(struct AdventureSaveRecord *record, const uint8_t *in)
{
	const uint8_t *cursor = in;
	memset(record, 0, sizeof(*record));
	const int version = *cursor++;
	if (AdventureSave_EncodedSize(version) == 0)
	{
		return false;
	}
	for (int byte = 0; byte < 4; byte++)
	{
		record->rulesDigest |= (uint32_t)*cursor++ << (8 * byte);
	}
	record->summary.trophies = *cursor++;
	record->summary.keys = *cursor++;
	record->summary.relics = *cursor++;
	record->summary.percent = *cursor++;
	for (int event = 0; event < ADV_RULES_MAX_EVENTS; event++)
	{
		for (int position = 0; position < ADV_RULES_MAX_POSITIONS; position++)
		{
			if (!AdventureSave_ReadFlag(&cursor, &record->granted[event][position]))
			{
				return false;
			}
		}
	}
	for (int door = 0; door < ADV_RULES_DOOR_COUNT; door++)
	{
		if (!AdventureSave_ReadFlag(&cursor, &record->doorOpened[door]))
		{
			return false;
		}
	}
	for (int hub = 0; version >= ADV_SAVE_VERSION_SECRETS && hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		for (int portal = 0; portal < ADV_RULES_PORTAL_LOOKUP_COUNT; portal++)
		{
			uint8_t value = *cursor++;
			if (version >= ADV_SAVE_VERSION_LOSSES && portal == ADV_RULES_ARENA_PORTAL)
			{
				record->arenaLosses[hub] = value >> ADV_SAVE_LOSS_SHIFT;
				if (record->arenaLosses[hub] > ADV_SAVE_MAX_LOSSES)
				{
					return false;
				}
				value &= (1 << ADV_SAVE_LOSS_SHIFT) - 1;
			}
			if (value > ADV_SAVE_SECRET_DESTINATION + ADV_SAVE_SECRET_REWARDS)
			{
				return false;
			}
			record->secrets[hub][portal] = (struct AdventureSecrets){
				.destination = (value & ADV_SAVE_SECRET_DESTINATION) != 0,
				.rewards = (value & ADV_SAVE_SECRET_REWARDS) != 0,
			};
		}
	}
	return version < ADV_SAVE_VERSION ||
	       (AdventureSave_ReadFlag(&cursor, &record->origin.randomized) && AdventureSave_ReadText(&cursor, record->origin.details.name) &&
	        AdventureSave_ReadText(&cursor, record->origin.details.author));
}
