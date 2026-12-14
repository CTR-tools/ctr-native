#include <shared/ctr_test_scratch.h>
#include <platform/custom-tracks/native_track_registry.c>
#include <platform/custom-tracks/native_track_library.c>
#include <platform/custom-tracks/native_track_validate.c>
#include <platform/custom-tracks/native_track_file.c>
#include <platform/custom-tracks/import/folder/track_folder_import.c>
#include <platform/custom-characters/native_character_model.c>
#include <platform/graphics/native_vram_extension.c>
#include <platform/custom-characters/native_character_textures.c>
#include <platform/custom-characters/native_character_library.c>
#include <platform/custom-characters/native_character_import.c>
#include <platform/custom-content/native_content_import.c>
#include <custom-characters/character_import_fixture.h>

static int s_minimapsPrepared;
bool NativeTrackMinimap_Prepare(const struct NativeTrackMetadata *track, NativeTrackMinimapSlowTerrain isSlow)
{
	(void)track; (void)isSlow;
	s_minimapsPrepared++;
	return true;
}


static void PatchTest_Disc(const char *root)
{
	CTR_TEST_SECTION("isolated ROM extraction");
	unsigned char image[24 * PATCH_DISC_RAW_BYTES] = {0};
	for (int i = 0; i < 24; i++)
	{
		memset(image + i * PATCH_DISC_RAW_BYTES + 1, 255, 10);
		image[i * PATCH_DISC_RAW_BYTES + 15] = 2;
	}
	unsigned char *pvd = image + 16 * PATCH_DISC_RAW_BYTES + PATCH_DISC_DATA_OFFSET;
	pvd[0] = 1;
	pvd[6] = 1;
	memcpy(pvd + 1, "CD001", 5);
	pvd[156] = 34;
	pvd[181] = 2;
	CtrTest_PutLE32(pvd + 158, 20);
	CtrTest_PutLE32(pvd + 166, PATCH_DISC_DATA_BYTES);
	unsigned char *record = image + 20 * PATCH_DISC_RAW_BYTES + PATCH_DISC_DATA_OFFSET;
	record[0] = 46;
	record[32] = 13;
	memcpy(record + 33, "BIGFILE.BIG;1", 13);
	CtrTest_PutLE32(record + 2, 21);
	CtrTest_PutLE32(record + 10, 3000);
	memset(image + 21 * PATCH_DISC_RAW_BYTES + PATCH_DISC_DATA_OFFSET, 42, PATCH_DISC_DATA_BYTES);
	memset(image + 22 * PATCH_DISC_RAW_BYTES + PATCH_DISC_DATA_OFFSET, 43, PATCH_DISC_DATA_BYTES);
	char disc[PATCH_PATH_BYTES], output[PATCH_PATH_BYTES];
	ContentImport_Path(disc, root, "fixture.bin");
	ContentImport_Path(output, root, "extracted.big");
	CtrTest_WriteFile(disc, image, sizeof(image));
	SDL_AtomicInt cancel = {0};
	CTR_TEST_CHECK(PatchDisc_ExtractBig(disc, output, &cancel), "a raw MODE2 image yields its BIGFILE without mounting the game CD");
	unsigned char extracted[3001] = {0};
	FILE *file = fopen(output, "rb");
	size_t read = file != NULL ? fread(extracted, 1, sizeof(extracted), file) : 0;
	if (file != NULL) { fclose(file); }
	CTR_TEST_CHECK(read == 3000 && extracted[0] == 42 && extracted[2047] == 42 && extracted[2048] == 43 &&
	               extracted[2999] == 43, "extraction strips sector headers and respects the exact ISO file length");
	SDL_SetAtomicInt(&cancel, 1);
	CTR_TEST_CHECK(!PatchDisc_ExtractBig(disc, output, &cancel), "ROM extraction observes cancellation");
	SDL_SetAtomicInt(&cancel, 0);
	record[32] = 200;
	CtrTest_WriteFile(disc, image, sizeof(image));
	CTR_TEST_CHECK(!PatchDisc_ExtractBig(disc, output, &cancel), "an out-of-bounds ISO name is refused");
	unsigned char big[PATCH_DISC_DATA_BYTES * 2] = {0};
	CtrTest_PutLE32(big + 4, 1);
	CtrTest_PutLE32(big + 8, 1);
	CtrTest_PutLE32(big + 12, 3);
	memcpy(big + PATCH_DISC_DATA_BYTES, "LOD", 3);
	CtrTest_WriteFile(disc, big, sizeof(big));
	CTR_TEST_CHECK(PatchExtract_BigEntry(disc, 0, output), "a referenced BIGFILE entry can be extracted independently of its LOD name");
	size_t size = 0;
	char *data = SDL_LoadFile(output, &size);
	CTR_TEST_CHECK(data != NULL && size == 3 && memcmp(data, "LOD", 3) == 0,
	               "BIGFILE entry extraction respects its exact length");
	SDL_free(data);
	CTR_TEST_CHECK(!PatchExtract_BigEntry(disc, 1, output), "a BIGFILE index outside the table is rejected");
	CtrTest_PutLE32(big + 12, PATCH_DISC_DATA_BYTES + 1);
	CtrTest_WriteFile(disc, big, sizeof(big));
	CTR_TEST_CHECK(!PatchExtract_BigEntry(disc, 0, output), "a BIGFILE entry outside the archive is rejected");
}

static void PatchTest_RetailNames(const char *root)
{
	CTR_TEST_SECTION("retail names for an extended BIGFILE");
	char work[PATCH_PATH_BYTES], path[PATCH_PATH_BYTES];
	SDL_PathInfo info;
	ContentImport_Path(work, root, "retail-names");
	ContentImport_Path(path, work, "patched");
	SDL_CreateDirectory(path);
	static const char original[] = "levels\\a\\data.lev\r\nempty.bin\r\nmodels\\b.ctr\r\n";
	static const char patched[] = "file_0000.bin\r\nfile_0001.bin\r\nfile_0002.bin\r\nfile_0003.bin\r\n";
	ContentImport_Path(path, work, "original.txt");
	CtrTest_WriteFile(path, original, sizeof(original) - 1);
	ContentImport_Path(path, work, "patched.txt");
	CtrTest_WriteFile(path, patched, sizeof(patched) - 1);
	const char *written[] = {"patched/file_0000.bin", "patched/file_0002.bin", "patched/file_0003.bin"};
	for (size_t i = 0; i < SDL_arraysize(written); i++)
	{
		ContentImport_Path(path, work, written[i]);
		CtrTest_WriteFile(path, "x", 1);
	}
	CTR_TEST_CHECK(PatchExtract_NameRetailEntries(work), "unnamed entries of an extended BIGFILE are named by retail index");
	CTR_TEST_CHECK(ContentImport_Path(path, work, "patched/levels/a/data.lev") && SDL_GetPathInfo(path, &info) &&
	               ContentImport_Path(path, work, "patched/models/b.ctr") && SDL_GetPathInfo(path, &info),
	               "retail indices take their retail paths, skipping entries bigtool left unwritten");
	CTR_TEST_CHECK(ContentImport_Path(path, work, "patched/file_0003.bin") && SDL_GetPathInfo(path, &info),
	               "entries the patch appended keep bigtool's name");
}

/* Prepares one more copy of the source track as a candidate with an identity of its own. */
static bool PatchTest_PrepareCandidate(const char *prepared, const char *source, const char *name)
{
	char manifest[PATCH_PATH_BYTES], text[64];
	size_t size = 0;
	ContentImport_Path(manifest, source, "track.ini");
	char *original = SDL_LoadFile(manifest, &size);
	const int length = SDL_snprintf(text, sizeof(text), "id = local:%s\n", name);
	CtrTest_WriteFile(manifest, text, (size_t)length);
	const bool ready = NativeTrackImport_Directory(prepared, source, name) == LNG_RESULT_OK;
	if (original != NULL) { CtrTest_WriteFile(manifest, original, size); }
	SDL_free(original);
	return ready;
}

/* The identity of the track in the folder `name`. */
static void PatchTest_Identity(const char *directory, const char *name, char identity[TRACK_PATCH_IDENTITY_BYTES])
{
	char path[PATCH_PATH_BYTES];
	ContentImport_Path(path, directory, name);
	struct NativeTrackRegistry *registry = TrackPair_Read(path, name);
	const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE);
	SDL_strlcpy(identity, track != NULL ? track->identity : "", TRACK_PATCH_IDENTITY_BYTES);
	NativeTrackRegistry_Destroy(registry);
}

static void PatchTest_Review(const char *root, const char *source)
{
	CTR_TEST_SECTION("prepared patch review transaction");
	char assets[PATCH_PATH_BYTES], work[PATCH_PATH_BYTES], prepared[PATCH_PATH_BYTES], library[PATCH_PATH_BYTES];
	ContentImport_Path(assets, root, "review-assets");
	ContentImport_Path(work, assets, ".import-review");
	ContentImport_Path(prepared, work, "prepared");
	ContentImport_Path(library, assets, "tracks");
	SDL_CreateDirectory(prepared);
	CTR_TEST_CHECK(PatchTest_PrepareCandidate(prepared, source, "candidate"),
	               "a validated candidate can be prepared outside the live library");
	memset(&s_contentImportJob, 0, sizeof(s_contentImportJob));
	s_contentImportJob.reviewReady = 1;
	s_contentImportJob.resultCount = 1;
	SDL_strlcpy(s_contentImportJob.assets, assets, sizeof(s_contentImportJob.assets));
	SDL_strlcpy(s_contentImportJob.work, work, sizeof(s_contentImportJob.work));
	SDL_PathInfo info;
	CTR_TEST_CHECK(NativeContentImport_ReviewDirectory() != NULL && !SDL_GetPathInfo(library, &info),
	               "prepared candidates are visible to review but not installed");
	CTR_TEST_CHECK(NativeContentImport_ReviewDiscard() && !SDL_GetPathInfo(work, &info) && !SDL_GetPathInfo(library, &info),
	               "discard removes only the temporary import and does not create the library");
	SDL_CreateDirectory(prepared);
	CTR_TEST_CHECK(PatchTest_PrepareCandidate(prepared, source, "candidate"),
	               "a second candidate can be prepared after discard");
	CTR_TEST_CHECK(PatchTest_PrepareCandidate(prepared, source, "other"),
	               "a second candidate is available for music exchange");
	CTR_TEST_CHECK(PatchTest_PrepareCandidate(prepared, source, "discard"),
	               "a third candidate can be excluded while retaining its music");
	char sca[PATCH_PATH_BYTES];
	ContentImport_Path(sca, prepared, "candidate/track.sca");
	CtrTest_WriteFile(sca, "first", 5);
	ContentImport_Path(sca, prepared, "other/track.sca");
	CtrTest_WriteFile(sca, "second", 6);
	ContentImport_Path(sca, prepared, "discard/track.sca");
	CtrTest_WriteFile(sca, "excluded music", 14);
	s_contentImportJob.reviewReady = 1;
	s_contentImportJob.resultCount = 3;
	SDL_strlcpy(s_contentImportJob.work, work, sizeof(s_contentImportJob.work));
	CTR_TEST_CHECK(NativeContentImport_ReviewSetMusic("local:candidate", "local:discard") &&
	               NativeContentImport_ReviewSetMusic("local:other", "local:candidate"),
	               "review can select music from other candidates");
	CTR_TEST_CHECK(NativeContentImport_ReviewSetIncluded("local:discard", 0) &&
	               !NativeContentImport_ReviewIncluded("local:discard"), "a candidate can be excluded without deleting its files");
	CTR_TEST_CHECK(NativeContentImport_ReviewSetIncluded("local:candidate", 0) && NativeContentImport_ReviewSetIncluded("local:other", 0) &&
	               NativeContentImport_ReviewCommit() != LNG_RESULT_OK && NativeContentImport_ReviewDirectory() != NULL,
	               "publishing no tracks fails while retaining the review");
	CTR_TEST_CHECK(NativeContentImport_ReviewSetIncluded("local:candidate", 1) && NativeContentImport_ReviewSetIncluded("local:other", 1),
	               "excluded candidates can be reselected");
	CTR_TEST_CHECK(NativeContentImport_ReviewCommit() == LNG_RESULT_OK && SDL_GetPathInfo(library, &info) && !SDL_GetPathInfo(work, &info),
	               "confirm publishes the candidate and removes the temporary import");
	ContentImport_Path(sca, library, "candidate/track.sca");
	size_t musicSize = 0;
	char *musicBytes = SDL_LoadFile(sca, &musicSize);
	CTR_TEST_CHECK(musicBytes != NULL && musicSize == 14 && memcmp(musicBytes, "excluded music", 14) == 0,
	               "music from an excluded candidate is copied into the installed track");
	SDL_free(musicBytes);
	ContentImport_Path(sca, library, "discard");
	CTR_TEST_CHECK(!SDL_GetPathInfo(sca, &info), "the excluded candidate is not published");
	ContentImport_Path(sca, library, "other/track.sca");
	musicBytes = SDL_LoadFile(sca, &musicSize);
	CTR_TEST_CHECK(musicBytes != NULL && musicSize == 5 && memcmp(musicBytes, "first", 5) == 0,
	               "crossed selections do not overwrite their staged sources");
	SDL_free(musicBytes);
	struct NativeTrackRegistry *published = NativeTrackLibrary_Scan(library, NULL);
	int candidateLevel;
	const struct NativeTrackMetadata *candidate = NativeTrackRegistry_Find(published, "local:candidate", &candidateLevel) ?
	    NativeTrackRegistry_Get(published, candidateLevel) : NULL;
	CTR_TEST_CHECK(candidate != NULL && candidate->music != NULL && strcmp(candidate->music, "custom") == 0,
	               "the installed manifest stores only custom, not the source identity");
	NativeTrackRegistry_Destroy(published);
	CTR_TEST_CHECK(NativeContentImport_ReviewDirectory() == NULL, "a committed review cannot be committed twice");
	memset(&s_contentImportJob, 0, sizeof(s_contentImportJob));
	ContentImport_Path(assets, root, "folder-review-assets");
	SDL_CreateDirectory(assets);
	ContentImport_Path(library, assets, "tracks");
	CTR_TEST_CHECK(NativeContentImport_PrepareFolder(assets, source, NULL) == LNG_RESULT_OK && NativeContentImport_ReviewDirectory() != NULL &&
	               !SDL_GetPathInfo(library, &info), "folder imports also prepare without publishing");
	CTR_TEST_CHECK(NativeContentImport_ReviewDiscardStart(), "discarding a folder import starts background cleanup");
	int discardResult;
	while ((discardResult = NativeContentImport_Poll()) == 0) { SDL_Delay(1); }
	CTR_TEST_CHECK(discardResult == 1 && NativeContentImport_ReviewDirectory() == NULL &&
	               SDL_GetPathInfo(source, &info) && !SDL_GetPathInfo(library, &info),
	               "background cleanup removes the review and preserves the user's source");
	CTR_TEST_CHECK(NativeContentImport_PrepareFolder(assets, source, NULL) == LNG_RESULT_OK, "a discarded folder can be prepared again");
	struct NativeTrackRegistry *registry = NativeTrackLibrary_Scan(NativeContentImport_ReviewDirectory(), NULL);
	const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE);
	CTR_TEST_CHECK(NativeTrackLibrary_SetMusic(track, -1, 1), "review saves music in the candidate manifest");
	char identity[256];
	SDL_strlcpy(identity, track != NULL ? track->identity : "", sizeof(identity));
	CTR_TEST_CHECK(NativeTrackLibrary_SetDetails(track, "Edited Circuit", "Example Author") && NativeTrackLibrary_Reload(registry, track),
	               "review can edit candidate title and attribution");
	track = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE);
	CTR_TEST_CHECK(NativeTrackRegistry_Count(registry) == 1 && strcmp(track->identity, identity) == 0 && strcmp(track->title, "Edited Circuit") == 0 &&
	               track->author != NULL && strcmp(track->author, "Example Author") == 0,
	               "reloading shows both values under the same identity");
	CTR_TEST_CHECK(NativeTrackLibrary_SetDetails(track, "Renamed Circuit", "") && NativeTrackLibrary_Reload(registry, track),
	               "editing again replaces the staged metadata and may clear the author");
	track = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE);
	CTR_TEST_CHECK(strcmp(track->title, "Renamed Circuit") == 0 && track->author == NULL,
	               "replacement keeps the manifest readable without an author");
	CTR_TEST_CHECK(!NativeTrackLibrary_SetDetails(track, "Invalid\nTitle", ""), "metadata cannot inject extra manifest lines");
	CTR_TEST_CHECK(!NativeTrackLibrary_SetDetails(track, "Title", "   "), "whitespace-only attribution cannot produce an invalid manifest");
	NativeTrackRegistry_Destroy(registry);
	CTR_TEST_CHECK(NativeContentImport_ReviewCommitStart(), "confirmation starts a background installation");
	int result;
	while ((result = NativeContentImport_Poll()) == 0) { SDL_Delay(1); }
	struct NativeTrackRegistry *installed = NativeContentImport_TakeRegistry();
	CTR_TEST_CHECK(result == 1 && installed != NULL && NativeTrackRegistry_Count(installed) == 1 &&
	               SDL_GetPathInfo(library, &info), "background confirmation publishes and scans the folder import");
	NativeTrackRegistry_Destroy(installed);
	CTR_TEST_CHECK(NativeContentImport_PrepareFolder(assets, source, NULL) == LNG_RESULT_OK,
	               "another folder import can be reviewed after installation");
	CTR_TEST_CHECK(!NativeContentImport_ReviewIncluded(identity), "a track already installed starts out excluded");
	CTR_TEST_CHECK(NativeContentImport_ReviewSetIncluded(identity, 1) && NativeContentImport_ReviewIncluded(identity), "but can still be included");
	const char *reviewDirectory = NativeContentImport_ReviewDirectory();
	registry = NativeTrackLibrary_Scan(reviewDirectory, NULL);
	track = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE);
	CTR_TEST_CHECK(track != NULL && NativeTrackRegistry_Count(registry) == 1 &&
	               strncmp(track->levPath, reviewDirectory, strlen(reviewDirectory)) == 0 &&
	               strcmp(track->title, "Renamed Circuit") != 0,
	               "a later review scans the new temporary import, not the previously installed library");
	NativeTrackRegistry_Destroy(registry);
	CTR_TEST_CHECK(NativeContentImport_ReviewDiscard(), "the later review can be discarded independently");
	memset(&s_contentImportJob, 0, sizeof(s_contentImportJob));
}

