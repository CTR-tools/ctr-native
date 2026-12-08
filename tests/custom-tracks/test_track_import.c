#include <shared/ctr_test_scratch.h>
#include <platform/custom-tracks/native_track_registry.c>
#include <platform/custom-tracks/native_track_library.c>
#include <platform/custom-tracks/native_track_validate.c>
#include <platform/custom-tracks/native_track_file.c>
#include <platform/custom-tracks/import/folder/track_folder_import.c>
#include <platform/custom-tracks/native_track_preview.c>

static void WriteImportFixture(const char *dir, const char *name, const void *data, size_t size)
{
	char path[1024];
	snprintf(path, sizeof(path), "%s/%s", dir, name);
	FILE *file = fopen(path, "wb");
	if (file == NULL || fwrite(data, 1, size, file) != size || fclose(file) != 0)
	{
		CtrTest_Bail("cannot write import fixture");
	}
}

static int s_textureWidth, s_textureHeight;
static unsigned char s_textureCentre[3];

unsigned int NativeRenderer_UploadTrackPreview(const unsigned char *rgb, int pitch, int width, int height)
{
	s_textureWidth = width;
	s_textureHeight = height;
	memcpy(s_textureCentre, rgb + height / 2 * pitch + width / 2 * 3, sizeof(s_textureCentre));
	return 1;
}

struct SDL_Surface *NativeRenderer_TakeFrameCapture(int width, int height)
{
	(void)width;
	(void)height;
	return NULL;
}

