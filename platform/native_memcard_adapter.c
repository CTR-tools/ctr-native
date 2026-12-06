#include <common.h>
#include <platform/native_memcard.h>

static u8 s_memcardNativeInfoSeen[2];

static u8 *MEMCARD_NativePrepareIcon(char *iconHeader, int fileSize, u32 saveFlags)
{
	u8 *icon = (u8 *)&data.memcardIcon_PsyqHand[0];

	memcardIconSize = 0x100;

	if (((saveFlags & MEMCARD_SAVE_FORCE_BACKUP_COPY) == 0) && (((memcardIconSize + fileSize * 2 + 0x1fff) >> 13) >= 2))
	{
		icon[3] = (memcardIconSize + fileSize + 0x1fff) >> 13;
		memcardStatusFlags |= MEMCARD_STATUS_NO_BACKUP_COPY;
	}
	else
	{
		memcardStatusFlags &= ~MEMCARD_STATUS_NO_BACKUP_COPY;
		icon[3] = (memcardIconSize + fileSize * 2 + 0x1fff) >> 13;
	}

	for (int i = 0; i < 0x40; i += 2)
	{
		icon[i + 4] = 0x81;
		icon[i + 5] = 0x40;
	}

	if ((iconHeader != NULL) && (iconHeader[0] != '\0'))
	{
		for (int i = 0; (i < 0x40) && (iconHeader[i] != '\0'); i++)
		{
			icon[i + 4] = iconHeader[i];
		}
	}

	return icon;
}

// NOTE(aalhendi): ctr-native adapts host-backed card operations here; the
// retail implementations stay in the retail MEMCARD domain files for non-native
// builds.
void MEMCARD_GetFreeBytes(int slotIdx)
{
	(void)slotIdx;
	memoryCard_SizeRemaining = 0x1e000;
}

s32 MEMCARD_GetInfo(int slotIdx)
{
	// NOTE(aalhendi): Native treats the host save directory as an inserted card;
	// PSX updates free space while handling the async info event that native skips.
	MEMCARD_GetFreeBytes(slotIdx);

	// NOTE(aalhendi): Report the host directory as a new card once; repeated
	// NEWCARD results make RefreshCard reload the profile forever.
	if (s_memcardNativeInfoSeen[slotIdx & 1] == 0)
	{
		s_memcardNativeInfoSeen[slotIdx & 1] = 1;
		return MC_RETURN_NEWCARD;
	}

	return MC_RETURN_IOE;
}

s32 MEMCARD_Format(int slotIdx)
{
	(void)slotIdx;
	return MC_RETURN_IOE;
}

int MEMCARD_IsFile(int slotIdx, char *save_name)
{
	char nativeName[64];

	MEMCARD_StringSet(nativeName, slotIdx, save_name);
	return NativeMemcard_FileExists(nativeName) ? MC_RETURN_IOE : MC_RETURN_NODATA;
}

char *MEMCARD_FindFirstGhost(int slotIdx, char *srcString)
{
	if (sdata->memcard_stage != MC_STAGE_IDLE)
	{
		return NULL;
	}

	MEMCARD_StringSet(s_memcardFileCurr, slotIdx, srcString);

	if (NativeMemcard_FindFirstFile(s_memcardFileCurr, &sdata->s_memcardFindGhostFile[0], sizeof(sdata->s_memcardFindGhostFile)) == 0)
	{
		return NULL;
	}

	sdata->memcard_stage = MC_STAGE_GHOST_FOUND;
	return &sdata->s_memcardFindGhostFile[0];
}

char *MEMCARD_FindNextGhost(void)
{
	if (sdata->memcard_stage != MC_STAGE_GHOST_FOUND)
	{
		return NULL;
	}

	if (NativeMemcard_FindNextFile(&sdata->s_memcardFindGhostFile[0], sizeof(sdata->s_memcardFindGhostFile)) == 0)
	{
		sdata->memcard_stage = MC_STAGE_IDLE;
		return NULL;
	}

	return &sdata->s_memcardFindGhostFile[0];
}

s32 MEMCARD_EraseFile(int slotIdx, char *srcString)
{
	char nativeName[64];

	MEMCARD_StringSet(nativeName, slotIdx, srcString);
	return NativeMemcard_RemoveFile(nativeName) == NATIVE_MEMCARD_OK ? MC_RETURN_IOE : MC_RETURN_NODATA;
}

