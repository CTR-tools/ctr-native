#include <shared/ctr_test.h>
#include <common.h>

struct sData sdata_static;
struct Data data;
static int s_criticalDepth;

#include <game/LIST.c>
#include <game/HOWL/HOWL_SongPool.c>
#include <game/HOWL/HOWL_CseqMusic.c>

u8 *howl_GetNextNote(u8 *note, int *length) { *length = *note; return note + 1; }
void Smart_EnterCriticalSection(void) { s_criticalDepth++; }
void Smart_ExitCriticalSection(void) { s_criticalDepth--; }

int main(void)
{
	static struct GameTracker tracker;
	sdata->gGT = &tracker;
	CTR_TEST_SECTION("unsigned sequence offsets and full-width tempo changes");
	static union { u32 alignment; char bytes[0x10000]; } songs;
	s16 offset = (s16)0x8000;
	struct CseqSongHeader *header = (void *)(songs.bytes + 0x8000);
	header->bpm = 120;
	header->tpqn = 60;
	sdata->ptrCseqSongData = songs.bytes;
	sdata->ptrCseqSongStartOffset = &offset;
	CTR_TEST_CHECK(GetCseqSongHeader(0) == header, "song offsets above 32767 advance from the data base instead of before it");
	struct Song *song = &sdata->songPool[0];
	SongPool_Start(song, 0, 0x10005, true, NULL, 0);
	CTR_TEST_CHECK(song->bpm == 125 && song->tpqn == 60, "the BPM store truncates only after adding the full tempo delta");
	CTR_TEST_CHECK_EQ((u32)song->tempo, SongPool_CalculateTempo(60, 60, 125), "starting a song computes its fixed-point tempo");
	SongPool_ChangeTempo(song, -20);
	CTR_TEST_CHECK_EQ(song->bpm, 100, "tempo changes are relative to the header BPM rather than the previous change");
	CTR_TEST_CHECK_EQ(SongPool_CalculateTempo(60, 60, 120), (120u << 16) / 60, "tempo calculation keeps the resident integer divisions");

	CTR_TEST_SECTION("music allocation gates and balanced critical sections");
	struct CseqHeader cseq = {.numSongs = 1};
	sdata->ptrCseqHeader = &cseq;
	CTR_TEST_CHECK(!CseqMusic_Start(0, 0, NULL, 0, false), "disabled audio does not allocate a music pool");
	sdata->boolAudioEnabled = 1;
	CTR_TEST_CHECK(!CseqMusic_Start(1, 0, NULL, 0, false), "out-of-range songs do not allocate a music pool");
	sdata->songPool[0].flags = 0;
	CTR_TEST_CHECK(CseqMusic_Start(0, 0, NULL, 0, false), "the first free music pool accepts a valid song");
	CTR_TEST_CHECK(CseqMusic_Start(0, 0, NULL, 0, false), "the second free music pool accepts a valid song");
	CTR_TEST_CHECK(!CseqMusic_Start(0, 0, NULL, 0, false), "a full music pool rejects a third song");
	CTR_TEST_CHECK_EQ(s_criticalDepth, 0, "successful and rejected starts both leave their critical sections");

	CTR_TEST_SECTION("stopping a sequence recycles only its music channels");
	struct SongSeq seq = {.soundID = 5, .flags = 1};
	struct ChannelStats matching = {.type = HOWL_CHANNEL_TYPE_MUSIC, .soundID = 5, .channelID = 0, .flags = 1};
	struct ChannelStats other = {.type = HOWL_CHANNEL_TYPE_MUSIC, .soundID = 6, .channelID = 1, .flags = 1};
	LIST_AddBack(&sdata->channelTaken, &matching.link.item);
	LIST_AddBack(&sdata->channelTaken, &other.link.item);
	sdata->ChannelUpdateFlags[0] = HOWL_CHANNEL_UPDATE_KEY_ON;
	SongPool_StopCseq(&seq);
	CTR_TEST_CHECK(sdata->channelFree.first == &matching.link.item && sdata->channelTaken.first == &other.link.item,
	               "sequence stop moves only matching channels to the free list");
	CTR_TEST_CHECK((sdata->ChannelUpdateFlags[0] & (HOWL_CHANNEL_UPDATE_OFF | HOWL_CHANNEL_UPDATE_KEY_ON)) == HOWL_CHANNEL_UPDATE_OFF,
	               "recycled channels request key-off and clear pending key-on");
	CTR_TEST_CHECK(!(seq.flags & 1), "a stopped sequence is marked inactive");
	return CtrTest_Summary();
}
