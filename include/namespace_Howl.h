#ifndef CTR_NATIVE_NAMESPACE_HOWL_H
#define CTR_NATIVE_NAMESPACE_HOWL_H

#if 0
// this is a type in libsnd.h
struct SndVolume
{
    u16 left;
    u16 right;
};
#endif

enum
{
	AUDIO_NONE = 0,
	AUDIO_LOADING = 1,
	AUDIO_STOP_ALL = 2,
	AUDIO_ADV_HUB = 5,
	AUDIO_ADV_HUB_WAIT = 6,
	AUDIO_GARAGE_ENTRY = 7,
	AUDIO_GARAGE = 8,
	AUDIO_RACE_INTRO = 9,
	AUDIO_TRAFFIC = 10,
	AUDIO_RACING = 11,
	AUDIO_PRE_LAST_LAP = 12,
	AUDIO_FINAL_LAP = 13,
	AUDIO_POST_LAST_LAP = 14,
	AUDIO_LAST_LAP = 15,
	AUDIO_RACE_END = 16,
};
typedef s16 AudioState;

CTR_STATIC_ASSERT(sizeof(AudioState) == 0x2);

struct VoicelineItem
{
	// 0x0
	struct Item item;

	// 0x8
	s16 voiceID;

	// 0xa
	u8 characterID;

	// 0xb
	u8 secondaryCharacterID;

	// 0xc
	s32 startFrame;
};

enum HowlSfxParam
{
	HOWL_SFX_LR_SHIFT = 0,
	HOWL_SFX_DISTORTION_SHIFT = 8,
	HOWL_SFX_VOLUME_SHIFT = 16,
	HOWL_SFX_ECHO_SHIFT = 24,

	HOWL_SFX_LR_CENTER = 0x80,
	HOWL_SFX_DISTORTION_NONE = 0x80,
	HOWL_SFX_VOLUME_MAX = 0xff,

	HOWL_SFX_CENTER_NO_DISTORTION = (HOWL_SFX_DISTORTION_NONE << HOWL_SFX_DISTORTION_SHIFT) | HOWL_SFX_LR_CENTER,
	HOWL_SFX_DEFAULT_FLAGS = (HOWL_SFX_VOLUME_MAX << HOWL_SFX_VOLUME_SHIFT) | HOWL_SFX_CENTER_NO_DISTORTION,
	HOWL_SFX_ECHO_FLAG = 1 << HOWL_SFX_ECHO_SHIFT,
};


enum HowlChannelType
{
	HOWL_CHANNEL_TYPE_ENGINE_FX = 0,
	HOWL_CHANNEL_TYPE_OTHER_FX = 1,
	HOWL_CHANNEL_TYPE_MUSIC = 2,
};

enum HowlVolumeType
{
	HOWL_VOLUME_TYPE_FX = 0,
	HOWL_VOLUME_TYPE_MUSIC = 1,
	HOWL_VOLUME_TYPE_VOICE = 2,
};

enum HowlChannelUpdateFlag
{
	HOWL_CHANNEL_UPDATE_OFF = 0x1,
	HOWL_CHANNEL_UPDATE_KEY_ON = 0x2,
	HOWL_CHANNEL_UPDATE_SPU_ADDR = 0x4,
	HOWL_CHANNEL_UPDATE_ADSR = 0x8,
	HOWL_CHANNEL_UPDATE_PITCH = 0x10,
	HOWL_CHANNEL_UPDATE_REVERB = 0x20,
	HOWL_CHANNEL_UPDATE_VOLUME = 0x40,

	HOWL_CHANNEL_UPDATE_ALL_ATTRS =
	    HOWL_CHANNEL_UPDATE_SPU_ADDR | HOWL_CHANNEL_UPDATE_ADSR | HOWL_CHANNEL_UPDATE_PITCH | HOWL_CHANNEL_UPDATE_REVERB | HOWL_CHANNEL_UPDATE_VOLUME,
	HOWL_CHANNEL_UPDATE_DYNAMIC_ATTRS = HOWL_CHANNEL_UPDATE_PITCH | HOWL_CHANNEL_UPDATE_REVERB | HOWL_CHANNEL_UPDATE_VOLUME,
	HOWL_CHANNEL_UPDATE_RESUME = HOWL_CHANNEL_UPDATE_KEY_ON | HOWL_CHANNEL_UPDATE_ALL_ATTRS,
};


