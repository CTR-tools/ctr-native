// Selection and cup retention share the prepared family roster with prediction.
// Included by LOAD_Assets.c and by the focused roster test.

static b32 LOAD_IsRandomBotSelectionEnabled(void)
{
	int mode = g_config.botSelectionMode;
	return mode == BOT_SELECTION_RANDOM_UNLOCKED || mode == BOT_SELECTION_RANDOM_ALL;
}

static void LOAD_ShuffleRoster(struct LOAD_Roster *roster)
{
	for (int i = roster->count - 1; i > 0; i--)
	{
		int swapIndex = (u32)RngDeadCoed(&sdata->advRng) % (i + 1);
		struct LOAD_RosterEntry entry = roster->entries[i];
		roster->entries[i] = roster->entries[swapIndex];
		roster->entries[swapIndex] = entry;
	}
}

static b32 LOAD_ShouldPreserveRandomBotRoster(void)
{
	struct GameTracker *gGT = sdata->gGT;
	b32 cupRace = (gGT->gameMode1 & ADVENTURE_CUP) != 0 || (gGT->gameMode2 & CUP_ANY_KIND) != 0;

	return cupRace && gGT->cup.trackIndex > 0;
}

static int LOAD_SelectRaceBots(int playerCount, int racerCount, int previousCount)
{
	struct LOAD_Roster roster;
	const b32 random = LOAD_IsRandomBotSelectionEnabled();
	const b32 unlockedOnly = g_config.botSelectionMode == BOT_SELECTION_RANDOM_UNLOCKED;
	LOAD_RosterPrepareAvailable(&roster, playerCount, random, unlockedOnly, MM_Characters_IsCharacterUnlocked);
	int next = playerCount;
	// Keep the eligible prefix in later cup rounds so points remain attached to
	// the same racers. A restart reuses the loaded models without selecting again.
	if (random && LOAD_ShouldPreserveRandomBotRoster())
	{
		while (next < racerCount && next < previousCount && LOAD_RosterRetainDriver(&roster, next))
		{
			next++;
		}
	}
	if (random && next < racerCount)
	{
		LOAD_ShuffleRoster(&roster);
	}

	// A random draw races any member of each family; predetermined bots stay retail.
	for (int i = 0; i < roster.count && next < racerCount; i++)
	{
		struct LOAD_RosterEntry entry = roster.entries[i];
		if (random)
		{
			entry = LOAD_RosterMember(&entry, (int)((u32)RngDeadCoed(&sdata->advRng) % (u32)LOAD_RosterMemberCount(&entry)));
		}
		LOAD_RosterSelectDriver(&entry, next++);
	}
	LOAD_RosterRelease(&roster);
	return next;
}
