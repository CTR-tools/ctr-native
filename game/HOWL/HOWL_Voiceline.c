#include <common.h>

u8 boolCanPlayVoicelines CTR_PSX_MATCH_SECTION(".sbss.boolCanPlayVoicelines") = 0;
s16 voicelineCooldown CTR_PSX_MATCH_SECTION(".sbss.voicelineCooldown") = 0;
struct ChannelStats channelStatsPrev[NUM_SFX_CHANNELS] CTR_PSX_MATCH_SECTION(".bss.channelStatsPrev") = {0};
s32 voicelineBackup[4] CTR_PSX_MATCH_SECTION(".bss.voicelineBackup") = {0};
struct LinkedList Voiceline1 CTR_PSX_MATCH_SECTION(".bss.Voiceline1") = {0};
struct LinkedList Voiceline2 CTR_PSX_MATCH_SECTION(".bss.Voiceline2") = {0};
struct VoicelineItem voicelinePool[8] CTR_PSX_MATCH_SECTION(".bss.voicelinePool") = {0};
s32 timeSet1[0x10] CTR_PSX_MATCH_SECTION(".bss.timeSet1") = {0};
s32 timeSet2[0x10] CTR_PSX_MATCH_SECTION(".bss.timeSet2") = {0};
// NOTE(aalhendi): HOWL_Voiceline shared the retail HOWL TU, so sibling scalars use $gp.
extern struct CseqHeader *ptrCseqHeader CTR_PSX_MATCH_SECTION(".sbss");
extern s16 desiredXA_RaceIntroIndex CTR_PSX_MATCH_SECTION(".sbss");
extern s32 desiredXA_FinalLapIndex CTR_PSX_MATCH_SECTION(".sbss");
extern u8 boolNeedXASeek CTR_PSX_MATCH_SECTION(".sbss");

#ifndef HOWL_VOICE_RNG
#define HOWL_VOICE_RNG (sdata->audioRNG)
#endif
#ifndef HOWL_VOICE_TYPES
#define HOWL_VOICE_TYPES (data.voiceID)
#endif
#ifndef HOWL_VOICE_SETS
#define HOWL_VOICE_SETS (data.voiceSetPtr)
#endif

// NOTE(aalhendi): This word view preserves the retail 16-byte backup copy.
struct VoicelineBackup
{
	u32 words[4];
} CTR_MAY_ALIAS;

// Initialize all audio pools.
void Voiceline_PoolInit(void)
{
	s32 index;

	criticalSectionCount = 0;

	numBackup_ChannelStats = 0;

	ptrCseqHeader = 0;
	// NOTE(aalhendi): Retail resets these fields before preparing the free list.
	CTR_PSX_MEMORY_BARRIER();

	Bank_ResetAllocator();

	Audio_SetDefaults();

	LIST_Clear(&channelFree);
	LIST_Clear(&channelTaken);

	LIST_Init(&channelFree, &channelStatsPrev[0].link.item, 0x20, 0x18);

	SpuSetReverbVoice(0, 0xffffff);

	// initialize all members in sound list
	for (index = 0; index < 24; index++)
	{
		struct ChannelStats *stats = &channelStatsPrev[index];
		struct ChannelAttr *curr = &channelAttrCur[index];

		SpuSetVoiceADSRAttr(index, 0, 0xf, 0x7f, 2, 0xf, 5, 1, 3);

		stats->flags = 0;
		stats->channelID = index;

		// NOTE(aalhendi): Retail materializes unsigned values before these halfword stores.
		*(u16 *)&stats->ad = 0x80ff;
		stats->sr = 0x1fc2;

		ChannelUpdateFlags[index] = 0;

		curr->spuStartAddr = (void *)-1;

		*(u16 *)&curr->ad = 0x80ff;
		curr->sr = 0x1fc2;

		*(u16 *)&curr->pitch = 0xffff;
		*(u16 *)&curr->reverb = 0xffff;
		curr->audioL = -1;
		curr->audioR = -1;
	}

	for (index = 0; index < 2; index++)
	{
		struct Song *pool = &songPool[index];

		// not playing
		pool->flags = 0;

		pool->songPoolIndex = index;
	}

	for (index = 0; index < 24; index++)
	{
		struct SongSeq *seq = &songSeq[index];

		// not playing
		seq->flags = 0;

		seq->soundID = index;
	}
}

