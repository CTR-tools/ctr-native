#include <common.h>

int cs_VertSplitLine CTR_PSX_MATCH_SECTION(".data.cs_VertSplitLine") = 0;

void CS_BoxScene_InstanceSplitLines(void)
{
	s16 split;
	struct Thread *t = GAME_TRACKER->threadBuckets[GHOST].thread;

	if (t == NULL)
		return;
	split = cs_VertSplitLine;
	do
	{
		t->inst->vertSplit = split;
		t = t->siblingThread;
	} while (t != NULL);
}