/* The fixture's custom circuit stored in an arena slot, as CTR Unlimited does (skull_rock LOD 3). */
enum { PATCH_TEST_ARENA_CIRCUIT = PATCH_TRACK_COUNT + 3 * PATCH_ARENA_LODS + 2 };

/* A minimal valid LEV/VRM pair. */
static void PatchTest_WritePair(const char *directory, unsigned char levVariant, unsigned char vrmVariant)
{
	unsigned char lev[4 + NATIVE_TRACK_LEV_HEADER_MIN_BYTES + 8] = {0};
	unsigned char *payload = lev + 4;
	CtrTest_PutLE32(lev, NATIVE_TRACK_LEV_HEADER_MIN_BYTES);
	payload[0] = 4;
	payload[4] = levVariant;
	payload[NATIVE_TRACK_LEV_HEADER_MIN_BYTES] = 4;
	unsigned char vrm[36] = {0x20, 0, 0, 0, 24};
	vrm[24] = 2;
	vrm[26] = 1;
	vrm[28] = vrmVariant;
	char path[PATCH_PATH_BYTES];
	SDL_CreateDirectory(directory);
	ContentImport_Path(path, directory, "data.lev");
	CtrTest_WriteFile(path, lev, sizeof(lev));
	ContentImport_Path(path, directory, "data.vrm");
	CtrTest_WriteFile(path, vrm, sizeof(vrm));
}

static void PatchTest_Collect(const char *root)
{
	CTR_TEST_SECTION("detect only modified single-player circuit pairs");
	struct ContentImportJob job = {0};
	SDL_strlcpy(job.name, "Example", sizeof(job.name));
	for (int side = 0; side < 2; side++)
	{
		for (int i = 0; i < PATCH_PAIR_COUNT; i++)
		{
			char relative[180], directory[PATCH_PATH_BYTES], pairDirectory[96], name[64];
			TrackSlots_PairNames(i, pairDirectory, sizeof(pairDirectory), name, sizeof(name));
			SDL_snprintf(relative, sizeof(relative), "%s/levels/%s", side ? "patched" : "original", pairDirectory);
			ContentImport_Path(directory, root, relative);
			unsigned char lev = 0, vrm = 0;
			if (side && i == 0) { lev = 17; }
			if (side && i == 1) { lev = 29; vrm = 77; }
			/* island1 is only retextured. */
			if (side && i == 3) { vrm = 91; }
			if (side && i == PATCH_TEST_ARENA_CIRCUIT) { lev = 43; }
			PatchTest_WritePair(directory, lev, vrm);
		}
	}
	char cloneSource[PATCH_PATH_BYTES], cloneTarget[PATCH_PATH_BYTES];
	ContentImport_Path(cloneSource, root, "patched/levels/tracks/proto8/1P/data.lev");
	ContentImport_Path(cloneTarget, root, "patched/levels/tracks/desert2/1P/data.lev");
	CTR_TEST_CHECK(SDL_CopyFile(cloneSource, cloneTarget), "duplicate fixture copies the modified LEV");
	ContentImport_Path(cloneSource, root, "patched/levels/tracks/proto8/1P/data.vrm");
	ContentImport_Path(cloneTarget, root, "patched/levels/tracks/desert2/1P/data.vrm");
	CTR_TEST_CHECK(SDL_CopyFile(cloneSource, cloneTarget), "duplicate fixture copies the matching VRM");
	int accepted[] = {0};
	CTR_TEST_CHECK(TrackSlots_DuplicatePair("", 2, accepted, 1) < 0, "unreadable comparisons are reported as errors");
	char patchedRoot[PATCH_PATH_BYTES];
	ContentImport_Path(patchedRoot, root, "patched/levels");
	CTR_TEST_CHECK(TrackSlots_DuplicatePair(patchedRoot, 2, accepted, 1) == 1, "matching LEV and VRM are detected as duplicates");
	ContentImport_Path(cloneTarget, root, "patched/levels/tracks/desert2/1P/data.vrm");
	unsigned char differentVrm[] = {1, 2, 3};
	CtrTest_WriteFile(cloneTarget, differentVrm, sizeof(differentVrm));
	CTR_TEST_CHECK(TrackSlots_DuplicatePair(patchedRoot, 2, accepted, 1) == 0, "matching geometry with different textures remains distinct");
	CTR_TEST_CHECK(SDL_CopyFile(cloneSource, cloneTarget), "duplicate fixture restores the matching VRM");
	int count = 0;
	unsigned char credits[] = "created by Example Author";
	struct PatchMusic music = {.menu = {credits, sizeof(credits)}};
	struct TrackOrigins origins = {0};
	enum ExpandedLngString error = TrackAttempt_NamedLevels(job.name, &job.cancel, root, &count, &music, &origins);
	if (error != LNG_RESULT_OK) { printf("Discovery error: %d\n", error); }
	CTR_TEST_CHECK(error == LNG_RESULT_OK && count == 3, "identical LEV/VRM pairs are imported once while distinct pairs remain separate");
	char candidate[PATCH_PATH_BYTES];
	SDL_PathInfo candidateInfo;
	ContentImport_Path(candidate, root, "prepared/Example-island1");
	CTR_TEST_CHECK(!SDL_GetPathInfo(candidate, &candidateInfo), "a circuit with only a changed VRM is a retexture, not a track");
	ContentImport_Path(candidate, root, "prepared/Example-skull_rock-lod3");
	CTR_TEST_CHECK(SDL_GetPathInfo(candidate, &candidateInfo), "a changed LEV in an arena LOD slot is a track candidate");
	char prepared[PATCH_PATH_BYTES];
	ContentImport_Path(prepared, root, "prepared");
	char reviewSource[PATCH_PATH_BYTES];
	ContentImport_Path(reviewSource, prepared, "Example-proto8");
	PatchTest_Review(root, reviewSource);
	char manifest[PATCH_PATH_BYTES];
	CTR_TEST_CHECK(origins.count == 3 && origins.items[0].vrm[0] == TrackSlots_VrmOfPair(0),
	               "each prepared circuit remembers the VRM file it was found in");
	CTR_TEST_CHECK(TrackComplete_Titles(&origins, prepared, &music, NULL, &job.cancel) == LNG_RESULT_OK,
	               "titles are completed for the prepared circuits");
	ContentImport_Path(manifest, prepared, "Example-proto8");
	struct NativeTrackRegistry *uncredited = TrackPair_Read(manifest, "Example-proto8");
	const struct NativeTrackMetadata *proto8 = NativeTrackRegistry_Get(uncredited, NATIVE_TRACK_CUSTOM_ID_BASE);
	CTR_TEST_CHECK(proto8 != NULL && proto8->author == NULL, "global credits are not attributed to multiple imported circuits");
	NativeTrackRegistry_Destroy(uncredited);
	struct NativeTrackScanResult scan;
	struct NativeTrackRegistry *registry = NativeTrackLibrary_Scan(prepared, &scan);
	CTR_TEST_CHECK(registry != NULL && scan.installed == 3 && scan.rejected == 0,
	               "detected pairs pass through the existing validated local importer");
	NativeTrackRegistry_Destroy(registry);
	char library[PATCH_PATH_BYTES], source[PATCH_PATH_BYTES];
	ContentImport_Path(library, root, "installed");
	ContentImport_Path(source, prepared, "Example-proto9");
	CTR_TEST_CHECK(NativeTrackImport_Directory(library, source, "Example-proto9") == LNG_RESULT_OK,
	               "the publication conflict fixture is installed");
	CTR_TEST_CHECK(TrackInstall_Prepared(&job.tracks, &job.cancel, prepared, library) != LNG_RESULT_OK,
	               "an import cannot overwrite an installed circuit");
	registry = NativeTrackLibrary_Scan(library, &scan);
	char proto9[TRACK_PATCH_IDENTITY_BYTES];
	PatchTest_Identity(prepared, "Example-proto9", proto9);
	CTR_TEST_CHECK(registry != NULL && scan.installed == 1 && strncmp(proto9, "track:", strlen("track:")) == 0 &&
	               NativeTrackRegistry_Find(registry, proto9, NULL),
	               "a multi-circuit conflict preserves existing content and rolls back newly published tracks");
	NativeTrackRegistry_Destroy(registry);
	SDL_SetAtomicInt(&job.cancel, 1);
	CTR_TEST_CHECK(TrackAttempt_NamedLevels(job.name, &job.cancel, root, &count, NULL, NULL) == LNG_EXPANDED_PATCH_CANCELLED, "cancellation stops circuit discovery");
	SDL_SetAtomicInt(&job.cancel, 0);
	NativeExternalFile_RemoveTree(prepared);
	char originalLevels[PATCH_PATH_BYTES];
	ContentImport_Path(originalLevels, root, "original/levels");
	for (int i = 0; i < PATCH_PAIR_COUNT; i++)
	{
		for (int role = 0; role < 2; role++)
		{
			char original[PATCH_PATH_BYTES], patched[PATCH_PATH_BYTES];
			TrackSlots_PairFile(original, originalLevels, i, role ? "data.vrm" : "data.lev");
			TrackSlots_PairFile(patched, patchedRoot, i, role ? "data.vrm" : "data.lev");
			SDL_CopyFile(original, patched);
		}
	}
	CTR_TEST_CHECK(TrackAttempt_NamedLevels(job.name, &job.cancel, root, &count, NULL, NULL) == LNG_RESULT_OK && count == 0,
	               "unchanged circuits produce no candidates without preventing other detectors from running");
	char missing[PATCH_PATH_BYTES];
	ContentImport_Path(missing, root, "patched/levels/tracks/proto8/1P/data.vrm");
	SDL_RemovePath(missing);
	CTR_TEST_CHECK(TrackAttempt_NamedLevels(job.name, &job.cancel, root, &count, NULL, NULL) != LNG_RESULT_OK, "an incomplete extracted pair is an error, not a guessed match");
}

enum { PATCH_TEST_LEV_BYTES = 4 + NATIVE_TRACK_LEV_HEADER_MIN_BYTES + 8, PATCH_TEST_VRM_BYTES = 36, PATCH_TEST_BIG_ENTRIES = 16 };

static void PatchTest_LevBytes(unsigned char lev[PATCH_TEST_LEV_BYTES], unsigned char variant, bool model)
{
	memset(lev, 0, PATCH_TEST_LEV_BYTES);
	CtrTest_PutLE32(lev, NATIVE_TRACK_LEV_HEADER_MIN_BYTES);
	if (model)
	{
		/* Same relocation table as a LEV, with a racer's name and 0xffff marker. */
		memcpy(lev + 4, "hero", 4);
		lev[20] = lev[21] = 0xff;
		return;
	}
	lev[4] = 4;
	lev[8] = variant;
	lev[4 + NATIVE_TRACK_LEV_HEADER_MIN_BYTES] = 4;
}

/* A LEV whose two quadblocks each point at one texture layout; a tagged pointer is off by two. */
static void PatchTest_TexturedLevBytes(unsigned char lev[PATCH_TEST_LEV_BYTES], unsigned char variant, bool tagged)
{
	enum { MESH = 0x20, ARRAY = 0x40, BLOCKS = 2 };
	unsigned char *payload = lev + 4;
	memset(lev, 0, PATCH_TEST_LEV_BYTES);
	CtrTest_PutLE32(lev, NATIVE_TRACK_LEV_HEADER_MIN_BYTES);
	CtrTest_PutLE32(payload, MESH);
	CtrTest_PutLE32(payload + MESH, BLOCKS);
	CtrTest_PutLE32(payload + MESH + 12, ARRAY);
	for (int i = 0; i < BLOCKS; i++)
	{
		CtrTest_PutLE32(payload + ARRAY + i * LEV_QUADBLOCK_BYTES + LEV_QUADBLOCK_TEXTURES, 0x100 + (tagged ? 2 : 0));
	}
	payload[0x120] = variant;
}

static void PatchTest_VrmBytes(unsigned char vrm[PATCH_TEST_VRM_BYTES], unsigned char variant)
{
	memset(vrm, 0, PATCH_TEST_VRM_BYTES);
	vrm[0] = 0x20;
	vrm[4] = 24;
	vrm[24] = 2;
	vrm[26] = 1;
	vrm[28] = variant;
}

