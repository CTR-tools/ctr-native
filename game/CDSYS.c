#include <common.h>

char s_DCH[4] CTR_PSX_MATCH_SECTION(".data.s_DCH") = "DCH";
char s_SPN[4] CTR_PSX_MATCH_SECTION(".data.s_SPN") = "SPN";
char s_ITL[4] CTR_PSX_MATCH_SECTION(".data.s_ITL") = "ITL";
char s_GRM[4] CTR_PSX_MATCH_SECTION(".data.s_GRM") = "GRM";
char s_FRN[4] CTR_PSX_MATCH_SECTION(".data.s_FRN") = "FRN";
char s_ENG[4] CTR_PSX_MATCH_SECTION(".data.s_ENG") = "ENG";
char s_JPN[4] CTR_PSX_MATCH_SECTION(".data.s_JPN") = "JPN";
char s_XINF[8] CTR_PSX_MATCH_SECTION(".data.s_XINF") = "XINF";

char s_XA_ENG_XNF[0x10] CTR_PSX_MATCH_SECTION(".data.s_XA_ENG_XNF") = "\\XA\\ENG.XNF;1";
char s_XA_MUSIC[0x14] CTR_PSX_MATCH_SECTION(".data.s_XA_MUSIC") = "\\XA\\MUSIC\\S00.XA;1";
char s_XA_ENG_EXTRA[0x18] CTR_PSX_MATCH_SECTION(".data.s_XA_ENG_EXTRA") = "\\XA\\ENG\\EXTRA\\S00.XA;1";
char s_XA_ENG_GAME[0x18] CTR_PSX_MATCH_SECTION(".data.s_XA_ENG_GAME") = "\\XA\\ENG\\GAME\\S00.XA;1";
char *xaLanguagePtrs[8] CTR_PSX_MATCH_SECTION(".data.xaLanguagePtrs") = {s_JPN, s_ENG, s_FRN, s_GRM, s_ITL, s_SPN, s_DCH};
struct AudioMeta audioMeta[3] CTR_PSX_MATCH_SECTION(".data.audioMeta") = {
    [0] = {.stringIndex_char1 = 0xB, .stringIndex_char2 = 0xC, .name = s_XA_MUSIC},
    [1] = {.stringIndex_char1 = 0xF, .stringIndex_char2 = 0x10, .name = s_XA_ENG_EXTRA},
    [2] = {.stringIndex_char1 = 0xE, .stringIndex_char2 = 0xF, .name = s_XA_ENG_GAME},
};


s32 discMode CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 boolUseDisc CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 bool_XnfLoaded CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 XA_boolFinished CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 XA_MaxSampleIndex CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 XA_MaxSampleNumSaved CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 irqAddr CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 XA_VolumeDeduct CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 *ptrArray_numSongs CTR_PSX_MATCH_SECTION(".sdata") = NULL;
s32 *ptrArray_firstSongIndex CTR_PSX_MATCH_SECTION(".sdata") = NULL;
s32 XA_CurrPos CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 countPass_CdTransferCallback CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 xa_numTypes CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 XA_Playing_Index CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 XA_Playing_Category CTR_PSX_MATCH_SECTION(".sdata") = 0;
struct XaSize *ptrArray_XaSize CTR_PSX_MATCH_SECTION(".sdata") = NULL;
s32 XA_PauseFrame CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 XA_StartPos CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 XA_MaxSampleValInArr CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 XA_CurrOffset CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 *ptrArray_NumXAs CTR_PSX_MATCH_SECTION(".sdata") = NULL;
s32 unused_8008d700 CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 countPass_CdReadyCallback CTR_PSX_MATCH_SECTION(".sdata") = 0;
XAState XA_State CTR_PSX_MATCH_SECTION(".sdata") = XA_IDLE;
s32 XA_VolumeBitshift CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 XA_EndPos CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 XA_MaxSampleVal CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 *ptrArray_XaCdPos CTR_PSX_MATCH_SECTION(".sdata") = NULL;
s32 *ptrArray_firstXaIndex CTR_PSX_MATCH_SECTION(".sdata") = NULL;
s32 countFail_CdSyncCallback CTR_PSX_MATCH_SECTION(".sdata") = 0;
s32 countFail_CdReadyCallback CTR_PSX_MATCH_SECTION(".sdata") = 0;

s16 SpuDecodedBuf[0x400] CTR_PSX_MATCH_SECTION(".bss.SpuDecodedBuf") = {0};
s16 unused400[200] CTR_PSX_MATCH_SECTION(".bss.unused400") = {0};
CdlLOC cdlFile_CdReady[4] CTR_PSX_MATCH_SECTION(".bss.cdlFile_CdReady") = {0};
s32 XA_MaxSampleValArr[3] CTR_PSX_MATCH_SECTION(".bss.XA_MaxSampleValArr") = {0};