static void CheckPreviews(const char *root, const char *library, const struct NativeTrackMetadata *track)
{
	CTR_TEST_SECTION("track previews");
	CTR_TEST_CHECK(!NativeTrackPreview_Exists(track), "a track without a preview file has none");
	struct NativeTrackPreviewImage shown;
	CTR_TEST_CHECK(!NativeTrackPreview_Load(track, 170, 71, 1000, &shown), "a missing preview does not load");
	char wide[900], junk[900];
	snprintf(wide, sizeof(wide), "%s/wide.bmp", root);
	snprintf(junk, sizeof(junk), "%s/junk.png", root);
	SDL_Surface *image = SDL_CreateSurface(200, 50, SDL_PIXELFORMAT_RGB24);
	SDL_FillSurfaceRect(image, NULL, SDL_MapSurfaceRGB(image, 255, 0, 0));
	CTR_TEST_CHECK(SDL_SaveBMP(image, wide), "the image fixture is written");
	SDL_DestroySurface(image);
	CTR_TEST_CHECK(NativeTrackPreview_Import(track, wide), "a BMP can be imported");
	CTR_TEST_CHECK(NativeTrackPreview_Exists(track), "the imported preview is found");
	WriteImportFixture(root, "junk.png", "junk", 4);
	CTR_TEST_CHECK(!NativeTrackPreview_Import(track, junk), "an unreadable image is refused");
	char path[1024];
	CTR_TEST_CHECK(TrackPreview_Find(track, path, sizeof(path)), "a refused import keeps the previous preview");
	image = TrackPreview_Decode(path);
	CTR_TEST_CHECK(image != NULL && image->w == NATIVE_TRACK_PREVIEW_WIDTH && image->h == NATIVE_TRACK_PREVIEW_HEIGHT,
	               "saved previews are 640x480");
	if (image != NULL)
	{
		const unsigned char *pixels = image->pixels;
		const unsigned char *middle = pixels + image->h / 2 * image->pitch + image->w / 2 * 3;
		CTR_TEST_CHECK(pixels[0] == 0 && middle[0] == 255, "a wide image is letterboxed rather than stretched");
		SDL_DestroySurface(image);
	}
	CTR_TEST_CHECK(NativeTrackPreview_Load(track, 170, 71, 1000, &shown), "the preview loads into a texture");
	CTR_TEST_CHECK(s_textureWidth == NATIVE_TRACK_PREVIEW_WIDTH && s_textureHeight == NATIVE_TRACK_PREVIEW_HEIGHT && s_textureCentre[0] == 255 &&
	               s_textureCentre[1] == 0,
	               "the texture keeps the full resolution and colour");
	CTR_TEST_CHECK(shown.height == 71 && shown.width < 170 && shown.x == (170 - shown.width) / 2 && shown.y == 0,
	               "the image is placed in the box with its presented proportions");
	struct NativeTrackPreviewImage again;
	CTR_TEST_CHECK(NativeTrackPreview_IsCurrent(&shown) && NativeTrackPreview_Load(track, 170, 71, 1000, &again) &&
	               !NativeTrackPreview_IsCurrent(&shown),
	               "a later load takes over the single texture");

	CTR_TEST_CHECK(NativeTrackImport_Directory(library, root, "no-track") != LNG_TRACK_RESULT_OK, "a preview alone is not a track");
	char directory[900], copies[900];
	CTR_TEST_CHECK(NativeTrackLibrary_TrackPath(track, "", directory, sizeof(directory)), "the track directory is known");
	snprintf(copies, sizeof(copies), "%s/copies", root);
	CTR_TEST_CHECK(NativeTrackImport_Directory(copies, directory, "copied") == LNG_TRACK_RESULT_OK, "a track with a preview installs");
	struct NativeTrackRegistry *registry = NativeTrackLibrary_Scan(copies, NULL);
	CTR_TEST_CHECK(NativeTrackPreview_Exists(NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE)),
	               "the generated preview follows the installed track");
	NativeTrackRegistry_Destroy(registry);

	char named[900], image2[1000], installedPng[1000], other[900];
	snprintf(named, sizeof(named), "%s/named-image", copies);
	SDL_CreateDirectory(named);
	const char *trackFiles[] = {"track.lev", "track.vrm", "track.ini"};
	for (size_t i = 0; i < SDL_arraysize(trackFiles); i++)
	{
		char from[1000], to[1000];
		snprintf(from, sizeof(from), "%s%s", directory, trackFiles[i]);
		snprintf(to, sizeof(to), "%s/%s", named, trackFiles[i]);
		SDL_CopyFile(from, to);
	}
	snprintf(image2, sizeof(image2), "%s/Cover Art.PNG", named);
	CTR_TEST_CHECK(SDL_CopyFile(path, image2), "the named image fixture is written");
	snprintf(other, sizeof(other), "%s/other-library", copies);
	CTR_TEST_CHECK(NativeTrackImport_Directory(other, named, "renamed") == LNG_TRACK_RESULT_OK, "a freely named PNG is accepted");
	snprintf(installedPng, sizeof(installedPng), "%s/renamed/preview.png", other);
	SDL_PathInfo info;
	CTR_TEST_CHECK(SDL_GetPathInfo(installedPng, &info), "it is installed as preview.png");
	WriteImportFixture(named, "second.jpg", "junk", 4);
	snprintf(other, sizeof(other), "%s/unnamed-library", copies);
	CTR_TEST_CHECK(NativeTrackImport_Directory(other, named, "unnamed") == LNG_TRACK_RESULT_OK, "several unrelated images do not stop an import");
	snprintf(installedPng, sizeof(installedPng), "%s/unnamed/preview.png", other);
	CTR_TEST_CHECK(!SDL_GetPathInfo(installedPng, &info), "and none of them becomes the preview");
	snprintf(image2, sizeof(image2), "%s/preview.jpg", named);
	SDL_CopyFile(path, image2);
	snprintf(other, sizeof(other), "%s/preferred-library", copies);
	CTR_TEST_CHECK(NativeTrackImport_Directory(other, named, "preferred") == LNG_TRACK_RESULT_OK, "a folder with preview.jpg and other images imports");
	snprintf(installedPng, sizeof(installedPng), "%s/preferred/preview.jpg", other);
	CTR_TEST_CHECK(SDL_GetPathInfo(installedPng, &info), "preview.jpg wins over unrelated images");
	/* The suite removes its fixtures by name, so drop what this block added. */
	SDL_RemovePath(path);
	SDL_RemovePath(wide);
	SDL_RemovePath(junk);
	NativeExternalFile_RemoveTree(copies);
}