/* A BIGFILE of entry sizes and contents; each entry starts on its own sector. */
static void PatchTest_WriteBig(const char *path, const unsigned char *const *entries, const size_t *sizes, unsigned int count)
{
	unsigned char *big = SDL_calloc(1, PATCH_DISC_DATA_BYTES * (1 + (size_t)count));
	CtrTest_PutLE32(big + 4, count);
	for (unsigned int i = 0; i < count; i++)
	{
		CtrTest_PutLE32(big + 8 + i * 8, 1 + i);
		CtrTest_PutLE32(big + 12 + i * 8, (uint32_t)sizes[i]);
		memcpy(big + (1 + (size_t)i) * PATCH_DISC_DATA_BYTES, entries[i], sizes[i]);
	}
	CtrTest_WriteFile(path, big, PATCH_DISC_DATA_BYTES * (1 + (size_t)count));
	SDL_free(big);
}

enum { PATCH_TEST_ROUTE_CODE = 0x100, PATCH_TEST_ROUTE_ORDER = 0x40, PATCH_TEST_ROUTE_LENGTHS = 0x60,
       PATCH_TEST_ROUTE_NAMES = 0x80, PATCH_TEST_ROUTE_STRING = 0xf0, PATCH_TEST_ROUTE_BYTES = 0x200 };

/* An ADVC.BIN with the title lookup and the routine that builds the route. */
static void PatchTest_RouteBytes(unsigned char advc[PATCH_TEST_ROUTE_BYTES])
{
	memset(advc, 0, PATCH_TEST_ROUTE_BYTES);
	static const uint32_t lookup[] = {0x3c04807f, 0, 0, 0x3c02807f, 0x24421000 + PATCH_TEST_ROUTE_ORDER, 0x01021021, 0x90420000,
	                                  0x24841000 + PATCH_TEST_ROUTE_NAMES, 0x00021080};
	for (size_t i = 0; i < SDL_arraysize(lookup); i++) { CtrTest_PutLE32(advc + i * 4, lookup[i]); }
	for (int i = 0; i < ADVC_SELECTIONS; i++)
	{
		advc[PATCH_TEST_ROUTE_ORDER + i] = (unsigned char)i;
		CtrTest_PutLE32(advc + PATCH_TEST_ROUTE_NAMES + i * 4, s_patchAdvcBase + PATCH_TEST_ROUTE_STRING);
	}
	advc[PATCH_TEST_ROUTE_STRING] = 'A';
	for (size_t i = 0; i < SDL_arraysize(s_advcRouteCode); i++) { CtrTest_PutLE32(advc + PATCH_TEST_ROUTE_CODE + i * 4, s_advcRouteCode[i]); }
	CtrTest_PutLE32(advc + PATCH_TEST_ROUTE_CODE + ADVC_ROUTE_LENGTHS_UPPER * 4, 0x3c0d807f);
	CtrTest_PutLE32(advc + PATCH_TEST_ROUTE_CODE + ADVC_ROUTE_LENGTHS_LOWER * 4, 0x25ad1000 + PATCH_TEST_ROUTE_LENGTHS);
	CtrTest_PutLE32(advc + PATCH_TEST_ROUTE_CODE + ADVC_ROUTE_ORDER_UPPER * 4, 0x3c0b807f);
	CtrTest_PutLE32(advc + PATCH_TEST_ROUTE_CODE + ADVC_ROUTE_ORDER_LOWER * 4, 0x256b1000 + PATCH_TEST_ROUTE_ORDER);
	static const unsigned char lengths[ADVC_ROUTE_HUBS] = {5, 5, 5, 5, 1};
	memcpy(advc + PATCH_TEST_ROUTE_LENGTHS, lengths, sizeof(lengths));
}

/* Loads the racer of a boss the way the menus with and without skins do. */
static void PatchTest_AdventureBosses(void)
{
	CTR_TEST_SECTION("who races as an adventure's bosses");
	enum { CODE = 0x40, RACERS = 0x100, SKINS = 0x110, BYTES = 0x200 };
	static const unsigned char racers[ADVC_ROUTE_HUBS] = {8, 5, 9, 11, 15}, worn[ADVC_ROUTE_HUBS] = {1, 0, 0, 0, 0};
	static const uint32_t skinless[] = {0x3c03807f, 0x24631000 + RACERS, 0x00431021, 0x9046ffeb, 0xa60664e6};
	static const uint32_t skinned[] = {0x2652ffeb, 0x3c02807f, 0x24421000 + RACERS, 0x02421021, 0x90440000,
	                                   0x3c02807f, 0x24421000 + SKINS, 0x02429021, 0x92450000, 0xa60464e6};
	unsigned char advc[BYTES] = {0};
	struct PatchMusic music = {.loaderTitles = {advc, sizeof(advc)}};
	const unsigned char *tables[ADVC_BOSS_TABLES];
	static struct ContentImportJob job = {.name = "No_Campaign"};
	struct XdeltaRun run = {.job = &job, .music = &music};
	CTR_TEST_CHECK(XdeltaAdventure_Campaign(&run) == LNG_RESULT_OK && !job.adventureFound && job.adventure.name[0] == '\0' &&
	               job.adventure.bosses[0].character == 0, "a missing campaign skips its name and boss tables");
	memcpy(advc + RACERS, racers, sizeof(racers));
	memcpy(advc + SKINS, worn, sizeof(worn));
	struct NativeCharacterImport *batch = NativeCharacterImport_Create(TestRetailSource);
	if (batch == NULL) { CtrTest_Bail("cannot allocate the boss fixture"); }
	batch->count = 3;
	for (int i = 0; i < 3; i++)
	{
		struct CharacterImportItem *item = &batch->items[i];
		item->appended = i != 0;
		item->entry = i;
		item->candidate.sourceID = item->appended ? NATIVE_CHARACTER_IMPORT_NO_SOURCE : racers[2];
		SDL_snprintf(item->candidate.metadata.identity, sizeof(item->candidate.metadata.identity), "test:%d", i);
	}
	struct NativeImportAdventure adventure;
	XdeltaAdventure_FindBosses(&music, batch, &adventure);
	CTR_TEST_CHECK(adventure.bosses[0].character == -1 && adventure.bosses[0].identity[0] == '\0', "bosses no routine picks are unknown");
	for (size_t i = 0; i < SDL_arraysize(skinless); i++) { CtrTest_PutLE32(advc + CODE + i * 4, skinless[i]); }
	XdeltaAdventure_FindBosses(&music, batch, &adventure);
	CTR_TEST_CHECK(adventure.bosses[0].character == racers[0] && adventure.bosses[0].identity[0] == '\0', "a boss is a retail racer");
	CTR_TEST_CHECK(adventure.bosses[2].character == racers[2] && strcmp(adventure.bosses[2].identity, "test:0") == 0, "or the character that replaces one");
	for (size_t i = 0; i < SDL_arraysize(skinned); i++) { CtrTest_PutLE32(advc + CODE + i * 4, skinned[i]); }
	CTR_TEST_CHECK(PatchAdvc_BossTables(&music.loaderTitles, tables) == 2 && memcmp(tables[0], racers, sizeof(racers)) == 0 &&
	               memcmp(tables[1], worn, sizeof(worn)) == 0, "a menu with skins has a table for them");
	const struct AdvcSkins skins = {.racer = {8, 8}, .skin = {0, 3}, .count = 2};
	CTR_TEST_CHECK(XdeltaAdventure_SkinCharacter(batch, &skins, 8, 1) == NativeCharacterImport_Get(batch, 2) &&
	               XdeltaAdventure_SkinCharacter(batch, &skins, 8, 2) == NULL, "which counts the skins a racer has");
	advc[RACERS] = ADVC_SKIN_RACERS;
	CTR_TEST_CHECK(PatchAdvc_BossTables(&music.loaderTitles, tables) == 0, "a table of anything but racers is refused");
	NativeCharacterImport_Destroy(batch);
}

static void PatchTest_AdventureRoute(void)
{
	CTR_TEST_SECTION("the order an adventure plays its selections");
	unsigned char advc[PATCH_TEST_ROUTE_BYTES];
	PatchTest_RouteBytes(advc);
	struct PatchMusicBytes bytes = {advc, sizeof(advc)};
	static const int expected[NATIVE_IMPORT_ADVENTURE_STOPS] = {0, 1, 2, 3, 21, 4, 5, 6, 7, 22, 8, 9, 10, 11, 23, 12, 13, 14, 15, 24, 25};
	int route[NATIVE_IMPORT_ADVENTURE_STOPS];
	CTR_TEST_CHECK(PatchAdvc_Route(&bytes, route) && memcmp(route, expected, sizeof(expected)) == 0, "each hub's races come before its boss");
	advc[PATCH_TEST_ROUTE_LENGTHS + 1] = 4;
	CTR_TEST_CHECK(!PatchAdvc_Route(&bytes, route), "hubs unlike the retail ones are not an adventure the game can play");
	PatchTest_RouteBytes(advc);
	advc[PATCH_TEST_ROUTE_CODE + ADVC_ROUTE_ORDER_LOWER * 4] ^= 4;
	CTR_TEST_CHECK(!PatchAdvc_Route(&bytes, route), "a route for another table is not the menu's");
	PatchTest_RouteBytes(advc);
	advc[PATCH_TEST_ROUTE_CODE + 20 * 4] ^= 1;
	CTR_TEST_CHECK(!PatchAdvc_Route(&bytes, route), "nor is one built by another routine");
}

/* A loader that gives each selection the files of the circuit slot `slots` names. */
static void PatchTest_LoaderBytes(unsigned char *exe, const unsigned char slots[ADVC_SELECTIONS])
{
	const size_t init = 0x23e40, arrays = 0x24000;
	memcpy(exe, "PS-X EXE", 8);
	CtrTest_PutLE32(exe + 24, UINT32_C(0x80010000));
	CtrTest_PutLE32(exe + 28, PATCH_MUSIC_SONG_TABLE + 32 - PATCH_MUSIC_EXE_HEADER);
	CtrTest_PutLE32(exe + init, UINT32_C(0x24a53800));
	CtrTest_PutLE32(exe + init + 16, UINT32_C(0x3c058003));
	CtrTest_PutLE32(exe + init + 20, UINT32_C(0x2406001c));
	CtrTest_PutLE32(exe + init + 24, UINT32_C(0x24a53820));
	CtrTest_PutLE32(exe + init + 28, UINT32_C(0x0c01df2e));
	CtrTest_PutLE32(exe + init + 32, UINT32_C(0x27a40018));
	CtrTest_PutLE32(exe + PATCH_MUSIC_LOADER_START + 8, UINT32_C(0x9046001c));
	CtrTest_PutLE32(exe + PATCH_MUSIC_LOADER_START + 16, UINT32_C(0x0c00cb4c));
	for (int i = 0; i < ADVC_SELECTIONS; i++)
	{
		exe[arrays + i] = (unsigned char)(slots[i] * PATCH_FILES_PER_GROUP);
		exe[arrays + 32 + i] = (unsigned char)(slots[i] * PATCH_FILES_PER_GROUP + 1);
	}
}

/* Two selections load custom tracks that share a VRM; a boss repeats the second; the rest stay retail. */
static void PatchTest_Adventure(const char *root)
{
	PatchTest_AdventureRoute();
	PatchTest_AdventureBosses();
	CTR_TEST_SECTION("the tracks an adventure plays");
	enum { ENTRIES = PATCH_TRACK_COUNT * PATCH_FILES_PER_GROUP, RETAIL_SLOT = 3 };
	char work[PATCH_PATH_BYTES], prepared[PATCH_PATH_BYTES], path[PATCH_PATH_BYTES];
	ContentImport_Path(work, root, "adventure-work");
	ContentImport_Path(prepared, work, "prepared");
	SDL_CreateDirectory(prepared);
	unsigned char vrm[PATCH_TEST_VRM_BYTES], retailLev[PATCH_TEST_LEV_BYTES], customLev[2][PATCH_TEST_LEV_BYTES];
	PatchTest_VrmBytes(vrm, 11);
	PatchTest_LevBytes(retailLev, 20, false);
	const unsigned char *entries[ENTRIES];
	size_t sizes[ENTRIES];
	for (int i = 0; i < ENTRIES; i++)
	{
		entries[i] = i % 2 == 0 ? vrm : retailLev;
		sizes[i] = i % 2 == 0 ? sizeof(vrm) : sizeof(retailLev);
	}
	ContentImport_Path(path, work, "original.big");
	PatchTest_WriteBig(path, entries, sizes, ENTRIES);
	static const char *const names[] = {"first", "second"};
	for (int i = 0; i < 2; i++)
	{
		char track[PATCH_PATH_BYTES];
		PatchTest_LevBytes(customLev[i], (unsigned char)(21 + i), false);
		entries[i * PATCH_FILES_PER_GROUP + 1] = customLev[i];
		ContentImport_Path(track, prepared, names[i]);
		SDL_CreateDirectory(track);
		ContentImport_Path(path, track, "track.lev");
		CtrTest_WriteFile(path, customLev[i], sizeof(customLev[i]));
		ContentImport_Path(path, track, "track.vrm");
		CtrTest_WriteFile(path, vrm, sizeof(vrm));
	}
	ContentImport_Path(path, work, "patched.big");
	PatchTest_WriteBig(path, entries, sizes, ENTRIES);

	unsigned char slots[ADVC_SELECTIONS], advc[PATCH_TEST_ROUTE_BYTES];
	for (int i = 0; i < ADVC_SELECTIONS; i++) { slots[i] = (unsigned char)(i < PATCH_TRACK_COUNT ? i : RETAIL_SLOT); }
	slots[ADVC_FIRST_BOSS_LEVEL] = 1;
	unsigned char *exe = calloc(1, PATCH_MUSIC_SONG_TABLE + 32);
	if (exe == NULL) { CtrTest_Bail("cannot allocate the loader fixture"); }
	PatchTest_LoaderBytes(exe, slots);
	PatchTest_RouteBytes(advc);
	struct PatchMusic music = {.exe = {exe, PATCH_MUSIC_SONG_TABLE + 32}, .loaderTitles = {advc, sizeof(advc)}};
	SDL_AtomicInt cancel = {0};
	struct NativeImportAdventure adventure = {0};
	const struct NativeImportAdventureTrack *stops = adventure.stops;
	CTR_TEST_CHECK(XdeltaAdventure_Find(&music, work, &cancel, &adventure), "an adventure whose tracks are all known is found");
	CTR_TEST_CHECK(stops[0].retailLevel < 0 && strcmp(stops[0].identity, "local:first") == 0 && strcmp(stops[1].identity, "local:second") == 0,
	               "tracks that share a VRM are told apart");
	CTR_TEST_CHECK(stops[4].retailLevel < 0 && strcmp(stops[4].identity, "local:second") == 0, "a boss can repeat a track");
	CTR_TEST_CHECK(stops[2].retailLevel == 2 && stops[NATIVE_IMPORT_ADVENTURE_STOPS - 1].retailLevel == RETAIL_SLOT, "an untouched circuit stays the retail one");
	ContentImport_Path(path, prepared, "second");
	NativeExternalFile_RemoveTree(path);
	CTR_TEST_CHECK(!XdeltaAdventure_Find(&music, work, &cancel, &adventure), "a track that was not imported leaves no adventure to offer");
	free(exe);
}