// NOTE(aalhendi): CD/SPU callbacks communicate through full-width volatile slots.
#define CDSYS_VOL_S32(sym)        (*(volatile s32 *)&(sym))
#define CDSYS_VOL_XA_STATE        (*(volatile XAState *)&XA_State)
#define CDSYS_VOL_S32_PTR(sym)    (*(s32 *volatile *)&(sym))
#define CDSYS_VOL_XASIZE_PTR(sym) (*(struct XaSize *volatile *)&(sym))
#define CDSYS_XNF_NAME            (s_XA_ENG_XNF)
#define CDSYS_EXTRA_NAME          (s_XA_ENG_EXTRA)
#define CDSYS_GAME_NAME           (s_XA_ENG_GAME)
#define CDSYS_LANGUAGES           (xaLanguagePtrs)
#define CDSYS_AUDIO_META          (audioMeta)
#ifndef CDSYS_READ_XNF_MAGIC
#define CDSYS_READ_XNF_MAGIC(headerMagic, expectedMagic, header) \
	do                                                           \
	{                                                            \
		(headerMagic) = CTR_ReadU32AlignedLE(header);            \
		(expectedMagic) = CTR_ReadU32AlignedLE(s_XINF);          \
	} while (0)
#endif

#if defined(CTR_NATIVE)
#include <platform/native_audio.h>
#endif

b32 CDSYS_Init(b32 useDisc)
{
	register b32 result CTR_PSX_REGISTER("$2");
	boolUseDisc = useDisc;

	unused400[0] = 0;

	// if using parallel port (Naughty Dog Devs only)
	if (useDisc != 0)
	{
		// if Cd does not initialize
		if (CdInit() == 0)
		{
			result = 0;
			CTR_PSX_OBSERVE_VALUE(result);
			// use parallel port (Naughty Dog Devs only)
			boolUseDisc = 0;
			CTR_PSX_MEMORY_BARRIER();
			return result;
		}

		CdSetDebug(1);
	}

	discMode = -1;
	bool_XnfLoaded = 0;

	XA_State = XA_IDLE;
	XA_boolFinished = 0;

	countFail_CdSyncCallback = 0;
	countPass_CdReadyCallback = 0;
	countFail_CdReadyCallback = 0;
	XA_CurrOffset = 0;
	countPass_CdTransferCallback = 0;

	XA_Playing_Category = 0;
	XA_Playing_Index = 0;

	XA_StartPos = 0;
	XA_EndPos = 0;

	XA_VolumeBitshift = 0;
	XA_VolumeDeduct = 0;

	XA_MaxSampleVal = 0;
	XA_MaxSampleValInArr = 0;

	irqAddr = 0;

	unused_8008d700 = 0;

	XA_CurrPos = 0;
	XA_PauseFrame = 0;
	CTR_PSX_MEMORY_BARRIER();

	CDSYS_SetMode_StreamData();

	CDSYS_SetXAToLang(CDSYS_LANGUAGE_ENGLISH);

	Voiceline_PoolClear();

	return true;
}


u32 CDSYS_GetFilePosInt(char *fileString, int *filePos)
{
	CdlFILE cdlFile;
	u32 result;

	if (CdSearchFile(&cdlFile, fileString) != 0)
	{
		*filePos = CdPosToInt(&cdlFile.pos);
		result = 1;
	}
	else
	{
		CTR_PSX_ZERO_VALUE(result);
	}
	return result;
}


void CDSYS_SetMode_StreamData()
{
	u8 buf[8];
	s32 xnfLoaded;

#if defined(CTR_NATIVE)
	// NOTE(aalhendi): Native has no disc-mode switch, but retail force-stops
	// XA on every data-mode entry via CDSYS_XAPauseForce when XNF is loaded.
	// Mirror that safety net so any caller expecting XA to be stopped before
	// data reads begin keeps working. Guarded by XA_State so early-boot
	// callers (CDSYS_Init, bigfile load, HOWL load) that run before gGT or
	// any XA playback exists are no-ops.
	if (XA_State != XA_IDLE)
	{
		CDSYS_XAPauseForce();
	}
	return;
#endif

	// quit if using parallel
	if (boolUseDisc == 0)
	{
		return;
	}

	if (discMode == DM_DATA)
	{
		return;
	}

	// if XAs "might" be in play, cause XNF loaded
	if (bool_XnfLoaded != 0)
	{
		// force stop, and cancel callbacks
		CDSYS_XAPauseForce();
	}

	// https://www.cybdyn-systems.com.au/forum/viewtopic.php?t=1956
	// CdControl('\x0e',local_10,(u8 *)0x0);
	// param_1: 0xe = CdlSetmode
	// param_2: 0x80 = Speed mode (separate modes exist)
	// param_3: 0 = normal speed, 1 = double speed

	// Set Mode to Data
	buf[0] = CdlModeSpeed;
	CdControl(CdlSetmode, buf, 0);

	xnfLoaded = bool_XnfLoaded;
	CDSYS_VOL_XA_STATE = XA_IDLE;
	CDSYS_VOL_S32(discMode) = DM_DATA;

	if (xnfLoaded != 0)
	{
		CdSyncCallback(0);
		CdReadyCallback(0);
	}
}


void CDSYS_SetMode_StreamAudio()
{
	u8 buf[8];

	if (boolUseDisc == 0)
	{
		return;
	}

	if (bool_XnfLoaded == 0)
	{
		return;
	}

	if (discMode == DM_AUDIO)
	{
		return;
	}

	// https://www.cybdyn-systems.com.au/forum/viewtopic.php?t=1956
	// CdControl('\x0e',local_10,(u8 *)0x0);
	// param_1: 0xe = CdlSetmode
	// param_2: 0xE8 = set speed, play ADPCM, set sector
	// param_3: 0 = normal speed, 1 = double speed

	// Set Mode to Audio
	buf[0] = CDSYS_CD_MODE_XA_AUDIO;
	CdControl(CdlSetmode, buf, 0);

	discMode = DM_AUDIO;
	CDSYS_VOL_XA_STATE = XA_IDLE;

	CdSyncCallback(CDSYS_XaCallbackCdSync);
	CdReadyCallback(CDSYS_XaCallbackCdReady);
}


