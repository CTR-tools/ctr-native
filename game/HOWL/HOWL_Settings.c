#include <common.h>

u8 advHubSongSetBytes[0x14] CTR_PSX_MATCH_SECTION(".data.advHubSongSetBytes") = {
    0x1f, 0x17, 0x08, 0x1f, 0x10, 0x1f, 0x01, 0x08, 0x01, 0x10, 0x01, 0x1f, 0x04, 0x04, 0x02, 0x1f, 0x10, 0x08, 0x10, 0x02,
};

u8 boolAudioEnabled CTR_PSX_MATCH_SECTION(".sdata.boolAudioEnabled") = 0;
struct SongSet advHubSongSet CTR_PSX_MATCH_SECTION(".data.advHubSongSet") = {
    0x14,
    &advHubSongSetBytes[0],
};
char reverbModeBossID[8] CTR_PSX_MATCH_SECTION(".data.reverbModeBossID") = {3, 1, 1, 0, 3, 3, 0, 0};
u8 songBankBossID[8] CTR_PSX_MATCH_SECTION(".data.songBankBossID") = {0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1E, 0, 0};
u8 garageSoundIDs[8] CTR_PSX_MATCH_SECTION(".data.garageSoundIDs") = {0xDC, 0xDF, 0, 0xE7, 0, 0xEE, 0xF0, 0};
s32 OptionSlider_BoolPlay CTR_PSX_MATCH_SECTION(".sbss.OptionSlider_BoolPlay") = 0;
s32 OptionSlider_Index CTR_PSX_MATCH_SECTION(".sbss.OptionSlider_Index") = 0;
u32 OptionSlider_soundID CTR_PSX_MATCH_SECTION(".sbss.OptionSlider_soundID") = 0;
u8 boolStereoEnabled CTR_PSX_MATCH_SECTION(".sbss.boolStereoEnabled") = 0;

// NOTE(aalhendi): HOWL_Settings shared the retail HOWL_Load TU, so these five
// volume and metadata globals use $gp here.
extern u8 vol_FX CTR_PSX_MATCH_SECTION(".sbss");
extern u8 vol_Music CTR_PSX_MATCH_SECTION(".sbss");
extern u8 vol_Voice CTR_PSX_MATCH_SECTION(".sbss");
extern struct EngineFX *howl_metaEngineFX CTR_PSX_MATCH_SECTION(".sbss");
extern struct OtherFX *howl_metaOtherFX CTR_PSX_MATCH_SECTION(".sbss");

b32 howl_Disable(void)
{
	if (boolAudioEnabled == 0)
	{
		return 0;
	}

	boolAudioEnabled = 0;
	return 1;
}

void UpdateChannelVol_EngineFX(struct EngineFX *engineFX, struct ChannelAttr *attr, u32 vol, s32 LR)
{
	u32 fxVolume = vol_FX;
	Channel_SetVolume(attr, (fxVolume * engineFX->volume * vol) >> 10, LR);
}

void UpdateChannelVol_OtherFX(struct OtherFX *otherFX, struct ChannelAttr *attr, u32 vol, s32 LR)
{
	register struct ChannelAttr *output CTR_PSX_REGISTER("$8") = attr;
	u32 otherVol;
	u32 finalVolume;

	if ((otherFX->flags & 4) != 0)
	{
		otherVol = vol_Voice;
	}
	else
	{
		otherVol = vol_FX;
	}

	// NOTE(aalhendi): Retail finishes the wrapping gain before preparing call arguments.
	finalVolume = (otherVol * otherFX->volume * vol) >> 10;
	CTR_PSX_OBSERVE_VALUE(finalVolume);
	Channel_SetVolume(output, finalVolume, LR);
}