/* The same track from two patches, and two versions of one patch's track. */
static void PatchTest_InstalledCopies(const char *root)
{
	CTR_TEST_SECTION("tracks the library already has");
	static struct ContentImportJob job;
	char work[PATCH_PATH_BYTES], prepared[PATCH_PATH_BYTES], library[PATCH_PATH_BYTES], path[PATCH_PATH_BYTES];
	ContentImport_Path(job.assets, root, "copies-assets");
	ContentImport_Path(library, job.assets, "tracks");
	ContentImport_Path(job.work, root, "copies-work");
	ContentImport_Path(prepared, job.work, "prepared");
	static const char *const sources[] = {"same", "updated"};
	for (int i = 0; i < 2; i++)
	{
		ContentImport_Path(work, root, sources[i]);
		PatchTest_WritePair(work, 50, (unsigned char)(60 + i));
	}
	ContentImport_Path(path, root, "same");
	CTR_TEST_CHECK(NativeTrackImport_Directory(library, path, "Old-space") == LNG_RESULT_OK, "a track is installed");
	CTR_TEST_CHECK(NativeTrackImport_Directory(prepared, path, "New-space") == LNG_RESULT_OK, "another patch has the same track");
	ContentImport_Path(path, root, "updated");
	CTR_TEST_CHECK(NativeTrackImport_Directory(prepared, path, "Old-space") == LNG_RESULT_OK, "and one named like the installed track");
	char same[TRACK_PATCH_IDENTITY_BYTES], updated[TRACK_PATCH_IDENTITY_BYTES];
	PatchTest_Identity(prepared, "New-space", same);
	PatchTest_Identity(prepared, "Old-space", updated);
	CTR_TEST_CHECK(same[0] != '\0' && strcmp(same, updated) != 0, "different files give different identities");
	s_minimapsPrepared = 0;
	ContentImport_PrepareReview(&job);
	CTR_TEST_CHECK(job.registry == NULL && s_minimapsPrepared == 0, "a review without track candidates skips the prepared directory");
	job.resultCount = 2;
	ContentImport_PrepareReview(&job);
	CTR_TEST_CHECK(s_minimapsPrepared == 2 && NativeTrackRegistry_Count(job.registry) == 2, "the job leaves the tracks scanned, with their minimaps");
	NativeTrackRegistry_Destroy(job.registry);
	CTR_TEST_CHECK(!TrackReview_Included(&job.tracks, same), "the installed track starts out excluded under any name");
	CTR_TEST_CHECK(TrackReview_Included(&job.tracks, updated),
	               "a new version is not taken for the one installed under its name");
	CTR_TEST_CHECK(TrackInstall_Prepared(&job.tracks, &job.cancel, prepared, library) == LNG_RESULT_OK, "the new version installs beside the old one");
	struct NativeTrackScanResult scan;
	struct NativeTrackRegistry *registry = NativeTrackLibrary_Scan(library, &scan);
	CTR_TEST_CHECK(scan.installed == 2 && scan.rejected == 0 && NativeTrackRegistry_Find(registry, same, NULL) &&
	               NativeTrackRegistry_Find(registry, updated, NULL), "and both keep their identity");
	NativeTrackRegistry_Destroy(registry);
}

static void PatchTest_Appended(const char *root)
{
	CTR_TEST_SECTION("tracks appended to the BIGFILE");
	char work[PATCH_PATH_BYTES], path[PATCH_PATH_BYTES], prepared[PATCH_PATH_BYTES];
	ContentImport_Path(work, root, "appended-work");
	SDL_CreateDirectory(work);
	unsigned char retail[PATCH_TEST_VRM_BYTES] = {0}, vrm[2][PATCH_TEST_VRM_BYTES], lev[2][PATCH_TEST_LEV_BYTES], model[PATCH_TEST_LEV_BYTES];
	unsigned char garbage[40] = {0xde, 0xad, 0xbe, 0xef};
	PatchTest_VrmBytes(vrm[0], 11);
	PatchTest_VrmBytes(vrm[1], 12);
	PatchTest_LevBytes(lev[0], 21, false);
	PatchTest_LevBytes(lev[1], 22, false);
	PatchTest_LevBytes(model, 0, true);
	unsigned char tagged[PATCH_TEST_LEV_BYTES], textured[PATCH_TEST_LEV_BYTES];
	PatchTest_TexturedLevBytes(tagged, 31, true);
	PatchTest_TexturedLevBytes(textured, 32, false);
	/* Two retail entries, then: VRM LEV | LEV VRM | model VRM | other LEV other. */
	const unsigned char *original[] = {retail, retail};
	const size_t originalSizes[] = {sizeof(retail), sizeof(retail)};
	const unsigned char *patched[] = {retail, retail, vrm[0], lev[0], lev[1], vrm[1], model, vrm[0], garbage, lev[0], garbage,
	                                  tagged, vrm[0], garbage, textured, vrm[1]};
	const size_t patchedSizes[] = {sizeof(retail), sizeof(retail), sizeof(vrm[0]), sizeof(lev[0]), sizeof(lev[1]), sizeof(vrm[1]),
	                               sizeof(model), sizeof(vrm[0]), sizeof(garbage), sizeof(lev[0]), sizeof(garbage),
	                               sizeof(tagged), sizeof(vrm[0]), sizeof(garbage), sizeof(textured), sizeof(vrm[1])};
	ContentImport_Path(path, work, "original.big");
	PatchTest_WriteBig(path, original, originalSizes, SDL_arraysize(original));
	CTR_TEST_CHECK(!XdeltaJob_AddsEntries(work), "a BIGFILE with the retail entry count has no custom loader to report");
	ContentImport_Path(path, work, "patched.big");
	PatchTest_WriteBig(path, patched, patchedSizes, SDL_arraysize(patched));
	CTR_TEST_CHECK(XdeltaJob_AddsEntries(work), "extra BIGFILE entries mark a custom loader");
	CTR_TEST_CHECK(PatchExtract_BigCount(path) == SDL_arraysize(patched), "the entry count comes from the BIGFILE header");
	struct ContentImportJob job = {0};
	job.adventureFound = true;
	CTR_TEST_CHECK(XdeltaJob_CheckCandidates(&job, work, 0) == LNG_EXPANDED_CONTENT_UNSUPPORTED_CUSTOM_CODE,
	               "direct installation still needs tracks or characters");
	job.review = true;
	CTR_TEST_CHECK(XdeltaJob_CheckCandidates(&job, work, 0) == LNG_RESULT_OK && job.emptyReviewError == LNG_EXPANDED_CONTENT_UNSUPPORTED_CUSTOM_CODE,
	               "review admits an adventure alone and keeps the diagnostic in case it matches retail");
	job.adventureFound = false;
	CTR_TEST_CHECK(XdeltaJob_CheckCandidates(&job, work, 0) == LNG_EXPANDED_CONTENT_UNSUPPORTED_CUSTOM_CODE,
	               "a patch without any candidates still reports its custom loader");
	struct TrackOrigins origins = {0};
	int count = 0;
	CTR_TEST_CHECK(TrackAttempt_AppendedEntries("Example", &job.cancel, work, &count, &origins) == LNG_RESULT_OK,
	               "appended entries are scanned without error");
	CTR_TEST_CHECK(count == 3 && origins.count == 3,
	               "only a LEV with an adjacent VRM is a track; a racer model, an orphan LEV and other data are not");
	ContentImport_Path(prepared, work, "prepared/Example-entry14/track.lev");
	SDL_PathInfo info;
	CTR_TEST_CHECK(SDL_GetPathInfo(prepared, &info), "a LEV with aligned texture pointers is imported");
	ContentImport_Path(prepared, work, "prepared/Example-entry11/track.lev");
	CTR_TEST_CHECK(!SDL_GetPathInfo(prepared, &info),
	               "a LEV whose texture pointers are tagged for a patch's own renderer is not imported, as the game would draw garbage");
	ContentImport_Path(prepared, work, "prepared/Example-entry3/track.lev");
	size_t size = 0;
	unsigned char *bytes = SDL_LoadFile(prepared, &size);
	CTR_TEST_CHECK(bytes != NULL && size == PATCH_TEST_LEV_BYTES && bytes[8] == 21,
	               "a LEV takes the VRM before it, as in Swap Team Racing");
	SDL_free(bytes);
	ContentImport_Path(prepared, work, "prepared/Example-entry4/track.vrm");
	bytes = SDL_LoadFile(prepared, &size);
	CTR_TEST_CHECK(bytes != NULL && size == PATCH_TEST_VRM_BYTES && bytes[28] == 12,
	               "a LEV whose preceding VRM is taken uses the one after it, as in Bearmin Panic");
	SDL_free(bytes);
	count = 0;
	SDL_SetAtomicInt(&job.cancel, 1);
	CTR_TEST_CHECK(TrackAttempt_AppendedEntries("Example", &job.cancel, work, &count, NULL) == LNG_EXPANDED_PATCH_CANCELLED,
	               "cancellation stops the scan of appended entries");
}

static void PatchTest_MixedCharacters(const char *root)
{
	CTR_TEST_SECTION("mixed track and character publication");
	char work[PATCH_PATH_BYTES], assets[PATCH_PATH_BYTES], prepared[PATCH_PATH_BYTES], library[PATCH_PATH_BYTES];
	char source[PATCH_PATH_BYTES];
	ContentImport_Path(work, root, "character-work");
	ContentImport_Path(assets, root, "character-assets");
	ContentImport_Path(prepared, work, "prepared");
	ContentImport_Path(library, assets, "tracks");
	SDL_CreateDirectory(prepared);
	SDL_CreateDirectory(assets);
	CharacterImportFixture_WriteRetail(work);
	CharacterImportFixture_WriteChanged(work);
	SDL_AtomicInt cancel = {0};
	struct NativeCharacterImport *batch = NativeCharacterImport_Create(TestRetailSource);
	if (NativeCharacterImport_DiscoverRetailSlots(batch, work, "Example", &cancel) != LNG_RESULT_OK || NativeCharacterImport_Count(batch) != 2)
	{
		CtrTest_Bail("character fixtures were not discovered");
	}
	const struct NativeCharacterImportCandidate *first = NativeCharacterImport_Get(batch, 0);
	ContentImport_Path(source, root, "installed/Example-proto9");
	CTR_TEST_CHECK(NativeTrackImport_Directory(prepared, source, "Mixed") == LNG_RESULT_OK,
	               "a mixed review can contain a validated track alongside character packages");
	CTR_TEST_CHECK(NativeTrackImport_Directory(library, source, "Mixed") == LNG_RESULT_OK,
	               "the mixed transaction conflict fixture is installed independently");
	struct ContentImportJob job = {.characters = batch};
	SDL_strlcpy(job.assets, assets, sizeof(job.assets));
	CTR_TEST_CHECK(XdeltaJob_Install(&job, "missing-track-directory", library) == LNG_RESULT_OK &&
	               !job.installedTracks && NativeCharacterImport_Rollback(batch),
	               "character-only publication does not scan or depend on the prepared track directory");
	job.resultCount = 1;
	CTR_TEST_CHECK(XdeltaJob_Install(&job, prepared, library) != LNG_RESULT_OK,
	               "a track conflict rejects the mixed transaction");
	SDL_PathInfo info;
	CTR_TEST_CHECK(SDL_GetPathInfo(first->metadata.directory, &info) && info.type == SDL_PATHTYPE_DIRECTORY &&
	               !batch->items[0].published && !batch->items[1].published,
	               "track publication failure rolls characters back to an editable review, not just out of the installed library");
	char identity[TRACK_PATCH_IDENTITY_BYTES];
	PatchTest_Identity(prepared, "Mixed", identity);
	TrackReview_SetIncluded(&job.tracks, identity, 0);
	CTR_TEST_CHECK(XdeltaJob_Install(&job, prepared, library) == LNG_RESULT_OK,
	               "excluding all tracks still allows the selected characters to be imported");
	CTR_TEST_CHECK(NativeCharacterImport_Rollback(batch), "test publication is returned to staging before checking stable detection");
	char mixed[PATCH_PATH_BYTES];
	ContentImport_Path(mixed, library, "Mixed");
	NativeExternalFile_RemoveTree(mixed);
	TrackReview_SetIncluded(&job.tracks, identity, 1);
	CTR_TEST_CHECK(XdeltaJob_Install(&job, prepared, library) == LNG_RESULT_OK &&
	               SDL_GetPathInfo(mixed, &info) && batch->items[0].published && batch->items[1].published,
	               "a successful mixed transaction publishes both the selected track and character packages");
	CTR_TEST_CHECK(NativeCharacterImport_Rollback(batch), "mixed test characters can be returned to staging for the next discovery check");
	NativeCharacterImport_Destroy(batch);
}

static void PatchTest_Author(const char *root)
{
	CTR_TEST_SECTION("optional author from patch credits");
	char author[PATCH_AUTHOR_BYTES] = {0};
	const unsigned char absent[] = "unrelated text";
	CTR_TEST_CHECK(TrackPair_FindAuthor(absent, sizeof(absent), author) && author[0] == 0,
	               "missing credits leave the author unset");
	const unsigned char embedded[] = "not created by Someone";
	CTR_TEST_CHECK(TrackPair_FindAuthor(embedded, sizeof(embedded), author) && author[0] == 0,
	               "a substring inside another string is not treated as a credit");
	const unsigned char credit[] = "CREATED BY:  Example Author  ";
	CTR_TEST_CHECK(TrackPair_FindAuthor(credit, sizeof(credit), author) && strcmp(author, "Example Author") == 0,
	               "a complete credit provides the author without surrounding spaces");
	const unsigned char same[] = "created by example author";
	CTR_TEST_CHECK(TrackPair_FindAuthor(same, sizeof(same), author), "matching duplicate credits are unambiguous");
	const unsigned char different[] = "created by Someone Else";
	CTR_TEST_CHECK(!TrackPair_FindAuthor(different, sizeof(different), author), "conflicting credits are not attributed");
	char directory[PATCH_PATH_BYTES], manifest[PATCH_PATH_BYTES];
	ContentImport_Path(directory, root, "author-track");
	SDL_CreateDirectory(directory);
	char levPath[PATCH_PATH_BYTES];
	ContentImport_Path(levPath, directory, "track.lev");
	CtrTest_WriteFile(levPath, "LEV", 3);
	char vrmPath[PATCH_PATH_BYTES];
	ContentImport_Path(vrmPath, directory, "track.vrm");
	CtrTest_WriteFile(vrmPath, "VRM", 3);
	ContentImport_Path(manifest, directory, "track.ini");
	struct PatchMusic noCredit = {.menu = {(unsigned char *)absent, sizeof(absent)}};
	SDL_PathInfo info;
	CTR_TEST_CHECK(TrackPair_WriteAuthor(root, "author-track", &noCredit) == LNG_RESULT_OK && !SDL_GetPathInfo(manifest, &info),
	               "an absent credit does not create a manifest or set an author");
	struct PatchMusic music = {.menu = {(unsigned char *)credit, sizeof(credit)}};
	CTR_TEST_CHECK(TrackPair_WriteAuthor(root, "author-track", &music) == LNG_RESULT_OK, "a valid credit can be saved in track metadata");
	size_t size = 0;
	char *content = SDL_LoadFile(manifest, &size);
	CTR_TEST_CHECK(content != NULL && strstr(content, "author = Example Author\n") != NULL,
	               "the generated manifest contains the detected author");
	SDL_free(content);
	CtrTest_WriteFile(manifest, "title = Detected Title\n", strlen("title = Detected Title\n"));
	CTR_TEST_CHECK(TrackPair_WriteAuthor(root, "author-track", &music) == LNG_RESULT_OK, "a detected author can be added to a detected title");
	content = SDL_LoadFile(manifest, &size);
	CTR_TEST_CHECK(content != NULL && strstr(content, "title = Detected Title\n") != NULL &&
	               strstr(content, "author = Example Author\n") != NULL, "both detected metadata fields survive");
	SDL_free(content);
	CtrTest_WriteFile(manifest, "author = Existing\n", strlen("author = Existing\n"));
	CTR_TEST_CHECK(TrackPair_WriteAuthor(root, "author-track", &music) == LNG_RESULT_OK, "existing metadata is preserved");
	content = SDL_LoadFile(manifest, &size);
	CTR_TEST_CHECK(content != NULL && strcmp(content, "author = Existing\n") == 0,
	               "a pre-existing author is not overwritten");
	SDL_free(content);
}

