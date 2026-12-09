#ifndef ADVENTURE_SAVE_H
#define ADVENTURE_SAVE_H

// What a custom adventure slot keeps next to its card file: which rules file the
// adventure was created from, and what the player has collected under it. The rules
// themselves live in that file, so a slot never carries a second copy of them.

#include "AdventureProgress.h"

enum
{
	ADV_SAVE_VERSION = 1,
	ADV_SAVE_RULES_ID_SIZE = 33,
	// One byte per field, little-endian numbers, no packing.
	ADV_SAVE_ENCODED_SIZE = 1 + ADV_SAVE_RULES_ID_SIZE + 4 + ADV_RULES_MAX_EVENTS * ADV_RULES_MAX_POSITIONS + ADV_RULES_DOOR_COUNT,
};

struct AdventureSaveRecord
{
	// Names the rules file of this adventure, and fingerprints its contents so a file
	// edited behind the save is noticed instead of misread.
	char rulesId[ADV_SAVE_RULES_ID_SIZE];
	uint32_t rulesDigest;
	// Collected positions by event index, and doors the player has seen open.
	bool granted[ADV_RULES_MAX_EVENTS][ADV_RULES_MAX_POSITIONS];
	bool doorOpened[ADV_RULES_DOOR_COUNT];
};

void AdventureSave_FromProgress(struct AdventureSaveRecord *record, const char *rulesId, uint32_t rulesDigest,
                                const struct AdventureProgress *progress);

// Rebuilds the progress, with its totals, against the rules the record names.
void AdventureSave_ToProgress(const struct AdventureSaveRecord *record, const struct AdventureRules *rules, struct AdventureProgress *progress);

// Writes ADV_SAVE_ENCODED_SIZE bytes.
void AdventureSave_Encode(const struct AdventureSaveRecord *record, uint8_t out[ADV_SAVE_ENCODED_SIZE]);

// False for another version, an id without terminator, or a flag byte that is not 0 or 1.
bool AdventureSave_Decode(struct AdventureSaveRecord *record, const uint8_t in[ADV_SAVE_ENCODED_SIZE]);

#endif
