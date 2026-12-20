#pragma once

#include <common.h>

// Fraction of one logical update in the game's fixed-point units.
static inline int PresentationPhase_Bounded(const struct GameTracker *game, int phase)
{
	if (phase <= 0 || (game->gameMode1 & (PAUSE_ALL | LOADING)))
	{
		return 0;
	}
	return phase < FP_ONE ? phase : FP_ONE;
}
