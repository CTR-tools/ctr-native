#include "PSX_SDK_PadInternal.h"

void _mtapRecvAuto(struct PsxPadSlot *slot)
{
	u8 *rx = slot->rxBuf;
	u8 *dst;
	s32 newType;
	s32 oldType;
	s32 i;

	if ((rx[0] & 0xf0u) == 0u)
	{
		slot->recvBuf[0] = 0xffu;
		slot->recvBuf[1] = 0u;
		slot->mtapType = 0u;
		slot->recvLen = 0u;
		psxPadResetSlot(slot);
		return;
	}

	// NOTE(aalhendi): Prevent GCC 2.8.1 from caching rx[0] across the early
	// disconnect check; retail reloads rx[0] inside the sub-slot validation.
	CTR_PSX_MEMORY_BARRIER();
	if (slot != slot->parent)
	{
		if ((rx[1] != 0u && rx[1] != 0x5au) || (rx[0] >> 4) == 8u)
		{
			_mtapFailAuto(slot, 0xff);
			return;
		}
	}

	rx = slot->rxBuf;
	dst = slot->recvBuf;
	newType = rx[0] >> 4;
	oldType = slot->mtapType;
	if (rx[1] == 0x5au)
	{
		if (oldType == 8)
		{
			*dst = 0u;
		}
		else if (newType != 0xf)
		{
			// NOTE(aalhendi): Retail reloads slot->rxBuf before copying the
			// active packet payload.
			CTR_PSX_MEMORY_BARRIER();
			rx = slot->rxBuf;
			slot->mtapType = (u8)newType;
			*dst++ = 0u;
			*dst++ = *rx++;
			if (slot != slot->parent)
			{
				slot->recvLen = 8u;
				rx++;
				for (i = 2; i < 8; i++)
				{
					*dst++ = *rx++;
				}
			}
			else if (newType == 8)
			{
				slot->recvLen = 2u;
			}
			else
			{
				i = 2;
				slot->recvLen = slot->recvBufLen;
				// NOTE(aalhendi): Retail reloads slot->recvLen for the copy
				// bound while keeping i = 2 in the branch delay slot above.
				CTR_PSX_MEMORY_BARRIER();
				rx++;
				for (; i < (s32)slot->recvLen; i++)
				{
					*dst++ = *rx++;
				}
			}
		}
	}

	if ((slot->rxBuf[1] == 0u && (slot->cmdStage != 1u || slot->sendCb != NULL) && slot->unk50 == 0u) || slot->mtapType != oldType)
	{
		psxPadResetSlot(slot);
	}

	if (slot->subSlots != NULL || slot->flag55 == 0u)
	{
		slot->failCount = 0u;
	}

	if (slot->cmdStage == 0xffu)
	{
		return;
	}

	if ((u8)(slot->cmdStage - 2u) < 0xfcu && slot->rxBuf[0] != 0xf3u)
	{
		psxPadResetSlot(slot);
		return;
	}

	if (slot->mtapType == 8u)
	{
		if (slot->cmdStage != 0u)
		{
			slot->cmdStage++;
			return;
		}
	}
	else if (slot->cmdStage != 0u)
	{
		s32 active;

		if (slot == slot->parent)
		{
			active = slot->flag55;
		}
		else
		{
			active = slot->flag56;
		}
		if (active == 0)
		{
			return;
		}
	}

	switch (slot->cmdStage)
	{
	case 0:
		if (slot->subSlots == NULL && slot->flag55 != 0u)
		{
			return;
		}
		if (slot->mtapType == 8u && slot->subSlots != NULL && slot->subSlots->rxBuf[0] == 0xffu)
		{
			slot->state = 2u;
			slot->cmdStage = 0xffu;
			break;
		}
		slot->state = 1u;
		slot->cmdStage++;
		break;
	case 1:
		slot->cmdSubIdx = 0u;
		slot->cmdStage++;
		break;
	case 0xfe:
	{
		// NOTE(aalhendi): Holding 0xff in an s32 matches SImode 255 in the
		// switch dispatch delay slot so reorg redirects case 0xfe past li 255.
		s32 done = 0xff;
		slot->cmdStage = (u8)done;
	}
	break;
	case 0xff:
		break;
	default:
		if (slot->recvCb != NULL)
		{
			slot->cmdStage = (u8)(slot->cmdStage + (u8)slot->recvCb(slot));
		}
		else
		{
			slot->cmdStage = (u8)(slot->cmdStage + (u8)_padRecvAtLoadInfo(slot));
		}
		break;
	}
}
