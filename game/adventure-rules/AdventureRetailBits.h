#ifndef ADVENTURE_RETAIL_BITS_H
#define ADVENTURE_RETAIL_BITS_H

// Maps retail adventure reward bits (AdvProgress.rewards) to event positions, so the
// retail save and the rules model describe the same progress.

#include "AdventureProgress.h"

// Retail reward bit of an event position, or -1 when retail has no bit for it.
int AdventureRetailBits_Bit(const struct AdventureEvent *event, int position);

void AdventureRetailBits_ReadProgress(const u32 *rewards, const struct AdventureRules *rules, struct AdventureProgress *progress);

#endif