int MEMCARD_HandleEvent(void)
{
	// Native MEMCARD operations complete synchronously in this adapter. If the
	// retail polling path reaches here, report a timeout instead of touching PSX
	// card event APIs.
	return MC_RETURN_TIMEOUT;
}

// NOTE(aalhendi): Native keeps the card setup flow through its SDK shims;
// retail selects the instruction-exact implementation in game_unity.h.
void MEMCARD_InitCard(void)
{
	EnterCriticalSection();
	SwCARD_EvSpIOE = OpenEvent(SwCARD, EvSpIOE, EvMdNOINTR, NULL);
	SwCARD_EvSpERROR = OpenEvent(SwCARD, EvSpERROR, EvMdNOINTR, NULL);
	SwCARD_EvSpTIMOUT = OpenEvent(SwCARD, EvSpTIMOUT, EvMdNOINTR, NULL);
	SwCARD_EvSpNEW = OpenEvent(SwCARD, EvSpNEW, EvMdNOINTR, NULL);
	HwCARD_EvSpIOE = OpenEvent(HwCARD, EvSpIOE, EvMdNOINTR, NULL);
	HwCARD_EvSpERROR = OpenEvent(HwCARD, EvSpERROR, EvMdNOINTR, NULL);
	HwCARD_EvSpTIMOUT = OpenEvent(HwCARD, EvSpTIMOUT, EvMdNOINTR, NULL);
	HwCARD_EvSpNEW = OpenEvent(HwCARD, EvSpNEW, EvMdNOINTR, NULL);
	EnableEvent(SwCARD_EvSpIOE);
	EnableEvent(SwCARD_EvSpERROR);
	EnableEvent(SwCARD_EvSpTIMOUT);
	EnableEvent(SwCARD_EvSpNEW);
	EnableEvent(HwCARD_EvSpIOE);
	EnableEvent(HwCARD_EvSpERROR);
	EnableEvent(HwCARD_EvSpTIMOUT);
	EnableEvent(HwCARD_EvSpNEW);
	ExitCriticalSection();

	InitCARD(0);
	StartCARD();
	_bu_init();
	// NOTE(aalhendi): Bit 0 makes the first successful card-info event enter
	// the new-card path; with both bits 0 and 1 clear it is unformatted.
	memcardStatusFlags = 1;
}

s32 MEMCARD_Load(int slotIdx, char *name, u8 *ptrMemcard, int fileSize, u32 loadFlags)
{
	char nativeName[64];
	int checksumResult;

	(void)loadFlags;

	MEMCARD_StringSet(nativeName, slotIdx, name);
	enum NativeMemcardResult nativeResult = NativeMemcard_ReadSaveData(nativeName, ptrMemcard, fileSize, 0x100);
	if (nativeResult == NATIVE_MEMCARD_NOT_FOUND)
	{
		return MC_RETURN_NODATA;
	}

	if (nativeResult != NATIVE_MEMCARD_OK)
	{
		return MC_RETURN_TIMEOUT;
	}

	crc16_checkpoint_byteIndex = 0;
	crc16_checkpoint_status = 0;
	do
	{
		checksumResult = MEMCARD_ChecksumLoad(ptrMemcard, fileSize);
	} while (checksumResult == MC_RETURN_PENDING);

	return checksumResult == MC_RETURN_IOE ? MC_RETURN_IOE : MC_RETURN_TIMEOUT;
}

s32 MEMCARD_Save(int slotIdx, char *name, char *icon, u8 *ptrMemcard, int fileSize, u32 saveFlags)
{
	char nativeName[64];

	crc16_checkpoint_byteIndex = 0;
	crc16_checkpoint_status = 0;
	MEMCARD_ChecksumSave(ptrMemcard, fileSize);

	u8 *cardIcon = MEMCARD_NativePrepareIcon(icon, fileSize, saveFlags);
	MEMCARD_StringSet(nativeName, slotIdx, name);
	enum NativeMemcardResult nativeResult = NativeMemcard_WriteSaveData(nativeName, cardIcon, memcardIconSize, ptrMemcard, fileSize);
	if (nativeResult == NATIVE_MEMCARD_OPEN_FAILED)
	{
		return MC_RETURN_FULL;
	}

	if (nativeResult != NATIVE_MEMCARD_OK)
	{
		return MC_RETURN_TIMEOUT;
	}

	return MC_RETURN_IOE;
}