static inline u32 HowlSfx_Pack(u32 lr, u32 distortion, u32 volume, u32 echo)
{
	// NOTE(aalhendi): echo is the raw high-byte field. Most callers use 0/1,
	// but 3D quadblock audio passes QUADBLOCK_FLAG_ENGINE_ECHO (0x80).
	return ((lr & 0xff) << HOWL_SFX_LR_SHIFT) | ((distortion & 0xff) << HOWL_SFX_DISTORTION_SHIFT) | ((volume & 0xff) << HOWL_SFX_VOLUME_SHIFT) |
	       ((echo & 0xff) << HOWL_SFX_ECHO_SHIFT);
}

static inline u32 HowlSfx_LR(u32 flags)
{
	return (flags >> HOWL_SFX_LR_SHIFT) & 0xff;
}

static inline u32 HowlSfx_Distortion(u32 flags)
{
	return (flags >> HOWL_SFX_DISTORTION_SHIFT) & 0xff;
}

static inline u32 HowlSfx_Volume(u32 flags)
{
	return (flags >> HOWL_SFX_VOLUME_SHIFT) & 0xff;
}

static inline u32 HowlSfx_Echo(u32 flags)
{
	return (flags >> HOWL_SFX_ECHO_SHIFT) & 0xff;
}

// Global song indices into howl_songOffsets[].
enum HowlSong
{
	HOWL_SONG_BOSS_RACE = 25, // 0x19, shared by all boss races
	HOWL_SONG_MAIN_MENU = 27,
	HOWL_SONG_ND_CRATE = 28,
	HOWL_SONG_INTRO_RACE = 29,
	HOWL_SONG_OXIDE_END = 30,
	HOWL_SONG_OXIDE_TRUE = 31,
	HOWL_SONG_CREDITS = 32,
};

// Local song indices within a loaded CSEQ song pack. These are relative to
// whatever song pack is currently resident.
enum CseqSong
{
	CSEQ_SONG_LEVEL = 0,
	CSEQ_SONG_AKU = 1,
	CSEQ_SONG_UKA = 2,
};

// similar to SndRegisterAttr in psyq libsnd.h
struct ChannelAttr
{
	// 0x0
	void *spuStartAddr;

	// as + dr = ASDR (envelope standard)

	// 0x4
	s16 ad;
	s16 sr;

	// 0x8
	s16 pitch;

	// 0xa
	s16 reverb;

	// 0xc
	s16 audioL;

	// 0xe
	s16 audioR;

	// 0x10 bytes large
};

// similar to SndVoiceStats in psyq libsnd.h
struct ChannelStats
{
	union
	{
		// 0x0
		struct Item item;

		struct
		{
			// 0x0
			struct ChannelStats *next;

			// 0x4
			struct ChannelStats *prev;
		} links;
	} link;

	// 0x8
	u8 flags;

	// 0x9
	u8 channelID;

	// 0xa
	// ??? set in "noteon"
	u8 unk1;

	// 0xb
	// Type (0=engineFX,1=otherFX,2=music)
	u8 type;

	// 0xc
	// ??? set in "noteon"
	u8 unk2;

	// 0xd
	// union, either or
	u8 drumIndex_pitchIndex;

	// 0xe
	u8 echo;

	// 0xf
	u8 vol;

	// 0x10
	u8 distort;

	// 0x11
	u8 LR;

	// 0x12
	s16 ad;
	s16 sr;

	// 0x16
	s16 timeLeft;

	// 0x18
	// bitshifted top 2 bytes are "CountSounds"
	int soundID; // from Sound_Play

	// 0x1c
	int startFrame;
};

enum GarageSoundPos
{
	GSP_CENTER = 0,
	GSP_LEFT,
	GSP_RIGHT,
	GSP_GONE,
	GSP_NUM
};

struct GarageFX
{
	// enum GarageSoundPos
	u8 gsp_curr;
	u8 gsp_prev;

	// 0x2
	s16 volume;

	// 0x4
	s16 LR;
	u16 padding_0x6;

	// 0x8
	u32 soundIDCount;

	// 0xC - size of each member
};

struct OtherFX
{
	// 0x0
	u8 flags;
	u8 volume;

	// 0x2
	u16 pitch;

	// 0x4
	u16 spuIndex;

