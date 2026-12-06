#include <common.h>

// NOTE(aalhendi): Sibling HOWL units address boolAudioEnabled via $gp in retail.
extern u8 boolAudioEnabled CTR_PSX_MATCH_SECTION(".sdata");

s32 numBackup_ChannelStats CTR_PSX_MATCH_SECTION(".sbss.numBackup_ChannelStats") = 0;
s16 currentVolume CTR_PSX_MATCH_SECTION(".sbss.currentVolume") = 0;
u8 storedVolume CTR_PSX_MATCH_SECTION(".sbss.storedVolume") = 0;
char boolStoringVolume CTR_PSX_MATCH_SECTION(".sbss.boolStoringVolume") = 0;
struct ChannelStats channelStatsCurr[NUM_SFX_CHANNELS] CTR_PSX_MATCH_SECTION(".bss.channelStatsCurr") = {0};

// NOTE(aalhendi): HOWL_Playback shared the retail HOWL_Load TU, so these five
// volume and metadata pointers use $gp here.
extern u8 vol_FX CTR_PSX_MATCH_SECTION(".sbss");
extern u8 vol_Voice CTR_PSX_MATCH_SECTION(".sbss");
extern struct EngineFX *howl_metaEngineFX CTR_PSX_MATCH_SECTION(".sbss");
extern struct OtherFX *howl_metaOtherFX CTR_PSX_MATCH_SECTION(".sbss");
extern struct SpuAddrEntry *howl_spuAddrs CTR_PSX_MATCH_SECTION(".sbss");

#ifndef GAME_PLAYBACK_ENGINE_DISTORTIONS
#define GAME_PLAYBACK_ENGINE_DISTORTIONS (data.distortConst_Engine)
#endif

void Cutscene_VolumeBackup(void)
{
	// enter critical section
	Smart_EnterCriticalSection();

	// make another copy volume of FX and clamp to 0x100
	storedVolume = howl_VolumeGet(0) & 0xff;
	currentVolume = storedVolume;

	// copy exists
	boolStoringVolume = 1;
	// NOTE(aalhendi): Keep the state store ahead of the next call on PSX.
	CTR_PSX_MEMORY_BARRIER();

	// exit critical section
	Smart_ExitCriticalSection();

	return;
}

void Cutscene_VolumeRestore(void)
{
	int savedVolume;

	// enter critical section
	Smart_EnterCriticalSection();

	savedVolume = storedVolume;
	// copy does not exist
	boolStoringVolume = 0;
	// NOTE(aalhendi): Keep the state store ahead of the next call on PSX.
	CTR_PSX_MEMORY_BARRIER();

	// Set volume of FX
	howl_VolumeSet(0, savedVolume);

	// exit critical section
	Smart_ExitCriticalSection();

	return;
}

void howl_PlayAudio_Update(void)
{
	struct ChannelStats *curr, *backupNext;
	if (GAME_AUDIO_ENABLED != 0)
	{
		if (boolStoringVolume != 0)
		{
			s16 volume = currentVolume - 2;
			currentVolume = volume;
			if (volume < 0)
			{
				currentVolume = 0;
			}
			{
				// NOTE(aalhendi): Retail reloads the low byte. PSX and native i686
				// use little-endian storage, and unsigned-char access may alias it.
				int fadeVolume = *(u8 *)&currentVolume;
				criticalSectionCount = 1;
				// NOTE(aalhendi): Keep the critical-section store before the call.
				CTR_PSX_OBSERVE_MEMORY(criticalSectionCount);
				howl_VolumeSet(0, fadeVolume);
			}
			criticalSectionCount = 0;
		}
		for (curr = (struct ChannelStats *)channelTaken.first; curr != NULL; curr = backupNext)
		{
			backupNext = curr->link.links.next;
			if ((curr->flags & 4) != 0)
			{
				continue;
			}
			{
				s16 timeLeft = curr->timeLeft - 5;
				curr->timeLeft = timeLeft;
				if (timeLeft > 0)
				{
					continue;
				}
			}
			ChannelUpdateFlags[curr->channelID] |= HOWL_CHANNEL_UPDATE_OFF;
			// NOTE(aalhendi): Retail performs separate indexed OFF and KEY_ON updates.
			*(volatile u32 *)&ChannelUpdateFlags[curr->channelID] &= ~HOWL_CHANNEL_UPDATE_KEY_ON;
			curr->flags &= (u8)~1;
			LIST_RemoveMember(&channelTaken, (struct Item *)curr);
			LIST_AddBack(&channelFree, (struct Item *)curr);
		}
		Channel_ParseSongToChannels();
	}
	Channel_UpdateChannels();
}