void UpdateChannelVol_Music(struct SongSeq *seq, struct ChannelAttr *attr, s32 index, u32 vol)
{
	register struct ChannelAttr *output CTR_PSX_REGISTER("$9") = attr;
	struct Song *song = &songPool[seq->songPoolIndex];
	register u32 product CTR_PSX_REGISTER("$10");
	register s32 mix CTR_PSX_REGISTER("$5");
	s32 sampleVol;
	u32 finalVolume;

	// NOTE(aalhendi): Keep the shift between sequence and sample gain: moving it
	// changes rounding. The bindings preserve retail's sample-load scheduling;
	// their constraints emit no instructions and are inert on native.
	if ((seq->flags & 4) != 0)
	{
		register s32 master CTR_PSX_REGISTER("$3");
		register s32 level CTR_PSX_REGISTER("$2");
		register struct SampleDrums *sample CTR_PSX_REGISTER("$2");

		master = vol_Music;
		level = song->vol_Curr;
		product = master * level;
		level = seq->vol_Curr;
		product *= level;
		sample = ptrCseqShortSamples;
		sample += index;
		CTR_PSX_DEPEND_VALUE(sample, product);
		sampleVol = sample->volume;
		mix = (s32)product >> 10;
	}
	else
	{
		register s32 master CTR_PSX_REGISTER("$3");
		register s32 level CTR_PSX_REGISTER("$2");
		register struct SampleInstrument *sample CTR_PSX_REGISTER("$3");
		register s32 offset CTR_PSX_REGISTER("$2");
		register s32 instrument CTR_PSX_REGISTER("$3");

		master = vol_Music;
		level = song->vol_Curr;
		product = master * level;
		level = seq->vol_Curr;
		product *= level;
		instrument = seq->instrumentID;
		CTR_PSX_KEEP_VALUE_RELAXED(instrument);
		offset = instrument * ((s32)sizeof(struct SampleInstrument) / (s32)sizeof(u32));
		CTR_PSX_KEEP_VALUE_RELAXED(offset);
		sample = ptrCseqLongSamples;
		offset *= (s32)sizeof(u32);
		sample = (struct SampleInstrument *)((u8 *)sample + offset);
		CTR_PSX_DEPEND_VALUE(sample, product);
		sampleVol = sample->volume;
		CTR_PSX_ORDER_VALUES(product, sampleVol);
		mix = (s32)product >> 10;
	}

	// The final channel gain is a wrapping 32-bit product.
	product = mix * sampleVol;
	product *= vol;
	finalVolume = product >> 15;
	CTR_PSX_OBSERVE_VALUE(finalVolume);
	Channel_SetVolume(output, finalVolume, seq->LR);
}

void UpdateChannelVol_EngineFX_All(void)
{
	struct ChannelStats *curr;

	for (curr = (struct ChannelStats *)channelTaken.first; curr != NULL; curr = curr->link.links.next)
	{
		if (curr->type == HOWL_CHANNEL_TYPE_ENGINE_FX)
		{
			ChannelUpdateFlags[curr->channelID] |= HOWL_CHANNEL_UPDATE_VOLUME;
			UpdateChannelVol_EngineFX(&howl_metaEngineFX[curr->soundID & 0xffff], &channelAttrNew[curr->channelID], curr->vol, curr->LR);
		}
		else if (curr->type == HOWL_CHANNEL_TYPE_OTHER_FX)
		{
			ChannelUpdateFlags[curr->channelID] |= HOWL_CHANNEL_UPDATE_VOLUME;
			UpdateChannelVol_OtherFX(&howl_metaOtherFX[curr->soundID & 0xffff], &channelAttrNew[curr->channelID], curr->vol, curr->LR);
		}
	}
}

void UpdateChannelVol_Music_All(void)
{
	struct ChannelStats *curr;
	struct ChannelAttr *attr;

	for (curr = (struct ChannelStats *)channelTaken.first; curr != NULL; curr = curr->link.links.next)
	{
		if (curr->type != HOWL_CHANNEL_TYPE_MUSIC)
		{
			continue;
		}

		// update volume
		ChannelUpdateFlags[curr->channelID] |= HOWL_CHANNEL_UPDATE_VOLUME;

		attr = &channelAttrNew[curr->channelID];
		UpdateChannelVol_Music(&songSeq[curr->soundID], attr, curr->drumIndex_pitchIndex, curr->vol);
	}
}

void UpdateChannelVol_OtherFX_All(void)
{
	struct ChannelStats *curr;
	struct ChannelAttr *attr;

	for (curr = (struct ChannelStats *)channelTaken.first; curr != NULL; curr = curr->link.links.next)
	{
		if (curr->type != HOWL_CHANNEL_TYPE_OTHER_FX)
		{
			continue;
		}

		// update volume
		ChannelUpdateFlags[curr->channelID] |= HOWL_CHANNEL_UPDATE_VOLUME;

		attr = &channelAttrNew[curr->channelID];
		UpdateChannelVol_OtherFX(&howl_metaOtherFX[curr->soundID & 0xffff], attr, curr->vol, curr->LR);
	}
}

// real Naughty Dog name
s32 howl_VolumeGet(s32 type)
{
	switch ((u32)type)
	{
	case HOWL_VOLUME_TYPE_FX:
	{
		return vol_FX;
	}
	case HOWL_VOLUME_TYPE_MUSIC:
	{
		return vol_Music;
	}
	case HOWL_VOLUME_TYPE_VOICE:
	{
		return vol_Voice;
	}
	}
	return 0;
}