	// 0x6
	u16 duration;

	// 0x8 -- size
};

struct EngineFX
{
	// 0x0
	u8 flags;
	u8 volume;

	// 0x2
	u16 pitch;

	// 0x4
	u16 unk;

	// 0x6
	u16 spuIndex;

	// 0x8 -- size
};

struct HowlHeader
{
	int magic;
	int version;
	int unk1;
	int unk2;

	// 0x10
	int numSpuAddrs;
	int numOtherFX;
	int numEngineFX;
	int numBanks;

	// 0x20
	int numSequences;
	int headerSize;

	// 0x28 -- size
};

// Start of a Cseq Pack,
// contains CseqHeader,
// then SampleInstrument array,
// then ShortSamples array,
// then songs (CseqSongHeader + Seq/Note array)
struct CseqHeader
{
	int songSize;

	// 0x4
	u8 numLongSamples;
	u8 numShortSamples;
	u16 numSongs;
};

struct SampleInstrument
{
	// 0x0
	u8 alwaysOne;
	u8 volume;

	// 0x2
	s16 alwaysZero;

	// 0x4
	// middle C at frequency 60
	u16 basePitch;

	// 0x6
	s16 spuIndex;

	// 0x8
	s16 ad;
	s16 sr;

	// 0xC -- end of struct
};

struct SampleDrums
{
	// 0x0
	u8 alwaysOne;
	u8 volume;

	// 0x2
	s16 pitch;

	// 0x4
	s16 spuIndex;

	// 0x6
	s16 alwaysZero;

	// 0x8 -- end of struct
};

// inside CseqPack (after CseqHeader, Instrument Array, and Drums Array)
struct CseqSongHeader
{
	// 0x0
	u8 unk;
	u8 numSeqs;

	// 0x2
	s16 bpm; // beats per minute

	// 0x4
	s16 tpqn; // ticks per quarter note

	// size of numSeqs
	// each seq is an array of SongNote
	// s16 seqOffsetArr[0];
};
#define SONGHEADER_GETSEQOFFARR(x) ((u32)x + sizeof(struct CseqSongHeader))

// right before first note
struct SongNoteHeader
{
	// instrument or drums
	u8 flags;

	u8 unk;

	// char notes[0];
};
#define NOTEHEADER_GETNOTES(x) ((u32)x + sizeof(struct SongNoteHeader))

struct SongSeq
{
	// pointer in SongPool->CseqSequences
	// stored in global array 800902cc songSeq[NUM_SFX_CHANNELS]

	// 0x0
	// & 1 - playing
	// & 2 - song loops
	// & 4 - instrument or drums
	// & 8 - restart song
	u8 flags;

	// 0x1
	u8 soundID;
	u8 unk;

	// 0x3 (SampleInstrument*)
	u8 instrumentID;

	// 0x4
	u8 reverb;

	// one is curr, one is desired

	// 0x5
	u8 vol_Curr;

	// 0x6
	u8 vol_New;

	// 0x7
	u8 vol_StepRate;

	// one is curr, one is desired

	// 0x8
	u8 distort;

	// 0x9
	u8 LR;

	// 0xA
	u8 unk0A;

	// 0xb
	u8 songPoolIndex;

	// 0xc (time until next note is played)
	int NoteLength;

	// 0x10
	int NoteTimeElapsed;

	// 0x14
	u8 *firstNote;

	// 0x18
	u8 *currNote;

	// 0x1C -- size
};

// 80095D84
// Song in SongPool,
// not a song in HOWL file, need renaming
struct Song
{
	// 0x0
	// & 1 = Playing
	// & 2 = Paused (can be &3 in menus)
	// & 4 = needs to stop
	u8 flags;

	// 0x1
	u8 songPoolIndex;

	// 0x2
	// songID out of all songs in RAM
	u16 id;

	// 0x4
	int songSetActiveBits;

	// 0x8
	// ticks per quarter note
	s16 tpqn;

	// 0xA
	// beats per minute
	s16 bpm;

	// 0xC
	int tempo;

	// 0x10
	int unk10;

	// 0x14
	int timeSpentPlaying;

	// 0x18 = vol_Curr
	u8 vol_Curr;
	u8 vol_New;
	u8 vol_StepRate;

	// 0x1b
	u8 numSequences;

