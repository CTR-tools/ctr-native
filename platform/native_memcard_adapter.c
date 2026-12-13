#include <common.h>
#include <platform/native_memcard.h>
#include <game/adventure-rules/AdventureSlots.h>

static u8 s_memcardNativeInfoSeen[2];

// Keep the retail payload and its checksum unchanged. Native identities travel
// in the same SLOTS file, so card cloning and replay isolation include them too.
// Version 1 holds the Adventure identities; version 2 adds the records' identities.
enum
{
	// Every trailer starts with a tag whose last byte is its version.
	MEMCARD_TAG_SIZE = 8,
	MEMCARD_TAG_VERSION_BYTE = MEMCARD_TAG_SIZE - 1,
	MEMCARD_CHARACTER_TRAILER_ADVENTURE = 1,
	MEMCARD_CHARACTER_TRAILER_RECORDS = 2,
};

struct NativeMemcardCharacterTrailer
{
	u8 tag[8];
	struct CustomCharacterAdventureSelection slots[MEMCARD_ADV_PROFILE_COUNT];
	u8 records[sizeof(((struct sData *)0)->customRecordIdentitiesSaved)];
	u8 checksum[MEMCARD_FILE_CHECKSUM_SIZE];
};

struct NativeMemcardCharacterTrailerV1
{
	u8 tag[8];
	struct CustomCharacterAdventureSelection slots[MEMCARD_ADV_PROFILE_COUNT];
	u8 checksum[MEMCARD_FILE_CHECKSUM_SIZE];
};

CTR_STATIC_ASSERT(sizeof(struct NativeMemcardCharacterTrailer) ==
                  8 + sizeof(((struct sData *)0)->customCharacterAdventureSaved) +
                  sizeof(((struct sData *)0)->customRecordIdentitiesSaved) + MEMCARD_FILE_CHECKSUM_SIZE);
CTR_STATIC_ASSERT(sizeof(struct NativeMemcardCharacterTrailerV1) ==
                  8 + sizeof(((struct sData *)0)->customCharacterAdventureSaved) + MEMCARD_FILE_CHECKSUM_SIZE);

static const u8 s_memcardCharacterTag[MEMCARD_TAG_SIZE] = {'C', 'T', 'R', 'C', 'H', 'A', 'R', MEMCARD_CHARACTER_TRAILER_RECORDS};

// Reads one version of the trailer with this tag; false when it is absent, damaged or another version.
static bool MEMCARD_NativeReadTrailer(const char *name, int dataOffset, u8 *trailer, int size, const u8 tag[MEMCARD_TAG_SIZE], u8 version)
{
	if (NativeMemcard_ReadSaveData(name, trailer, size, dataOffset) != NATIVE_MEMCARD_OK ||
	    memcmp(trailer, tag, MEMCARD_TAG_VERSION_BYTE) != 0 ||
	    trailer[MEMCARD_TAG_VERSION_BYTE] != version)
	{
		return false;
	}
	u32 crc = 0;
	for (int byte = 0; byte < size; byte++) { crc = MEMCARD_CRC16(crc, trailer[byte]); }
	return crc == 0;
}

static bool MEMCARD_NativeValidAdventure(const struct CustomCharacterAdventureSelection *slots)
{
	for (int slot = 0; slot < MEMCARD_ADV_PROFILE_COUNT; slot++)
	{
		for (int player = 0; player < (int)len(slots[slot].identity); player++)
		{
			if (memchr(slots[slot].identity[player], '\0', sizeof(slots[slot].identity[player])) == NULL) { return false; }
		}
	}
	return true;
}

static void MEMCARD_NativeLoadCharacters(const char *name, int dataOffset)
{
	struct NativeMemcardCharacterTrailer trailer;
	struct NativeMemcardCharacterTrailerV1 legacy;
	memset(sdata->customCharacterAdventureSaved, 0, sizeof(sdata->customCharacterAdventureSaved));
	memset(sdata->customRecordIdentitiesSaved, 0, sizeof(sdata->customRecordIdentitiesSaved));
	if (MEMCARD_NativeReadTrailer(name, dataOffset, (u8 *)&trailer, sizeof(trailer), s_memcardCharacterTag, MEMCARD_CHARACTER_TRAILER_RECORDS))
	{
		if (!MEMCARD_NativeValidAdventure(trailer.slots)) { return; }
		memcpy(sdata->customCharacterAdventureSaved, trailer.slots, sizeof(trailer.slots));
		memcpy(sdata->customRecordIdentitiesSaved, trailer.records, sizeof(trailer.records));
	}
	else if (MEMCARD_NativeReadTrailer(name, dataOffset, (u8 *)&legacy, sizeof(legacy), s_memcardCharacterTag, MEMCARD_CHARACTER_TRAILER_ADVENTURE) &&
	         MEMCARD_NativeValidAdventure(legacy.slots))
	{
		memcpy(sdata->customCharacterAdventureSaved, legacy.slots, sizeof(legacy.slots));
	}
}