void howl_VolumeSet(s32 type, u8 vol)
{
	// Only changed sliders refresh active channels; store the new gain before
	// entering the audio critical section, and leave it once after the walk.
	switch ((u32)type)
	{
	case HOWL_VOLUME_TYPE_FX:
	{
		if (vol_FX == vol)
		{
			return;
		}
		vol_FX = vol;
		Smart_EnterCriticalSection();
		UpdateChannelVol_EngineFX_All();
		break;
	}
	case HOWL_VOLUME_TYPE_MUSIC:
	{
		if (vol_Music == vol)
		{
			return;
		}
		vol_Music = vol;
		Smart_EnterCriticalSection();
		UpdateChannelVol_Music_All();
		break;
	}
	case HOWL_VOLUME_TYPE_VOICE:
	{
		if (vol_Voice == vol)
		{
			return;
		}
		vol_Voice = vol;
		Smart_EnterCriticalSection();
		UpdateChannelVol_OtherFX_All();
		break;
	}
	default:
	{
		return;
	}
	}

	Smart_ExitCriticalSection();
}

s32 howl_ModeGet(void)
{
	return boolStereoEnabled;
}

void howl_ModeSet(s32 newMode)
{
	boolStereoEnabled = newMode;
}

void OptionsMenu_TestSound(s32 newRow, b32 newBoolPlay)
{
	// Stop the previous row's preview before changing the slider selection.
	if (OptionSlider_BoolPlay && newRow != OptionSlider_Index)
	{
		switch (OptionSlider_Index)
		{
		case HOWL_VOLUME_TYPE_FX:
		{
			OtherFX_Stop2(0x48);
			break;
		}
		case HOWL_VOLUME_TYPE_MUSIC:
		{
			if (Music_GetHighestSongPlayIndex() == 1)
			{
				CseqMusic_Stop(CSEQ_SONG_UKA);
			}
			else
			{
				CseqMusic_Stop(CSEQ_SONG_AKU);
			}
			break;
		}
		case HOWL_VOLUME_TYPE_VOICE:
		{
			if (OptionSlider_soundID)
			{
				OtherFX_Stop1(OptionSlider_soundID);
				OptionSlider_soundID = 0;
			}
			break;
		}
		}
	}
	// NOTE(aalhendi): Re-read preview state after stop calls; retail does not
	// cache the playing flag or selected row across those calls.
	if (newBoolPlay != OptionSlider_BoolPlay || newRow != OptionSlider_Index)
	{
		if (newBoolPlay)
		{
			switch (newRow)
			{
			case HOWL_VOLUME_TYPE_FX:
			{
				OtherFX_Play(0x48, 0);
				break;
			}
			case HOWL_VOLUME_TYPE_MUSIC:
			{
				if (Music_GetHighestSongPlayIndex() == 1)
				{
					CseqMusic_Start(CSEQ_SONG_UKA, 0, NULL, 0, 1);
				}
				else
				{
					CseqMusic_Start(CSEQ_SONG_AKU, 0, NULL, 0, 1);
				}
				break;
			}
			}
		}
		else
		{
			switch (OptionSlider_Index)
			{
			case HOWL_VOLUME_TYPE_FX:
			{
				OtherFX_Stop2(0x48);
				break;
			}
			case HOWL_VOLUME_TYPE_MUSIC:
			{
				if (Music_GetHighestSongPlayIndex() == 1)
				{
					CseqMusic_Stop(CSEQ_SONG_UKA);
				}
				else
				{
					CseqMusic_Stop(CSEQ_SONG_AKU);
				}
				break;
			}
			case HOWL_VOLUME_TYPE_VOICE:
			{
				if (OptionSlider_soundID)
				{
					OtherFX_Stop1(OptionSlider_soundID);
					OptionSlider_soundID = 0;
				}
				break;
			}
			}
		}
		OptionSlider_BoolPlay = newBoolPlay;
		OptionSlider_Index = newRow;
	}
	// Voice preview alternates the followed driver's clips every 25 frames.
	if (OptionSlider_BoolPlay && OptionSlider_Index == HOWL_VOLUME_TYPE_VOICE)
	{
		struct GameTracker *gGT = GAME_TRACKER;
		u32 frames = gGT->frameTimer_MainFrame_ResetDB;
		if (frames == (frames / 25) * 25)
		{
			if (frames == (frames / 50) * 50)
			{
				OptionSlider_soundID = OtherFX_Play((u16)((u16)GAME_CHARACTER_IDS[gGT->cameraDC[0].driverToFollow->driverID] + 0x1c), 0);
			}
			else
			{
				OptionSlider_soundID = OtherFX_Play((u16)((u16)GAME_CHARACTER_IDS[gGT->cameraDC[0].driverToFollow->driverID] + 0x2c), 0);
			}
		}
	}
}
