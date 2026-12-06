#ifndef CTR_NATIVE_NAMESPACE_CDSYS_H
#define CTR_NATIVE_NAMESPACE_CDSYS_H

enum XA_TYPE
{
	CDSYS_XA_TYPE_MUSIC,
	CDSYS_XA_TYPE_EXTRA,
	CDSYS_XA_TYPE_GAME,


	CDSYS_XA_NUM_TYPES
};

enum DiscMode
{
	DM_DATA,
	DM_AUDIO
};

enum
{
	XA_IDLE = 0,
	XA_SEEKING = 1,
	XA_STARTING = 2,
	XA_PLAYING = 3,
	XA_FADING = 4,
};
typedef s32 XAState;

enum CdsysConstants
{
	CDSYS_LANGUAGE_ENGLISH = 1,
	CDSYS_LANGUAGE_COUNT = 8,
	CDSYS_LANGUAGE_CODE_OFFSET = 4,
	CDSYS_LANGUAGE_CODE_LENGTH = 3,
	CDSYS_XNF_VERSION_RETAIL = 102,

	CDSYS_CD_MODE_XA_AUDIO = CdlModeSpeed | CdlModeRT | CdlModeSize1 | CdlModeSF,
	CDSYS_XA_VOLUME_SHIFT = 7,
	CDSYS_XA_FADE_VOLUME_STEP = 0x400,

	CDSYS_SPU_DECODED_HALF_SAMPLES = 0x100,
	CDSYS_SPU_DECODED_BUFFER_SAMPLES = 0x200,
	CDSYS_SPU_DECODED_IRQ_ADDR = 0x200,
	CDSYS_XA_MAX_SAMPLE_WINDOW = 3,
};

CTR_STATIC_ASSERT(sizeof(XAState) == 0x4);

struct XNF
{
	// 0x0
	int magic;

	// 0x4
	int version;

	// 0x8
	int numTypes;

	// 0xC
	int numXAs_total;

	// 0x10
	int numAudioTracks_total;

	// 0x14
	int numXA[CDSYS_XA_NUM_TYPES];

	// 0x24
	int firstXaIndex[CDSYS_XA_NUM_TYPES];

	// 0x34
	int numSongs[CDSYS_XA_NUM_TYPES];

	// 0x44
	int firstSongIndex[CDSYS_XA_NUM_TYPES];

	// 0x54
	// size = numXAs_total
	// int XaCdPos[0];
};
#define XNF_GETXACDPOS(x) (int *)((u32)x + sizeof(struct XNF))

struct XaSize
{
	char XaIndex;
	char XaPrefix;
	s16 XaBytes;
};

struct AudioMeta
{
	// for inserting "Sxx.XA" string numbers
	char stringIndex_char1;
	char stringIndex_char2;

	// filler
	char junk1;
	char junk2;

	// \XA\MUSIC\S01.XA;1
	// \XA\ENG\EXTRA\S05.XA;1
	// \XA\ENG\GAME\S20.XA;1
	char *name;
};

CTR_STATIC_ASSERT(sizeof(struct AudioMeta) == 8);

extern s32 discMode;
extern s32 boolUseDisc;
extern s32 bool_XnfLoaded;
extern s32 XA_boolFinished;
extern s32 XA_MaxSampleIndex;
extern s32 XA_MaxSampleNumSaved;
extern s32 irqAddr;
extern s32 XA_VolumeDeduct;
extern s32 *ptrArray_numSongs;
extern s32 *ptrArray_firstSongIndex;
extern s32 XA_CurrPos;
extern s32 countPass_CdTransferCallback;
extern s32 xa_numTypes;
extern s32 XA_Playing_Index;
extern struct XaSize *ptrArray_XaSize;
extern s32 XA_StartPos;
extern s32 *ptrArray_NumXAs;
extern s32 unused_8008d700;
extern s32 countPass_CdReadyCallback;
extern s32 XA_VolumeBitshift;
extern s32 XA_EndPos;
extern s32 XA_MaxSampleVal;
extern s32 *ptrArray_XaCdPos;
extern s32 *ptrArray_firstXaIndex;
extern s32 countFail_CdSyncCallback;
extern s32 countFail_CdReadyCallback;

// NOTE(aalhendi): External callers address these XA state scalars absolutely
// on PSX; CDSYS.c defines them in .sdata for gp-relative local access.
extern s32 XA_Playing_Category CTR_PSX_MATCH_SECTION(".bss");
extern s32 XA_PauseFrame CTR_PSX_MATCH_SECTION(".bss");
extern s32 XA_MaxSampleValInArr CTR_PSX_MATCH_SECTION(".bss");
extern s32 XA_CurrOffset CTR_PSX_MATCH_SECTION(".bss");
extern XAState XA_State CTR_PSX_MATCH_SECTION(".bss");

extern s16 SpuDecodedBuf[0x400];
extern s16 unused400[200];
extern CdlLOC cdlFile_CdReady[4];
extern s32 XA_MaxSampleValArr[3];

#endif
