// The host arena behind custom driver models, and the checkpoint container that
// stores only its live part.

#include <shared/ctr_test.h>
#include <shared/ctr_test_scratch.h>

#include <common.h>

#ifndef CTR_INTERNAL
#define CTR_INTERNAL
#endif
#include <platform/native_memory.c>
#include <platform/native_checkpoint_file.c>

struct sData sdata_static;

static const void *s_forgottenStart;
static u32 s_forgottenSize;

void NativeCheckpoint_OnMempackArenaReset(void) {}

void NativeCheckpoint_ForgetPointerSlots(const void *start, u32 size)
{
	s_forgottenStart = start;
	s_forgottenSize = size;
}

static void TestArena(void)
{
	CTR_TEST_SECTION("allocation, exhaustion and reset");
	Platform_ResetCharacterArena();
	const int empty = Platform_GetCharacterArenaUsedSize();
	CTR_TEST_CHECK(empty < Platform_GetCharacterArenaBackingSize(), "an empty arena captures only its allocator state");

	u8 *first = Platform_CharacterArenaAlloc(1);
	u8 *second = Platform_CharacterArenaAlloc(17);
	CTR_TEST_CHECK(first != NULL && second == first + 16, "allocations are aligned and do not overlap");
	CTR_TEST_CHECK_EQ(Platform_GetCharacterArenaUsedSize(), empty + 48, "the live size covers every aligned allocation");
	CTR_TEST_CHECK(Platform_CharacterArenaAlloc(0) == NULL && Platform_CharacterArenaAlloc(-1) == NULL, "empty requests are rejected");
	CTR_TEST_CHECK(Platform_CharacterArenaAlloc((int)CTR_NATIVE_CHARACTER_ARENA_SIZE) == NULL &&
	                   Platform_GetCharacterArenaUsedSize() == empty + 48,
	               "an oversized request leaves the arena intact");
	CTR_TEST_CHECK(Platform_CharacterArenaAlloc((int)CTR_NATIVE_CHARACTER_ARENA_SIZE - 48) != NULL &&
	                   Platform_CharacterArenaAlloc(1) == NULL,
	               "the last byte can be used and nothing beyond it");

	Platform_ResetCharacterArena();
	CTR_TEST_CHECK(s_forgottenStart == first && s_forgottenSize == CTR_NATIVE_CHARACTER_ARENA_SIZE,
	               "a reset forgets the pointer slots of everything it releases");
	CTR_TEST_CHECK(Platform_CharacterArenaAlloc(1) == first, "a reset releases the whole arena");
}

static void TestShorterRecords(const char *path)
{
	CTR_TEST_SECTION("a capture shorter than the buffer round-trips");
	const u8 payload[5] = {1, 2, 3, 4, 5};
	u8 buffer[64] = {0};
	struct NativeCheckpointFileRecordInfo info = {0};
	CTR_TEST_CHECK(NativeCheckpointFile_WriteSingle(path, payload, sizeof(payload), 0, 0), "the record is written");
	CTR_TEST_CHECK(NativeCheckpointFile_ReadSingle(path, buffer, sizeof(buffer), &info) && info.payloadSize == sizeof(payload) &&
	                   memcmp(buffer, payload, sizeof(payload)) == 0,
	               "a single read reports the record's own size");
	memset(buffer, 0, sizeof(buffer));
	CTR_TEST_CHECK(NativeCheckpointFile_ReadRecord(path, 0, buffer, sizeof(buffer), &info) && info.payloadSize == sizeof(payload) &&
	                   memcmp(buffer, payload, sizeof(payload)) == 0,
	               "an indexed read reports it too");
	CTR_TEST_CHECK(!NativeCheckpointFile_ReadSingle(path, buffer, sizeof(payload) - 1, &info) &&
	                   !NativeCheckpointFile_ReadRecord(path, 0, buffer, sizeof(payload) - 1, &info),
	               "a record larger than the buffer is rejected");
}

int main(void)
{
	char directory[1024], path[1200];
	CtrTestScratch_Open(directory, sizeof(directory), "test-character-arena", "record.ctrstates");
	snprintf(path, sizeof(path), "%srecord.ctrstates", directory);
	TestArena();
	TestShorterRecords(path);
	CtrTestScratch_Remove("test-character-arena", "record.ctrstates");
	return CtrTest_Summary();
}