static void ImportWrite32(unsigned char *p, uint32_t value)
{
	for (int i = 0; i < 4; i++)
	{
		p[i] = (unsigned char)(value >> (8 * i));
	}
}

int main(void)
{
	char root[700], source[800], library[800], target[900], path[1000];
	CtrTestScratch_Open(root, sizeof(root), "test-track-import", NULL);
	snprintf(source, sizeof(source), "%s/source", root);
	snprintf(library, sizeof(library), "%s/library", root);
	snprintf(target, sizeof(target), "%s/installed", library);
	SDL_CreateDirectory(source);
	unsigned char lev[0x508] = {0};
	ImportWrite32(lev, 0x500);
	ImportWrite32(lev + 4 + 0x0c, 1);
	ImportWrite32(lev + 4 + 0x10, 0x180);
	ImportWrite32(lev + 4 + 0x180 + 0x10, 0x200);
	lev[4 + 0x200 + 0x10] = 0x5c;
	unsigned char vrm[36] = {0x20, 0, 0, 0, 24};
	vrm[24] = 2;
	vrm[26] = 1;
	WriteImportFixture(source, "track.lev", lev, sizeof(lev));
	WriteImportFixture(source, "track.vrm", vrm, sizeof(vrm));
	const char manifest[] = "id=example:1\ntitle=Example\nmusic=retail:7\n";
	WriteImportFixture(source, "track.ini", manifest, sizeof(manifest) - 1);
	CTR_TEST_SECTION("local track import");
	CTR_TEST_CHECK(NativeTrackImport_Directory(library, source, "../escape") == LNG_EXPANDED_IMPORT_INVALID_DESTINATION, "destination traversal is refused");
	enum ExpandedLngString error = NativeTrackImport_Directory(library, source, "installed");
	CTR_TEST_CHECK(error == LNG_TRACK_RESULT_OK, "a valid directory is installed");
	struct NativeTrackScanResult result;
	struct NativeTrackRegistry *registry = NativeTrackLibrary_Scan(library, &result);
	CTR_TEST_CHECK(registry != NULL && result.installed == 1 && NativeTrackRegistry_Find(registry, "example:1", NULL),
	               "the installed track is discoverable with its identity");
	const struct NativeTrackMetadata *installed = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE);
	CTR_TEST_CHECK(NativeTrackLibrary_Music(installed) == 7, "installation preserves the reviewed music selection");
	CTR_TEST_CHECK(installed != NULL && installed->detectionKnown && (installed->detectedModes & NATIVE_TRACK_DETECTED_RELIC),
	               "folder import detects time crates from the copied LEV");
	CTR_TEST_CHECK(NativeTrackLibrary_AllowsDetectedMode(installed, NATIVE_TRACK_DETECTED_TIME_TRIAL) &&
	               !NativeTrackLibrary_AllowsDetectedMode(installed, NATIVE_TRACK_DETECTED_ARCADE),
	               "the game allows time trial but not arcade without bot paths");
	CheckPreviews(root, library, installed);
	NativeTrackRegistry_Destroy(registry);
	lev[4 + 0x200 + 0x10] = 0;
	WriteImportFixture(target, "track.lev", lev, sizeof(lev));
	registry = NativeTrackLibrary_Scan(library, NULL);
	installed = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE);
	CTR_TEST_CHECK(installed != NULL && installed->detectionKnown && !(installed->detectedModes & NATIVE_TRACK_DETECTED_RELIC),
	               "rescanning uses the current LEV instead of stale import results");
	NativeTrackRegistry_Destroy(registry);
	CTR_TEST_CHECK(NativeTrackImport_Directory(library, source, "installed") != LNG_TRACK_RESULT_OK, "existing tracks are not overwritten");
	CTR_TEST_CHECK(NativeTrackImport_Directory(library, source, "duplicate") != LNG_TRACK_RESULT_OK, "duplicate identities are refused");
	char otherSource[800], otherTarget[900];
	snprintf(otherSource, sizeof(otherSource), "%s/other-source", root);
	snprintf(otherTarget, sizeof(otherTarget), "%s/named-files", library);
	SDL_CreateDirectory(otherSource);
	WriteImportFixture(otherSource, "custom.LEV", lev, sizeof(lev));
	WriteImportFixture(otherSource, "textures.VRM", vrm, sizeof(vrm));
	CTR_TEST_CHECK(NativeTrackImport_Directory(library, otherSource, "named-files") == LNG_TRACK_RESULT_OK,
	               "folder import accepts uniquely named files and case-insensitive extensions");
	WriteImportFixture(otherSource, "second.lev", lev, sizeof(lev));
	CTR_TEST_CHECK(NativeTrackImport_Directory(library, otherSource, "ambiguous") != LNG_TRACK_RESULT_OK,
	               "a folder with multiple LEV files is refused rather than chosen arbitrarily");
 	const unsigned char emptyLev[8] = {0};
	WriteImportFixture(source, "track.lev", emptyLev, sizeof(emptyLev));
	CTR_TEST_CHECK(NativeTrackImport_Directory(library, source, "empty") != LNG_TRACK_RESULT_OK,
	               "an empty LEV with a bounded pointer map cannot be imported");
	snprintf(path, sizeof(path), "%s/empty", library);
	SDL_PathInfo info;
	CTR_TEST_CHECK(!SDL_GetPathInfo(path, &info), "a truncated LEV is not published");
	lev[0] = 255;
	WriteImportFixture(source, "track.lev", lev, sizeof(lev));
	CTR_TEST_CHECK(NativeTrackImport_Directory(library, source, "invalid") != LNG_TRACK_RESULT_OK, "invalid LEV data is refused");
	snprintf(path, sizeof(path), "%s/invalid", library);
	CTR_TEST_CHECK(!SDL_GetPathInfo(path, &info), "a rejected import does not publish a track");
	snprintf(path, sizeof(path), "%s/track.vrm", source);
	SDL_RemovePath(path);
	CTR_TEST_CHECK(NativeTrackImport_Directory(library, source, "missing") != LNG_TRACK_RESULT_OK, "a missing VRM is refused");
	const char *files[] = {"track.lev", "track.vrm", "track.ini"};
	for (size_t i = 0; i < SDL_arraysize(files); i++)
	{
		snprintf(path, sizeof(path), "%s/%s", source, files[i]);
		SDL_RemovePath(path);
		snprintf(path, sizeof(path), "%s/%s", target, files[i]);
		SDL_RemovePath(path);
	}
	SDL_RemovePath(source);
	SDL_RemovePath(target);
	const char *otherFiles[] = {"custom.LEV", "textures.VRM", "second.lev"};
	for (size_t i = 0; i < SDL_arraysize(otherFiles); i++)
	{
		snprintf(path, sizeof(path), "%s/%s", otherSource, otherFiles[i]);
		SDL_RemovePath(path);
	}
	snprintf(path, sizeof(path), "%s/track.lev", otherTarget);
	SDL_RemovePath(path);
	snprintf(path, sizeof(path), "%s/track.vrm", otherTarget);
	SDL_RemovePath(path);
	SDL_RemovePath(otherSource);
	SDL_RemovePath(otherTarget);
	SDL_RemovePath(library);
	CtrTestScratch_Remove("test-track-import", NULL);
	return CtrTest_Summary();
}