// After the character trailer, the custom adventure each profile slot keeps beside it. A
// slot that is not custom is stored as an empty entry, and a file without this trailer
// (an older build wrote it) leaves every slot retail.
// The trailer's version is its records'; version 1 had shorter ones.
static const u8 s_memcardAdventureTag[MEMCARD_TAG_SIZE] = {'C', 'T', 'R', 'A', 'D', 'V', 'R', ADV_SAVE_VERSION};

struct NativeMemcardAdventureSlot
{
	u8 custom;
	u8 record[ADV_SAVE_ENCODED_SIZE];
};

struct NativeMemcardAdventureTrailer
{
	u8 tag[8];
	struct NativeMemcardAdventureSlot slots[MEMCARD_ADV_PROFILE_COUNT];
	u8 checksum[MEMCARD_FILE_CHECKSUM_SIZE];
};

struct NativeMemcardAdventureTrailerV1
{
	u8 tag[8];
	struct
	{
		u8 custom;
		u8 record[ADV_SAVE_REWARDS_ENCODED_SIZE];
	} slots[MEMCARD_ADV_PROFILE_COUNT];
	u8 checksum[MEMCARD_FILE_CHECKSUM_SIZE];
};

static void MEMCARD_NativeLoadAdventure(int slot, u8 custom, const u8 *bytes)
{
	struct AdventureSaveRecord record;
	if (custom == 1 && AdventureSave_Decode(&record, bytes))
	{
		AdventureSlots_SetRecord(slot, &record);
	}
}

static void MEMCARD_NativeLoadAdventures(const char *name, int dataOffset)
{
	struct NativeMemcardAdventureTrailer trailer;
	struct NativeMemcardAdventureTrailerV1 legacy;
	AdventureSlots_ResetCard();
	if (MEMCARD_NativeReadTrailer(name, dataOffset, (u8 *)&trailer, sizeof(trailer), s_memcardAdventureTag, ADV_SAVE_VERSION) ||
	    MEMCARD_NativeReadTrailer(name, dataOffset, (u8 *)&trailer, sizeof(trailer), s_memcardAdventureTag, ADV_SAVE_VERSION_SECRETS))
	{
		for (int slot = 0; slot < MEMCARD_ADV_PROFILE_COUNT; slot++)
		{
			MEMCARD_NativeLoadAdventure(slot, trailer.slots[slot].custom, trailer.slots[slot].record);
		}
	}
	else if (MEMCARD_NativeReadTrailer(name, dataOffset, (u8 *)&legacy, sizeof(legacy), s_memcardAdventureTag, ADV_SAVE_VERSION_REWARDS))
	{
		for (int slot = 0; slot < MEMCARD_ADV_PROFILE_COUNT; slot++)
		{
			MEMCARD_NativeLoadAdventure(slot, legacy.slots[slot].custom, legacy.slots[slot].record);
		}
	}
}

static void MEMCARD_NativeFillAdventures(struct NativeMemcardAdventureTrailer *trailer)
{
	memset(trailer, 0, sizeof(*trailer));
	memcpy(trailer->tag, s_memcardAdventureTag, sizeof(trailer->tag));
	for (int slot = 0; slot < MEMCARD_ADV_PROFILE_COUNT; slot++)
	{
		struct AdventureSaveRecord record;
		trailer->slots[slot].custom = AdventureSlots_Record(slot, &record);
		if (trailer->slots[slot].custom)
		{
			AdventureSave_Encode(&record, trailer->slots[slot].record);
		}
	}
	MEMCARD_ChecksumSave((u8 *)trailer, sizeof(*trailer));
}

static bool MEMCARD_NativeIsMainProfile(const u8 *bytes, int size)
{
	return bytes == (const u8 *)sdata->ptrToMemcardBuffer1 && size == MEMCARD_FILE_DATA_SIZE;
}