void Voiceline_ClearTimeStamp(void)
{
	s32 i;

	for (i = 0; i < 16; i++)
	{
		// Clear audio timestamps arrays
		timeSet1[i] = 0;
		timeSet2[i] = 0;
	}
}

void Voiceline_PoolClear(void)
{
	struct LinkedList *freeList = &Voiceline1;

	sdata->boolCanPlayWrongWaySFX = false;

	voicelineCooldown = 0;

	boolCanPlayVoicelines = false;
	// NOTE(aalhendi): Keep the state resets before the first list call.
	CTR_PSX_MEMORY_BARRIER();

	LIST_Clear(freeList);

	LIST_Clear(&Voiceline2);

	// put them all on free list
	LIST_Init(freeList, &voicelinePool[0].item, sizeof(struct VoicelineItem), 8);

	Voiceline_ClearTimeStamp();
}

void Voiceline_StopAll(void)
{
	struct Item *voiceLine;

	while ((voiceLine = Voiceline2.last) != 0)
	{
		LIST_RemoveMember(&Voiceline2, voiceLine);
		LIST_AddFront(&Voiceline1, voiceLine);
	}
}

void Voiceline_ToggleEnable(int toggle)
{
	// if this is disabling
	if (toggle == 0)
	{
		voicelineCooldown = 0;
		// NOTE(aalhendi): Retail clears the cooldown before stopping voices.
		CTR_PSX_MEMORY_BARRIER();

		Voiceline_StopAll();
	}
	boolCanPlayVoicelines = toggle;
}

static inline u32 Voiceline_RequestPlay_NextAudioRNG(void)
{
	u32 rng = ((HOWL_VOICE_RNG >> 3) + HOWL_VOICE_RNG * 0x20000000) * 5 + 1;
	HOWL_VOICE_RNG = rng;
	return rng;
}

