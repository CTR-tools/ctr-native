#include <common.h>

int MEMCARD_ChecksumLoad(u8 *bytes, int byteIndexEnd)
{
	// NOTE(aalhendi): Retail keeps payload, index, limit and finish state across CRC calls.
	int crc = crc16_checkpoint_status;
	u32 flags = memcardStatusFlags;
	int byteIndex = crc16_checkpoint_byteIndex;
	register b32 boolFinishThisFrame CTR_PSX_REGISTER("$18");
	int chunkEnd;
	u8 *checksumByte;

	if ((flags & MEMCARD_STATUS_SYNC_CHECKSUM) == 0)
	{
		chunkEnd = byteIndex + 0x200;
		boolFinishThisFrame = false;
		if (chunkEnd < byteIndexEnd - 2)
		{
			byteIndexEnd = chunkEnd;
			goto RunChecksum;
		}
	}
	boolFinishThisFrame = true;
	byteIndexEnd -= 2;
RunChecksum:
	for (; byteIndex < byteIndexEnd; byteIndex++)
		crc = MEMCARD_CRC16(crc, bytes[byteIndex]);
	// NOTE(aalhendi): Commit the prefix checkpoint before checking the two suffix bytes.
	crc16_checkpoint_status = crc;
	crc16_checkpoint_byteIndex = byteIndex;
	if (!boolFinishThisFrame)
		return MC_RETURN_PENDING;
	crc = MEMCARD_CRC16(crc, bytes[byteIndex++]);
	// NOTE(aalhendi): Retail rebuilds the second byte address after the first CRC call.
	checksumByte = (void *)((char *)(bytes) + (byteIndex));
	crc = MEMCARD_CRC16(crc, checksumByte[0]);
	return (u32)(crc != 0);
}