int CDSYS_SetXAToLang(int lang)
{
	char **xaLang;
	register char **languageTable CTR_PSX_REGISTER("$2");
	char *languageCode;
	register char *destination CTR_PSX_REGISTER("$4");
	s32 fileSize;
	u8 *cursor;
	s32 value;
	register s32 numXAs CTR_PSX_REGISTER("$3");
	register s32 expectedTypes CTR_PSX_REGISTER("$2");
	s32 expectedMagic;
	s32 numTypes;
	s32 categoryID;
	register s32 categoryOffset CTR_PSX_REGISTER("$18");
	struct AudioMeta *am;

	if (boolUseDisc == 0)
	{
		return 1;
	}
	if (lang >= CDSYS_LANGUAGE_COUNT)
	{
		goto failed;
	}

	bool_XnfLoaded = 0;
	CTR_PSX_MEMORY_BARRIER();
	CDSYS_SetMode_StreamData();

	languageCode = &CDSYS_XNF_NAME[CDSYS_LANGUAGE_CODE_OFFSET];
	destination = languageCode;
	CTR_PSX_OBSERVE_VALUE(destination);
	languageTable = CDSYS_LANGUAGES;
	CTR_PSX_DEPEND_VALUE(lang, languageTable);
	xaLang = &languageTable[lang];
	strncpy(destination, *xaLang, CDSYS_LANGUAGE_CODE_LENGTH);
	strncpy(&CDSYS_EXTRA_NAME[CDSYS_LANGUAGE_CODE_OFFSET], *xaLang, CDSYS_LANGUAGE_CODE_LENGTH);
	strncpy(&CDSYS_GAME_NAME[CDSYS_LANGUAGE_CODE_OFFSET], *xaLang, CDSYS_LANGUAGE_CODE_LENGTH);

	cursor = LOAD_XnfFile(languageCode - CDSYS_LANGUAGE_CODE_OFFSET, 0, &fileSize);

	// read error
	if (cursor == 0)
	{
		return 0;
	}

	// NOTE(aalhendi): XNF is serialized data. Advance a byte cursor by the
	// canonical member sizes instead of indexing across distinct scalar fields.
	CDSYS_READ_XNF_MAGIC(value, expectedMagic, cursor);
	cursor += sizeof(((struct XNF *)0)->magic);
	if (value != expectedMagic)
	{
		goto failed;
	}
	CTR_PSX_KEEP_VALUE_RELAXED(cursor);

	value = CTR_ReadU32AlignedLE(cursor);
	cursor += sizeof(((struct XNF *)0)->version);
	if (value != CDSYS_XNF_VERSION_RETAIL)
	{
		goto failed;
	}
	CTR_PSX_KEEP_VALUE_RELAXED(cursor);

	value = CTR_ReadU32AlignedLE(cursor);
	// NOTE(aalhendi): Keep the comparison temporary independent of the loaded header word.
	CTR_PSX_BIND_VALUE_CLOBBER(value, "$2");
	expectedTypes = CDSYS_XA_NUM_TYPES;
	CTR_PSX_OBSERVE_VALUE(expectedTypes);
	xa_numTypes = value;
	CTR_PSX_OBSERVE_MEMORY(xa_numTypes);
	cursor += sizeof(((struct XNF *)0)->numTypes);
	if (value != expectedTypes)
	{
	failed:
		CTR_PSX_MEMORY_BARRIER();
		return 0;
	}
	CTR_PSX_KEEP_VALUE_RELAXED(cursor);

	numXAs = CTR_ReadU32AlignedLE(cursor);
	cursor += sizeof(((struct XNF *)0)->numXAs_total) + sizeof(((struct XNF *)0)->numAudioTracks_total);
	CDSYS_VOL_S32_PTR(ptrArray_NumXAs) = (s32 *)cursor;
	cursor += sizeof(((struct XNF *)0)->numXA);
	CDSYS_VOL_S32_PTR(ptrArray_firstXaIndex) = (s32 *)cursor;
	cursor += sizeof(((struct XNF *)0)->firstXaIndex);
	CDSYS_VOL_S32_PTR(ptrArray_numSongs) = (s32 *)cursor;
	cursor += sizeof(((struct XNF *)0)->numSongs);
	CDSYS_VOL_S32_PTR(ptrArray_firstSongIndex) = (s32 *)cursor;
	cursor += sizeof(((struct XNF *)0)->firstSongIndex);
	categoryID = 0;
	// The logical category and its byte offset advance independently through
	// the per-category word tables and the AudioMeta array.
	CTR_PSX_COPY_VALUE(categoryOffset, categoryID);
	am = CDSYS_AUDIO_META;
	CDSYS_VOL_S32_PTR(ptrArray_XaCdPos) = (s32 *)cursor;
	cursor += numXAs * sizeof(s32);
	CTR_PSX_KEEP_VALUE_RELAXED(cursor);
	CDSYS_VOL_XASIZE_PTR(ptrArray_XaSize) = (struct XaSize *)cursor;

	do
	{
		s32 xaID;
		s32 count;
		register s32 *categoryEntry CTR_PSX_REGISTER("$2");
		CTR_PSX_KEEP_VALUE_RELAXED(am);
		categoryEntry = ptrArray_NumXAs;
		CTR_PSX_ADD_POINTER_OFFSET_OFFSET_FIRST(categoryEntry, categoryEntry, categoryOffset);
		count = *categoryEntry;

		for (xaID = 0; xaID < count;)
		{
			s32 firstXaIndex;
			s32 found;
			register s32 *returnPtr_xaCdPos CTR_PSX_REGISTER("$3");
			am->name[(u8)am->stringIndex_char1] = '0' + (xaID / 10);
			am->name[(u8)am->stringIndex_char2] = '0' + (xaID % 10);

			categoryEntry = ptrArray_firstXaIndex;
			destination = am->name;
			CTR_PSX_DEPEND_VALUE(categoryEntry, destination);
			CTR_PSX_ADD_POINTER_OFFSET_OFFSET_FIRST(categoryEntry, categoryEntry, categoryOffset);
			firstXaIndex = *categoryEntry;
			CTR_PSX_LOAD_WORD_AFTER(returnPtr_xaCdPos, ptrArray_XaCdPos, firstXaIndex);
			returnPtr_xaCdPos += firstXaIndex;
			CTR_PSX_KEEP_VALUE_RELAXED(returnPtr_xaCdPos);
			returnPtr_xaCdPos += xaID;

			// quit on error to find XA file
			found = CDSYS_GetFilePosInt(destination, returnPtr_xaCdPos);
			CTR_PSX_OBSERVE_VALUE(xaID);
			xaID++;
			if (found == 0)
			{
				goto failed;
			}
			categoryEntry = ptrArray_NumXAs;
			CTR_PSX_ADD_POINTER_OFFSET_OFFSET_FIRST(categoryEntry, categoryEntry, categoryOffset);
			count = *categoryEntry;
		}
		categoryOffset += sizeof(s32);
		CTR_PSX_LOAD_WORD_AFTER(numTypes, xa_numTypes, categoryOffset);
		CTR_PSX_OBSERVE_VALUE(numTypes);
		categoryID++;
		am++;
	} while (categoryID < numTypes);

	bool_XnfLoaded = 1;
	return 1;
}