void howl_InitChannelAttr_EngineFX(struct EngineFX *engineFX, struct ChannelAttr *attr, int vol, int LR, int distort)
{
	register struct EngineFX *source CTR_PSX_REGISTER("$17") = engineFX;
	register struct ChannelAttr *output CTR_PSX_REGISTER("$18") = attr;
	u32 volume = vol_FX;
	register u32 pitch CTR_PSX_REGISTER("$2");

	// Retail reads pitch after the volume callback through the captured metadata pointer.
	Channel_SetVolume(output, (volume * source->volume * (u32)vol) >> 10, LR);

	if (distort != HOWL_SFX_DISTORTION_NONE)
	{
		pitch = ((u32)source->pitch * (u32)GAME_PLAYBACK_ENGINE_DISTORTIONS[distort]) >> 16;
	}
	else
	{
		pitch = source->pitch;
	}

	output->pitch = pitch;
	{
		u32 sampleAddr = howl_spuAddrs[source->spuIndex].spuAddr;
		u32 ad;
		ad = 0x80ff;
		output->ad = ad;
		output->sr = 0x1fc2;
		output->spuStartAddr = (void *)(sampleAddr << 3);
	}
}

void howl_InitChannelAttr_OtherFX(struct OtherFX *otherFX, struct ChannelAttr *attr, int vol, int LR, int distort)
{
	struct OtherFX *source = otherFX;
	struct ChannelAttr *output = attr;
	register u32 master CTR_PSX_REGISTER("$3");
	register int distortion CTR_PSX_REGISTER("$4") = distort;
	register u32 product CTR_PSX_REGISTER("$8");
	u32 volume;
	u32 pitch;

	if ((source->flags & 4) != 0)
	{
		master = vol_Voice;
	}
	else
	{
		master = vol_FX;
	}
	{
		register u32 sampleVolume CTR_PSX_REGISTER("$2") = source->volume;
		product = master * sampleVolume;
		product *= (u32)vol;
		// NOTE(aalhendi): Finish the wrapping volume product before preparing the pitch branch.
		CTR_PSX_OBSERVE_VALUE(product);
		volume = product >> 10;
	}

	if (distortion != HOWL_SFX_DISTORTION_NONE)
	{
		s32 *table = GAME_DISTORT_CONST_OTHER_FX;
		register u32 offset CTR_PSX_REGISTER("$3");
		s32 *factor;
		register u32 rawPitch CTR_PSX_REGISTER("$4");
		register u32 coefficient CTR_PSX_REGISTER("$2");
		// NOTE(aalhendi): Retail forms the table base before scaling the saved index.
		CTR_PSX_DEPEND_VALUE(distortion, table);
		offset = (u32)distortion << 2;
		factor = (s32 *)((u8 *)table + offset);
		rawPitch = source->pitch;
		coefficient = (u32)*factor;
		product = rawPitch * coefficient;
		pitch = product >> 16;
	}
	else
	{
		pitch = source->pitch;
	}

	// Retail captures unsigned pitch before this callback and reloads the SPU index afterward.
	Channel_SetVolume(output, volume, LR);
	output->pitch = pitch;
	{
		u32 sampleAddr = howl_spuAddrs[source->spuIndex].spuAddr;
		u32 ad;
		ad = 0x80ff;
		output->ad = ad;
		output->sr = 0x1fc2;
		output->spuStartAddr = (void *)(sampleAddr << 3);
	}
}

void howl_PauseAudio(void)
{
	struct ChannelStats *curr, *backupNext;
	CDSYS_XAPauseRequest();
	if (numBackup_ChannelStats != 0)
	{
		return;
	}
	CseqMusic_Pause();
	Smart_EnterCriticalSection();
	for (curr = (struct ChannelStats *)channelTaken.first; curr != NULL; curr = backupNext)
	{
		struct LinkedList *takenList = &channelTaken;
		struct Item *member;
		// NOTE(aalhendi): The clear mask reuses the retail channel-ID scratch.
		register u32 clearMask CTR_PSX_REGISTER("$3");
		int backupIndex;
		struct ChannelStats *snapshot;
		u32 *updateFlags;
		u32 *pendingFlags;
		int oldCount;
		// NOTE(aalhendi): Keep the initial channel-ID load in the same scratch.
		register int channelID CTR_PSX_REGISTER("$3");
		channelID = curr->channelID;
		member = (struct Item *)curr;
		updateFlags = &ChannelUpdateFlags[channelID];
		backupNext = curr->link.links.next;
		*updateFlags |= HOWL_CHANNEL_UPDATE_OFF;
		clearMask = ~HOWL_CHANNEL_UPDATE_KEY_ON;
		oldCount = numBackup_ChannelStats;
		pendingFlags = &ChannelUpdateFlags[curr->channelID];
		backupIndex = oldCount;
		oldCount++;
		numBackup_ChannelStats = oldCount;
		snapshot = &channelStatsCurr[backupIndex];
		// NOTE(aalhendi): Retain the second indexed flag read before the snapshot.
		*(volatile u32 *)pendingFlags &= clearMask;
		*snapshot = *curr;
		LIST_RemoveMember(takenList, member);
		LIST_AddBack(&channelFree, (struct Item *)curr);
	}
	Smart_ExitCriticalSection();
}

