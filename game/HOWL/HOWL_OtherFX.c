#include <common.h>
extern struct SpuAddrEntry *howl_spuAddrs CTR_PSX_MATCH_SECTION(".bss");
extern struct OtherFX *howl_metaOtherFX CTR_PSX_MATCH_SECTION(".bss");
extern u8 vol_Voice CTR_PSX_MATCH_SECTION(".bss");
extern u8 vol_FX CTR_PSX_MATCH_SECTION(".bss");

int distortConst_OtherFX[0x100] = {
    0x8000,  0x80B1,  0x8164,  0x8218,  0x82CD,  0x8383,  0x843A,  0x84F1,  0x85AA,  0x8664,  0x871F,  0x87DB,  0x8898,  0x8955,  0x8A14,  0x8AD4,
    0x8B95,  0x8C57,  0x8D1A,  0x8DDF,  0x8EA4,  0x8F6A,  0x9031,  0x90FA,  0x91C3,  0x928E,  0x935A,  0x9426,  0x94F4,  0x95C3,  0x9694,  0x9765,
    0x9837,  0x990B,  0x99E0,  0x9AB6,  0x9B8D,  0x9C65,  0x9D3E,  0x9E19,  0x9EF5,  0x9FD2,  0xA0B0,  0xA18F,  0xA270,  0xA352,  0xA435,  0xA519,
    0xA5FE,  0xA6E5,  0xA7CD,  0xA8B6,  0xA9A1,  0xAA8D,  0xAB7A,  0xAC68,  0xAD58,  0xAE49,  0xAF3B,  0xB02F,  0xB123,  0xB21A,  0xB311,  0xB40A,
    0xB504,  0xB600,  0xB6FD,  0xB7FB,  0xB8FB,  0xB9FC,  0xBAFF,  0xBC03,  0xBD08,  0xBE0F,  0xBF17,  0xC021,  0xC12C,  0xC238,  0xC346,  0xC456,
    0xC567,  0xC679,  0xC78D,  0xC8A2,  0xC9B9,  0xCAD2,  0xCBEC,  0xCD07,  0xCE24,  0xCF43,  0xD063,  0xD184,  0xD2A8,  0xD3CC,  0xD4F3,  0xD61B,
    0xD744,  0xD870,  0xD99D,  0xDACB,  0xDBFB,  0xDD2D,  0xDE60,  0xDF96,  0xE0CC,  0xE205,  0xE33F,  0xE47B,  0xE5B9,  0xE6F8,  0xE839,  0xE97C,
    0xEAC0,  0xEC07,  0xED4F,  0xEE99,  0xEFE4,  0xF132,  0xF281,  0xF3D2,  0xF525,  0xF67A,  0xF7D0,  0xF929,  0xFA83,  0xFBDF,  0xFD3E,  0xFE9E,

    0x10000, 0x10163, 0x102C9, 0x10431, 0x1059B, 0x10706, 0x10874, 0x109E3, 0x10B55, 0x10CC9, 0x10E3E, 0x10FB6, 0x11130, 0x112AB, 0x11429, 0x115A9,
    0x1172B, 0x118AF, 0x11A35, 0x11BBE, 0x11D48, 0x11ED5, 0x12063, 0x121F4, 0x12387, 0x1251C, 0x126B4, 0x1284D, 0x129E9, 0x12B87, 0x12D28, 0x12ECA,
    0x1306F, 0x13217, 0x133C0, 0x1356C, 0x1371A, 0x138CA, 0x13A7D, 0x13C32, 0x13DEA, 0x13FA4, 0x14160, 0x1431F, 0x144E0, 0x146A4, 0x1486A, 0x14A32,
    0x14BFD, 0x14DCB, 0x14F9B, 0x1516D, 0x15342, 0x1551A, 0x156F4, 0x158D1, 0x15AB0, 0x15C92, 0x15E76, 0x1605E, 0x16247, 0x16434, 0x16623, 0x16815,
    0x16A09, 0x16C01, 0x16DFB, 0x16FF7, 0x171F7, 0x173F9, 0x175FE, 0x17806, 0x17A11, 0x17C1E, 0x17E2F, 0x18042, 0x18258, 0x18471, 0x1868D, 0x188AC,
    0x18ACE, 0x18CF3, 0x18F1A, 0x19145, 0x19373, 0x195A4, 0x197D8, 0x19A0F, 0x19C49, 0x19E86, 0x1A0C6, 0x1A309, 0x1A550, 0x1A799, 0x1A9E6, 0x1AC36,
    0x1AE89, 0x1B0E0, 0x1B33A, 0x1B597, 0x1B7F7, 0x1BA5B, 0x1BCC1, 0x1BF2C, 0x1C199, 0x1C40A, 0x1C67F, 0x1C8F6, 0x1CB72, 0x1CDF0, 0x1D072, 0x1D2F8,
    0x1D581, 0x1D80E, 0x1DA9E, 0x1DD32, 0x1DFC9, 0x1E264, 0x1E502, 0x1E7A5, 0x1EA4A, 0x1ECF4, 0x1EFA1, 0x1F252, 0x1F507, 0x1F7BF, 0x1FA7C, 0x1FD3C};