// The unused argument is required by CdlCB.
void CDSYS_XaCallbackCdSync(u8 result, u8 *unk)
{
	u32 com;
	(void)unk;

	if (result == CdlComplete)
	{
		// determine CdlSeekL or CdlSeekP
		com = CdLastCom() - 0x15;

		if (com < 2)
		{
			XA_State = XA_IDLE;
			// NOTE(aalhendi): Complete the callback store before its return branch.
			CTR_PSX_MEMORY_BARRIER();
		}

		return;
	}

	countFail_CdSyncCallback++;
}


// The unused argument is required by CdlCB.
void CDSYS_XaCallbackCdReady(u8 result, u8 *unk)
{
	(void)unk;
	if (result == CdlDataReady)
	{
		CdGetSector(&cdlFile_CdReady[0], 3);
		CDSYS_VOL_S32(XA_CurrPos) = CdPosToInt(&cdlFile_CdReady[0]);

		if (
		    // queued to start (CD seeking?)
		    (CDSYS_VOL_XA_STATE == XA_STARTING) && (CDSYS_VOL_S32(XA_CurrPos) >= CDSYS_VOL_S32(XA_StartPos)))
		{
			// XA playing
			CDSYS_VOL_XA_STATE = XA_PLAYING;

			CDSYS_VOL_S32(XA_CurrOffset) = (CDSYS_VOL_S32(XA_CurrPos) - CDSYS_VOL_S32(XA_StartPos)) * 4;
		}

		if (
		    // XA is playing
		    (CDSYS_VOL_XA_STATE == XA_PLAYING) && (CDSYS_VOL_S32(XA_CurrPos) > CDSYS_VOL_S32(XA_EndPos)))
		{
			// XA should stop
			CDSYS_VOL_XA_STATE = XA_FADING;

			// disable music
			CDSYS_VOL_S32(XA_VolumeDeduct) = CDSYS_XA_FADE_VOLUME_STEP;
		}

		CDSYS_VOL_S32(countPass_CdReadyCallback)++;
		CTR_PSX_MEMORY_BARRIER();
		return;
	}

	CDSYS_VOL_S32(countFail_CdReadyCallback)++;
}


void CDSYS_SpuCallbackIRQ(void)
{
	// disable IRQ, now that it's finished
	SpuSetIRQ(0);

	// SPU_CDONLY writes the two-channel CD storage, not the full four-channel
	// SDK object. Each channel has two 256-sample halves; the transfer callback
	// selects a half for amplitude tracking.
	SpuReadDecodedData(SpuDecodedBuf, SPU_CDONLY);

	if ((CDSYS_VOL_S32(XA_boolFinished) == 0) &&

	    // if XA is requested to stop,
	    // either by CdReadyCallback,
	    // or CDSYS_XAPauseRequest
	    (CDSYS_VOL_XA_STATE == XA_FADING))
	{
		// fade volume to zero, over multiple frames

		CDSYS_VOL_S32(XA_VolumeBitshift) -= CDSYS_VOL_S32(XA_VolumeDeduct);

		if (CDSYS_VOL_S32(XA_VolumeBitshift) < 0)
		{
			CDSYS_VOL_S32(XA_VolumeBitshift) = 0;
			CDSYS_VOL_S32(XA_boolFinished) = 1;
		}

		SpuSetCommonCDVolume((s16)CDSYS_VOL_S32(XA_VolumeBitshift), (s16)CDSYS_VOL_S32(XA_VolumeBitshift));
	}

	// really? ND bug? or variable reuse?
	XA_CurrOffset++;
}


