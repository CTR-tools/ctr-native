#ifndef ADVENTURE_SLOTS_H
#define ADVENTURE_SLOTS_H

// The card's copy of each profile slot's adventure. A slot without a record is a retail
// adventure; a custom one keeps its record here, outside the retail profile.

#include "AdventureSave.h"
#include "AdventureSession.h"

enum AdventureSlotLoad
{
	ADV_SLOT_LOADED,
	ADV_SLOT_RULES_MISSING,
	ADV_SLOT_RULES_CHANGED,
	// The rules file is invalid, unreadable or needs a track that is not installed.
	ADV_SLOT_RULES_UNUSABLE,
};

// `Save` stores the active adventure in a slot and writes the slot's rules file; false when
// that file cannot be written, and the slot is then unchanged. A retail adventure has no
// file, so saving one, like `Clear`, deletes whatever the slot had. `Load` makes a slot's
// adventure the active one; a failed load changes nothing, so a custom slot is never
// played under other rules.
void AdventureSlots_ResetCard(void);
void AdventureSlots_Clear(int slot);
bool AdventureSlots_Save(int slot);
enum AdventureSlotLoad AdventureSlots_Load(int slot);

// What the card file keeps of a slot: false when the slot is a retail adventure.
bool AdventureSlots_Record(int slot, struct AdventureSaveRecord *record);

// A listed slot's counts and percent, given the reward bits of its profile.
void AdventureSlots_Summary(int slot, const u32 *rewards, struct AdventureSummary *summary);
void AdventureSlots_SetRecord(int slot, const struct AdventureSaveRecord *record);

#endif
