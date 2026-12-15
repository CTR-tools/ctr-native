 #pragma once

#include <common.h>

// Valid while the current cup and its driver order are still active.
struct CupStandingsFrame
{
	int timer;
	int numDrivers;
	int visibleIcons;
	int trackCount;
	int cupID;
	bool customCup;
	bool totals;
	bool prompt;
};

bool UI_CupStandings_Prepare(struct CupStandingsFrame *frame);
void UI_CupStandings_Draw(const struct CupStandingsFrame *frame, int phase);
void UI_CupStandings_Finish(const struct CupStandingsFrame *frame);
