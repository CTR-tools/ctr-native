#include <shared/ctr_test.h>
#include <common.h>

struct sData sdata_static;
struct Data data;
static struct GameTracker s_tracker;
static struct Driver s_driver;
static struct Instance s_instance;
static struct Thread s_thread;
static struct
{
	struct GhostHeader header;
	char bytes[GHOST_RECORD_BUFFER_SIZE - sizeof(struct GhostHeader)];
} s_recording;

#include <game/GhostTape.c>

void MEMPACK_ClearHighMem(void) {}

static void ResetRecording(void)
{
	memset(&sdata_static, 0, sizeof(sdata_static));
	memset(&s_recording, 0, sizeof(s_recording));
	memset(&s_tracker, 0, sizeof(s_tracker));
	memset(&s_driver, 0, sizeof(s_driver));
	memset(&s_instance, 0, sizeof(s_instance));
	sdata->gGT = &s_tracker;
	s_thread.object = &s_driver;
	s_tracker.threadBuckets[PLAYER].thread = &s_thread;
	s_tracker.drivers[0] = &s_driver;
	s_tracker.gameMode1 = TIME_TRIAL;
	s_tracker.elapsedTimeMS = 32;
	s_driver.instSelf = &s_instance;
	sdata->GhostRecording.ptrGhost = &s_recording.header;
	sdata->GhostRecording.ptrStartOffset = s_recording.bytes;
	sdata->GhostRecording.ptrEndOffset = s_recording.bytes + sizeof(s_recording.bytes) - 4;
	data.characterIDs[0] = CRASH_BANDICOOT;
}

int main(void)
{
	CTR_TEST_SECTION("recording starts only with a live player and retains custom identity");
	ResetRecording();
	s_driver.instSelf = NULL;
	GhostTape_Start();
	CTR_TEST_CHECK(!sdata->boolCanSaveGhost, "missing player instances cannot enable recording");
	s_driver.instSelf = &s_instance;
	snprintf(sdata->customCharacters[0].identity, sizeof(sdata->customCharacters[0].identity), "test-ghost-character");
	GhostTape_Start();
	CTR_TEST_CHECK(sdata->boolCanSaveGhost, "a live player enables recording");
	CTR_TEST_CHECK_EQ(s_recording.header.version, GHOST_TAPE_VERSION_RETAIL, "the serialized version remains retail compatible");
	CTR_TEST_CHECK(CustomCharacter_GhostIdentity(&s_recording.header) == CustomCharacter_RecordIdentity("test-ghost-character"),
	               "recording retains the selected custom character identity");

	CTR_TEST_SECTION("absolute samples precede deltas and finalization stores the complete size");
	s_instance.matrix.t[0] = 80;
	s_instance.matrix.t[1] = -16;
	s_instance.matrix.t[2] = 24;
	GhostTape_WriteMoves(0);
	const u8 *bytes = (const u8 *)s_recording.bytes;
	CTR_TEST_CHECK_EQ(bytes[0], GHOST_OP_ANIMATION, "the initial animation is recorded before movement");
	CTR_TEST_CHECK_EQ(bytes[GHOST_SIZE_ANIMATION], GHOST_OP_POSITION, "the first sample anchors an absolute position");
	CTR_TEST_CHECK_EQ((s16)Ghost_ReadBE16(bytes + GHOST_SIZE_ANIMATION + 3), -2, "negative positions round-trip as big-endian signed words");
	char *next = sdata->GhostRecording.ptrCurrOffset;
	s_instance.matrix.t[0] += 8;
	for (int frame = 0; frame < 8; frame++) { GhostTape_WriteMoves(0); }
	CTR_TEST_CHECK_EQ((u8)next[0], 1, "the next movement sample uses its small positional delta");
	s_driver.timeElapsedInRace = 1234;
	GhostTape_End();
	CTR_TEST_CHECK(!sdata->boolCanSaveGhost, "finishing a recording disables further writes");
	CTR_TEST_CHECK_EQ(s_recording.header.timeElapsedInRace, 1234, "the completed header retains the driver's race time");
	CTR_TEST_CHECK_EQ(s_recording.header.size, sdata->GhostRecording.ptrCurrOffset - s_recording.bytes,
	                  "the completed header stores all encoded packet bytes");

	CTR_TEST_SECTION("boost cooldown and overflow retain their recording guards");
	ResetRecording();
	GhostTape_Start();
	GhostTape_WriteBoosts(0x1234, TURBO_PAD, 0x2345);
	bytes = (const u8 *)s_recording.bytes;
	CTR_TEST_CHECK_EQ(bytes[0], GHOST_OP_BOOST, "a turbo pad records a boost packet");
	CTR_TEST_CHECK_EQ(Ghost_ReadBE16(bytes + 1), 0x1234, "boost reserves use big-endian encoding");
	next = sdata->GhostRecording.ptrCurrOffset;
	GhostTape_WriteBoosts(1, TURBO_PAD, 1);
	CTR_TEST_CHECK(sdata->GhostRecording.ptrCurrOffset == next, "the pad cooldown suppresses duplicate boost packets");
	sdata->GhostRecording.ptrEndOffset = s_recording.bytes + GHOST_RECORD_BUFFER_END_GUARD;
	GhostTape_WriteMoves(0);
	CTR_TEST_CHECK(!sdata->boolCanSaveGhost && sdata->boolGhostTooBigToSave, "exhausting the recording guard disables saving");
	CTR_TEST_CHECK_EQ(sdata->ghostOverflowTextTimer, GHOST_RECORD_OVERFLOW_TEXT_FRAMES, "overflow arms the warning for six seconds");
	return CtrTest_Summary();
}