void CDSYS_SpuCallbackTransfer(void)
{
	if (irqAddr == 0)
	{
		CDSYS_VOL_S32(irqAddr) = CDSYS_SPU_DECODED_IRQ_ADDR;
		CTR_PSX_MEMORY_BARRIER();
	}
	else
	{
		CDSYS_VOL_S32(irqAddr) = 0;
	}

	SpuSetIRQAddr(CDSYS_VOL_S32(irqAddr));
	SpuSetIRQ(1);

	CDSYS_VOL_S32(countPass_CdTransferCallback)++;
	CTR_PSX_MEMORY_BARRIER();

	CDSYS_SpuGetMaxSample();
}


void CDSYS_SpuEnableIRQ(void)
{
	int i;
	XA_MaxSampleVal = 0;
	XA_MaxSampleValInArr = 0;
	for (i = 0; i < CDSYS_SPU_DECODED_BUFFER_SAMPLES; i++)
	{
		SpuDecodedBuf[i] = 0;
	}

	SpuSetTransferMode(SPU_TRANSFER_BY_DMA);
	SpuSetTransferCallback(CDSYS_SpuCallbackTransfer);
	SpuSetIRQCallback(CDSYS_SpuCallbackIRQ);

	CDSYS_VOL_S32(irqAddr) = CDSYS_SPU_DECODED_IRQ_ADDR;
	CDSYS_VOL_S32(unused_8008d700) = 0;

	SpuSetIRQAddr(CDSYS_VOL_S32(irqAddr));
	SpuSetIRQ(1);
}


void CDSYS_SpuDisableIRQ(void)
{
	SpuSetIRQ(0);
	SpuSetIRQCallback(0);
	SpuSetTransferCallback(0);

	XA_MaxSampleVal = 0;
	XA_MaxSampleValInArr = 0;
}


#if defined(CTR_NATIVE)
internal s32 CDSYS_NativeGetXAFadeAmount(s32 fadeSteps)
{
	if (fadeSteps <= 0)
	{
		fadeSteps = 1;
	}

	if (XA_VolumeDeduct <= 0)
	{
		return XA_VolumeBitshift;
	}

	if (fadeSteps >= (XA_VolumeBitshift + XA_VolumeDeduct - 1) / XA_VolumeDeduct)
	{
		return XA_VolumeBitshift;
	}

	return XA_VolumeDeduct * fadeSteps;
}

static void CDSYS_SaveMaxSample(int max)
{
	// save max for this block
	XA_MaxSampleVal = max;
	XA_MaxSampleValArr[XA_MaxSampleIndex] = max;

	// Cycle through ring buffer
	XA_MaxSampleIndex++;
	if (XA_MaxSampleIndex >= CDSYS_XA_MAX_SAMPLE_WINDOW)
	{
		XA_MaxSampleIndex = 0;
	}

	if (XA_MaxSampleNumSaved < CDSYS_XA_MAX_SAMPLE_WINDOW)
	{
		XA_MaxSampleNumSaved++;
	}

	// Find max of last 3 block maxes,
	// as long as 3 blocks have already passed
	XA_MaxSampleValInArr = 0;
	int index = XA_MaxSampleIndex;
	for (int i = XA_MaxSampleNumSaved; i > 0; i--)
	{
		index--;
		if (index < 0)
		{
			index = CDSYS_XA_MAX_SAMPLE_WINDOW - 1;
		}

		if (XA_MaxSampleValInArr < XA_MaxSampleValArr[index])
		{
			XA_MaxSampleValInArr = XA_MaxSampleValArr[index];
		}
	}
}

void CDSYS_SpuGetMaxSampleAtOffset(int xaCurrOffset)
{
	// NOTE(aalhendi): Retail reads decoded CD-XA samples from SPU IRQ
	// buffers. Native XA is decoded by the native audio backend, so feed
	// the same amplitude globals from the matching native PCM block.
	if (boolUseDisc == 0)
	{
		CDSYS_SaveMaxSample(NativeAudio_GetXAMaxSampleAtOffset(xaCurrOffset));
		return;
	}

	CDSYS_SpuGetMaxSample();
}
#endif