	// 0x1c array of all cseq sequences in song
	struct SongSeq *CseqSequences[0x18];
};

struct SongSet
{
	int numSeqs;
	u8 *ptrSongSetBits;
};

struct SampleBlockHeader
{
	u16 numSamples;

	// u16 spuIndexArr[0];
};
#define SBHEADER_GETARR(x) (u16 *)((u32)x + sizeof(struct SampleBlockHeader))

struct SpuAddrEntry
{
	u16 spuAddr;
	u16 spuSize;
};

struct Bank
{
	// 0x0
	s16 bankID;

	// 0x2
	u16 flags;

	// min and max are ranges used in FUN_80029730,
	// range for what kind of data?

	// could also be offset 0x4 as base index,
	// and offset 0x6 as number of elements

	// 0x4
	u16 min;

	// 0x6
	u16 max;

	// 8 elements of 8-byte struct
};

#if 0
enum VoiceType_SFX
{
	VT_Blasted = 1,
	VT_Spinout = 3,
	VT_Jump = 7,
	// 0xa,
	// 0xb,
	// 0xf,
	VT_Turbo = 0x10,
	VT_Crate = 0x13,
}

// This is XA_Game, move to CDSYS, and the WRONG ORDER
enum VoiceType_XAGAME2
{
	VT_ActiveTaunt1=0,
	VT_ActiveTaunt2=1,
	VT_BigAir1,
	VT_BigAir2,
	VT_Finish1,
	VT_Finish2,
	VT_Finish3,
	VT_LaughTaunt1,
	VT_LaughTaunt2,
	VT_Ouch1,
	VT_Ouch2,
	VT_PassiveTaunt1,
	VT_PassiveTaunt2,
	VT_SneakyTaunt1,
	VT_SneakyTaunt2,
	VT_Spinout1,
	VT_Spinout2,
	VT_Yay1,
	VT_Yay2,
	VT_NUM // 0x13
}
#endif

CTR_STATIC_ASSERT(sizeof(SpuReverbAttr) == 0x14);
CTR_STATIC_ASSERT(sizeof(struct VoicelineItem) == 0x10);
CTR_STATIC_ASSERT(sizeof(struct ChannelAttr) == 0x10);
CTR_STATIC_ASSERT(sizeof(struct ChannelStats) == 0x20);
CTR_STATIC_ASSERT(sizeof(struct GarageFX) == 0xC);
CTR_STATIC_ASSERT(OFFSETOF(struct GarageFX, LR) == 0x4);
CTR_STATIC_ASSERT(OFFSETOF(struct GarageFX, soundIDCount) == 0x8);
#define NUM_SFX_CHANNELS 24

struct SoundFadeInput
{
	int unk;
	int desiredVolume;
	int currentVolume;
	int soundID_soundCount;
};

CTR_STATIC_ASSERT(sizeof(struct SoundFadeInput) == 0x10);

CTR_STATIC_ASSERT(sizeof(struct SongSeq) == 0x1C);
CTR_STATIC_ASSERT(sizeof(struct Song) == 0x7C);