static u8 *MEMCARD_NativePrepareIcon(char *iconHeader, int memcardFileSize, u32 saveFlags)
{
	u8 *icon = (u8 *)&data.memcardIcon_PsyqHand[0];

	sdata->memcardIconSize = 0x100;

	if (((saveFlags & MEMCARD_SAVE_FORCE_BACKUP_COPY) == 0) && (((sdata->memcardIconSize + memcardFileSize * 2 + 0x1fff) >> 13) >= 2))
	{
		icon[3] = (sdata->memcardIconSize + memcardFileSize + 0x1fff) >> 13;
		sdata->memcardStatusFlags |= MEMCARD_STATUS_NO_BACKUP_COPY;
	}
	else
	{
		sdata->memcardStatusFlags &= ~MEMCARD_STATUS_NO_BACKUP_COPY;
		icon[3] = (sdata->memcardIconSize + memcardFileSize * 2 + 0x1fff) >> 13;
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
	sdata->memoryCard_SizeRemaining = 0x1e000;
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

	MEMCARD_StringSet(sdata->s_memcardFileCurr, slotIdx, srcString);

	if (NativeMemcard_FindFirstFile(sdata->s_memcardFileCurr, &sdata->s_memcardFindGhostFile[0], sizeof(sdata->s_memcardFindGhostFile)) == 0)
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

// Reads a file's first data bytes, past the icon header, without a checksum.
bool MEMCARD_ReadPrefix(int slotIdx, const char *name, u8 *dst, int byteCount)
{
	char nativeName[64];
	MEMCARD_StringSet(nativeName, slotIdx, (char *)name);
	return NativeMemcard_ReadSaveData(nativeName, dst, byteCount, 0x100) == NATIVE_MEMCARD_OK;
}

s32 MEMCARD_Load(int slotIdx, char *name, u8 *ptrMemcard, int memcardFileSize, u32 loadFlags)
{
	char nativeName[64];
	int checksumResult;

	(void)loadFlags;

	MEMCARD_StringSet(nativeName, slotIdx, name);
	enum NativeMemcardResult nativeResult = NativeMemcard_ReadSaveData(nativeName, ptrMemcard, memcardFileSize, 0x100);
	if (nativeResult == NATIVE_MEMCARD_NOT_FOUND)
	{
		return MC_RETURN_NODATA;
	}

	if (nativeResult != NATIVE_MEMCARD_OK)
	{
		return MC_RETURN_TIMEOUT;
	}

	sdata->crc16_checkpoint_byteIndex = 0;
	sdata->crc16_checkpoint_status = 0;
	do
	{
		checksumResult = MEMCARD_ChecksumLoad(ptrMemcard, memcardFileSize);
	} while (checksumResult == MC_RETURN_PENDING);

	if (checksumResult != MC_RETURN_IOE) { return MC_RETURN_TIMEOUT; }
	if (MEMCARD_NativeIsMainProfile(ptrMemcard, memcardFileSize))
	{
		MEMCARD_NativeLoadCharacters(nativeName, 0x100 + memcardFileSize);
		MEMCARD_NativeLoadAdventures(nativeName, 0x100 + memcardFileSize + (int)sizeof(struct NativeMemcardCharacterTrailer));
	}
	return MC_RETURN_IOE;
}

s32 MEMCARD_Save(int slotIdx, char *name, char *icon, u8 *ptrMemcard, int memcardFileSize, u32 saveFlags)
{
	char nativeName[64];

	sdata->crc16_checkpoint_byteIndex = 0;
	sdata->crc16_checkpoint_status = 0;
	MEMCARD_ChecksumSave(ptrMemcard, memcardFileSize);

	u8 *cardIcon = MEMCARD_NativePrepareIcon(icon, memcardFileSize, saveFlags);
	MEMCARD_StringSet(nativeName, slotIdx, name);
	u8 extended[MEMCARD_FILE_DATA_SIZE + sizeof(struct NativeMemcardCharacterTrailer) + sizeof(struct NativeMemcardAdventureTrailer)];
	const u8 *bytes = ptrMemcard;
	int byteCount = memcardFileSize;
	const bool mainProfile = MEMCARD_NativeIsMainProfile(ptrMemcard, memcardFileSize);
	if (mainProfile)
	{
		struct NativeMemcardCharacterTrailer trailer = {0};
		memcpy(trailer.tag, s_memcardCharacterTag, sizeof(trailer.tag));
		memcpy(trailer.slots, sdata->customCharacterAdventureSaved, sizeof(trailer.slots));
		memcpy(trailer.records, sdata->customRecordIdentitiesSaved, sizeof(trailer.records));
		MEMCARD_ChecksumSave((u8 *)&trailer, sizeof(trailer));
		memcpy(extended, ptrMemcard, memcardFileSize);
		memcpy(extended + memcardFileSize, &trailer, sizeof(trailer));
		struct NativeMemcardAdventureTrailer adventures;
		MEMCARD_NativeFillAdventures(&adventures);
		memcpy(extended + memcardFileSize + sizeof(trailer), &adventures, sizeof(adventures));
		bytes = extended;
		byteCount = memcardFileSize + (int)sizeof(trailer) + (int)sizeof(adventures);
	}
	enum NativeMemcardResult nativeResult = NativeMemcard_WriteSaveData(nativeName, cardIcon, sdata->memcardIconSize, bytes, byteCount);
	if (mainProfile)
	{
		AdventureSlots_FinishWrite(nativeResult == NATIVE_MEMCARD_OK);
	}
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