void CDSYS_SpuGetMaxSample(void)
{
	s32 rawSample;
	s16 sample;
	s16 max;
	int start;
	int end;
	int i;
	int index;
	max = 0;

#if defined(CTR_NATIVE)
	if (boolUseDisc == 0)
	{
		CDSYS_SaveMaxSample(NativeAudio_GetXAMaxSample());
		return;
	}
#endif

	if (boolUseDisc == 0)
	{
		return;
	}

	if (irqAddr == 0)
	{
		start = 0;
		end = CDSYS_SPU_DECODED_HALF_SAMPLES;
	}
	else
	{
		start = CDSYS_SPU_DECODED_HALF_SAMPLES;
		end = CDSYS_SPU_DECODED_BUFFER_SAMPLES;
	}

	// absolute value, find max in block
	for (i = start; i < end; i++)
	{
		rawSample = SpuDecodedBuf[i];
		sample = rawSample;
		if (rawSample < 0)
		{
			// NOTE(aalhendi): Retail negates in place and compares the signed
			// low halfword; -32768 therefore remains negative rather than clipping.
			CTR_PSX_NEGATE_IN_PLACE(sample);
		}
		if (max < sample)
		{
			max = sample;
		}
	}

	// save max for this block
	CDSYS_VOL_S32(XA_MaxSampleVal) = max;
	XA_MaxSampleValArr[XA_MaxSampleIndex] = CDSYS_VOL_S32(XA_MaxSampleVal);

	// Cycle through ring buffer
	XA_MaxSampleIndex++;
	if (XA_MaxSampleIndex >= CDSYS_XA_MAX_SAMPLE_WINDOW)
	{
		XA_MaxSampleIndex = 0;
	}

	if (XA_MaxSampleNumSaved < CDSYS_XA_MAX_SAMPLE_WINDOW)
	{
		XA_MaxSampleNumSaved++;
	}

	// Find the maximum among the available blocks in the three-block history.
	XA_MaxSampleValInArr = 0;
	i = XA_MaxSampleIndex;
	index = XA_MaxSampleNumSaved;
	if (index != 0)
	{
		for (index--; index != -1; index--)
		{
			i--;
			if (i < 0)
			{
				i = CDSYS_XA_MAX_SAMPLE_WINDOW - 1;
			}

			if (XA_MaxSampleValInArr < XA_MaxSampleValArr[i])
			{
				XA_MaxSampleValInArr = XA_MaxSampleValArr[i];
			}
		}
	}
}


int CDSYS_XAGetNumTracks(int categoryID)
{
	if (boolUseDisc == 0)
	{
	no_tracks:
		return 0;
	}
	else if (categoryID >= CDSYS_XA_NUM_TYPES)
	{
		goto no_tracks;
	}

	return ptrArray_numSongs[categoryID];
}


int CDSYS_XASeek(b32 boolCdControl, int categoryID, int xaID)
{
	CdlLOC loc;
	s32 com;
	register struct XaSize *xas CTR_PSX_REGISTER("$3");
	s32 sum;
	register s32 *cdPositions CTR_PSX_REGISTER("$2");
	register s32 prefix CTR_PSX_REGISTER("$3");
	s32 *firstXa;
	s32 firstSong;
	s32 firstXaIndex;
	s32 *positionsBase;

	if (boolUseDisc == 0)
	{
		return 1;
	}

	if (bool_XnfLoaded == 0)
	{
		return 0;
	}

	if (categoryID >= CDSYS_XA_NUM_TYPES)
	{
		return 0;
	}

	if (xaID >= CDSYS_XAGetNumTracks(categoryID))
	{
		return 0;
	}

	if (discMode != DM_AUDIO)
	{
		CDSYS_SetMode_StreamAudio();
	}

	firstSong = ptrArray_firstSongIndex[categoryID];
	// Resolve the category's base before adding the track and XA-file indices.
	CTR_PSX_LOAD_WORD_AFTER(xas, ptrArray_XaSize, firstSong);
	xas += firstSong;
	CTR_PSX_KEEP_VALUE_RELAXED(xas);
	xas += xaID;
	firstXa = CDSYS_VOL_S32_PTR(ptrArray_firstXaIndex);
	CTR_PSX_DEPEND_VALUE(xas, firstXa);
	prefix = (u8)xas->XaPrefix;
	CTR_PSX_LOAD_WORD_AFTER(firstXaIndex, firstXa[categoryID], prefix * sizeof(s32));
	CTR_PSX_LOAD_WORD_AFTER(positionsBase, ptrArray_XaCdPos, firstXaIndex);
	CTR_PSX_ADD_POINTER_OFFSET_OFFSET_FIRST(cdPositions, positionsBase, firstXaIndex * sizeof(s32));
	sum = cdPositions[prefix];

	CdIntToPos(sum, &loc);

	CDSYS_VOL_XA_STATE = XA_SEEKING;
	CTR_PSX_MEMORY_BARRIER();

	com = CdlSeekP;
	if (boolCdControl != 0)
	{
		com = CdlSeekL;
	}

	CdControl(com, (u8 *)&loc, 0);

	return 1;
}


int CDSYS_XAGetTrackLength(int categoryID, int xaID)
{
	register struct XaSize *xas CTR_PSX_REGISTER("$3");
	s32 firstSong;
	if (boolUseDisc == 0)
	{
#if defined(CTR_NATIVE)
		return NativeAudio_GetXATrackLength(categoryID, xaID);
#endif
		return 0;
	}

	if (bool_XnfLoaded == 0)
	{
		return 0;
	}

	if (categoryID >= CDSYS_XA_NUM_TYPES)
	{
		return 0;
	}

	if (xaID >= CDSYS_XAGetNumTracks(categoryID))
	{
		return 0;
	}

	firstSong = ptrArray_firstSongIndex[categoryID];
	CTR_PSX_LOAD_WORD_AFTER(xas, ptrArray_XaSize, firstSong);
	xas += firstSong;
	CTR_PSX_KEEP_VALUE_RELAXED(xas);
	xas += xaID;
	return xas->XaBytes;
}


