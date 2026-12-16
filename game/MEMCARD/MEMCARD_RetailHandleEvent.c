#include <common.h>

extern s32 memoryCard_SizeRemaining CTR_PSX_MATCH_SECTION(".sbss");

int MEMCARD_HandleEvent(void)
{
	int ret;

	switch (memcard_stage)
	{
	case MC_STAGE_GETINFO:
		ret = MEMCARD_GetNextSwEvent();
		if (ret == MC_RETURN_IOE)
		{
			if ((memcardStatusFlags & 1) != 0)
			{
				memcard_stage = MC_STAGE_NEWCARD;
				MEMCARD_SkipEvents();
				while (_card_load(memcardSlot) != 1)
				{
				}
				ret = MC_RETURN_PENDING;
			}
			else
			{
				if ((memcardStatusFlags & 2) == 0)
				{
					memoryCard_SizeRemaining = 0;
					ret = MC_RETURN_UNFORMATTED;
				}
				memcard_stage = MC_STAGE_IDLE;
			}
		}
		else if (ret == MC_RETURN_NEWCARD)
		{
			MEMCARD_SkipEvents();
			while (_card_clear(memcardSlot) != 1)
			{
			}
			ret = MEMCARD_WaitForHwEvent();
			if (ret == MC_RETURN_IOE)
			{
				memcard_stage = MC_STAGE_NEWCARD;
				MEMCARD_SkipEvents();
				while (_card_load(memcardSlot) != 1)
				{
				}
				ret = MC_RETURN_PENDING;
			}
			else
			{
				memcard_stage = MC_STAGE_IDLE;
			}
		}
		else if (ret != MC_RETURN_PENDING)
		{
			memcard_stage = MC_STAGE_IDLE;
			memoryCard_SizeRemaining = 0;
		}
		return ret;

	case MC_STAGE_NEWCARD:
		ret = MEMCARD_GetNextSwEvent();
		if (ret == MC_RETURN_IOE)
		{
			memcard_stage = MC_STAGE_IDLE;
			memcardStatusFlags = (memcardStatusFlags | 2) & ~1;
			MEMCARD_GetFreeBytes(memcardSlot);
			ret = MC_RETURN_NEWCARD;
		}
		else if (ret == MC_RETURN_NEWCARD)
		{
			ret = MC_RETURN_UNFORMATTED;
			memcard_stage = MC_STAGE_IDLE;
			memcardStatusFlags &= ~3;
		}
		else if (ret != MC_RETURN_PENDING)
		{
			memcard_stage = MC_STAGE_IDLE;
		}
		return ret;

	case MC_STAGE_LOAD_PART0_START:
		ret = MEMCARD_GetNextSwEvent();
		if (ret == MC_RETURN_IOE)
		{
			s32 fileSize = memcardFileSize;
			s32 iconSize = ((memcard_ptrStart[2] & 0xf) + 1) << 7;
			memcard_stage = MC_STAGE_LOAD_PART2_READ;
			memcardIconSize = iconSize;
			ret = MEMCARD_ReadFile(iconSize, fileSize);
			if (((memcardIconSize + memcardFileSize + 0x1fff) >> 13) < memcard_ptrStart[3] && ((memcardIconSize + (memcardFileSize << 1) + 0x1fff) >> 13) >= 2)
			{
				memcardStatusFlags &= ~MEMCARD_STATUS_NO_BACKUP_COPY;
			}
			else
			{
				memcardStatusFlags |= MEMCARD_STATUS_NO_BACKUP_COPY;
			}
		}
		else if (ret != MC_RETURN_PENDING)
		{
			if (memcard_remainingAttempts > 0)
			{
				memcard_remainingAttempts--;
				ret = MEMCARD_ReadFile(0, 128);
			}
			else
			{
				MEMCARD_CloseFile();
			}
		}
		return ret;

	case MC_STAGE_LOAD_PART3_CHECK:
	case MC_STAGE_LOAD_PART5_CHECK:
	check_checksum:
		ret = MEMCARD_ChecksumLoad(memcard_ptrStart, memcardFileSize);
		if (ret == MC_RETURN_IOE)
		{
			MEMCARD_CloseFile();
		}
		else if (ret != MC_RETURN_PENDING)
		{
			if ((memcardStatusFlags & MEMCARD_STATUS_NO_BACKUP_COPY) == 0 && memcard_stage < MC_STAGE_LOAD_PART5_CHECK)
			{
				int prevStage = memcard_stage;
				memcard_stage = prevStage + 1;
				ret = MEMCARD_ReadFile(memcardIconSize + (prevStage - MC_STAGE_LOAD_PART0_START) * memcardFileSize, memcardFileSize);
			}
			else
			{
				MEMCARD_CloseFile();
			}
		}
		return ret;

	case MC_STAGE_LOAD_PART2_READ:
	case MC_STAGE_LOAD_PART4_READ:
		ret = MEMCARD_GetNextSwEvent();
		if (ret == MC_RETURN_IOE)
		{
			crc16_checkpoint_byteIndex = 0;
			crc16_checkpoint_status = 0;
			memcard_stage++;
			if ((memcardStatusFlags & MEMCARD_STATUS_SYNC_CHECKSUM) != 0)
			{
				goto check_checksum;
			}
			ret = MC_RETURN_PENDING;
		}
		else if (ret != MC_RETURN_PENDING)
		{
			if (memcard_remainingAttempts > 0)
			{
				memcard_remainingAttempts--;
				ret = MEMCARD_ReadFile(memcardIconSize + (memcard_stage - MC_STAGE_LOAD_PART2_READ) * memcardFileSize, memcardFileSize);
			}
			else
			{
				MEMCARD_CloseFile();
			}
		}
		return ret;

	case MC_STAGE_SAVE_PART0_START:
	case MC_STAGE_SAVE_PART1_ICON:
	case MC_STAGE_SAVE_PART2_WRITE:
		ret = MEMCARD_GetNextSwEvent();
		if (ret == MC_RETURN_IOE)
		{
			if (memcard_stage == MC_STAGE_SAVE_PART0_START ||
			    (memcard_stage < MC_STAGE_SAVE_PART2_WRITE && (memcardStatusFlags & MEMCARD_STATUS_NO_BACKUP_COPY) == 0))
			{
				int prevStage = memcard_stage;
				memcard_stage = prevStage + 1;
				ret = MEMCARD_WriteFile(memcardIconSize + (prevStage - MC_STAGE_SAVE_PART0_START) * memcardFileSize, memcard_ptrStart, memcardFileSize);
			}
			else
			{
				MEMCARD_CloseFile();
				MEMCARD_GetFreeBytes(memcardSlot);
			}
		}
		else if (ret != MC_RETURN_PENDING)
		{
			if (memcard_remainingAttempts > 0)
			{
				memcard_remainingAttempts--;
				if (memcard_stage == MC_STAGE_SAVE_PART0_START)
				{
					ret = MEMCARD_WriteFile(0, (const u8 *)&memcardIcon_PsyqHand, memcardIconSize);
				}
				else
				{
					ret = MEMCARD_WriteFile(memcardIconSize + (memcard_stage - MC_STAGE_SAVE_PART1_ICON) * memcardFileSize, memcard_ptrStart, memcardFileSize);
				}
			}
			else
			{
				MEMCARD_CloseFile();
			}
		}
		return ret;

	case MC_STAGE_ERASE_FAIL:
		memcard_stage = MC_STAGE_IDLE;
		return MC_RETURN_TIMEOUT;

	case MC_STAGE_ERASE_PASS:
		memcard_stage = MC_STAGE_IDLE;
		return MC_RETURN_IOE;

	default:
		return MC_RETURN_TIMEOUT;
	}
}