static SDL_EnumerationResult SDLCALL PatchTest_NoTemporary(void *userdata, const char *directory, const char *name)
{
	(void)directory;
	if (SDL_strncmp(name, ".import-", 8) == 0) { *(int *)userdata = 0; }
	return SDL_ENUM_CONTINUE;
}

static void PatchTest_Worker(const char *root)
{
	CTR_TEST_SECTION("background failure and cleanup");
	char patch[PATCH_PATH_BYTES];
	ContentImport_Path(patch, root, "bad.xdelta");
	CtrTest_WriteFile(patch, "bad", 3);
	CTR_TEST_CHECK(NativeContentImport_Start(root, patch, TestRetailSource), "a selected local patch starts a background job");
	CTR_TEST_CHECK(!NativeContentImport_Start(root, patch, TestRetailSource), "a second job cannot overwrite an active job");
	int result;
	do { result = NativeContentImport_Poll(); if (result == 0) { SDL_Delay(1); } } while (result == 0);
	CTR_TEST_CHECK(result < 0 && NativeContentImport_Message() == LNG_EXPANDED_PATCH_MISSING_BIGTOOL,
	               "missing local tool dependencies are reported");
	int cleaned = 1;
	SDL_EnumerateDirectory(root, PatchTest_NoTemporary, &cleaned);
	CTR_TEST_CHECK(cleaned, "a failed worker removes its entire temporary directory");
	CTR_TEST_CHECK(!NativeContentImport_Start(root, "wrong.zip", TestRetailSource), "only an actual xdelta selection is accepted");
	NativeContentImport_Shutdown();
}

static void PatchTest_Process(void)
{
	CTR_TEST_SECTION("tool process arguments and cancellation");
	struct ContentImportJob job = {0};
	char executable[PATCH_PATH_BYTES];
#if defined(_WIN32)
	const char *name = "test_track_patch.exe";
#else
	const char *name = "test_track_patch";
#endif
	ContentImport_Path(executable, SDL_GetBasePath(), name);
	const char *args[] = {executable, "--child", "path with spaces & symbols", NULL};
	CTR_TEST_CHECK(PatchExtract_Process(&job.cancel, args), "external tools receive a literal argv vector, including spaces and shell metacharacters");
	const char *wait[] = {executable, "--wait-child", NULL};
	SDL_SetAtomicInt(&job.cancel, 1);
	Uint64 start = SDL_GetTicks();
	CTR_TEST_CHECK(!PatchExtract_Process(&job.cancel, wait) && SDL_GetTicks() - start < 3000,
	               "cancelling kills and reaps a running tool before temporary cleanup");
}

/* A HOOKSC.BIN image loaded at 0x80700000: a three-entry menu, then the seven arena titles. */
static void PatchTest_UnlimitedTitles(void)
{
	CTR_TEST_SECTION("CTR Unlimited arena titles");
	enum { STRINGS = 0x100, MENU = 0x10, TABLE = 0x40, ENTRY = 0x10 };
	unsigned char image[STRINGS + 10 * ENTRY] = {0};
	for (int i = 0; i < 10; i++)
	{
		SDL_snprintf((char *)image + STRINGS + i * ENTRY, ENTRY, "TITLE %d", i);
		size_t slot = i < 3 ? MENU + (size_t)i * 4 : TABLE + (size_t)(i - 3) * 4;
		CtrTest_PutLE32(image + slot, UINT32_C(0x80700000) + STRINGS + (uint32_t)i * ENTRY);
	}
	struct TrackUnlimited hooks;
	TrackUnlimited_Init(&hooks, (struct PatchMusicBytes){image, sizeof(image)});
	char title[32];
	CTR_TEST_CHECK(TrackUnlimited_Title(&hooks, 5, title, sizeof(title)) && strcmp(title, "TITLE 8") == 0,
	               "the seven-pointer table names arenas in level order, ignoring other title runs");
	CTR_TEST_CHECK(!TrackUnlimited_Title(&hooks, PATCH_ARENA_COUNT, title, sizeof(title)), "only the seven arenas have titles");
	CTR_TEST_CHECK(!TrackUnlimited_Title(&hooks, 0, title, 4), "a title longer than the buffer is refused");
	CtrTest_PutLE32(image + TABLE + PATCH_ARENA_COUNT * 4, UINT32_C(0x80700000) + STRINGS);
	TrackUnlimited_Init(&hooks, (struct PatchMusicBytes){image, sizeof(image)});
	CTR_TEST_CHECK(!TrackUnlimited_Title(&hooks, 0, title, sizeof(title)), "a longer pointer run is not the arena table");
	struct TrackUnlimited missing;
	TrackUnlimited_Init(&missing, (struct PatchMusicBytes){0});
	CTR_TEST_CHECK(!TrackUnlimited_Title(&missing, 0, title, sizeof(title)) && !TrackUnlimited_Title(NULL, 0, title, sizeof(title)),
	               "a patch without HOOKSC.BIN has no arena titles");
}

/* An ADVC.BIN menu: names through an order table, and a jump table of handlers that
   store the level each selection starts. Addresses are relative to 0x807f1000. */
static void PatchTest_AdvcMenu(void)
{
	CTR_TEST_SECTION("ADVC.BIN track menu");
	enum { SIZE = 0x600, ORDER = 0x180, NAMES = 0x200, STRINGS = 0x300, DISPATCH = 0x40, TABLE = 0x400, HANDLERS = 0x500 };
	const uint32_t base = UINT32_C(0x807f1000);
	unsigned char advc[SIZE] = {0};
	static const uint32_t lookup[] = {0x3c04807f, 0, 0, 0x3c02807f, 0x24421180, 0x01021021, 0x90420000, 0x24841200, 0x00021080};
	for (size_t i = 0; i < SDL_arraysize(lookup); i++) { CtrTest_PutLE32(advc + i * 4, lookup[i]); }
	for (int i = 0; i < ADVC_SELECTIONS; i++)
	{
		advc[ORDER + i] = (unsigned char)(ADVC_SELECTIONS - 1 - i);
		CtrTest_PutLE32(advc + NAMES + i * 4, base + STRINGS + (uint32_t)i * 16);
		SDL_snprintf((char *)advc + STRINGS + i * 16, 16, "Name %d", i);
	}
	struct PatchMusicBytes bytes = {advc, sizeof(advc)};
	char title[32];
	CTR_TEST_CHECK(PatchAdvc_Title(&bytes, 3, title, sizeof(title)) && strcmp(title, "Name 3") == 0,
	               "a selection's title is its entry in the names table");
	CTR_TEST_CHECK(!PatchAdvc_Title(&bytes, ADVC_FIRST_BOSS_LEVEL, title, sizeof(title)), "a boss race is named after its character, not a track");
	advc[ORDER] = advc[ORDER + 1];
	CTR_TEST_CHECK(!PatchAdvc_Title(&bytes, 3, title, sizeof(title)), "an order table that is not a permutation is not the menu's");
	advc[ORDER] = ADVC_SELECTIONS - 1;

	static const uint32_t dispatch[] = {0x2c43001c, 0x10600010, 0x00021880, 0x3c02807f, 0x24421400, 0x00431021, 0x8c4e0000, 0, 0x01c00008};
	for (size_t i = 0; i < SDL_arraysize(dispatch); i++) { CtrTest_PutLE32(advc + DISPATCH + i * 4, dispatch[i]); }
	static const uint32_t handlers[] = {0x240e0007, 0xa1ae99f4, 0, 0, 0x10000002, 0x240e0009, 0, 0xa1ae99f4, 0xa1a099f4, 0, 0, 0, 0x0c000000};
	for (size_t i = 0; i < SDL_arraysize(handlers); i++) { CtrTest_PutLE32(advc + HANDLERS + i * 4, handlers[i]); }
	static const uint32_t entry[] = {0x00, 0x10, 0x20, 0x30};
	for (int i = 0; i < 28; i++)
	{
		CtrTest_PutLE32(advc + TABLE + i * 4, base + HANDLERS + (i < 4 ? entry[i] : 0));
	}
	CTR_TEST_CHECK(PatchAdvc_Level(&bytes, 0) == 7, "a handler stores the level it loads");
	CTR_TEST_CHECK(PatchAdvc_Level(&bytes, 1) == 9, "a branch runs its delay slot before the target");
	CTR_TEST_CHECK(PatchAdvc_Level(&bytes, 2) == 0, "a handler that stores zero starts level zero");
	CTR_TEST_CHECK(PatchAdvc_Level(&bytes, 3) < 0, "a handler with a call cannot be followed");
	CTR_TEST_CHECK(PatchAdvc_Level(&bytes, ADVC_SELECTIONS) < 0, "a selection past the menu has no level");
	CtrTest_PutLE32(advc + DISPATCH, 0x2c430010);
	CTR_TEST_CHECK(PatchAdvc_Level(&bytes, 0) < 0, "a dispatch that does not cover the menu is not recognized");
}

/* The skin names and portraits of an ADVC.BIN character menu. */
static void PatchTest_AdvcSkins(void)
{
	CTR_TEST_SECTION("ADVC.BIN skins and portraits");
	enum { SIZE = 0xe00, PORTRAIT_CODE = 0x100, TABLE = 0x200, STRINGS = 0x500, RECORDS = 0x600, PALETTE_A = 0x700, PALETTE_B = 0x960 };
	const uint32_t base = UINT32_C(0x807f1000);
	static unsigned char advc[SIZE];
	memset(advc, 0, sizeof(advc));
	/* sll/addu/sll multiply the racer by six, then lui, sll by two, addiu and addu address the table. */
	static const uint32_t lookup[] = {0x00031040, 0x00431021, 0x00021040, 0x00441021, 0x3c03807f, 0x00021080, 0x24631200, 0x00431021, 0x8c440000};
	for (size_t i = 0; i < SDL_arraysize(lookup); i++) { CtrTest_PutLE32(advc + i * 4, lookup[i]); }
	static const char *const names[] = {"Classic Tawna", "NST Tawna"};
	static const int entries[] = {3 * ADVC_SKINS_PER_RACER, 3 * ADVC_SKINS_PER_RACER + 1};
	for (size_t i = 0; i < SDL_arraysize(names); i++)
	{
		SDL_strlcpy((char *)advc + STRINGS + i * 32, names[i], 32);
		CtrTest_PutLE32(advc + TABLE + entries[i] * 4, base + STRINGS + (uint32_t)i * 32);
	}
	static struct AdvcSkins skins;
	struct PatchMusicBytes bytes = {advc, sizeof(advc)};
	CTR_TEST_CHECK(PatchAdvc_Skins(&bytes, &skins) && skins.count == 2 && strcmp(skins.names[1], "NST Tawna") == 0 &&
	               skins.racer[0] == 3 && skins.skin[0] == 0 && skins.skin[1] == 1,
	               "skin names are the non-null entries of each racer's row, in order");
	CtrTest_PutLE32(advc + TABLE + 4, base + SIZE);
	CTR_TEST_CHECK(!PatchAdvc_Skins(&bytes, &skins), "a pointer outside the overlay is not a skin table");
	CtrTest_PutLE32(advc + TABLE + 4, 0);

	CtrTest_PutLE32(advc + PORTRAIT_CODE, 0x3c02807f);
	CtrTest_PutLE32(advc + PORTRAIT_CODE + 4, 0x24441600);
	CtrTest_PutLE32(advc + PORTRAIT_CODE + 8, 0x24870024);
	static const uint32_t records[3][3] = {{0x00010003, base + PALETTE_A + 32, base + PALETTE_A},
	                                       {0x00020203, base + PALETTE_B + 32, base + PALETTE_B},
	                                       {0x00ffff03, base + PALETTE_B + 32, base + PALETTE_B}};
	for (size_t i = 0; i < 3; i++)
	{
		CtrTest_PutLE32(advc + RECORDS + i * 12, records[i][0]);
		CtrTest_PutLE32(advc + RECORDS + i * 12 + 4, records[i][1]);
		CtrTest_PutLE32(advc + RECORDS + i * 12 + 8, records[i][2]);
	}
	advc[PALETTE_A] = 0x12;
	advc[PALETTE_A + 32] = 0x34;
	advc[PALETTE_B + 32] = 0x56;
	struct NativeCharacterImportIcon icon = {0};
	CTR_TEST_CHECK(PatchAdvc_Portrait(&bytes, 3, 1, &icon) && icon.present && icon.palette[0] == 0x12 && icon.pixels[0] == 0x34,
	               "a skin inside a record's range takes its portrait");
	memset(&icon, 0, sizeof(icon));
	CTR_TEST_CHECK(PatchAdvc_Portrait(&bytes, 3, 2, &icon) && icon.pixels[0] == 0x56, "the next record covers the next skin");
	memset(&icon, 0, sizeof(icon));
	CTR_TEST_CHECK(!PatchAdvc_Portrait(&bytes, 3, 3, &icon) && !PatchAdvc_Portrait(&bytes, 4, 0, &icon) && !icon.present,
	               "the picture past the last skin and other racers' skins have no portrait here");
	CtrTest_PutLE32(advc + RECORDS + 4, base + PALETTE_A + 31);
	CTR_TEST_CHECK(!PatchAdvc_Portrait(&bytes, 3, 0, &icon), "records whose palette does not precede the pixels are not a portrait table");
}

static void PatchTest_Origins(void)
{
	CTR_TEST_SECTION("track origins");
	struct TrackOrigins origins = {0};
	TrackOrigins_Add(&origins, "a", 8);
	TrackOrigins_Add(&origins, "b", 70);
	TrackOrigins_Add(&origins, "a", 70);
	TrackOrigins_Add(&origins, "a", 70);
	CTR_TEST_CHECK(origins.count == 2 && origins.items[0].vrmCount == 2 && origins.items[1].vrmCount == 1,
	               "a track found again gains the file once");
	CTR_TEST_CHECK(TrackSlots_PairOfVrm(TrackSlots_VrmOfPair(PATCH_TRACK_COUNT + 5)) == PATCH_TRACK_COUNT + 5 && TrackSlots_PairOfVrm(70) < 0,
	               "only retail 1P and arena files are candidate pairs");
}