u16 countSounds;

int CountSounds(void)
{
	// watch it increase when scrolling in main menu
	countSounds += 1;
	if (countSounds == 0)
	{
		countSounds = 1;
	}
	return countSounds;
}

// param1 - soundID
// param2:
// 0 - allocate a new channel
// 1 - recycle matching sounds started within 10 frames
// 2 - reject a sound that is already playing
int OtherFX_Play(u32 soundID, int flags)
{
	return OtherFX_Play_LowLevel(soundID & 0xffff, flags & 0xff, HOWL_SFX_DEFAULT_FLAGS);
}

// param_3:
// 0 - normal
// 1 - echo
void OtherFX_Play_Echo(u32 soundID, int flags, int echoFlag)
{
	u32 id = soundID & 0xffff;
	OtherFX_Play_LowLevel(id, flags & 0xff, echoFlag ? HOWL_SFX_DEFAULT_FLAGS | HOWL_SFX_ECHO_FLAG : HOWL_SFX_DEFAULT_FLAGS);
}

int OtherFX_Play_LowLevel(u32 incomingSound, u8 incomingAntiSpam, u32 flags)
{
	// NOTE(aalhendi): Separate argument lifetimes preserve the retail prologue under GCC 2.8.1.
	u32 soundID = incomingSound;
	u8 boolAntiSpam = incomingAntiSpam;
	struct ChannelStats *channel;
	u32 count;
	u16 id;
	struct OtherFX *ptrOtherFX;
	u32 volume;
	u32 LR;
	u32 distortion;
	u32 echo;
	struct ChannelAttr channelAttr;

	if (boolAudioEnabled == 0)
		return 0;
	id = soundID & 0xffff;
	if (id >= (u32)ptrHowlHeader->numOtherFX)
		return 0;
	ptrOtherFX = &howl_metaOtherFX[id];
	if (howl_spuAddrs[ptrOtherFX->spuIndex].spuAddr == 0)
		return 0;

	volume = HowlSfx_Volume(flags);
	LR = HowlSfx_LR(flags);
	distortion = HowlSfx_Distortion(flags);
	echo = HowlSfx_Echo(flags);
	howl_InitChannelAttr_OtherFX(ptrOtherFX, &channelAttr, volume, LR, distortion);
	channelAttr.reverb = echo;
	Smart_EnterCriticalSection();

	if (boolAntiSpam == 2 && Channel_FindSound(id) != 0)
	{
		Smart_ExitCriticalSection();
		return 0;
	}

	soundID &= 0xffff;
	channel = Channel_AllocSlot_AntiSpam(soundID, boolAntiSpam, HOWL_CHANNEL_UPDATE_ALL_ATTRS, &channelAttr);
	if (channel != 0)
	{
		if ((ptrOtherFX->flags & 2) != 0)
			channel->flags |= 4;
		channel->type = HOWL_CHANNEL_TYPE_OTHER_FX;
		channel->unk2 = 0;
		channel->echo = echo;
		channel->vol = volume;
		channel->distort = distortion;
		channel->LR = LR;
		channel->timeLeft = ptrOtherFX->duration;
		count = CountSounds();
		channel->soundID = (count << 16) | soundID;
		// The tracker is read after the initializer and critical-section calls.
		channel->startFrame = GAME_TRACKER->frameTimer_MainFrame_ResetDB;
	}

	Smart_ExitCriticalSection();
#ifdef CTR_NATIVE
	// NOTE(aalhendi): Retail reads address 0x18 after a null allocation; native
	// preserves the no-sound result without accessing unmapped null storage.
	if (channel == 0)
		return 0;
#endif
	return channel->soundID;
}

