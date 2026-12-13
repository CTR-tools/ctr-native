#ifndef ADVENTURE_BOSSES_H
#define ADVENTURE_BOSSES_H

// The racers behind an adventure's bosses: any character of the game, or an installed custom one.

#include "AdventureRules.h"

enum
{
	ADVENTURE_BOSS_NAME_BYTES = 96,
	ADVENTURE_BOSS_CHALLENGE_BYTES = 128,
};

// A custom character that is not installed leaves its place to the retail one it builds on.
const char *AdventureBosses_Name(const struct AdventureBoss *boss);

// For where the racer is chosen: tells the skins of a character apart.
void AdventureBosses_FullName(const struct AdventureBoss *boss, char *buffer, size_t capacity);

// "X's challenge" for the boss ID a race carries. Text that is not the game's own is written to
// `buffer`, fitted to the screen.
const char *AdventureBosses_Challenge(int bossID, char *buffer, size_t capacity);

// Puts the boss in the driver slot they race from.
void AdventureBosses_Field(int bossID, int driver);

#endif