static void PatchTest_Music(const char *root)
{
	CTR_TEST_SECTION("bounded patch music parsing");
	unsigned char bytes[64] = {0};
	struct PatchHowl howl = {.bytes = {bytes, sizeof(bytes)}};
	CTR_TEST_CHECK(!PatchMusic_Howl(&howl), "unrecognized HWL headers are rejected");
	memcpy(bytes, "HOWL", 4);
	CtrTest_PutLE32(bytes + 16, UINT32_MAX);
	CTR_TEST_CHECK(!PatchMusic_Howl(&howl), "oversized HWL tables are rejected without overflow");
	unsigned char code[256] = {0};
	struct PatchMusicBytes menu = {code, sizeof(code)};
	/* lui s2,0x8001; addiu v0,zero,3; sb v0,0xab4(s2). */
	CtrTest_PutLE32(code, UINT32_C(0x3c128001));
	CtrTest_PutLE32(code + 4, UINT32_C(0x24020003));
	CtrTest_PutLE32(code + 8, UINT32_C(0xa2420ab4));
	CTR_TEST_CHECK(PatchMusic_ConfigLevel(&menu, UINT32_C(0x80010ab4)) == 3,
	               "the menu's explicit configuration write supplies the runtime level");
	CtrTest_PutLE32(code + 12, UINT32_C(0x24020002));
	CtrTest_PutLE32(code + 16, UINT32_C(0xa2420ab4));
	CTR_TEST_CHECK(PatchMusic_ConfigLevel(&menu, UINT32_C(0x80010ab4)) < 0,
	               "conflicting runtime level writes are ambiguous rather than guessed");

	size_t exeSize = PATCH_MUSIC_SONG_TABLE + 32;
	unsigned char *retail = calloc(1, exeSize), *modified = calloc(1, exeSize);
	if (retail == NULL || modified == NULL) { CtrTest_Bail("cannot allocate executable fixture"); }
	memcpy(retail, "PS-X EXE", 8);
	CtrTest_PutLE32(retail + 24, UINT32_C(0x80010000));
	CtrTest_PutLE32(retail + 28, (uint32_t)exeSize - PATCH_MUSIC_EXE_HEADER);
	memcpy(modified, retail, exeSize);
	struct PatchMusicBytes originalExe = {retail, exeSize}, modifiedExe = {modified, exeSize};
	CTR_TEST_CHECK(PatchMusic_Level(&originalExe, &modifiedExe, &menu, 3) == 3,
	               "an unchanged retail loader uses the physical circuit level");
	size_t branch = PATCH_MUSIC_LOADER_START + 64;
	CtrTest_PutLE32(modified + branch - 8, UINT32_C(0x8e041a10)); /* lw a0,levelID(s0) */
	CtrTest_PutLE32(modified + branch - 4, UINT32_C(0x2403000e)); /* addiu v1,zero,14 */
	CtrTest_PutLE32(modified + branch, UINT32_C(0x14830010)); /* bne a0,v1,after */
	CtrTest_PutLE32(modified + branch + 8, UINT32_C(0x24060018));
	CtrTest_PutLE32(modified + branch + 12, UINT32_C(0x24050003));
	CtrTest_PutLE32(modified + branch + 16, UINT32_C(0x0c00cb4c));
	CtrTest_PutLE32(modified + branch + 24, UINT32_C(0x24060019));
	CtrTest_PutLE32(modified + branch + 28, UINT32_C(0x24050002));
	CtrTest_PutLE32(modified + branch + 32, UINT32_C(0x0c00cb4c));
	CTR_TEST_CHECK(PatchMusic_Level(&originalExe, &modifiedExe, &menu, 3) == 14,
	               "an explicit TrackROM pair uses the compared logical level, not its storage slot");
	modified[0x1deec + 2048] = 1;
	CTR_TEST_CHECK(PatchMusic_Level(&originalExe, &modifiedExe, &menu, 3) < 0,
	               "a modified audio lookup routine is not interpreted as the retail table");
	struct PatchMusic selection = {.originalExe = originalExe, .exe = modifiedExe, .menu = menu, .available = 1};
	CTR_TEST_CHECK(PatchMusic_SelectLevel(&selection, 3) == 3,
	               "an unrecognized mapping falls back to the physical circuit slot");
	CTR_TEST_CHECK(PatchMusic_SelectLevel(&selection, 18) < 0, "out-of-range slots are not used as audio indices");
	unsigned char allBytes[0x1224 + 18] = {0};
	selection.all = (struct PatchMusicBytes){allBytes, sizeof(allBytes)};
	/* lbu index; lui/addiu table; addu address; lbu mapped level. */
	static const uint32_t mapping[] = {0x9222f320, 0x3c038080, 0x2463f224, 0x00431021, 0x90440000};
	for (size_t i = 0; i < SDL_arraysize(mapping); i++) { CtrTest_PutLE32(modified + 0x3436c + i * 4, mapping[i]); }
	allBytes[0x1224 + 3] = 1;
	CTR_TEST_CHECK(PatchMusic_SelectLevel(&selection, 3) == 1, "recognized ALL.BIN mapping overrides the physical slot");
	allBytes[0x1224 + 3] = 18;
	CTR_TEST_CHECK(PatchMusic_SelectLevel(&selection, 3) == 3, "an invalid ALL.BIN level falls back to slot order");
	allBytes[0x1224 + 3] = 1;
	modified[0x3436f] ^= 0x80;
	CTR_TEST_CHECK(PatchMusic_SelectLevel(&selection, 3) == 3, "an altered loader signature does not trust the ALL.BIN table");

	CTR_TEST_SECTION("multi-track loader signatures");
	unsigned char *all = calloc(1, 0x2000);
	if (all == NULL) { CtrTest_Bail("cannot allocate multi-track fixture"); }
	static const uint32_t musicCode[] = {0x2c820013, 0x10400016, 0x3c02807f, 0x24421000,
	                                      0x00a22821, 0x90a30000, 0, 0x2c620012};
	static const uint32_t titleCode[] = {0x90830003, 0x3c02807f, 0x2c640012, 0x14800004,
	                                      0x24421100, 0x8c420048, 0x03e00008, 0};
	for (size_t i = 0; i < SDL_arraysize(musicCode); i++) { CtrTest_PutLE32(all + 0x100 + i * 4, musicCode[i]); }
	for (size_t i = 0; i < SDL_arraysize(titleCode); i++) { CtrTest_PutLE32(all + 0x200 + i * 4, titleCode[i]); }
	CtrTest_PutLE32(all + 0x300, UINT32_C(0x0c1fc040)); /* jal 807f0100 */
	all[0x1000 + 3] = 14;
	CtrTest_PutLE32(all + 0x1100 + 3 * 4, UINT32_C(0x807f1200));
	memcpy(all + 0x1200, "Custom Circuit", 15);
	struct PatchMusicBytes allLoader = {all, 0x2000};
	char title[64];
	CTR_TEST_CHECK(PatchMusic_AllBinTrack(&modifiedExe, &allLoader, 3, title, sizeof(title)) == 14 &&
	               strcmp(title, "Custom Circuit") == 0, "a recognized loader yields its own title and music mapping");
	all[0x1206] = '\n';
	CTR_TEST_CHECK(PatchMusic_AllBinTrack(&modifiedExe, &allLoader, 3, title, sizeof(title)) == 14 && title[0] == 0,
	               "invalid title bytes do not become metadata");
	all[0x100] ^= 1;
	CTR_TEST_CHECK(PatchMusic_AllBinTrack(&modifiedExe, &allLoader, 3, title, sizeof(title)) < 0,
	               "a changed music lookup is not interpreted as the recognized loader");
	free(all);

	memset(modified + PATCH_MUSIC_LOADER_START, 0, PATCH_MUSIC_LOADER_END - PATCH_MUSIC_LOADER_START);
	size_t init = 0x23e40, arrays = 0x24000;
	CtrTest_PutLE32(modified + init, UINT32_C(0x24a53800));
	CtrTest_PutLE32(modified + init + 16, UINT32_C(0x3c058003));
	CtrTest_PutLE32(modified + init + 20, UINT32_C(0x2406001c));
	CtrTest_PutLE32(modified + init + 24, UINT32_C(0x24a53820));
	CtrTest_PutLE32(modified + init + 28, UINT32_C(0x0c01df2e));
	CtrTest_PutLE32(modified + init + 32, UINT32_C(0x27a40018));
	CtrTest_PutLE32(modified + PATCH_MUSIC_LOADER_START + 8, UINT32_C(0x9046001c));
	CtrTest_PutLE32(modified + PATCH_MUSIC_LOADER_START + 16, UINT32_C(0x0c00cb4c));
	for (int i = 0; i < 27; i++) { modified[arrays + i] = i * 2; modified[arrays + 32 + i] = i * 2 + 1; }
	unsigned char vrmIDs[27], levIDs[27];
	CTR_TEST_CHECK(PatchLoader_Files(&modifiedExe, vrmIDs, levIDs) && vrmIDs[3] == 6 && levIDs[3] == 7,
	               "a recognized custom loader exposes its actual BIGFILE pairs");
	static const uint32_t titleLoader[] = {0x3c02807f, 0x3c05807f, 0x27a40020, 0x24421200,
	                                       0x00001825, 0x24a51300, 0x2408001b};
	for (size_t i = 0; i < SDL_arraysize(titleLoader); i++) { CtrTest_PutLE32(modified + 0x1000 + i * 4, titleLoader[i]); }
	unsigned char loaderTitles[0x400] = {0};
	for (int i = 0; i < 27; i++) { CtrTest_PutLE32(loaderTitles + 0x200 + i * 4, UINT32_C(0x807f1300)); }
	memcpy(loaderTitles + 0x300, "Imperial Grand Prix", sizeof("Imperial Grand Prix"));
	struct PatchMusicBytes advBytes = {loaderTitles, sizeof(loaderTitles)};
	CTR_TEST_CHECK(PatchLoader_Title(&modifiedExe, &advBytes, 3, title, sizeof(title)) &&
	               strcmp(title, "Imperial Grand Prix") == 0, "a matched loader title follows the selected pair index");
	CtrTest_PutLE32(loaderTitles + 0x200 + 4, UINT32_C(0x807f0000));
	CTR_TEST_CHECK(!PatchLoader_Title(&modifiedExe, &advBytes, 3, title, sizeof(title)),
	               "an out-of-range title pointer rejects the table");
	modified[arrays + 32 + 3] = 8;
	CTR_TEST_CHECK(!PatchLoader_Files(&modifiedExe, vrmIDs, levIDs),
	               "mismatched VRM and LEV indices reject the entire inferred mapping");
	free(retail);
	free(modified);
	PatchTest_AdvcMenu();
	PatchTest_Origins();
	PatchTest_AdvcSkins();

	unsigned char original[8192] = {0}, patched[8192] = {0}, exe[PATCH_MUSIC_SONG_TABLE + NATIVE_TRACK_RETAIL_MUSIC_COUNT] = {0};
	memcpy(original, "HOWL", 4);
	CtrTest_PutLE32(original + 16, 1);
	CtrTest_PutLE32(original + 28, 1);
	CtrTest_PutLE32(original + 32, 1);
	original[42] = 2; /* sample size, in eight-byte units */
	original[44] = 1; /* bank sector */
	original[46] = 3; /* song sector */
	original[2048] = 1; /* one sample, ID zero */
	CtrTest_PutLE32(original + 6144, 32);
	original[6148] = 1; /* one melodic instrument */
	original[6150] = 1; /* one song */
	memcpy(patched, original, sizeof(original));
	struct PatchMusic music = {.original.bytes = {original, sizeof(original)},
	                           .patched.bytes = {patched, sizeof(patched)}, .exe = {exe, sizeof(exe)},
	                           .originalExe = {exe, sizeof(exe)}};
	char output[PATCH_PATH_BYTES];
	ContentImport_Path(output, root, "synthetic.sca");
	CTR_TEST_CHECK(PatchMusic_Howl(&music.original) && PatchMusic_Howl(&music.patched),
	               "bounded HWL tables can be parsed");
	CTR_TEST_CHECK(PatchMusic_WriteSca(&music, 0, output), "a compatible bank and CSEQ produce an SCA");
	CTR_TEST_CHECK(PatchMusic_RetailMatch(&music, 3) == 3, "unchanged audio selects the matching retail level instead of custom SCA");
	CTR_TEST_CHECK(PatchMusic_RetailMatch(&music, NATIVE_TRACK_RETAIL_MUSIC_COUNT - 1) == NATIVE_TRACK_RETAIL_MUSIC_COUNT - 1,
	               "an unchanged battle arena song is retail music, not custom");
	/* One sequence: its note header (flags, unk), then a single end event after a
	   two-byte delta. The bytes after it and the alignment padding are never played. */
	enum { SEQUENCE = 6144 + 32, END_EVENT = SEQUENCE + PATCH_CSEQ_NOTE_HEADER + 2 };
	const unsigned char sequence[] = {0x80, 0x0b, 0x81, 0x00, PATCH_CSEQ_END};
	for (int disc = 0; disc < 2; disc++)
	{
		unsigned char *song = (disc == 0 ? original : patched) + 6144;
		CtrTest_PutLE32(song, 40);
		song[25] = 1;
		memcpy(song + SEQUENCE - 6144, sequence, sizeof(sequence));
	}
	patched[6144 + 22] = 0x55;
	patched[END_EVENT + 1] = 0x66;
	CTR_TEST_CHECK(PatchMusic_RetailMatch(&music, 3) == 3,
	               "a note header outside the event range, unplayed padding and bytes after the end opcode keep retail music");
	patched[END_EVENT - 1] = 1;
	CTR_TEST_CHECK(PatchMusic_RetailMatch(&music, 3) == -1, "a changed multi-byte delta is custom music");
	patched[END_EVENT - 1] = 0;
	patched[SEQUENCE + 1] = 0;
	CTR_TEST_CHECK(PatchMusic_RetailMatch(&music, 3) == -1, "a changed note header is custom music");
	memcpy(patched, original, sizeof(original));

	CTR_TEST_SECTION("arena candidate music");
	char arenaPrepared[PATCH_PATH_BYTES], arenaTrack[PATCH_PATH_BYTES], arenaFile[PATCH_PATH_BYTES];
	ContentImport_Path(arenaPrepared, root, "arena-prepared");
	ContentImport_Path(arenaTrack, arenaPrepared, "arena");
	CTR_TEST_CHECK(SDL_CreateDirectory(arenaTrack), "arena candidate fixture is created");
	const char *arenaFiles[] = {"track.lev", "track.vrm"};
	for (size_t i = 0; i < SDL_arraysize(arenaFiles); i++)
	{
		ContentImport_Path(arenaFile, arenaTrack, arenaFiles[i]);
		CtrTest_WriteFile(arenaFile, sequence, sizeof(sequence));
	}
	struct TrackOrigins arenaOrigins = {0};
	CTR_TEST_CHECK(TrackPair_WriteMusic(arenaPrepared, "arena", PATCH_TRACK_COUNT + 3, &music, &arenaOrigins) == LNG_RESULT_OK &&
	               arenaOrigins.scored == 1,
	               "an arena candidate's music is prepared");
	struct NativeTrackRegistry *arenaRegistry = NativeTrackRegistry_Create();
	const struct NativeTrackMetadata *arenaMetadata = arenaRegistry != NULL && NativeTrackLibrary_ReadDirectory(arenaRegistry, arenaTrack, "arena") ?
	    NativeTrackRegistry_Get(arenaRegistry, NATIVE_TRACK_CUSTOM_ID_BASE) : NULL;
	ContentImport_Path(arenaFile, arenaTrack, "track.sca");
	CTR_TEST_CHECK(arenaMetadata != NULL && NativeTrackLibrary_Music(arenaMetadata) == PATCH_TRACK_COUNT + 3 && !SDL_GetPathInfo(arenaFile, NULL),
	               "an unchanged arena song is stored as that arena's retail music without an SCA");
	NativeTrackRegistry_Destroy(arenaRegistry);
	unsigned char *retailExe = calloc(1, sizeof(exe));
	if (retailExe == NULL) { CtrTest_Bail("cannot allocate retail music fixture"); }
	memset(retailExe + PATCH_MUSIC_BANK_TABLE, 255, 18);
	retailExe[PATCH_MUSIC_BANK_TABLE + 5] = 0;
	music.originalExe = (struct PatchMusicBytes){retailExe, sizeof(exe)};
	CTR_TEST_CHECK(PatchMusic_RetailMatch(&music, 3) == 5, "retail audio redirected to a different level is identified by content");
	patched[6144 + 31] = 1;
	CTR_TEST_CHECK(PatchMusic_RetailMatch(&music, 3) < 0, "a modified song is not classified as retail");
	patched[6144 + 31] = 0;
	free(retailExe);
	FILE *file = fopen(output, "rb");
	unsigned char sca[2200] = {0};
	size_t n = file != NULL ? fread(sca, 1, sizeof(sca), file) : 0;
	if (file != NULL) { fclose(file); }
	CTR_TEST_CHECK(n == 2126 && memcmp(sca, "SCA\1BANK", 8) == 0 &&
	               memcmp(sca + 2076, "CSEQ", 4) == 0 && memcmp(sca + 2116, "SIZE", 4) == 0,
	               "SCA chunks contain the selected bank, sequence and sample sizes");
	patched[6144 + 8 + 6] = 1;
	CTR_TEST_CHECK(!PatchMusic_WriteSca(&music, 0, output), "an unavailable instrument sample is rejected");
	patched[6144 + 8 + 6] = 0;
	patched[2048 + PATCH_SCA_SECTOR] ^= 1;
	CTR_TEST_CHECK(!PatchMusic_WriteSca(&music, 0, output), "changed shared samples are not silently replaced by retail audio");
}