int CDSYS_XAPlay(int categoryID, int xaID)
{
	u8 buf1[8];
	u8 buf2[8];
	s32 vol;
	struct XaSize *xas;
	s32 sum;
	register s32 *cdPositions CTR_PSX_REGISTER("$2");
	register CdlLOC *loc CTR_PSX_REGISTER("$18");
	register s32 prefix CTR_PSX_REGISTER("$3");
	s32 *firstXa;
	register s32 *positionsBase CTR_PSX_REGISTER("$4");
	s32 firstXaIndex;
	s32 endPos;
	register s32 command CTR_PSX_REGISTER("$4");
	register u8 *argument CTR_PSX_REGISTER("$5");
	register u8 *result CTR_PSX_REGISTER("$6");

	if (boolUseDisc == 0)
	{
#if defined(CTR_NATIVE)
		int nativeVol = (categoryID == CDSYS_XA_TYPE_MUSIC) ? vol_Music : vol_Voice;

		// NOTE(aalhendi): Native CD has no CD-XA IRQ stream. Feed extracted
		// XA assets to the native audio backend and synthesize the minimal
		// retail XA state gates.
		if (NativeAudio_PlayXATrack(categoryID, xaID, nativeVol << CDSYS_XA_VOLUME_SHIFT, nativeVol << CDSYS_XA_VOLUME_SHIFT) == 0)
		{
			return 0;
		}

		XA_State = XA_PLAYING;
		XA_Playing_Index = xaID;
		XA_Playing_Category = categoryID;
		XA_VolumeBitshift = nativeVol << CDSYS_XA_VOLUME_SHIFT;
		XA_boolFinished = 0;
		XA_CurrOffset = 0;
		XA_MaxSampleIndex = 0;
		XA_MaxSampleNumSaved = 0;
		for (int i = 0; i < CDSYS_XA_MAX_SAMPLE_WINDOW; i++)
		{
			XA_MaxSampleValArr[i] = 0;
		}
		XA_MaxSampleVal = 0;
		XA_MaxSampleValInArr = 0;
		return 1;
#endif
		return 1;
	}

	if (bool_XnfLoaded == 0)
	{
		goto failed;
	}

	if (categoryID >= CDSYS_XA_NUM_TYPES)
	{
		return 0;
	}

	if (xaID >= CDSYS_XAGetNumTracks(categoryID))
	{
		return 0;
	}

	CTR_PSX_CLOBBER("$2");
	if (GAME_LOAD_IN_PROGRESS != 0)
	{
		OtherFX_Play(5, 1);
		return 0;
	}

	if (discMode != DM_AUDIO)
	{
		CDSYS_SetMode_StreamAudio();
	}

	XA_State = XA_STARTING;
	XA_Playing_Category = categoryID;
	XA_Playing_Index = xaID;
	CTR_PSX_MEMORY_BARRIER();

	// NOTE(aalhendi): Each volume branch opens its own absolute byte slot;
	// release the branch temporary before that branch-local address lifetime.
	if (categoryID == CDSYS_XA_TYPE_MUSIC)
	{
		CTR_PSX_CLOBBER("$2");
		vol = vol_Music << CDSYS_XA_VOLUME_SHIFT;
	}
	else
	{
		CTR_PSX_CLOBBER("$2");
		vol = vol_Voice << CDSYS_XA_VOLUME_SHIFT;
	}

	CDSYS_VOL_S32(XA_VolumeBitshift) = vol;
	SpuSetCommonCDVolume((s16)CDSYS_VOL_S32(XA_VolumeBitshift), (s16)CDSYS_VOL_S32(XA_VolumeBitshift));

	xas = &ptrArray_XaSize[ptrArray_firstSongIndex[categoryID]];
	CTR_PSX_KEEP_VALUE_RELAXED(xas);
	xas += xaID;

	buf1[0] = 1;
	buf1[1] = xas->XaIndex;
	CdControl(CdlSetfilter, &buf1[0], 0);

	loc = (CdlLOC *)&buf2[0];
	CTR_PSX_KEEP_VALUE_RELAXED(loc);
	firstXa = ptrArray_firstXaIndex;
	CTR_PSX_DEPEND_VALUE(xas, firstXa);
	prefix = (u8)xas->XaPrefix;
	CTR_PSX_LOAD_WORD_AFTER(positionsBase, ptrArray_XaCdPos, prefix);
	firstXaIndex = firstXa[categoryID];
	CTR_PSX_ADD_POINTER_OFFSET_OFFSET_FIRST(cdPositions, positionsBase, firstXaIndex * sizeof(s32));
	sum = cdPositions[prefix];
	endPos = sum + xas->XaBytes;
	argument = (u8 *)loc;
	CTR_PSX_OBSERVE_VALUE(argument);
	XA_StartPos = sum;
	XA_EndPos = endPos;
	CTR_PSX_MEMORY_BARRIER();
	CdIntToPos(sum, (CdlLOC *)argument);

	// Prepare the asynchronous command, then publish all reset counters before
	// the SDK can expose the first read callback.
	command = CdlReadS;
	argument = (u8 *)loc;
	result = 0;
	CTR_PSX_OBSERVE_VALUE(command);
	CTR_PSX_OBSERVE_VALUE(argument);
	CTR_PSX_OBSERVE_VALUE(result);

	XA_MaxSampleVal = 0;
	XA_MaxSampleValInArr = 0;
	unused_8008d700 = 0;

	countPass_CdReadyCallback = 0;
	countFail_CdReadyCallback = 0;
	XA_CurrOffset = 0; // ND bug? Variable resuse?
	countPass_CdTransferCallback = 0;
	CTR_PSX_MEMORY_BARRIER();

	if (CdControl(command, argument, result) == 1)
	{
		// As of now, XA plays indefinitely, until CdReadyCallback
		// determines the current CD position is past the end position,
		// and then when IRQ determines the SPU is done playing the last
		// of the XA, CDSYS_XAPauseForce is called to stop playing XA.

		// Emulators with no IRQ support will keep playing random
		// XA audio on the disc infinitely, and never reach ND Box

		CDSYS_SpuEnableIRQ();
		return 1;
	}

	XA_State = XA_IDLE;
	CTR_PSX_MEMORY_BARRIER();
failed:
	return 0;
}


