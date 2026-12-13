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

// Save and Clear stage one slot before the menu edits the profile. The main card write
// publishes the rules or restores the previous profile through FinishWrite.
void AdventureSlots_ResetCard(void);
void AdventureSlots_Clear(int slot);
bool AdventureSlots_Save(int slot);
void AdventureSlots_FinishWrite(bool committed);
// Checkpoints pair this pointer-free slot table with the resident profile buffer.
// A queued write also owns a staged file, so wait for it to finish first.
bool AdventureSlots_WritePending(void);
void *AdventureSlots_State(void);
int AdventureSlots_StateSize(void);
enum AdventureSlotLoad AdventureSlots_Load(int slot);

// Where a slot's custom adventure came from; NULL when the slot is a retail adventure.
const struct AdventureOrigin *AdventureSlots_Origin(int slot);

// What the card file keeps of a slot: false when the slot is a retail adventure.
bool AdventureSlots_Record(int slot, struct AdventureSaveRecord *record);

// A listed slot's counts and percent, given the reward bits of its profile.
void AdventureSlots_Summary(int slot, const u32 *rewards, struct AdventureSummary *summary);
void AdventureSlots_SetRecord(int slot, const struct AdventureSaveRecord *record);

#endif