void Voiceline_RequestPlay(u32 voiceID, u32 characterID, u32 characterID2)
{
	// NOTE(aalhendi): Retail keeps the type and decision flags in the argument registers.
	register u32 voiceType CTR_PSX_REGISTER("$6");
	u32 elapsedFrames;
	register u32 canImmediate CTR_PSX_REGISTER("$5");
	register u32 canQueue CTR_PSX_REGISTER("$4");
	struct Item *item;

	if (voiceID >= 0x18)
	{
		return;
	}

	if (characterID >= 0x10)
	{
		return;
	}

	if (characterID2 >= 0x11)
	{
		return;
	}

	if ((GAME_TRACKER->gameMode1 & END_OF_RACE) != 0)
	{
		return;
	}

	voiceType = HOWL_VOICE_TYPES[voiceID];

	if ((s32)voiceID >= 8)
	{
		u32 alreadyPlayed = timeSet1[characterID] & (1u << voiceID);
		u32 rng;

		// NOTE(aalhendi): Keep separate RNG stores for the two retail masking branches.
		if (alreadyPlayed != 0)
		{
			rng = Voiceline_RequestPlay_NextAudioRNG();
			CTR_PSX_MEMORY_BARRIER();
			rng &= 7;
		}
		else
		{
			rng = Voiceline_RequestPlay_NextAudioRNG();
			CTR_PSX_MEMORY_BARRIER();
			rng &= 3;
		}

		if (rng != 0)
		{
			return;
		}
	}

	elapsedFrames = (u32)GAME_TRACKER->frameTimer_MainFrame_ResetDB - (u32)timeSet2[characterID];
	canImmediate = 0;
	if (elapsedFrames >= 0x3d)
	{
		canImmediate = voiceType < 2;
	}

	if (boolCanPlayVoicelines == 0 || (voicelineCooldown != 0 && ((u8 *)voicelineBackup)[0xa] == characterID) || elapsedFrames < 0x3c)
	{
		canQueue = 0;
	}
	else
	{
		canQueue = 1;
	}

	if (canQueue == 0 && canImmediate == 0)
	{
		return;
	}
	if (canQueue != 0 && canImmediate != 0)
	{
		u32 rng = Voiceline_RequestPlay_NextAudioRNG();
		canImmediate = 0;
		if ((rng & 1) != 0)
		{
			// NOTE(aalhendi): Keep the zero assignment in the RNG branch delay slot.
			CTR_PSX_FORGET_VALUE(canImmediate);
			canQueue = 0;
			goto playImmediate;
		}
	}
	if (canImmediate == 0)
	{
		goto queueVoiceline;
	}

playImmediate:
	// NOTE(aalhendi): Retain the decision flags until the immediate playback branch.
	CTR_PSX_OBSERVE_VALUE(canQueue);
	if (voiceType == 0)
	{
		OtherFX_Play((characterID + 0x1c) & 0xffff, 2);
	}
	else if (voiceType == 1)
	{
		OtherFX_Play((characterID + 0x2c) & 0xffff, 2);
	}

	timeSet2[characterID] = GAME_TRACKER->frameTimer_MainFrame_ResetDB;
	return;

queueVoiceline:
	if (canQueue == 0)
	{
		return;
	}

	timeSet1[characterID] |= 1u << voiceID;

	for (item = Voiceline2.first; item != NULL;)
	{
		// NOTE(aalhendi): Retail shares this traversal value with the parameter-store register.
		register struct VoicelineItem *voiceLine CTR_PSX_REGISTER("$5") = (struct VoicelineItem *)item;
		CTR_PSX_KEEP_VALUE_RELAXED(voiceLine);

		if ((voiceID == (u32)voiceLine->voiceID) && (characterID == voiceLine->characterID))
		{
			return;
		}
		item = voiceLine->item.next;
	}

	// NOTE(aalhendi): Separate insertion paths preserve the retail address scheduling.
	item = Voiceline1.first;
	if (item != NULL)
	{
		LIST_RemoveMember(&Voiceline1, item);
		LIST_AddFront(&Voiceline2, item);
	}
	else
	{
		struct LinkedList *taken = &Voiceline2;
		item = taken->last;
		if (item != NULL)
		{
			LIST_RemoveMember(taken, item);
			// NOTE(aalhendi): Keep the recycled list address live through removal.
			CTR_PSX_OBSERVE_VALUE(taken);
			LIST_AddFront(&Voiceline2, item);
		}
		else
		{
			goto setParams;
		}
	}

setParams:
{
	// NOTE(aalhendi): Retail writes all parameters through the argument register.
	register struct VoicelineItem *voiceLine CTR_PSX_REGISTER("$5") = (struct VoicelineItem *)item;
	CTR_PSX_KEEP_VALUE_RELAXED(voiceLine);

	voiceLine->characterID = characterID;
	voiceLine->secondaryCharacterID = characterID2;
	voiceLine->voiceID = voiceID;
	voiceLine->startFrame = GAME_TRACKER->timer;
}
}

void Voiceline_StartPlay(struct Item *voiceLine)
{
	struct VoicelineItem *voiceLineItem = (struct VoicelineItem *)voiceLine;
	struct GameTracker *gGT = GAME_TRACKER;
	u32 voiceSetIndex;
	__typeof__(data.voiceData[0].voiceSet[0]) *voiceSet;
	u32 voiceIndex;
	u32 numVoiceIDs;
	*(struct VoicelineBackup *)voicelineBackup = *(struct VoicelineBackup *)voiceLine;
	if (IS_BOSS_RACE(gGT->gameMode1) && (u32)((u16)voiceLineItem->voiceID - 10) < 6 &&
	    ((u32)(voiceLineItem->characterID - 8) < 4 || voiceLineItem->characterID == 15))
	{
		voiceSetIndex = (Voiceline_RequestPlay_NextAudioRNG() & 3) + 4;
	}
	else
	{
		voiceSetIndex = HOWL_VOICE_TYPES[voiceLineItem->voiceID];
	}
	// NOTE(aalhendi): Keep this entry across XAPlay, then reread its sample pointer.
	voiceSet = (__typeof__(voiceSet))HOWL_VOICE_SETS[voiceLineItem->characterID] + voiceSetIndex;
	numVoiceIDs = (u16)voiceSet->num;
	if (numVoiceIDs != 0)
	{
		voiceIndex = Voiceline_RequestPlay_NextAudioRNG() % numVoiceIDs;
		if (CDSYS_XAPlay(CDSYS_XA_TYPE_GAME, ((u16 *)voiceSet->ptr)[voiceIndex]) != 0)
		{
			voicelineCooldown = CDSYS_XAGetTrackLength(CDSYS_XA_TYPE_GAME, ((u16 *)voiceSet->ptr)[voiceIndex]) / 5 + 30;
			// NOTE(aalhendi): Keep the cooldown store before the exit jump.
			CTR_PSX_MEMORY_BARRIER();
		}
		else
		{
			voicelineCooldown = 30;
			CTR_PSX_MEMORY_BARRIER();
		}
	}
	else
	{
		Voiceline_StopAll();
	}
}

