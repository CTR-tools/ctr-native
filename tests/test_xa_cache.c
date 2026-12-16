#include <shared/ctr_test_scratch.h>
#include <platform/native_audio.c>
#include <platform/native_task.c>

NativeConfig g_config;
static int s_reads, s_rawReads;
static char s_path[1024];

static unsigned s_libraryGeneration;
unsigned NativeCharacterLibrary_Generation(void) { return s_libraryGeneration; }

u32 NativeDiscImage_Generation(void) { return 1; }

int NativeDiscImage_ReadDataSectorsOn(enum NativeDiscImageId id, const struct NativeDiscImageFile *file, u32 start, u32 count, void *dst)
{
	(void)id; (void)file; (void)start; (void)count; (void)dst;
	return 0;
}

#include <platform/text/native_language_disc.c>

// One interleaved file per category. Both game clips start at sector zero,
// but each has a different channel and XNF scan limit.
static int ReadTable(u8 **bytes, int *size)
{
	enum { EXTRA_COUNT = XA_WRONG_WAY_EVIL + 1, GAME_COUNT = 17, HEADER = 68 };
	s_reads++;
	*size = HEADER + 4 * (EXTRA_COUNT + GAME_COUNT);
	u8 *x = *bytes = calloc(1, *size);
	if (x == NULL) { CtrTest_Bail("fixture allocation failed"); }
	memcpy(x, "XINF", 4);
	x[4] = 102;
	x[8] = 3;
	x[16] = EXTRA_COUNT + GAME_COUNT;
	x[48] = EXTRA_COUNT;
	x[52] = GAME_COUNT;
	x[64] = EXTRA_COUNT;
	x[HEADER + 4 * XA_WRONG_WAY_GOOD + 2] = 1;
	x[HEADER + 4 * XA_WRONG_WAY_EVIL + 2] = 3;
	u8 *game = x + HEADER + 4 * EXTRA_COUNT;
	game[2] = 3;
	game[16 * 4] = 1;
	game[16 * 4 + 2] = 2;
	return 1;
}

void NativeAssets_FreeBytes(struct NativeAssetsByteBuffer *bytes) { free(bytes->data); }

int NativeAssets_ReadBytes(const char *path, int mode, struct NativeAssetsByteBuffer *out)
{
	(void)mode;
	return strcmp(path, "XA/ENG.XNF") == 0 && ReadTable(&out->data, &out->size);
}

int NativeDiscImage_ReadFileBytesOn(enum NativeDiscImageId id, const char *path, int raw, u8 **bytes, int *size)
{
	(void)raw;
	return id == NATIVE_DISC_IMAGE_EUROPE && strcmp(path, "XA/ITL.XNF") == 0 && ReadTable(bytes, size);
}

int NativeAssets_ResolvePath(const char *path, char *out, size_t size)
{
	(void)path; (void)out; (void)size;
	s_reads++;
	return 0;
}

int NativeDiscImage_FindFileOn(enum NativeDiscImageId id, const char *path, struct NativeDiscImageFile *out)
{
	(void)id; (void)path;
	s_reads++;
	*out = (struct NativeDiscImageFile){.size = 3 * XA_FORM2_SECTOR_SIZE};
	return 1;
}

int NativeDiscImage_ReadRawSectorsOn(enum NativeDiscImageId id, const struct NativeDiscImageFile *file, u32 start, u32 count, void *dst)
{
	(void)file;
	s_rawReads++;
	s_reads++;
	for (u32 i = 0; i < count; i++)
	{
		u8 *sector = (u8 *)dst + i * XA_FORM2_SECTOR_SIZE;
		memset(sector, 0, XA_FORM2_SECTOR_SIZE);
		sector[0] = 1;
		sector[1] = (u8)((start + i) % 2);
		sector[2] = 4;
		sector[3] = id == NATIVE_DISC_IMAGE_EUROPE ? 4 : 0;
	}
	return 1;
}

static const char *Override(int category, int track)
{
	return category == NATIVE_XA_GAME && track == 0 ? s_path : NULL;
}