u32 OtherFX_Modify(u32 soundId, u32 flags)
{
	struct ChannelStats *channel;
	struct ChannelAttr channelAttr;
	// NOTE(aalhendi): These bindings preserve retail operand and saved-register order.
	register u32 modify CTR_PSX_REGISTER("$3");
	struct OtherFX *ptrOtherFX;
	u32 distort;
	u32 volume;
	register u16 echo CTR_PSX_REGISTER("$19");
	register u16 LR CTR_PSX_REGISTER("$20");
	u16 id;
	u16 pitch;
	u32 finalVolume;
	register u32 product CTR_PSX_REGISTER("$8");
	register u32 gain CTR_PSX_REGISTER("$2");

	if (boolAudioEnabled == 0)
		return 0;

	id = soundId & 0xffff;
	if (id >= (u32)ptrHowlHeader->numOtherFX)
		return 0;

	ptrOtherFX = &howl_metaOtherFX[id];
	volume = HowlSfx_Volume(flags);
	distort = HowlSfx_Distortion(flags);
	echo = (u16)HowlSfx_Echo(flags);
	LR = (u16)HowlSfx_LR(flags);

	if ((ptrOtherFX->flags & 4) != 0)
		modify = vol_Voice;
	else
		modify = vol_FX;

	gain = ptrOtherFX->volume;
	product = modify * gain;
	product *= volume;
	// NOTE(aalhendi): Keep the multiplier result before the distortion-threshold setup.
	CTR_PSX_KEEP_VALUE(product);
	finalVolume = product >> 10;
	if (distort != HOWL_SFX_DISTORTION_NONE)
	{
		register u32 samplePitch CTR_PSX_REGISTER("$4");
		// Gain, table, and factor use $2 during separate lifetimes.
		register u32 factor CTR_PSX_REGISTER("$2");
		register s32 *table CTR_PSX_REGISTER("$2");
		table = distortConst_OtherFX;
		samplePitch = ptrOtherFX->pitch;
		factor = table[distort];
		product = samplePitch * factor;
		pitch = product >> 16;
	}
	else
		pitch = ptrOtherFX->pitch;

	// Reverb is visible to SetVolume and is written again after that call.
	channelAttr.reverb = echo;
	Channel_SetVolume(&channelAttr, finalVolume, LR);
	channelAttr.pitch = pitch;
	channelAttr.reverb = echo;

	Smart_EnterCriticalSection();
	channel = Channel_SearchFX_EditAttr(HOWL_CHANNEL_TYPE_OTHER_FX, soundId, HOWL_CHANNEL_UPDATE_DYNAMIC_ATTRS, &channelAttr);
	if (channel != 0)
	{
		channel->echo = echo;
		channel->vol = volume;
		channel->distort = distort;
		channel->LR = LR;
	}
	Smart_ExitCriticalSection();
	return 1;
}

// specific instance of soundID
void OtherFX_Stop1(int soundID_count)
{
	Smart_EnterCriticalSection();

	// specific instance of soundID
	Channel_SearchFX_Destroy(HOWL_CHANNEL_TYPE_OTHER_FX, soundID_count, 0xffffffff);

	Smart_ExitCriticalSection();
}

// all instances of soundID
void OtherFX_Stop2(int soundID_count)
{
	Smart_EnterCriticalSection();

	// all instances of soundID
	Channel_SearchFX_Destroy(HOWL_CHANNEL_TYPE_OTHER_FX, soundID_count & 0xffff, 0xffff);

	Smart_ExitCriticalSection();
}