void Voiceline_Update(void)
{
	if (boolCanPlayVoicelines == 0)
	{
		return;
	}

	{
		// NOTE(aalhendi): Preserve the signed check and unsigned decrement loads.
		s32 oldCooldown = voicelineCooldown;
		u16 cooldownBits;
		cooldownBits = (u16)voicelineCooldown;
		if (oldCooldown != 0)
		{
			s16 cooldown = cooldownBits - 1;
			voicelineCooldown = cooldown;
			if (cooldown != 0)
			{
				return;
			}
		}
	}
	if (XA_State != 0)
	{
		return;
	}
	if (sdata->boolCanPlayWrongWaySFX != 0)
	{
		if (WrongWayDirection_bool != 0 && framesDrivingSameDirection > 30)
		{
			struct GameTracker *gGT = GAME_TRACKER;
			sdata->boolCanPlayWrongWaySFX = 0;
			if (gGT->numPlyrCurrGame == 1)
			{
				// NOTE(aalhendi): Retail tests the low halfword of the result.
				if ((s16)VehPickupItem_MaskBoolGoodGuy(gGT->drivers[0]) != 0)
				{
					if (CDSYS_XAPlay(CDSYS_XA_TYPE_EXTRA, 30) == 0)
					{
						goto cooldown;
					}
					voicelineCooldown = CDSYS_XAGetTrackLength(CDSYS_XA_TYPE_EXTRA, 30) / 5 + 30;
				}
				else
				{
					if (CDSYS_XAPlay(CDSYS_XA_TYPE_EXTRA, 61) == 0)
					{
						goto cooldown;
					}
					voicelineCooldown = CDSYS_XAGetTrackLength(CDSYS_XA_TYPE_EXTRA, 61) / 5 + 30;
				}
				CTR_PSX_MEMORY_BARRIER();
				return;
			cooldown:
				voicelineCooldown = 30;
				CTR_PSX_MEMORY_BARRIER();
				return;
			}
		}
		if (sdata->boolCanPlayWrongWaySFX != 0)
		{
			goto playQueuedVoice;
		}
	}
	if (WrongWayDirection_bool == 0 && framesDrivingSameDirection > 30)
	{
		sdata->boolCanPlayWrongWaySFX = 1;
	}
playQueuedVoice:
	if (Voiceline2.first != NULL)
	{
		struct Item *first = Voiceline2.first;
		LIST_RemoveMember(&Voiceline2, first);
		LIST_AddBack(&Voiceline1, first);
		Voiceline_StartPlay(first);
	}
}

void Voiceline_EmptyFunc(void)
{
}

void Voiceline_SetDefaults(void)
{
	audioState = AUDIO_NONE;
	desiredXA_FinalLapIndex = 0;
	desiredXA_RaceIntroIndex = 0;

	WrongWayDirection_bool = false;

	framesDrivingSameDirection = 0;
	nTropyVoiceCount = 0;
	boolNeedXASeek = 0;
	// NOTE(aalhendi): Retail stores the seek flag before calling music defaults.
	CTR_PSX_MEMORY_BARRIER();

	Music_SetDefaults();
}