/* Optional diagnostics: caller supplies images and an output in scratch space. */
static int PatchTest_AudioLive(const char *base, const char *patched, const char *output, int slot)
{
	SDL_AtomicInt cancel = {0};
	struct PatchMusic music;
	PatchMusic_Open(&music, base, patched, &cancel);
	int level = PatchMusic_SelectLevel(&music, slot);
	int ok = level >= 0 && PatchMusic_WriteSca(&music, level, output);
	printf("available=%d slot=%d level=%d generated=%d\n", music.available, slot, level, ok);
	PatchMusic_Close(&music);
	return ok ? 0 : 1;
}

static void PatchTest_ImportAudioLive(const char *root, const char *assets, const char *patch, const char *expected, const char *expectedAuthor,
                                      const char *slot)
{
	CTR_TEST_SECTION("complete xdelta import with music");
	char from[PATCH_PATH_BYTES], to[PATCH_PATH_BYTES], tools[PATCH_PATH_BYTES];
	ContentImport_Path(from, assets, "ctr-u.bin");
	ContentImport_Path(to, root, "ctr-u.bin");
	if (!SDL_CopyFile(from, to)) { CtrTest_Bail("cannot copy test ROM"); }
	ContentImport_Path(tools, root, "tools");
	SDL_CreateDirectory(tools);
#if defined(_WIN32)
	const char *names[] = {"xdelta3.exe", "bigtool.exe", "CTRFramework.dll", "NAudio.dll", "Newtonsoft.Json.dll"};
#else
	const char *names[] = {"xdelta3", "bigtool"};
#endif
	for (size_t i = 0; i < SDL_arraysize(names); i++)
	{
		char relative[128];
		SDL_snprintf(relative, sizeof(relative), "tools/%s", names[i]);
		ContentImport_Path(from, assets, relative);
		ContentImport_Path(to, root, relative);
		if (!SDL_CopyFile(from, to)) { CtrTest_Bail("cannot copy test tools"); }
	}
	CTR_TEST_CHECK(NativeContentImport_Start(root, patch, TestRetailSource), "the local patch starts");
	int result;
	do { result = NativeContentImport_Poll(); if (result == 0) { SDL_Delay(20); } } while (result == 0);
	printf("%d\n", NativeContentImport_Message());
	CTR_TEST_CHECK(result > 0 && s_contentImportJob.musicGenerated == 1 && s_contentImportJob.musicSkipped == 0,
	               "the complete import generates a custom music file");
	char relative[PATCH_NAME_BYTES + 40];
	SDL_snprintf(relative, sizeof(relative), "tracks/%s-%s/track.sca", s_contentImportJob.name, slot);
	ContentImport_Path(to, root, relative);
	CTR_TEST_CHECK(PatchExtract_Different(expected, to) == 0, "installed audio matches the verified SCA");
	if (expectedAuthor != NULL)
	{
		ContentImport_Path(to, root, "tracks");
		struct NativeTrackRegistry *registry = NativeTrackLibrary_Scan(to, NULL);
		const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE);
		int hasAuthor = track != NULL && track->author != NULL && track->author[0] != '\0';
		CTR_TEST_CHECK(strcmp(expectedAuthor, "-") == 0 ? !hasAuthor : hasAuthor && strcmp(track->author, expectedAuthor) == 0,
		               "installed metadata contains exactly the expected optional author");
		NativeTrackRegistry_Destroy(registry);
	}
	int clean = 1;
	SDL_EnumerateDirectory(root, PatchTest_NoTemporary, &clean);
	CTR_TEST_CHECK(clean, "temporary disc images and extracted files are removed");
	NativeContentImport_Shutdown();
}

/* Swap the two retail 1P pairs by exchanging their BIGFILE extents. Only the
 * scratch image's archive index changes; the track bytes come from the ROM.
 * This image is for extraction tests, not for booting on a console. */
static void PatchTest_SwapRetailPairs(const char *image)
{
	FILE *file = fopen(image, "r+b");
	uint32_t lba, bytes;
	unsigned char index[PATCH_DISC_DATA_BYTES], entry[8];
	if (file == NULL || !PatchDisc_FindBig(file, &lba, &bytes) || !PatchDisc_Sector(file, lba, index) ||
	    NativeBytes_ReadLE32(index) != 0 || NativeBytes_ReadLE32(index + 4) <= 9)
	{
		CtrTest_Bail("cannot read the retail BIGFILE index");
	}
	/* NTSC-U: proto8 VRM/LEV are entries 0/1; proto9 VRM/LEV are 8/9. */
	for (int role = 0; role < 2; role++)
	{
		unsigned char *first = index + 8 + role * 8;
		unsigned char *second = index + 8 + (8 + role) * 8;
		memcpy(entry, first, sizeof(entry));
		memcpy(first, second, sizeof(entry));
		memcpy(second, entry, sizeof(entry));
	}
	if (fseek(file, (long)((uint64_t)lba * PATCH_DISC_RAW_BYTES + PATCH_DISC_DATA_OFFSET), SEEK_SET) != 0 ||
	    fwrite(index, 1, sizeof(index), file) != sizeof(index) || fclose(file) != 0)
	{
		CtrTest_Bail("cannot write the scratch retail BIGFILE index");
	}
}

/* Opt-in only: generates its own patch from the supplied retail ROM. */
static void PatchTest_RetailLive(const char *root, const char *assets)
{
	CTR_TEST_SECTION("retail ROM xdelta integration");
	char from[PATCH_PATH_BYTES], to[PATCH_PATH_BYTES], tools[PATCH_PATH_BYTES];
	ContentImport_Path(from, assets, "ctr-u.bin");
	ContentImport_Path(to, root, "ctr-u.bin");
	if (!SDL_CopyFile(from, to)) { CtrTest_Bail("cannot copy the test base ROM"); }
	ContentImport_Path(tools, root, "tools");
	SDL_CreateDirectory(tools);
#if defined(_WIN32)
	const char *names[] = {"xdelta3.exe", "bigtool.exe", "CTRFramework.dll", "NAudio.dll", "Newtonsoft.Json.dll"};
#else
	const char *names[] = {"xdelta3", "bigtool"};
#endif
	for (size_t i = 0; i < SDL_arraysize(names); i++)
	{
		char relative[128];
		SDL_snprintf(relative, sizeof(relative), "tools/%s", names[i]);
		ContentImport_Path(from, assets, relative);
		ContentImport_Path(to, root, relative);
		if (!SDL_CopyFile(from, to)) { CtrTest_Bail("cannot copy the test tools"); }
	}
	char original[PATCH_PATH_BYTES], target[PATCH_PATH_BYTES], patch[PATCH_PATH_BYTES];
	char bigfile[PATCH_PATH_BYTES], bigtool[PATCH_PATH_BYTES], xdelta[PATCH_PATH_BYTES];
	ContentImport_Path(original, root, "ctr-u.bin");
	ContentImport_Path(target, root, "retail-swap.bin");
	ContentImport_Path(patch, root, "RetailSwap.xdelta");
	ContentImport_Path(bigfile, root, "retail.big");
	ContentImport_Path(xdelta, tools, names[0]);
	ContentImport_Path(bigtool, tools, names[1]);
	if (!SDL_CopyFile(original, target)) { CtrTest_Bail("cannot copy the scratch target image"); }
	PatchTest_SwapRetailPairs(target);
	struct ContentImportJob job = {0};
	if (!PatchDisc_ExtractBig(original, bigfile, &job.cancel)) { CtrTest_Bail("cannot extract the retail BIGFILE"); }
	const char *extract[] = {bigtool, bigfile, NULL};
	if (!PatchExtract_Process(&job.cancel, extract)) { CtrTest_Bail("cannot extract the retail track fixtures with CTR-tools"); }
	const char *encode[] = {xdelta, "-e", "-s", original, target, patch, NULL};
	if (!PatchExtract_Process(&job.cancel, encode)) { CtrTest_Bail("cannot generate the retail-only xdelta fixture"); }
	CTR_TEST_CHECK(NativeContentImport_Start(root, patch, TestRetailSource), "a patch generated entirely from retail tracks starts");
	int result;
	do { result = NativeContentImport_Poll(); if (result == 0) { SDL_Delay(20); } } while (result == 0);
	printf("%d\n", NativeContentImport_Message());
	CTR_TEST_CHECK(result > 0, "the generated retail patch is applied, extracted and installed");
	ContentImport_Path(to, root, "tracks");
	struct NativeTrackScanResult scan;
	struct NativeTrackRegistry *registry = NativeTrackLibrary_Scan(to, &scan);
	CTR_TEST_CHECK(registry != NULL && scan.installed == 2 && scan.rejected == 0,
	               "only the two swapped retail circuits appear in the scratch library");
	for (int slot = 0; slot < 2; slot++)
	{
		for (int role = 0; role < 2; role++)
		{
			char expected[PATCH_PATH_BYTES], installed[PATCH_PATH_BYTES], relative[180];
			const char *extension = role == 0 ? "lev" : "vrm";
			SDL_snprintf(relative, sizeof(relative), "retail/levels/tracks/%s/1P/data.%s", s_patchTrackSlots[1 - slot], extension);
			ContentImport_Path(expected, root, relative);
			SDL_snprintf(relative, sizeof(relative), "tracks/RetailSwap-%s/track.%s", s_patchTrackSlots[slot], extension);
			ContentImport_Path(installed, root, relative);
			CTR_TEST_CHECK(PatchExtract_Different(expected, installed) == 0,
			               "the imported file matches the opposite retail slot extracted from the original ROM");
		}
	}
	NativeTrackRegistry_Destroy(registry);
	ContentImport_Path(from, assets, "ctr-u.bin");
	ContentImport_Path(to, root, "ctr-u.bin");
	CTR_TEST_CHECK(PatchExtract_Different(from, to) == 0, "the base ROM is unchanged after the complete import");
	int cleaned = 1;
	SDL_EnumerateDirectory(root, PatchTest_NoTemporary, &cleaned);
	CTR_TEST_CHECK(cleaned, "the complete real import removes all temporary images and extraction output");
	NativeContentImport_Shutdown();
}

/* Live patches use the retail NTSC-U English text indices (GAME_CHARACTER_METADATA);
   Oxide precedes Penta Penguin and Fake Crash in the language file. */
static bool PatchTest_LiveRetailSource(int id, struct NativeCharacterRetailSource *source)
{
	enum { LONG_NAMES = 44, SHORT_NAMES = 60, PEN = 13, OXIDE = 15 };
	if (!TestRetailSource(id, source)) { return false; }
	int text = id < PEN ? id : id == OXIDE ? PEN : id + 1;
	source->longName = LONG_NAMES + text;
	source->shortName = SHORT_NAMES + text;
	return true;
}

static int PatchTest_EqualXA(const char *left, const char *right)
{
	size_t aSize = 0, bSize = 0;
	unsigned char *a = SDL_LoadFile(left, &aSize), *b = SDL_LoadFile(right, &bSize);
	int equal = a != NULL && b != NULL && aSize == bSize && aSize % PATCH_DISC_RAW_BYTES == 0;
	if (!equal) { printf("XA size mismatch: %zu / %zu\n", aSize, bSize); }
	for (size_t at = 0; equal && at < aSize; at += PATCH_DISC_RAW_BYTES)
	{
		memset(a + at + 12, 0, 3); memset(b + at + 12, 0, 3);
		if (memcmp(a + at, b + at, PATCH_DISC_RAW_BYTES) != 0) { printf("XA differs in sector %zu\n", at / PATCH_DISC_RAW_BYTES); equal = 0; }
	}
	SDL_free(a); SDL_free(b);
	return equal;
}

static int s_textureUploads;
static unsigned int s_textureWords;
static void PatchTest_CountUpload(int x, int y, int width, int height, const uint16_t *pixels)
{
	(void)x; (void)y; (void)pixels;
	s_textureUploads++;
	s_textureWords += (unsigned int)(width * height);
}

/* Binds the HI model of a character like the game would and checks where its layouts end up. */
static void PatchTest_PrintTextures(const struct NativeCharacterMetadata *entry)
{
	const char *path = NativeCharacterLibrary_ModelPath(entry, NATIVE_CHARACTER_MODEL_HI);
	size_t size = 0;
	unsigned char *bytes = path != NULL ? SDL_LoadFile(path, &size) : NULL;
	NativeCharacterTextures_Reset();
	s_textureUploads = 0;
	s_textureWords = 0;
	enum NativeCharacterTexturesBind bound = bytes != NULL ? NativeCharacterTextures_Bind(path, bytes, size, PatchTest_CountUpload) : NATIVE_CHARACTER_TEXTURES_FAILED;
	uint32_t layouts[1024];
	size_t count = bytes != NULL ? NativeCharacterModel_TextureLayouts(bytes, size, layouts, SDL_arraysize(layouts)) : 0, outside = 0;
	for (size_t i = 0; bound == NATIVE_CHARACTER_TEXTURES_BOUND && i < count; i++)
	{
		unsigned int page = bytes[layouts[i] + 6] | bytes[layouts[i] + 7] << 8, clut = bytes[layouts[i] + 2] | bytes[layouts[i] + 3] << 8;
		outside += (page & 0x800) == 0 || (clut >> 6) < 768 || (clut & 63) < 60;
	}
	printf("textures=%s uploads=%d words=%u layouts=%zu outside=%zu\n", bound == NATIVE_CHARACTER_TEXTURES_BOUND ? "bound" : bound == NATIVE_CHARACTER_TEXTURES_NONE ? "none" : "failed",
	       s_textureUploads, s_textureWords, count, outside);
	CTR_TEST_CHECK(bound != NATIVE_CHARACTER_TEXTURES_FAILED && outside == 0, "imported textures bind into the extension and the palette strip");
	SDL_free(bytes);
}

