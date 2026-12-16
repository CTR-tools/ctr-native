#include <common.h>
#include <psn00bsdk/include/sys/fcntl.h>

extern char s_memcardFileCurr[0x20] CTR_PSX_MATCH_SECTION(".bss");
extern char s_memcardFindGhostFile[0x20] CTR_PSX_MATCH_SECTION(".bss");
extern char s_AnyFile[4] CTR_PSX_MATCH_SECTION(".data");
extern s32 memoryCard_SizeRemaining CTR_PSX_MATCH_SECTION(".sbss");

// NOTE(aalhendi): Retail free-space accounting rounds each file up to 8 KiB
// blocks against a 120 KiB capacity. Native card accounting is selected from
// platform/native_memcard_adapter.c.
void MEMCARD_GetFreeBytes(int slotIdx)
{
	struct DIRENTRY dirEntry;
	struct DIRENTRY *found;
	s32 totalBytes;

	MEMCARD_StringSet(s_memcardFileCurr, slotIdx, s_AnyFile);
	totalBytes = 0;
	found = firstfile(s_memcardFileCurr, &dirEntry);
	if (found == &dirEntry)
	{
		s32 blockMask;
		register struct DIRENTRY *expected CTR_PSX_REGISTER("$16");

		CTR_PSX_LOAD_IMMEDIATE(blockMask, -8192);
		CTR_PSX_COPY_VALUE(expected, found);
		do
		{
			totalBytes += (dirEntry.size + 8191) & blockMask;
		} while (nextfile(&dirEntry) == expected);
	}

	memoryCard_SizeRemaining = 0x1e000 - totalBytes;
}

s32 MEMCARD_GetInfo(int slotIdx)
{
	if (memcard_stage != 0)
	{
		return 1;
	}

	MEMCARD_SkipEvents();
	memcardSlot = slotIdx;
	memcard_stage = 1;
	while (_card_info(slotIdx) != 1)
	{
	}

	memcard_remainingAttempts = 8;
	return 7;
}

s32 MEMCARD_Format(int slotIdx)
{
	register int slot CTR_PSX_REGISTER("$16") = slotIdx;

	if (memcard_stage == 0)
	{
		s32 formatted;

		CTR_PSX_KEEP_VALUE(slot);
		formatted = format(MEMCARD_StringInit(slot, NULL));
		if (formatted == 1)
		{
			memcardSlot = slot;
			memcard_stage = 2;
			MEMCARD_SkipEvents();
			while (_card_load(memcardSlot) != 1)
			{
			}

			memcard_remainingAttempts = 8;
			return 7;
		}

		return 1;
	}

	return 1;
}

int MEMCARD_IsFile(int slotIdx, char *save_name)
{
	char name[64];
	int fd;
	int invalidFd;

	MEMCARD_StringSet(name, slotIdx, save_name);

	fd = open(name, FASYNC | FWRITE);
	// NOTE(aalhendi): Retail loads -1, stores the descriptor, then branches on the result.
	invalidFd = -1;
	memcard_fd = fd;

	if (fd == invalidFd)
	{
		return MC_RETURN_NODATA;
	}

	close(fd);
	memcard_fd = invalidFd;
	return MC_RETURN_IOE;
}

char *MEMCARD_FindFirstGhost(int slotIdx, char *srcString)
{
	struct DIRENTRY dirEntry;

	if (memcard_stage == 0)
	{
		char *buf = s_memcardFileCurr;

		MEMCARD_StringSet(buf, slotIdx, srcString);
		if (firstfile(buf, &dirEntry) == &dirEntry)
		{
			memcard_stage = 15;
			strcpy(buf + 0x20, dirEntry.name);
			return buf + 0x20;
		}
	}

	return NULL;
}

char *MEMCARD_FindNextGhost(void)
{
	struct DIRENTRY dirEntry;

	if (memcard_stage == 15)
	{
		if (nextfile(&dirEntry) == &dirEntry)
		{
			strcpy(s_memcardFindGhostFile, dirEntry.name);
			return s_memcardFindGhostFile;
		}

		memcard_stage = 0;
	}

	return NULL;
}

s32 MEMCARD_EraseFile(int slotIdx, char *srcString)
{
	char buf[64];

	if (memcard_stage != 0)
	{
		return 1;
	}

	MEMCARD_StringSet(buf, slotIdx, srcString);
	memcard_stage = 14;
	if (erase(buf) != 1)
	{
		memcard_stage = 13;
	}

	MEMCARD_GetFreeBytes(slotIdx);
	return 7;
}
