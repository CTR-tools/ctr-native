#ifndef ADVENTURE_SLOTS_H
#define ADVENTURE_SLOTS_H

// The card's copy of each profile slot's adventure. A slot without a record is a retail
// adventure; a custom one keeps its record here, outside the retail profile.

#include "AdventureSave.h"
#include "AdventureSession.h"

// `Save` stores the active adventure in a slot (a retail adventure stores nothing) and
// `Load` makes a slot's adventure the active one; false means a custom slot whose rules
// could not be provided.
void AdventureSlots_ResetCard(void);
void AdventureSlots_Clear(int slot);
void AdventureSlots_Save(int slot);
bool AdventureSlots_Load(int slot);

// What the card file keeps of a slot: false when the slot is a retail adventure.
bool AdventureSlots_Record(int slot, struct AdventureSaveRecord *record);
void AdventureSlots_SetRecord(int slot, const struct AdventureSaveRecord *record);

#endif
