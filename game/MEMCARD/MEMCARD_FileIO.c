#include <common.h>

s32 memcard_stage CTR_PSX_MATCH_SECTION(".sdata.memcard_stage") = 0;
u8 *memcard_ptrStart CTR_PSX_MATCH_SECTION(".sdata.memcard_ptrStart") = NULL;
s32 memcard_fd CTR_PSX_MATCH_SECTION(".sdata.memcard_fd") = -1;
s32 memcard_remainingAttempts CTR_PSX_MATCH_SECTION(".sdata.memcard_remainingAttempts") = 8;
s32 memcardFileSize CTR_PSX_MATCH_SECTION(".sbss.memcardFileSize") = 0;
s32 memoryCard_SizeRemaining CTR_PSX_MATCH_SECTION(".sbss.memoryCard_SizeRemaining") = 0;
s32 memcardSlot CTR_PSX_MATCH_SECTION(".sbss.memcardSlot") = 0;
s32 memcardIconSize CTR_PSX_MATCH_SECTION(".sbss.memcardIconSize") = 0;
char s_memcardFileCurr[0x20] CTR_PSX_MATCH_SECTION(".bss.s_memcardFileCurr") = {0};
char s_memcardFindGhostFile[0x20] CTR_PSX_MATCH_SECTION(".bss.s_memcardFindGhostFile") = {0};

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

u8 MEMCARD_WriteFile(int start_offset, const u8 *data, int size)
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
