#include <shared/ctr_test.h>
#include <common.h>

struct sData sdata_static;
struct Data data;

#include <game/MEMCARD/MEMCARD_Checksum.c>
#include <game/MEMCARD/MEMCARD_String.c>
#include <game/MEMCARD/MEMCARD_Icon.c>

int main(void)
{
	CTR_TEST_SECTION("card save checksums");
	u8 bytes[8] = {1, 2, 3, 4, 5, 6};
	MEMCARD_ChecksumSave(bytes, sizeof(bytes));
	sdata->crc16_checkpoint_status = 0;
	CTR_TEST_CHECK_EQ(MEMCARD_ChecksumLoad(bytes, sizeof(bytes)), MC_RETURN_IOE, "a generated save checksum validates");
	bytes[2] ^= 0x80;
	sdata->crc16_checkpoint_status = 0;
	sdata->crc16_checkpoint_byteIndex = 0;
	CTR_TEST_CHECK_EQ(MEMCARD_ChecksumLoad(bytes, sizeof(bytes)), MC_RETURN_TIMEOUT, "a changed data byte invalidates the save");
	CTR_TEST_CHECK_EQ(MEMCARD_CRC16(0, 0xff), 0xffu, "the first input byte seeds the CRC shift register");

	CTR_TEST_SECTION("memory card paths use byte-safe stores");
	char storage[65] = {0};
	char *unaligned = storage + 1;
	CTR_TEST_CHECK(MEMCARD_StringInit(0x12, unaligned) == unaligned && strcmp(unaligned, "bu12:") == 0,
	               "an unaligned destination receives the selected port and slot");
	CTR_TEST_CHECK(MEMCARD_StringInit(0, NULL) == sdata->s_memcardDirHeader && strcmp(sdata->s_memcardDirHeader, "bu00:") == 0,
	               "a missing destination uses the resident path buffer");
	MEMCARD_StringSet(unaligned, 0x10, "save");
	CTR_TEST_CHECK(strcmp(unaligned, "bu10:save") == 0, "save names append to the device prefix");
	char longName[80];
	memset(longName, 'x', sizeof(longName) - 1);
	longName[sizeof(longName) - 1] = '\0';
	MEMCARD_StringSet(unaligned, 0, longName);
	CTR_TEST_CHECK_EQ(strlen(unaligned), (size_t)63, "long save names remain within the 64-byte path buffer");

	CTR_TEST_SECTION("card icon selection");
	for (int i = 0; i < (int)len(data.memcardIcon_Ghost); i++)
	{
		data.memcardIcon_Ghost[i] = i;
		data.memcardIcon_CrashHead[i] = i + 100;
	}
	MEMCARD_SetIcon(0);
	CTR_TEST_CHECK(memcmp(data.memcardIcon_PsyqHand, data.memcardIcon_Ghost, sizeof(data.memcardIcon_Ghost)) == 0,
	               "zero selects every word of the ghost icon");
	MEMCARD_SetIcon(0x10001);
	CTR_TEST_CHECK(memcmp(data.memcardIcon_PsyqHand, data.memcardIcon_CrashHead, sizeof(data.memcardIcon_CrashHead)) == 0,
	               "a nonzero low halfword selects every word of the Crash icon");
	return CtrTest_Summary();
}