void howl_UnPauseChannel(struct ChannelStats *stats)
{
	struct ChannelAttr attr;
#if defined(CTR_NATIVE)
	// NOTE(aalhendi): Retail FX leaves this halfword undefined. Native restores
	// the saved channel echo; Music overwrites it with its own reverb setting.
	attr.reverb = stats->echo;
#endif
	switch (stats->type)
	{
	case HOWL_CHANNEL_TYPE_OTHER_FX:
		howl_InitChannelAttr_OtherFX(&howl_metaOtherFX[(u16)stats->soundID], &attr, stats->vol, stats->LR, stats->distort);
		break;
	case HOWL_CHANNEL_TYPE_ENGINE_FX:
		howl_InitChannelAttr_EngineFX(&howl_metaEngineFX[(u16)stats->soundID], &attr, stats->vol, stats->LR, stats->distort);
		break;
	case HOWL_CHANNEL_TYPE_MUSIC:
		howl_InitChannelAttr_Music(&songSeq[stats->soundID], &attr, stats->drumIndex_pitchIndex, stats->vol);
		break;
	default:
		return;
	}
	ChannelUpdateFlags[stats->channelID] |= HOWL_CHANNEL_UPDATE_RESUME;
	channelAttrNew[stats->channelID] = attr;
}

void howl_UnPauseAudio(void)
{
	// NOTE(aalhendi): Retail preserves the loop count here across callbacks.
	register int i CTR_PSX_REGISTER("$18");
	struct ChannelStats *curr, *backupNext;
	struct ChannelStats *snapshot;
	if (numBackup_ChannelStats == 0)
	{
		return;
	}
	i = 0;
	Smart_EnterCriticalSection();
	curr = (struct ChannelStats *)channelFree.first;
	if (numBackup_ChannelStats > 0)
	{
		snapshot = channelStatsCurr;
		do
		{
			struct Item savedLinks;
			u8 savedID;
			// NOTE(aalhendi): Keep both list arguments live during the snapshot
			// so the ordinary struct copy uses the remaining argument registers.
			register struct LinkedList *freeList CTR_PSX_REGISTER("$4");
			register struct Item *member CTR_PSX_REGISTER("$5");
			if (curr == NULL)
			{
				break;
			}
			freeList = &channelFree;
			backupNext = curr->link.links.next;
			savedID = curr->channelID;
			// NOTE(aalhendi): Save the channel ID before preparing the list member.
			CTR_PSX_DEPEND_VALUE(curr, savedID);
			member = (struct Item *)curr;
			// NOTE(aalhendi): Keep the member argument live through the struct copy.
			CTR_PSX_KEEP_VALUE_RELAXED(member);
			savedLinks = curr->link.item;
			*curr = *snapshot++;
			curr->channelID = savedID;
			curr->link.item = savedLinks;
			// NOTE(aalhendi): Restore links before incrementing the loop count.
			CTR_PSX_MEMORY_BARRIER();
			i++;
			LIST_RemoveMember(freeList, member);
			{
				// NOTE(aalhendi): Rematerialize the list argument after the callback.
				register struct LinkedList *takenList CTR_PSX_REGISTER("$4") = &channelTaken;
				CTR_PSX_KEEP_VALUE_RELAXED(takenList);
				LIST_AddBack(takenList, (struct Item *)curr);
			}
			howl_UnPauseChannel(curr);
			curr = backupNext;
		} while (i < numBackup_ChannelStats);
	}
	Smart_ExitCriticalSection();
	CseqMusic_Resume();
	numBackup_ChannelStats = 0;
}

void howl_StopAudio(b32 boolErasePauseBackup, b32 boolEraseMusic, b32 boolDestroyAllFX)
{
	if (boolEraseMusic != 0)
	{
		CseqMusic_StopAll();
	}

	Smart_EnterCriticalSection();
	Channel_DestroyAll_LowLevel(boolDestroyAllFX, boolEraseMusic == 0, 2);
	Smart_ExitCriticalSection();

	if (boolErasePauseBackup != 0)
	{
		numBackup_ChannelStats = 0;
	}
}
