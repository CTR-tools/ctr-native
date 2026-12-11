#ifndef CTR_EXTENDED_LAP_TIMES_H
#define CTR_EXTENDED_LAP_TIMES_H

/* The existing per-player timing slots are part of resident state and therefore
   follow race resets and checkpoints. For long races only slots 0 and 1 are
   used, for the best completed lap and its zero-based index. */
enum { EXTENDED_LAP_HISTORY_CAPACITY = UI_LAP_TIME_SLOTS_PER_PLAYER };

static inline int *ExtendedLapTimes_PlayerSlots(int driverID)
{
	if ((unsigned int)driverID >= UI_LAP_TIME_PLAYER_COUNT)
	{
		return NULL;
	}
	return &sdata->LapTimes.minuteUnits[driverID * UI_LAP_TIME_SLOTS_PER_PLAYER];
}

static inline void ExtendedLapTimes_RecordBest(int driverID, int lapIndex, int lapTime)
{
	int *slots = ExtendedLapTimes_PlayerSlots(driverID);
	if (slots != NULL && (lapIndex == 0 || lapTime < slots[0]))
	{
		slots[0] = lapTime;
		slots[1] = lapIndex;
	}
}

#endif
