#ifndef ADVENTURE_SAVE_H
#define ADVENTURE_SAVE_H

// What a custom adventure slot keeps in its card file: what the player has collected, its
// summary and origin for the profile list, and a fingerprint of the slot's rules file. The rules themselves live in that file.

#include "AdventureProgress.h"

#include <platform/adventure-rules/native_adventure_details.h>

enum
{
	// Version 1 ends before the portals' secrets.
	ADV_SAVE_VERSION_REWARDS = 1,
	ADV_SAVE_VERSION_SECRETS = 2,
	ADV_SAVE_VERSION_LOSSES = 3,
	// Up to version 3 nothing tells where the adventure came from.
	ADV_SAVE_VERSION = 4,
	// The upper nibble of each arena portal's secrets byte stores its loss count.
	ADV_SAVE_LOSS_SHIFT = 4,
	ADV_SAVE_MAX_LOSSES = 10,
	// A portal's secrets share a byte.
	ADV_SAVE_SECRET_DESTINATION = 1,
	ADV_SAVE_SECRET_REWARDS = 2,
	// Little-endian numbers; the portal bytes combine secrets and arena losses.
	ADV_SAVE_SUMMARY_SIZE = 4,
	ADV_SAVE_REWARDS_ENCODED_SIZE = 1 + 4 + ADV_SAVE_SUMMARY_SIZE + ADV_RULES_MAX_EVENTS * ADV_RULES_MAX_POSITIONS + ADV_RULES_DOOR_COUNT,
	ADV_SAVE_LOSSES_ENCODED_SIZE = ADV_SAVE_REWARDS_ENCODED_SIZE + LOAD_ADV_HUB_COUNT * ADV_RULES_PORTAL_LOOKUP_COUNT,
	ADV_SAVE_ENCODED_SIZE = ADV_SAVE_LOSSES_ENCODED_SIZE + 1 + 2 * NATIVE_ADVENTURE_TEXT_SIZE,
};

// Where a custom adventure's rules came from.
struct AdventureOrigin
{
	// Randomized, and not customized since.
	bool randomized;
	struct NativeAdventureDetails details;
};

struct AdventureSaveRecord
{
	// So a rules file edited behind the save is noticed instead of misread.
	uint32_t rulesDigest;
	// Kept so the profile list needs no rules file; each figure fits a byte.
	struct AdventureSummary summary;
	// Collected positions by event index, and doors the player has seen open.
	bool granted[ADV_RULES_MAX_EVENTS][ADV_RULES_MAX_POSITIONS];
	bool doorOpened[ADV_RULES_DOOR_COUNT];
	struct AdventureSecrets secrets[LOAD_ADV_HUB_COUNT][ADV_RULES_PORTAL_LOOKUP_COUNT];
	s8 arenaLosses[LOAD_ADV_HUB_COUNT];
	struct AdventureOrigin origin;
};

// Leaves the digest at 0 for whoever writes the rules file, and the summary and origin empty.
void AdventureSave_FromProgress(struct AdventureSaveRecord *record, const struct AdventureProgress *progress);

// Rebuilds the progress, with its totals, against the slot's rules.
void AdventureSave_ToProgress(const struct AdventureSaveRecord *record, const struct AdventureRules *rules, struct AdventureProgress *progress);

// The bytes a record of a version takes; 0 for an unknown one.
int AdventureSave_EncodedSize(int version);

// Writes ADV_SAVE_ENCODED_SIZE bytes.
void AdventureSave_Encode(const struct AdventureSaveRecord *record, uint8_t out[ADV_SAVE_ENCODED_SIZE]);

// False for an unknown version or a value out of range. The first byte is the version,
// which tells how many follow.
bool AdventureSave_Decode(struct AdventureSaveRecord *record, const uint8_t *in);

#endif
