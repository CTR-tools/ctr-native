#include "AdventureSave.h"
#include <stdio.h>
#include <string.h>

void AdventureSave_FromProgress(struct AdventureSaveRecord *record, const char *rulesId, uint32_t rulesDigest,
                                const struct AdventureProgress *progress)
{
	memset(record, 0, sizeof(*record));
	snprintf(record->rulesId, sizeof(record->rulesId), "%.*s", ADV_SAVE_RULES_ID_SIZE - 1, rulesId);
	record->rulesDigest = rulesDigest;
	memcpy(record->granted, progress->granted, sizeof(record->granted));
	memcpy(record->doorOpened, progress->doorOpened, sizeof(record->doorOpened));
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
}

void AdventureSave_Encode(const struct AdventureSaveRecord *record, uint8_t out[ADV_SAVE_ENCODED_SIZE])
{
	uint8_t *cursor = out;
	*cursor++ = ADV_SAVE_VERSION;
	memcpy(cursor, record->rulesId, ADV_SAVE_RULES_ID_SIZE);
	cursor += ADV_SAVE_RULES_ID_SIZE;
	for (int byte = 0; byte < 4; byte++)
	{
		*cursor++ = (uint8_t)(record->rulesDigest >> (8 * byte));
	}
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
}

static bool AdventureSave_ReadFlag(const uint8_t **cursor, bool *flag)
{
	uint8_t value = *(*cursor)++;
	*flag = value == 1;
	return value <= 1;
}

bool AdventureSave_Decode(struct AdventureSaveRecord *record, const uint8_t in[ADV_SAVE_ENCODED_SIZE])
{
	const uint8_t *cursor = in;
	memset(record, 0, sizeof(*record));
	if (*cursor++ != ADV_SAVE_VERSION)
	{
		return false;
	}
	memcpy(record->rulesId, cursor, ADV_SAVE_RULES_ID_SIZE);
	cursor += ADV_SAVE_RULES_ID_SIZE;
	if (record->rulesId[ADV_SAVE_RULES_ID_SIZE - 1] != '\0')
	{
		return false;
	}
	for (int byte = 0; byte < 4; byte++)
	{
		record->rulesDigest |= (uint32_t)*cursor++ << (8 * byte);
	}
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
	return true;
}