void CDSYS_XAPauseRequest()
{
	if (boolUseDisc == 0)
	{
#if defined(CTR_NATIVE)
		if ((XA_State >= XA_STARTING) && (XA_State <= XA_PLAYING))
		{
			XA_State = XA_FADING;
			XA_VolumeDeduct = CDSYS_XA_FADE_VOLUME_STEP;
		}
#endif
		return;
	}
	if (bool_XnfLoaded == 0)
	{
		return;
	}
	if (CDSYS_VOL_XA_STATE != XA_PLAYING)
	{
		CTR_PSX_MEMORY_BARRIER();
		if (CDSYS_VOL_XA_STATE != XA_STARTING)
		{
			return;
		}
	}

	XA_State = XA_FADING;
	XA_VolumeDeduct = CDSYS_XA_FADE_VOLUME_STEP;
}


void CDSYS_XAPauseForce()
{
	if (boolUseDisc == 0)
	{
#if defined(CTR_NATIVE)
		NativeAudio_StopXA();
		XA_boolFinished = 0;
		XA_State = XA_IDLE;
		XA_PauseFrame = GAME_TRACKER->frameTimer_MainFrame_ResetDB;
#endif
		return;
	}
	if (bool_XnfLoaded == 0)
	{
		return;
	}
	if (XA_State == XA_IDLE)
	{
		return;
	}

	XA_boolFinished = 0;
	XA_State = XA_IDLE;
	CTR_PSX_MEMORY_BARRIER();

	SpuSetIRQ(0);
	CDSYS_SpuDisableIRQ();

	CdControl(CdlPause, 0, 0);

	XA_PauseFrame = GAME_TRACKER->frameTimer_MainFrame_ResetDB;
}


void CDSYS_XAPauseAtEnd()
{
// NOTE(aalhendi): Native services no-disc playback here; retail checks the
// shared finished flag directly, including when disc use is disabled.
#if defined(CTR_NATIVE)
	if (boolUseDisc == 0)
	{
		int xaPlaying = NativeAudio_IsXAPlaying();
		int fadeSteps = 0;

		if (xaPlaying != 0)
		{
			int prevOffset = XA_CurrOffset;
			int currOffset = NativeAudio_GetXACurrOffset();
			int firstOffset = -1;

			if (currOffset < prevOffset)
			{
				prevOffset = currOffset;
			}

			if (currOffset > prevOffset)
			{
				fadeSteps = currOffset - prevOffset;
			}

			if (XA_MaxSampleNumSaved == 0)
			{
				firstOffset = currOffset;
			}
			else if (fadeSteps > 0)
			{
				firstOffset = currOffset - 2;
				if (firstOffset < prevOffset + 1)
				{
					firstOffset = prevOffset + 1;
				}
				if (firstOffset < 0)
				{
					firstOffset = 0;
				}
			}

			for (int offset = firstOffset; offset >= 0 && offset <= currOffset; offset++)
			{
				CDSYS_SpuGetMaxSampleAtOffset(offset);
			}

			XA_CurrOffset = currOffset;
		}

		if (XA_State == XA_FADING)
		{
			XA_VolumeBitshift -= CDSYS_NativeGetXAFadeAmount(fadeSteps);
			if (XA_VolumeBitshift <= 0)
			{
				XA_VolumeBitshift = 0;
				NativeAudio_StopXA();
				XA_boolFinished = 0;
				XA_State = XA_IDLE;
				XA_MaxSampleVal = 0;
				XA_MaxSampleValInArr = 0;
				XA_PauseFrame = GAME_TRACKER->frameTimer_MainFrame_ResetDB;
			}
			else
			{
				NativeAudio_SetXAVolume((s16)XA_VolumeBitshift, (s16)XA_VolumeBitshift);
			}
		}
		else if (xaPlaying == 0)
		{
			if (XA_State != XA_IDLE)
			{
				XA_PauseFrame = GAME_TRACKER->frameTimer_MainFrame_ResetDB;
			}
			XA_State = XA_IDLE;
			XA_MaxSampleVal = 0;
			XA_MaxSampleValInArr = 0;
		}
		return;
	}
#endif

	// wait until IRQ says XA is finished
	if (XA_boolFinished == 0)
	{
		return;
	}

	CDSYS_XAPauseForce();
}