int main(void)
{
	SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
	g_config.voiceLanguage = NATIVE_LANGUAGE_ENGLISH;
	NativeAudio_BeginVoicePreload();
	NativeAudio_FinishVoicePreload();
	CTR_TEST_CHECK_EQ(s_rawReads, 4, "each source file is read once across its channels");
	CTR_TEST_CHECK_EQ(NativeAudio_GetQueuedFramesNoLock(), 0, "preloading queues no PCM");
	int before = s_reads;
	CTR_TEST_CHECK(NativeLanguageDisc_HasVoice(NATIVE_LANGUAGE_ITALIAN) && !NativeLanguageDisc_HasVoice(NATIVE_LANGUAGE_DUTCH),
	               "the menu can list available and missing languages from startup");
	CTR_TEST_CHECK(NativeAudio_PlayXATrack(NATIVE_XA_GAME, 0, 100, 100), "English voice starts");
	// Inspect the committed stream because the public length is the XNF
	// sector limit, not the number of sectors selected by the channel filter.
	CTR_TEST_CHECK_EQ(s_audio.xaStream.sectorCount, 2, "only channel zero is played");
	CTR_TEST_CHECK_EQ(NativeAudio_GetXATrackLength(NATIVE_XA_GAME, 0), 3, "cooldown retains the original scan limit");
	g_config.voiceLanguage = NATIVE_LANGUAGE_ITALIAN;
	NativeAudio_RefreshVoiceLanguage();
	CTR_TEST_CHECK_EQ(s_audio.xa.sampleRate, XA_SAMPLE_RATE_18900, "language change restarts the current voice from the PAL bank");
	CTR_TEST_CHECK(!NativeAudio_PlayLocalizedXATrack(NATIVE_XA_GAME, 16, 100, 100), "localized-only cannot use English");
	CTR_TEST_CHECK(NativeAudio_PlayXATrack(NATIVE_XA_GAME, 16, 100, 100) && s_audio.xaStream.sectorCount == 1 &&
	               s_audio.xa.sampleRate == XA_SAMPLE_RATE_37800, "an unmapped clip uses its English channel");
	CTR_TEST_CHECK_EQ(NativeAudio_GetXATrackLength(NATIVE_XA_EXTRA, XA_WRONG_WAY_GOOD), 1, "wrong-way warnings are resident");
	CTR_TEST_CHECK_EQ(s_reads, before, "playback, duration and language changes avoid all asset reads");

	CTR_TEST_SECTION("custom driver lifetime");
	char directory[900];
	CtrTestScratch_Open(directory, sizeof(directory), "test_xa_cache", "voice.xa");
	snprintf(s_path, sizeof(s_path), "%svoice.xa", directory);
	u8 sector[XA_FULL_SECTOR_SIZE] = {[16] = 1, [17] = 5, [18] = 4};
	if (!SDL_SaveFile(s_path, sector, sizeof(sector))) { CtrTest_Bail("write custom fixture"); }
	const char *paths[] = {s_path, s_path};
	NativeAudio_LoadCharacterVoices(paths, 2);
	while (!NativeAudio_FinishCharacterVoices(false)) { SDL_Delay(1); }
	CtrTestScratch_Remove("test_xa_cache", "voice.xa");
	NativeAudio_SetXaOverrideResolver(Override);
	CTR_TEST_CHECK_EQ(NativeAudio_GetXATrackLength(NATIVE_XA_GAME, 0), 1, "custom length survives removal of the source file");
	CTR_TEST_CHECK(NativeAudio_PlayXATrack(NATIVE_XA_GAME, 0, 100, 100) && s_audio.xaStream.sectorBase == 16,
	               "cached full sectors retain their header offset");
	NativeAudio_LoadCharacterVoices(paths, 1);
	CTR_TEST_CHECK(NativeAudio_FinishCharacterVoices(false) && NativeAudio_GetXATrackLength(NATIVE_XA_GAME, 0) == 1,
	               "a returning driver reuses the clip without another read or worker");
	s_libraryGeneration++;
	NativeAudio_LoadCharacterVoices(paths, 1);
	CTR_TEST_CHECK(NativeAudio_FinishCharacterVoices(true) && NativeAudio_GetXATrackLength(NATIVE_XA_GAME, 0) == 3,
	               "refreshing the library invalidates the old clip even when its path is unchanged");
	NativeAudio_LoadCharacterVoices(NULL, 0);
	CTR_TEST_CHECK_EQ(NativeAudio_GetXATrackLength(NATIVE_XA_GAME, 0), 3, "the next roster drops the old custom clip and falls back");
	NativeAudio_Shutdown();
	return CtrTest_Summary();
}
