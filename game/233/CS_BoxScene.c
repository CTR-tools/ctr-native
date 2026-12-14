#include <common.h>

int cs_VertSplitLine;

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