extern u32 audioRNG CTR_PSX_MATCH_SECTION(".data");
extern u8 boolAudioEnabled CTR_PSX_MATCH_SECTION(".data");
extern char s_HOWL[] CTR_PSX_MATCH_SECTION(".data");
extern struct SongSet advHubSongSet CTR_PSX_MATCH_SECTION(".data");
extern char reverbModeBossID[] CTR_PSX_MATCH_SECTION(".data");
extern u8 songBankBossID[8] CTR_PSX_MATCH_SECTION(".data");
extern u8 garageSoundIDs[8] CTR_PSX_MATCH_SECTION(".data");
extern u16 countSounds;
extern u16 curReverb;
extern s32 audioAllocSize;
extern s32 numAudioSectors;
extern s32 g_audioAllocPtr;
extern s32 bankSectorOffset;
extern s32 bankFlags;
extern struct Bank *ptrLastBank;
extern struct SampleBlockHeader *ptrSampleBlock1;
extern struct SampleBlockHeader *ptrSampleBlock2;
extern s16 currentVolume;
extern u8 storedVolume;
extern char boolStoringVolume CTR_PSX_MATCH_SECTION(".sbss");
extern s32 songSectorOffset;
extern s16 *ptrCseqSongStartOffset CTR_PSX_MATCH_SECTION(".sbss");
extern struct SampleDrums *ptrCseqShortSamples CTR_PSX_MATCH_SECTION(".sbss");
extern char *ptrCseqSongData CTR_PSX_MATCH_SECTION(".sbss");
extern s32 howl_endOfHowl;
extern u16 *howl_songOffsets;
extern struct SampleInstrument *ptrCseqLongSamples CTR_PSX_MATCH_SECTION(".sbss");
extern char boolCanPlayWrongWaySFX;
extern u8 numAudioBanks;
extern u8 bankLoadStage;
extern s32 criticalSectionCount;
extern s32 numBackup_ChannelStats;
extern s32 OptionSlider_BoolPlay;
extern s32 OptionSlider_Index;
extern u32 OptionSlider_soundID;
extern u8 songLoadStage;
extern u8 boolStereoEnabled;
extern u8 boolCanPlayVoicelines;
extern AudioState audioState;
extern s16 voicelineCooldown;
extern s16 desiredXA_RaceIntroIndex;
extern s32 desiredXA_FinalLapIndex;
extern s16 desiredXA_RaceEndIndex;
extern s16 nTropyVoiceCount;
extern u8 boolNeedXASeek;
extern s32 bankCount;
extern s32 bankPodiumStage;
extern u8 bankLoad54;
extern s32 cseqBoolPlay;
extern u32 cseqHighestIndex;
extern s32 cseqTempo;
extern s32 engineAudioDefaults[2] CTR_PSX_MATCH_SECTION(".bss");
extern s32 engineDistanceDefaults[2] CTR_PSX_MATCH_SECTION(".bss");
extern s32 enginePanDefaults[2] CTR_PSX_MATCH_SECTION(".bss");
extern s32 levelAudioInvalidSpawn;
extern u8 musicLoadInProgress;
extern u8 musicLoadStage;
extern s32 lastFeedbackFrame CTR_PSX_MATCH_SECTION(".bss");
extern s32 howlChainState;

// NOTE(aalhendi): External callers address these HOWL volume and table slots
// absolutely on PSX; HOWL_Load and sibling HOWL units override to .sbss.
extern u8 vol_FX CTR_PSX_MATCH_SECTION(".bss");
extern struct CseqHeader *ptrCseqHeader CTR_PSX_MATCH_SECTION(".bss");
extern u8 vol_Music CTR_PSX_MATCH_SECTION(".bss");
extern u8 vol_Voice CTR_PSX_MATCH_SECTION(".bss");
extern struct HowlHeader *ptrHowlHeader CTR_PSX_MATCH_SECTION(".bss");
extern struct EngineFX *howl_metaEngineFX CTR_PSX_MATCH_SECTION(".bss");
extern struct OtherFX *howl_metaOtherFX CTR_PSX_MATCH_SECTION(".bss");
extern struct SpuAddrEntry *howl_spuAddrs CTR_PSX_MATCH_SECTION(".bss");
extern u16 *howl_bankOffsets CTR_PSX_MATCH_SECTION(".bss");

extern struct Bank howlBanks[8];
extern u32 ChannelUpdateFlags[NUM_SFX_CHANNELS];
extern struct ChannelAttr channelAttrNew[NUM_SFX_CHANNELS];
extern struct ChannelAttr channelAttrCur[NUM_SFX_CHANNELS];
extern struct ChannelStats channelStatsCurr[NUM_SFX_CHANNELS];
extern struct SongSeq songSeq[NUM_SFX_CHANNELS];
extern struct LinkedList channelTaken;
extern struct LinkedList channelFree;
// NOTE(aalhendi): Contiguous 11-sector CSEQ staging buffer (header sector plus ten payload sectors).
extern char howlSongBuffer[11 * 0x800];
extern struct Song songPool[2];
extern CdlFILE KartHWL_CdFile;
extern struct ChannelStats channelStatsPrev[NUM_SFX_CHANNELS];
extern s32 voicelineBackup[4];
extern struct LinkedList Voiceline1;
extern struct LinkedList Voiceline2;
extern struct VoicelineItem voicelinePool[8];
extern s32 timeSet1[0x10];
extern s32 timeSet2[0x10];
extern struct SoundFadeInput soundFadeInput0;
extern struct SoundFadeInput soundFadeInput1;
extern struct GarageFX garageSoundPool[8];

#endif
