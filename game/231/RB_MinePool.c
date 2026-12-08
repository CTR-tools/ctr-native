#include <common.h>

struct LinkedList rb_minePoolTaken CTR_PSX_MATCH_SECTION(".bss.rb_minePoolTaken") = {0};
struct LinkedList rb_minePoolFree CTR_PSX_MATCH_SECTION(".bss.rb_minePoolFree") = {0};
// NOTE(aalhendi): Retail reserves 50 slots but puts at most 40 on the free list.
struct WeaponSlot231 rb_minePoolItems[50] CTR_PSX_MATCH_SECTION(".bss.rb_minePoolItems") = {0};

static inline s32 RB_MinePool_Capacity(void)
{
	struct GameTracker *gGT = GAME_TRACKER;
	s32 count;

	if (gGT->gameMode1 & CRYSTAL_CHALLENGE)
	{
		// NOTE(aalhendi): Keep retail's 40-slot limit, including Nitro Court's
		// premature mine recycling; increasing it changes gameplay.
		count = 40;
	}
	else if ((gGT->gameMode1 & ADVENTURE_BOSS) && gGT->levelID == DRAGON_MINES)
	{
		count = 3;
	}
	else
	{
		// NOTE(aalhendi): Retail reloads resident state for the second boss check.
		struct GameTracker *currentGT = GAME_TRACKER_RELOAD();
		count = 10;
		if ((currentGT->gameMode1 & ADVENTURE_BOSS) && currentGT->levelID == ROO_TUBES)
		{
			count = 7;
		}
	}
	return count;
}

static inline void RB_MinePool_Fill(s16 numMines)
{
	s32 i;

	// add all mines
	i = 0;
	if (numMines > 0)
	{
		do
		{
			LIST_AddFront(&rb_minePoolFree, &rb_minePoolItems[i].item);
			i++;
		} while (i < numMines);
	}
}

void RB_MinePool_Init(void)
{
	LIST_Clear(&rb_minePoolTaken);
	LIST_Clear(&rb_minePoolFree);
	RB_MinePool_Fill(RB_MinePool_Capacity());
}

void RB_MinePool_Remove(struct MineWeapon *mw)
{
	if (mw->weaponSlot231 == NULL)
	{
		return;
	}

	// remove from taken, add to free
	LIST_RemoveMember(&rb_minePoolTaken, (struct Item *)mw->weaponSlot231);
	LIST_AddFront(&rb_minePoolFree, (struct Item *)mw->weaponSlot231);

	mw->boolDestroyed = 1;
	mw->weaponSlot231 = NULL;
}

void RB_MinePool_Add(struct MineWeapon *mw)
{
	struct WeaponSlot231 *ws;
	// if no more items on free list
	if (rb_minePoolFree.count == 0)
	{
		// remove oldest mine
		RB_MinePool_Remove(((struct WeaponSlot231 *)rb_minePoolTaken.last)->mineWeapon);
	}

	// LIST_RemoveBack free list
	ws = (struct WeaponSlot231 *)LIST_RemoveBack(&rb_minePoolFree);

	// link together
	ws->mineWeapon = mw;
	mw->weaponSlot231 = ws;

	// LIST_AddFront to taken list
	LIST_AddFront(&rb_minePoolTaken, (struct Item *)ws);
}

#ifdef CTR_NATIVE
static const struct NativeOverlayVar s_ovr231MutableVars[] = {
    {&rb_minePoolTaken, (uint32_t)sizeof(rb_minePoolTaken), NATIVE_OVERLAY_FOURCC('M', 'P', 'T', 'K'), 1},
    {&rb_minePoolFree, (uint32_t)sizeof(rb_minePoolFree), NATIVE_OVERLAY_FOURCC('M', 'P', 'F', 'R'), 1},
    {rb_minePoolItems, (uint32_t)sizeof(rb_minePoolItems), NATIVE_OVERLAY_FOURCC('M', 'P', 'I', 'T'), 1},
    {&plantBounds, (uint32_t)sizeof(plantBounds), 0u, 1},
    {&fjBounds, (uint32_t)sizeof(fjBounds), 0u, 1},
};

static struct NativeOverlayState s_ovr231State = {
    s_ovr231MutableVars, (uint32_t)(sizeof(s_ovr231MutableVars) / sizeof(s_ovr231MutableVars[0])), NULL, 0, 0,
};

const struct NativeOverlayVar *OVR231_GetMutableVars(uint32_t *outCount)
{
	*outCount = s_ovr231State.count;
	return s_ovr231State.vars;
}

void OVR231_ResetRuntimeState(void)
{
	NativeOverlay_ResetState(&s_ovr231State);
}

void OVR231_InitData(void)
{
	OVR231_ResetRuntimeState();
}
#endif
