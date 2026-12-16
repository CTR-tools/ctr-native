#include <common.h>

s32 memcard_stage;
u8 *memcard_ptrStart;
s32 memcard_fd = -1;
s32 memcard_remainingAttempts = 8;
s32 memcardFileSize;
s32 memoryCard_SizeRemaining CTR_PSX_MATCH_SECTION(".sbss.memoryCard_SizeRemaining");
s32 memcardSlot;
s32 memcardIconSize;
char s_memcardFileCurr[0x20];
char s_memcardFindGhostFile[0x20];

int MEMCARD_NewTask(int slotIdx, char *name, u8 *ptrMemcard, int fileSize)
{
	memcardSlot = slotIdx;

	MEMCARD_StringSet(s_memcardFileCurr, slotIdx, name);

	memcard_ptrStart = ptrMemcard;
	memcard_remainingAttempts = 8;
	memcardFileSize = fileSize;

	return 0;
}

void MEMCARD_CloseFile(void)
{
	int fd = memcard_fd;

	if (fd != -1)
	{
		close(fd);
		memcard_fd = -1;
	}

	memcard_stage = MC_STAGE_IDLE;
}

int MEMCARD_ReadFile(int start_offset, int size)
{
	if (lseek(memcard_fd, start_offset, 0) != -1 && read(memcard_fd, memcard_ptrStart, size) != -1)
	{
		// The read has started, the result will be found
		// the next time we wait for an event result
		return MC_RETURN_PENDING;
	}

	MEMCARD_CloseFile();
	return MC_RETURN_TIMEOUT;
}

int MEMCARD_WriteFile(int start_offset, const u8 *data, int size)
{
	if (lseek(memcard_fd, start_offset, 0) != -1 && write(memcard_fd, (void *)data, size) != -1)
	{
		// The write has started, the result will be found
		// the next time we wait for an event result
		return MC_RETURN_PENDING;
	}

	MEMCARD_CloseFile();
	return MC_RETURN_TIMEOUT;
}