/* One model in an MP29 pack: a header of its own, a command list that uses two layouts, and
   a word that only looks like a pointer, which a map built from the structure leaves alone. */
static void PatchTest_MemoryPack(const char *root)
{
	CTR_TEST_SECTION("racer models in a memory pack");
	enum { MODEL = 0x10, HEADER = 0x30, COMMANDS = 0x80, LAYOUTS = 0x90, COLORS = 0xa0, LOOKALIKE = 0xb0, SIZE = 0xc0 };
	unsigned char pack[SIZE] = {0};
	memcpy(pack, "MP29", 4);
	memcpy(pack + MODEL, "polodile", 8);
	NativeBytes_WriteLE16(pack + MODEL + 16, 0xffff);
	NativeBytes_WriteLE16(pack + MODEL + 18, 1);
	CtrTest_PutLE32(pack + MODEL + 20, MEMORY_PACK_BASE + HEADER);
	memcpy(pack + HEADER, "polodile_hi", sizeof("polodile_hi"));
	CtrTest_PutLE32(pack + HEADER + 0x20, MEMORY_PACK_BASE + COMMANDS);
	CtrTest_PutLE32(pack + HEADER + 0x28, MEMORY_PACK_BASE + LAYOUTS);
	CtrTest_PutLE32(pack + HEADER + 0x2c, MEMORY_PACK_BASE + COLORS);
	CtrTest_PutLE32(pack + COMMANDS, 0x01);
	CtrTest_PutLE32(pack + COMMANDS + 4, 0x02);
	CtrTest_PutLE32(pack + COMMANDS + 8, 0xffffffff);
	CtrTest_PutLE32(pack + LAYOUTS, MEMORY_PACK_BASE + COLORS);
	CtrTest_PutLE32(pack + LAYOUTS + 4, MEMORY_PACK_BASE + COLORS);
	CtrTest_PutLE32(pack + LOOKALIKE, MEMORY_PACK_BASE + COLORS);
	char directory[PATCH_PATH_BYTES], path[PATCH_PATH_BYTES];
	ContentImport_Path(directory, root, "memory-pack");
	SDL_CreateDirectory(directory);
	CTR_TEST_CHECK(MemoryPack_ExtractModels(pack, sizeof(pack), 609, directory), "a pack's models are written");
	ContentImport_Path(path, directory, "0609-00.ctr");
	size_t size = 0;
	unsigned char *file = SDL_LoadFile(path, &size);
	CTR_TEST_CHECK(file != NULL && size > sizeof(pack), "the model becomes a file of its own");
	if (file == NULL) { return; }
	uint32_t mapBytes = NativeBytes_ReadLE32(file + 4 + sizeof(pack) - MODEL);
	/* headers pointer, three header pointers and two layouts; the lookalike is not mapped */
	CTR_TEST_CHECK(mapBytes == 6 * sizeof(uint32_t), "its pointer map follows the structure, not the values");
	CTR_TEST_CHECK(NativeBytes_ReadLE32(file + 4 + 20) == HEADER - MODEL, "pointers become relative to the model");
	SDL_free(file);
	pack[MODEL + 20] = 0;
	CTR_TEST_CHECK(MemoryPack_ExtractModels(pack, sizeof(pack), 610, directory), "a model that does not validate is skipped");
}

int main(int argc, char **argv)
{
	if (argc == 4 && strcmp(argv[1], "--extract-big") == 0)
	{
		SDL_AtomicInt cancel = {0};
		return PatchDisc_ExtractBig(argv[2], argv[3], &cancel) ? 0 : 1;
	}
	if (argc == 4 && strcmp(argv[1], "--inspect-loader") == 0)
	{
		SDL_AtomicInt cancel = {0};
		struct PatchMusic music;
		PatchMusic_Open(&music, argv[2], argv[3], &cancel);
		unsigned char vrm[27], lev[27];
		int hasLoader = PatchLoader_Files(&music.exe, vrm, lev);
		char title[256];
		int level = PatchMusic_AllBinTrack(&music.exe, &music.all, 10, title, sizeof(title));
		printf("loader=%d all-level=%d title=%s\n", hasLoader, level, level >= 0 ? title : "-");
		if (hasLoader)
		{
			int found = PatchLoader_Title(&music.exe, &music.loaderTitles, 0, title, sizeof(title));
			printf("first pair: %u/%u title=%s\n", vrm[0], lev[0], found ? title : "-");
		}
		struct TrackUnlimited unlimited;
		TrackUnlimited_Open(&unlimited, argv[3], &cancel);
		for (int arena = 0; arena < PATCH_ARENA_COUNT; arena++)
		{
			int found = TrackUnlimited_Title(&unlimited, arena, title, sizeof(title));
			printf("arena %d title=%s retail-music=%d\n", arena, found ? title : "-", PatchMusic_RetailMatch(&music, PATCH_TRACK_COUNT + arena));
		}
		TrackUnlimited_Close(&unlimited);
		PatchMusic_Close(&music);
		return 0;
	}
	if (argc == 6 && strcmp(argv[1], "--audio-live") == 0)
	{
		return PatchTest_AudioLive(argv[2], argv[3], argv[4], atoi(argv[5]));
	}
	if (argc == 3 && strcmp(argv[1], "--child") == 0)
	{
		return strcmp(argv[2], "path with spaces & symbols") == 0 ? 0 : 1;
	}
	if (argc == 2 && strcmp(argv[1], "--wait-child") == 0)
	{
		SDL_Delay(10000);
		return 0;
	}
	char root[PATCH_PATH_BYTES];
	CtrTestScratch_Open(root, sizeof(root), "test-track-patch", NULL);
	NativeExternalFile_RemoveTree(root);
	SDL_CreateDirectory(root);
	if (((argc == 4 || argc == 6) && strcmp(argv[1], "--import-patch-live") == 0) ||
	    (argc == 5 && strcmp(argv[1], "--character-patch-live") == 0))
	{
		char source[PATCH_PATH_BYTES], target[PATCH_PATH_BYTES], tools[PATCH_PATH_BYTES], work[PATCH_PATH_BYTES];
		ContentImport_Path(source, argv[2], "ctr-u.bin");
		ContentImport_Path(target, root, "ctr-u.bin");
		if (!SDL_CopyFile(source, target)) { CtrTest_Bail("cannot copy the test ROM"); }
		ContentImport_Path(tools, root, "tools");
		SDL_CreateDirectory(tools);
#if defined(_WIN32)
		const char *names[] = {"xdelta3.exe", "bigtool.exe", "bigtool.exe.config", "CTRFramework.dll", "NAudio.dll",
		                       "Newtonsoft.Json.dll", "Crc32.NET.dll", "System.Numerics.Vectors.dll"};
#else
		const char *names[] = {"xdelta3", "bigtool"};
#endif
		for (size_t i = 0; i < SDL_arraysize(names); i++)
		{
			char relative[128];
			SDL_snprintf(relative, sizeof(relative), "tools/%s", names[i]);
			ContentImport_Path(source, argv[2], relative);
			ContentImport_Path(target, root, relative);
			if (!SDL_CopyFile(source, target)) { CtrTest_Bail("cannot copy test tools"); }
		}
		ContentImport_Path(work, root, "work");
		SDL_CreateDirectory(work);
		struct ContentImportJob job = {.retail = PatchTest_LiveRetailSource};
		SDL_strlcpy(job.assets, root, sizeof(job.assets));
		SDL_strlcpy(job.patch, argv[3], sizeof(job.patch));
		SDL_strlcpy(job.name, "live", sizeof(job.name));
		int count = 0;
		enum ExpandedLngString error = XdeltaJob_Run(&job, work, &count);
		printf("tracks=%d characters=%zu music=%d skipped=%d error=%d\n", count, job.characterCount, job.musicGenerated, job.musicSkipped, error);
		char preparedTracks[PATCH_PATH_BYTES];
		ContentImport_Path(preparedTracks, work, "prepared");
		struct NativeTrackRegistry *tracks = NativeTrackLibrary_Scan(preparedTracks, NULL);
		for (size_t i = 0; i < NativeTrackRegistry_Count(tracks); i++)
		{
			const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(tracks, NATIVE_TRACK_CUSTOM_ID_BASE + (int)i);
			printf("track=%s title=%s music=%s\n", track->identity, track->title, track->scaPath != NULL ? "custom" : track->music != NULL ? track->music : "fallback");
		}
		NativeTrackRegistry_Destroy(tracks);
		printf("adventure=%s\n", job.adventureFound ? job.adventure.name : "-");
		for (int stop = 0; job.adventureFound && stop < NATIVE_IMPORT_ADVENTURE_STOPS; stop++)
		{
			const struct NativeImportAdventureTrack *track = &job.adventure.stops[stop];
			printf("stop %d retail=%d track=%s title=%s\n", stop, track->retailLevel, track->identity, track->title);
		}
		for (int i = 0; job.adventureFound && i < NATIVE_IMPORT_ADVENTURE_BOSSES; i++)
		{
			printf("boss %d retail=%d character=%s\n", i, job.adventure.bosses[i].character, job.adventure.bosses[i].identity);
		}
		CTR_TEST_CHECK(error == LNG_RESULT_OK && (count > 0 || job.characterCount > 0),
		               "a supplied patch imports recognized content into a disposable library");
		if (job.characterCount != 0)
		{
			ContentImport_Path(target, root, "characters");
			CTR_TEST_CHECK(NativeCharacterLibrary_Refresh(target) && NativeCharacterLibrary_Count() == job.characterCount,
			               "real imported characters are admitted by the runtime library");
			for (size_t i = 0; i < NativeCharacterLibrary_Count(); i++)
			{
				const struct NativeCharacterMetadata *entry = NativeCharacterLibrary_Get(i);
				printf("character=%s name=%s short_name=%s directory=%s\n", entry->identity, entry->name, entry->shortName,
				       strrchr(entry->directory, '/') + 1);
				printf("boost_short=%s hurt_short=%s\n",
				       entry->shortVoices[0][0] ? "custom" : "fallback", entry->shortVoices[1][0] ? "custom" : "fallback");
				int lines = 0;
				for (int line = 0; line < NATIVE_CHARACTER_XA_VOICES; line++) { lines += entry->xaVoices[line][0] != '\0'; }
				for (int detail = 0; detail < NATIVE_CHARACTER_MODEL_DETAILS; detail++)
				{
					const char *model = NativeCharacterLibrary_ModelPath(entry, detail);
					printf("%s=%s%s", NativeCharacterLibrary_ModelKey(detail), model != NULL ? strrchr(model, '/') + 1 : "fallback",
					       detail + 1 < NATIVE_CHARACTER_MODEL_DETAILS ? " " : "\n");
				}
				PatchTest_PrintTextures(entry);
				printf("icon=%s XA=%d\n", entry->iconPixels[0] && strstr(entry->iconPixels, "/icon/pixels.bin") != NULL ? "custom" : "fallback", lines);
				if (argc == 5)
				{
					char expected[PATCH_PATH_BYTES];
					ContentImport_Path(expected, argv[4], "icon/pixels.bin");
					CTR_TEST_CHECK(PatchExtract_Different(entry->iconPixels, expected) == 0, "the imported icon pixels equal the independently extracted fixture");
					ContentImport_Path(expected, argv[4], "icon/palette.bin");
					CTR_TEST_CHECK(PatchExtract_Different(entry->iconClut, expected) == 0, "the imported icon palette equals the independently extracted fixture");
					CTR_TEST_CHECK(lines == NATIVE_CHARACTER_XA_VOICES, "all expected changed XA voice roles are imported");
					for (int line = 0; line < NATIVE_CHARACTER_XA_VOICES; line++)
					{
						char name[64];
						SDL_snprintf(name, sizeof(name), "audio/%s.xa", NativeCharacterLibrary_VoiceKey(line, true));
						ContentImport_Path(expected, argv[4], name);
						int equal = PatchTest_EqualXA(entry->xaVoices[line], expected);
						if (!equal) { printf("XA role %d\n", line); }
						CTR_TEST_CHECK(equal, "the imported voice matches the independently isolated XA channel");
					}
					for (int voice = 0; voice < NATIVE_CHARACTER_SHORT_VOICES; voice++)
					{
						char name[64];
						SDL_snprintf(name, sizeof(name), "audio/%s.sfx", NativeCharacterLibrary_VoiceKey(voice, false));
						ContentImport_Path(expected, argv[4], name);
						CTR_TEST_CHECK(PatchExtract_Different(entry->shortVoices[voice], expected) == 0,
						               "the imported short voice equals the independently extracted HOWL sample");
					}
				}
				for (int voice = 0; voice < NATIVE_CHARACTER_SHORT_VOICES; voice++)
				{
					if (entry->shortVoices[voice][0] == '\0') { continue; }
					struct NativeCharacterVoiceSample sample = {0};
					CTR_TEST_CHECK(NativeCharacterLibrary_ReadVoice(entry->directory, voice, &sample),
					               "the runtime reads each imported short voice");
					free(sample.data);
				}
			}
			NativeCharacterLibrary_Shutdown();
		}
		NativeCharacterImport_Destroy(job.characters);
		if (argc == 6)
		{
			char relative[PATCH_PATH_BYTES];
			SDL_snprintf(relative, sizeof(relative), "tracks/%s/track.ini", argv[4]);
			ContentImport_Path(target, root, relative);
			size_t bytes = 0;
			char *manifest = SDL_LoadFile(target, &bytes);
			CTR_TEST_CHECK(manifest != NULL && strstr(manifest, argv[5]) != NULL,
			               "the expected title is attached to the selected BIGFILE pair");
			SDL_free(manifest);
		}
	}
	else if (argc >= 5 && argc <= 7 && strcmp(argv[1], "--import-audio-live") == 0)
	{
		PatchTest_ImportAudioLive(root, argv[2], argv[3], argv[4], argc >= 6 ? argv[5] : NULL, argc == 7 ? argv[6] : "island1");
	}
	else if (argc == 3 && strcmp(argv[1], "--retail-live") == 0)
	{
		PatchTest_RetailLive(root, argv[2]);
	}
	else
	{
		PatchTest_Disc(root);
		PatchTest_RetailNames(root);
		PatchTest_Collect(root);
		PatchTest_Appended(root);
	PatchTest_InstalledCopies(root);
		PatchTest_Adventure(root);
		PatchTest_MemoryPack(root);
		PatchTest_MixedCharacters(root);
		PatchTest_Author(root);
		PatchTest_Worker(root);
		PatchTest_Process();
		PatchTest_UnlimitedTitles();
		PatchTest_Music(root);
	}
	NativeExternalFile_RemoveTree(root);
	CtrTestScratch_Remove("test-track-patch", NULL);
	return CtrTest_Summary();
}
