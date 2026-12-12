#ifndef ADVENTURE_RETAIL_BITS_H
#define ADVENTURE_RETAIL_BITS_H

// Maps retail adventure reward bits (AdvProgress.rewards) to event positions, so the
// retail save and the rules model describe the same progress.

#include "AdventureProgress.h"

// Retail reward bit of an event position, or -1 when retail has no bit for it.
int AdventureRetailBits_Bit(const struct AdventureRules *rules, int index, int position);

void AdventureRetailBits_ReadProgress(const u32 *rewards, const struct AdventureRules *rules, struct AdventureProgress *progress);

// Retail marks a door opened in the story reward word. Opening either door to Glacier Park
// marks both, as the game always did.
void AdventureRetailBits_OpenDoor(u32 *rewards, int door);

// Sets the reward bits of one position. Oxide's wins also set the story flags the game
// keeps for them.
void AdventureRetailBits_Grant(u32 *rewards, const struct AdventureRules *rules, int index, int position);

// The retail completion percent of a reward word array: two points per relic and trophy,
// one per key, token, gem and purple token, Oxide's wins and the all-gold bonus.
int AdventureRetailBits_Percent(const u32 *rewards);

// The retail counts and percent of a profile's reward bits.
void AdventureRetailBits_Summary(const u32 *rewards, struct AdventureSummary *summary);

#endif
