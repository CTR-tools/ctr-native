#include "PSX_SDK_PadInternal.h"

int PadGetState(int port)
{
	struct PsxPadSlot *slot = psxPadResolvePort(port);

	if ((slot->flag55 != 0) || (slot->flag56 != 0) || ((slot != slot->parent) && (slot->flag57 != 0)) || (slot->recvBuf[0] != 0))
	{
		switch (slot->state)
		{
		case PadStateFindCTP1:
			return PadStateFindPad;
		case PadStateFindCTP2:
			return PadStateFindPad;
		case PadStateStable:
			return PadStateReqInfo;
		}
	}
	return slot->state;
}

void PadStopCom(void)
{
	EnterCriticalSection();
	ChangeClearRCnt(3, 1);
	SysDeqIntRP(2, psxPadIntrNode);
	ExitCriticalSection();
}

void _padSendActAlign(struct PsxPadSlot *slot)
{
	PadSetCmd(slot, 0x4d, slot->alignPtr, 6);
}

void _padSendMainMode(struct PsxPadSlot *slot)
{
	switch (slot->cmdStage)
	{
	case 2:
		PadSetCmd(slot, 0x44, &slot->modeOffs, 2);
		break;
	case 3:
		PadSetCmd(slot, 0x4d, slot->actAlign, 6);
		break;
	}
}

s32 _padRecvMainMode(struct PsxPadSlot *slot)
{
	if (slot->modeSame != 0)
	{
		if (slot->cmdStage == 2)
		{
			return 1;
		}
		slot->cmdStage = 0xfe;
		return 0;
	}
	psxPadResetSlot(slot);
	return 0;
}

void _padSendAtLoadInfo(struct PsxPadSlot *slot)
{
	switch (slot->cmdStage)
	{
	case 2:
		_padSendCmd45(slot);
		break;
	case 3:
		_padSendCmd4c(slot, slot->curMode);
		break;
	case 4:
		_padSendCmd47(slot, slot->cmdSubIdx);
		break;
	}
}

void _padSendLoadActInfo(struct PsxPadSlot *slot)
{
	switch (slot->cmdStage)
	{
	case 2:
		_padSendCmd4c(slot, slot->cmdSubIdx);
		break;
	case 3:
		_padSendCmd46(slot, slot->cmdSubIdx);
		break;
	case 4:
		if (slot->combRem == 0)
		{
			_padSendCmd47(slot, slot->cmdSubIdx);
		}
		else
		{
			_padSendCmd4b(slot);
		}
		break;
	}
}

s32 _mtapPreCom(struct PsxPadSlot *slotArg)
{
	// NOTE(aalhendi): Keep slot in $a1 so sub-slot traversal uses $a0/$v1 and
	// tail calls move $a1 into $a0 in their delay slots.
	register struct PsxPadSlot *slot CTR_PSX_REGISTER("$5") = slotArg;

	if (slot->subSlots == NULL)
	{
		if (slot->flag56 != 0)
		{
			if (psxPadPortStatus[psxPadPollCur] == 0)
			{
				return 0;
			}
			if (slot->flag56 != 0x43)
			{
				slot->flag55 = slot->flag56;
				slot->flag56 = 0;
			}
			return 0;
		}
		else
		{
			register s32 i CTR_PSX_REGISTER("$3");
			register struct PsxPadSlot *subBase CTR_PSX_REGISTER("$4") = slot->parent->subSlots;
			struct PsxPadSlot *sub = subBase;

			for (i = 0; i < 4; i++, sub++)
			{
				if ((sub->flag55 == 0x43 || sub->flag56 == 0x43) && sub->cmdData[0] == 1)
				{
					return 0;
				}
			}
		}
	}
	{
		// NOTE(aalhendi): Preserve the retail rxBuf[0] == 0xf3 check and barrier
		// so GCC 2.8.1 keeps both checks without caching 0xf3 across the inner test.
		register u8 *rxBuf CTR_PSX_REGISTER("$2") = *(u8 *const volatile *)&slot->rxBuf;
		register u32 rx0 CTR_PSX_REGISTER("$3");
		register u32 tag CTR_PSX_REGISTER("$2");

		CTR_PSX_KEEP_VALUE(rxBuf);
		rx0 = rxBuf[0];
		CTR_PSX_KEEP_VALUE(rx0);
		tag = 0xf3;
		CTR_PSX_KEEP_VALUE(tag);
		if (rx0 == tag)
		{
			if (slot->mtapType == 0 || (slot->cmdStage == 0xff && slot->state != 2))
			{
				goto exit_para;
			}
			CTR_PSX_MEMORY_BARRIER();
			if ((*(u8 *const volatile *)&slot->rxBuf)[0] == 0xf3 && slot->state == 2 && slot->mtapType != 8)
			{
				psxPadResetSlot(slot);
				return 0;
			}
		}
	}
	switch (slot->cmdStage)
	{
	case 0:
		return 0;
	case 1:
		_padCmdParaMode(slot, 1);
		return 0;
	case 0xff:
		if (slot->mtapType == 8)
		{
			struct PsxPadSlot *sub = slot->subSlots;

			if (sub != NULL)
			{
				s32 i;

				for (i = 0; i < 4; i++, sub++)
				{
					if (sub->cmdStage == 1)
					{
						_mtapPreCom(sub);
						return 0;
					}
				}
				return 1;
			}
		}
		return 0;
	case 0xfe:
		if (slot->state != 2)
		{
		exit_para:
			_padCmdParaMode(slot, 0);
			return 0;
		}
		slot->flag55 = 0;
		return 0;
	default:
		if (slot->sendCb != NULL)
		{
			slot->sendCb(slot);
		}
		else
		{
			_padSendAtLoadInfo(slot);
		}
		return 0;
	}
}
