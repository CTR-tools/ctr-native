#include <shared/ctr_test_scratch.h>
#include "character_model_fixture.h"
#include <platform/custom-characters/native_character_model.h>
#include <platform/custom-characters/native_character_library.h>
#include <platform/native_external_file.h>
#include <stdint.h>

static const char *s_characterRoot;

int NativeAssets_BuildPath(const char *relativePath, char *dst, size_t size)
{
	if (strcmp(relativePath, "characters") != 0 || s_characterRoot == NULL || strlen(s_characterRoot) >= size) { return 0; }
	memcpy(dst, s_characterRoot, strlen(s_characterRoot) + 1);
	return 1;
}

/* One drawable header: three vertices in a strip, two colors, one texture layout and a
   static frame. Offsets are payload offsets; every pointer field is relocated. */
enum
{
	DRAWABLE_HEADER = 24,
	DRAWABLE_COMMANDS = 88,
	DRAWABLE_COLORS = 108,
	DRAWABLE_TEXTURES = 116,
	DRAWABLE_LAYOUT = 120,
	DRAWABLE_FRAME = 132,
	DRAWABLE_PAYLOAD = 172,
	DRAWABLE_POINTERS = 6,
	DRAWABLE_BYTES = 4 + DRAWABLE_PAYLOAD + 4 + DRAWABLE_POINTERS * 4,
	DRAWABLE_VERTICES = 3,
	DRAWABLE_STRIP_START = 0x80,
	DRAWABLE_COLOR_FIELD_SHIFT = 7,
	DRAWABLE_FRAME_HEADER = 0x1c,
};

static uint32_t DrawableCommand(unsigned int stack, unsigned int colorOffset, unsigned int texture)
{
	return (uint32_t)DRAWABLE_STRIP_START << 24 | (uint32_t)stack << 16 | (uint32_t)colorOffset << DRAWABLE_COLOR_FIELD_SHIFT | texture;
}

static void BuildDrawableModel(unsigned char *model)
{
	unsigned char *payload = model + 4;
	memset(model, 0, DRAWABLE_BYTES);
	CtrTest_PutLE32(model, DRAWABLE_PAYLOAD);
	payload[18] = 1;
	CtrTest_PutLE32(payload + 20, DRAWABLE_HEADER);
	const uint32_t fields[][2] = {{0x20, DRAWABLE_COMMANDS}, {0x24, DRAWABLE_FRAME}, {0x28, DRAWABLE_TEXTURES}, {0x2c, DRAWABLE_COLORS}};
	for (size_t i = 0; i < SDL_arraysize(fields); i++) { CtrTest_PutLE32(payload + DRAWABLE_HEADER + fields[i][0], fields[i][1]); }
	CtrTest_PutLE32(payload + DRAWABLE_COMMANDS, 2);
	for (unsigned int i = 0; i < DRAWABLE_VERTICES; i++) { CtrTest_PutLE32(payload + DRAWABLE_COMMANDS + 4 + i * 4, DrawableCommand(i, 4, 1)); }
	CtrTest_PutLE32(payload + DRAWABLE_COMMANDS + 4 + DRAWABLE_VERTICES * 4, 0xffffffffu);
	CtrTest_PutLE32(payload + DRAWABLE_COLORS, 0x00808080);
	CtrTest_PutLE32(payload + DRAWABLE_COLORS + 4, 0x00404040);
	CtrTest_PutLE32(payload + DRAWABLE_TEXTURES, DRAWABLE_LAYOUT);
	memset(payload + DRAWABLE_LAYOUT, 0x11, 12);
	CtrTest_PutLE32(payload + DRAWABLE_FRAME + 0x18, DRAWABLE_FRAME_HEADER);
	unsigned char *map = payload + DRAWABLE_PAYLOAD;
	const uint32_t slots[DRAWABLE_POINTERS] = {20, DRAWABLE_HEADER + 0x20, DRAWABLE_HEADER + 0x24, DRAWABLE_HEADER + 0x28,
	                                           DRAWABLE_HEADER + 0x2c, DRAWABLE_TEXTURES};
	CtrTest_PutLE32(map, DRAWABLE_POINTERS * 4);
	for (int i = 0; i < DRAWABLE_POINTERS; i++) { CtrTest_PutLE32(map + 4 + i * 4, slots[i]); }
}

static void TestModelData(void)
{
	CTR_TEST_SECTION("character model data the renderer reads");
	unsigned char model[DRAWABLE_BYTES];
	unsigned char *payload = model + 4;
	BuildDrawableModel(model);
	CTR_TEST_CHECK(NativeCharacterModel_Validate(model, sizeof(model)), "a drawable model inside its bounds is accepted");
	CtrTest_PutLE32(payload + DRAWABLE_COMMANDS + 4, DrawableCommand(0xff, 4, 1));
	CTR_TEST_CHECK(NativeCharacterModel_Validate(model, sizeof(model)), "every 8-bit stack index fits the native scratch stack");

	BuildDrawableModel(model);
	CtrTest_PutLE32(payload + DRAWABLE_COMMANDS, 0x10000);
	CTR_TEST_CHECK(!NativeCharacterModel_Validate(model, sizeof(model)), "a color count larger than the scratch cache is rejected");
	BuildDrawableModel(model);
	CtrTest_PutLE32(payload + DRAWABLE_COMMANDS + 4 + DRAWABLE_VERTICES * 4, DrawableCommand(0, 4, 1));
	memset(payload + DRAWABLE_COLORS, 0x22, DRAWABLE_PAYLOAD - DRAWABLE_COLORS);
	CTR_TEST_CHECK(!NativeCharacterModel_Validate(model, sizeof(model)), "a command list without terminator is rejected");
	BuildDrawableModel(model);
	CtrTest_PutLE32(payload + DRAWABLE_COMMANDS + 4, DrawableCommand(0, 0x1fc, 1));
	CTR_TEST_CHECK(!NativeCharacterModel_Validate(model, sizeof(model)), "a color past the loaded file is rejected");
	BuildDrawableModel(model);
	CtrTest_PutLE32(payload + DRAWABLE_COMMANDS + 4, DrawableCommand(0, 4, 2));
	CTR_TEST_CHECK(!NativeCharacterModel_Validate(model, sizeof(model)), "a texture index past the layout table is rejected");
	BuildDrawableModel(model);
	CtrTest_PutLE32(payload + DRAWABLE_TEXTURES, DRAWABLE_PAYLOAD - 4);
	CTR_TEST_CHECK(!NativeCharacterModel_Validate(model, sizeof(model)), "a texture layout past the payload is rejected");
	BuildDrawableModel(model);
	CtrTest_PutLE32(payload + DRAWABLE_FRAME + 0x18, DRAWABLE_PAYLOAD);
	CTR_TEST_CHECK(!NativeCharacterModel_Validate(model, sizeof(model)), "a vertex stream past the payload is rejected");
	BuildDrawableModel(model);
	CtrTest_PutLE32(payload + DRAWABLE_HEADER + 0x34, 1);
	CTR_TEST_CHECK(!NativeCharacterModel_Validate(model, sizeof(model)), "an animation count without a table is rejected");
	BuildDrawableModel(model);
	CtrTest_PutLE32(payload + DRAWABLE_HEADER + 0x30, DRAWABLE_COLORS);
	CTR_TEST_CHECK(!NativeCharacterModel_Validate(model, sizeof(model)), "a pointer missing from the relocation table is rejected");
	BuildDrawableModel(model);
	CtrTest_PutLE32(payload + DRAWABLE_HEADER + 0x20, DRAWABLE_PAYLOAD + 4);
	CTR_TEST_CHECK(!NativeCharacterModel_Validate(model, sizeof(model)), "a command list outside the payload is rejected");
}

static void TestCharacterMetadata(const char *directory, const char *modelPath)
{
	CTR_TEST_SECTION("character metadata sections and local audio keys");
	char characterDirectory[1200], iniPath[1400], copiedModelPath[1400];
	snprintf(characterDirectory, sizeof(characterDirectory), "%scharacter", directory);
	snprintf(iniPath, sizeof(iniPath), "%s/character.ini", characterDirectory);
	snprintf(copiedModelPath, sizeof(copiedModelPath), "%s/model.ctr", characterDirectory);
	if (!SDL_CreateDirectory(characterDirectory) || !SDL_CopyFile(modelPath, copiedModelPath))
	{
		CtrTest_Bail("could not create a character metadata fixture");
	}
	FILE *file = fopen(iniPath, "wb");
	if (file == NULL)
	{
		CtrTest_Bail("could not open the character metadata fixture");
	}
	fputs("[character]\nid=fixture\nname=Fixture\nshort_name=FX\nauthor=Tests\nbase=polar\nmask=uka\nengine=speed\n"
	      "ignored malformed line\n"
	      "[assets]\nhi=model.ctr\npodium_win_2=pose.ctr\n[audio]\nboost_short=audio/impact.adpcm\nattack_2=audio/last.xa\n"
	      "short_01=../ignored\nline_18=../ignored\nother_3=../ignored\n"
	      "[audio] trailing\nboost_short=../ignored\n[broken\nid=ignored\n"
	      "[unknown]\nid=ignored\nother_3=../ignored\n", file);
	if (fclose(file) != 0)
	{
		CtrTest_Bail("could not write the character metadata fixture");
	}
	s_characterRoot = directory;
	CTR_TEST_CHECK(NativeCharacterLibrary_RefreshAssets() && NativeCharacterLibrary_Count() == 1,
	               "metadata scanning ignores unknown sections and unsupported audio keys");
	const struct NativeCharacterMetadata *metadata = NativeCharacterLibrary_Get(0);
	if (metadata == NULL)
	{
		CtrTest_Bail("the character metadata fixture was not admitted");
	}
	s_characterRoot = NULL;
	CTR_TEST_CHECK(!NativeCharacterLibrary_RefreshAssets() && NativeCharacterLibrary_Get(0) == metadata,
	               "an unavailable asset root preserves the previously prepared library");
	CTR_TEST_CHECK(strcmp(metadata->identity, "fixture") == 0 && strcmp(metadata->name, "Fixture") == 0 &&
	               strcmp(metadata->shortName, "FX") == 0 && strcmp(metadata->author, "Tests") == 0 && strcmp(metadata->base, "polar") == 0 &&
	               strcmp(metadata->mask, "uka") == 0 && strcmp(metadata->engine, "speed") == 0,
	               "the character section stores every supported metadata field");
	CTR_TEST_CHECK(strstr(metadata->models[NATIVE_CHARACTER_MODEL_HI], "/model.ctr") != NULL,
	               "the assets section resolves the character-local model path");
	CTR_TEST_CHECK(strstr(metadata->models[NATIVE_CHARACTER_MODEL_PODIUM_WIN_2], "/pose.ctr") != NULL &&
	               metadata->models[NATIVE_CHARACTER_MODEL_PODIUM_WIN][0] == '\0',
	               "podium poses are optional per-variant model keys");
	CTR_TEST_CHECK(strstr(metadata->shortVoices[0], "/audio/impact.adpcm") != NULL && metadata->shortVoices[1][0] == '\0',
	               "short voices use their role keys and remain optional");
	enum { LAST_XA_VOICE = NATIVE_CHARACTER_XA_VOICES - 1 };
	CTR_TEST_CHECK(NativeCharacterLibrary_GetVoicePath(metadata->directory, LAST_XA_VOICE, 1) == metadata->xaVoices[LAST_XA_VOICE] &&
	               strstr(metadata->xaVoices[LAST_XA_VOICE], "/audio/last.xa") != NULL,
	               "the last XA role key resolves through the public voice lookup");
	file = fopen(iniPath, "wb");
	if (file == NULL)
	{
		CtrTest_Bail("could not reopen the character metadata fixture");
	}
	fputs("[character]\nid=fixture\nname=Fixture\nbase=polar\n[assets]\nhi=model.ctr\n[audio]\nboost_short=../escape.adpcm\n", file);
	if (fclose(file) != 0)
	{
		CtrTest_Bail("could not write the invalid character metadata fixture");
	}
	CTR_TEST_CHECK(NativeCharacterLibrary_Refresh(directory) && NativeCharacterLibrary_Count() == 0,
	               "recognized audio keys still reject paths outside the character directory");
	NativeCharacterLibrary_Shutdown();
	SDL_RemovePath(iniPath);
	SDL_RemovePath(copiedModelPath);
	SDL_RemovePath(characterDirectory);
}

static void WriteText(const char *path, const char *text)
{
	FILE *file = fopen(path, "wb");
	if (file == NULL || fputs(text, file) < 0 || fclose(file) != 0) { CtrTest_Bail("could not write a character fixture"); }
}

static bool FileContains(const char *path, const char *text)
{
	char buffer[2048];
	FILE *file = fopen(path, "rb");
	if (file == NULL) { return false; }
	size_t size = fread(buffer, 1, sizeof(buffer) - 1, file);
	fclose(file);
	buffer[size] = '\0';
	return strstr(buffer, text) != NULL;
}

static void CreatePackage(const char *root, const char *name, const char *ini, const char *modelPath, char *iniPath, size_t size)
{
	char directory[1200], models[1300], model[1400];
	snprintf(directory, sizeof(directory), "%s%s", root, name);
	snprintf(models, sizeof(models), "%s/models", directory);
	snprintf(model, sizeof(model), "%s/models/med.ctr", directory);
	snprintf(iniPath, size, "%s/character.ini", directory);
	if (!SDL_CreateDirectory(directory) || !SDL_CreateDirectory(models) || !SDL_CopyFile(modelPath, model))
	{
		CtrTest_Bail("could not create a character package fixture");
	}
	WriteText(iniPath, ini);
}

static int s_fixtureResolutions;
static int ResolveFixtureBase(const char *base)
{
	s_fixtureResolutions++;
	return strcmp(base, "polar") == 0 || strcmp(base, "crash") == 0 ? 0 : -1;
}

static void TestCharacterManagement(const char *root, const char *modelPath)
{
	CTR_TEST_SECTION("character management edits packages through the library owner");
	char zedIni[1300], alphaIni[1300];
	CreatePackage(root, "zed-package", "; kept comment\n[character]\nid=zed\nname=Zed\nbase=polar\n[audio]\nboost_short=audio/a.adpcm\n",
	              modelPath, zedIni, sizeof(zedIni));
	CreatePackage(root, "alpha-package", "[character]\nid=alpha\nname=Alpha\nbase=crash\n[assets]\nhi=fallback\n",
	              modelPath, alphaIni, sizeof(alphaIni));
	s_characterRoot = root;
	CTR_TEST_CHECK(NativeCharacterLibrary_RefreshAssets() && NativeCharacterLibrary_Count() == 2 &&
	               strcmp(NativeCharacterLibrary_Get(0)->identity, "alpha") == 0 && strcmp(NativeCharacterLibrary_Get(1)->identity, "zed") == 0,
	               "the library is ordered by name, independently of directory enumeration");
	const struct NativeCharacterMetadata *alpha = NativeCharacterLibrary_Find("alpha");
	const struct NativeCharacterMetadata *zed = NativeCharacterLibrary_Find("zed");
	NativeCharacterLibrary_PrepareActive(ResolveFixtureBase);
	CTR_TEST_CHECK(alpha->active && zed->active && NativeCharacterLibrary_ActiveCount() == 2 &&
	               NativeCharacterLibrary_GetActive(0) == alpha && NativeCharacterLibrary_GetActive(1) == zed &&
	               FileContains(alphaIni, "active = on") && FileContains(zedIni, "active = on"),
	               "missing activation preferences become persistent ON, in library order");
	CTR_TEST_CHECK(NativeCharacterLibrary_IndexOf(alpha) == 0 && NativeCharacterLibrary_IndexOf(zed) == 1 &&
	               NativeCharacterLibrary_Find("missing") == NULL,
	               "identity lookup and library positions share the prepared indexes");
	int resolutions = s_fixtureResolutions;
	NativeCharacterLibrary_PrepareActive(ResolveFixtureBase);
	CTR_TEST_CHECK(s_fixtureResolutions == resolutions, "repeated active queries reuse the prepared table instead of scanning the library");
	CTR_TEST_CHECK(alpha != NULL && zed != NULL && NativeCharacterLibrary_ModelPath(alpha, NATIVE_CHARACTER_MODEL_HI) == NULL &&
	               strstr(NativeCharacterLibrary_ModelPath(zed, NATIVE_CHARACTER_MODEL_HI), "/hi.ctr") != NULL &&
	               NativeCharacterLibrary_ModelPath(zed, NATIVE_CHARACTER_MODEL_MED) == NULL,
	               "HI keeps its default file, an explicit fallback and unset MED/LOW select the retail base");

	struct NativeCharacterMetadata edited = *zed;
	strcpy(edited.name, "Zed Prime");
	strcpy(edited.author, "Tests");
	strcpy(edited.mask, "aku");
	strcpy(edited.engine, "acceleration");
	strcpy(edited.wheels, "off");
	strcpy(edited.mapColor, "FF8000");
	CTR_TEST_CHECK(NativeCharacterLibrary_Save(&edited) && zed == NativeCharacterLibrary_Find("zed") && strcmp(zed->name, "Zed Prime") == 0,
	               "saving publishes in place, so borrowed entry addresses stay valid");
	CTR_TEST_CHECK(FileContains(zedIni, "; kept comment") && FileContains(zedIni, "boost_short=audio/a.adpcm") &&
	               FileContains(zedIni, "name = Zed Prime") && FileContains(zedIni, "author = Tests") && FileContains(zedIni, "hi = hi.ctr") &&
	               FileContains(zedIni, "med = fallback") && FileContains(zedIni, "mask = aku") &&
	               FileContains(zedIni, "engine = acceleration"),
	               "character.ini keeps unrelated lines and records every model choice relative to the package");
	CTR_TEST_CHECK(FileContains(zedIni, "wheels = off") && FileContains(zedIni, "map_color = FF8000") &&
	               strcmp(zed->wheels, "off") == 0 && strcmp(zed->mapColor, "FF8000") == 0,
	               "wheels and the minimap colour are saved and published");
	edited.mapColor[0] = '\0';
	CTR_TEST_CHECK(NativeCharacterLibrary_Save(&edited) && !FileContains(zedIni, "map_color") && zed->mapColor[0] == '\0',
	               "an emptied minimap colour is removed to follow the base again");
	strcpy(edited.name, "bad\nname");
	CTR_TEST_CHECK(!NativeCharacterLibrary_Save(&edited) && strcmp(zed->name, "Zed Prime") == 0,
	               "invalid text is rejected without changing the published entry");

	struct NativeCharacterModels *models = NativeCharacterLibrary_ScanModels(zed);
	CTR_TEST_CHECK(models != NULL && NativeCharacterModels_Count(models) == 1 && strcmp(NativeCharacterModels_Get(models, 0), "models/med.ctr") == 0,
	               "model candidates are package-relative .ctr files, including subdirectories");
	CTR_TEST_CHECK(NativeCharacterLibrary_SetModel(zed, NATIVE_CHARACTER_MODEL_LOW, NativeCharacterModels_Get(models, 0)) &&
	               strstr(NativeCharacterLibrary_ModelPath(zed, NATIVE_CHARACTER_MODEL_LOW), "/models/med.ctr") != NULL &&
	               FileContains(zedIni, "low = models/med.ctr"),
	               "any racer model can be assigned to any racing detail");
	CTR_TEST_CHECK(!NativeCharacterModels_IsPodium(models, 0) &&
	               !NativeCharacterLibrary_SetModel(zed, NATIVE_CHARACTER_MODEL_PODIUM_WIN, NativeCharacterModels_Get(models, 0)) &&
	               NativeCharacterLibrary_ModelPath(zed, NATIVE_CHARACTER_MODEL_PODIUM_WIN) == NULL,
	               "racer models cannot be assigned to podium roles, whose fallback is the HI model");
	CTR_TEST_CHECK(!NativeCharacterLibrary_SetModel(zed, NATIVE_CHARACTER_MODEL_MED, "../escape.ctr"),
	               "model choices cannot leave the package");
	CTR_TEST_CHECK(NativeCharacterLibrary_SetModel(zed, NATIVE_CHARACTER_MODEL_LOW, NULL) &&
	               NativeCharacterLibrary_ModelPath(zed, NATIVE_CHARACTER_MODEL_LOW) == NULL,
	               "a detail can return to the retail fallback");
	NativeCharacterModels_Free(models);

	CTR_TEST_CHECK(NativeCharacterLibrary_SetActive(alpha, false) && !alpha->active && zed->active &&
	               NativeCharacterLibrary_ActiveCount() == 1 && FileContains(alphaIni, "active = off"),
	               "disabling persists OFF in the package manifest without touching other characters");
	CTR_TEST_CHECK(NativeCharacterLibrary_RefreshAssets(), "a rescan accepts saved ON/OFF preferences");
	NativeCharacterLibrary_PrepareActive(ResolveFixtureBase);
	CTR_TEST_CHECK(NativeCharacterLibrary_Find("zed")->active && !NativeCharacterLibrary_Find("alpha")->active,
	               "activation survives a rescan without promoting saved OFF entries");
	char newcomerIni[1300];
	CreatePackage(root, "newcomer", "[character]\nid=new\nname=Aardvark\nbase=crash\n", modelPath, newcomerIni, sizeof(newcomerIni));
	CTR_TEST_CHECK(NativeCharacterLibrary_RefreshAssets(), "new installations can be scanned alongside saved preferences");
	NativeCharacterLibrary_PrepareActive(ResolveFixtureBase);
	CTR_TEST_CHECK(NativeCharacterLibrary_Find("new")->active && NativeCharacterLibrary_Find("zed")->active &&
	               !NativeCharacterLibrary_Find("alpha")->active && NativeCharacterLibrary_ActiveCount() == 2 &&
	               FileContains(newcomerIni, "active = on"),
	               "a newly installed character defaults ON without changing saved choices");
	CTR_TEST_CHECK(NativeCharacterLibrary_SetActive(NativeCharacterLibrary_Find("alpha"), true) && NativeCharacterLibrary_ActiveCount() == 3,
	               "any number of characters can be enabled");

	const struct NativeCharacterMetadata *newcomer = NativeCharacterLibrary_Find("new");
	const struct NativeCharacterMetadata *parent;
	int retailID;
	CTR_TEST_CHECK(NativeCharacterLibrary_SetSkin(newcomer, "new") &&
	               !NativeCharacterLibrary_SkinParent(newcomer, &retailID, &parent),
	               "a character cannot be its own parent");
	CTR_TEST_CHECK(NativeCharacterLibrary_SetSkin(newcomer, "missing-parent") &&
	               !NativeCharacterLibrary_SkinParent(newcomer, &retailID, &parent) && FileContains(newcomerIni, "skin = missing-parent"),
	               "a missing parent leaves the saved preference unresolved");
	CTR_TEST_CHECK(NativeCharacterLibrary_SetSkin(newcomer, "zed") && FileContains(newcomerIni, "skin = zed") &&
	               NativeCharacterLibrary_SkinParent(newcomer, &retailID, &parent) && parent == NativeCharacterLibrary_Find("zed") &&
	               retailID < 0,
	               "a skin of an active custom resolves to it and persists its identity");
	CTR_TEST_CHECK(NativeCharacterLibrary_SetSkin(NativeCharacterLibrary_Find("alpha"), "new") &&
	               !NativeCharacterLibrary_SkinParent(NativeCharacterLibrary_Find("alpha"), &retailID, &parent),
	               "a skin of a skin is standalone");
	CTR_TEST_CHECK(NativeCharacterLibrary_SetActive(NativeCharacterLibrary_Find("zed"), false) &&
	               !NativeCharacterLibrary_SkinParent(newcomer, &retailID, &parent) &&
	               NativeCharacterLibrary_SetActive(NativeCharacterLibrary_Find("zed"), true) &&
	               NativeCharacterLibrary_SkinParent(newcomer, &retailID, &parent),
	               "a skin of an inactive parent is standalone until the parent returns");
	CTR_TEST_CHECK(NativeCharacterLibrary_SetSkin(newcomer, "polar") && NativeCharacterLibrary_SkinParent(newcomer, &retailID, &parent) &&
	               retailID == 0 && parent == NULL,
	               "a retail name resolves through the base resolver");
	CTR_TEST_CHECK(NativeCharacterLibrary_RefreshAssets(), "skins can be rescanned");
	NativeCharacterLibrary_PrepareActive(ResolveFixtureBase);
	newcomer = NativeCharacterLibrary_Find("new");
	CTR_TEST_CHECK(strcmp(newcomer->skinOf, "polar") == 0 && NativeCharacterLibrary_SkinParent(newcomer, &retailID, &parent),
	               "the skin choice survives a rescan");
	CTR_TEST_CHECK(NativeCharacterLibrary_SetSkin(newcomer, "") && !FileContains(newcomerIni, "skin =") &&
	               !NativeCharacterLibrary_SkinParent(newcomer, &retailID, &parent) &&
	               NativeCharacterLibrary_SetSkin(NativeCharacterLibrary_Find("alpha"), ""),
	               "an empty choice makes the character standalone and drops the key");
	NativeCharacterLibrary_Delete(NativeCharacterLibrary_Find("new"));
	NativeCharacterLibrary_PrepareActive(ResolveFixtureBase);
	NativeCharacterLibrary_SetActive(NativeCharacterLibrary_Find("zed"), true);
	char moved[1400];
	snprintf(moved, sizeof(moved), "%s.moved", zedIni);
	if (!SDL_RenamePath(zedIni, moved)) { CtrTest_Bail("cannot move the save-failure fixture"); }
	CTR_TEST_CHECK(!NativeCharacterLibrary_SetActive(NativeCharacterLibrary_Find("zed"), false) && NativeCharacterLibrary_Find("zed")->active,
	               "a failed preference write preserves the published active state");
	if (!SDL_RenamePath(moved, zedIni)) { CtrTest_Bail("cannot restore the save-failure fixture"); }

	struct NativeCharacterMetadata outside = *NativeCharacterLibrary_Find("alpha");
	strcpy(outside.directory, root);
	CTR_TEST_CHECK(!NativeCharacterLibrary_Delete(&outside), "only an installed entry's own package can be deleted");
	CTR_TEST_CHECK(NativeCharacterLibrary_Delete(NativeCharacterLibrary_Find("alpha")) && NativeCharacterLibrary_Count() == 1 &&
	               NativeCharacterLibrary_Find("alpha") == NULL && !SDL_GetPathInfo(alphaIni, NULL),
	               "deleting removes the package with its subdirectories and rescans");
	NativeCharacterLibrary_Delete(NativeCharacterLibrary_Find("zed"));
	s_characterRoot = NULL;
	NativeCharacterLibrary_Shutdown();
}

static void TestModelRole(const char *directory)
{
	char racerPath[1200], posePath[1200];
	unsigned char pose[CHARACTER_FIXTURE_MODEL_BYTES];
	snprintf(racerPath, sizeof(racerPath), "%smodel.ctr", directory);
	snprintf(posePath, sizeof(posePath), "%spose.ctr", directory);
	CharacterModelFixture_Build(pose, 0, true);
	CtrTest_WriteFile(posePath, pose, sizeof(pose));
	CTR_TEST_CHECK(!NativeCharacterModel_IsPodiumPose(racerPath) && NativeCharacterModel_IsPodiumPose(posePath),
	               "racer models carry no model ID while podium poses keep their dance model's");
	remove(posePath);
	snprintf(posePath, sizeof(posePath), "%smissing.ctr", directory);
	CTR_TEST_CHECK(!NativeCharacterModel_IsPodiumPose(posePath), "an unreadable file is not a podium pose");
}

int main(int argc, char **argv)
{
	/* Optional local check: ordinary CTest runs never need game assets. */
	if (argc == 3 && strcmp(argv[1], "--check-file") == 0)
	{
		struct NativeExternalFile *file = NativeExternalFile_Open(argv[2]);
		if (file == NULL)
		{
			CtrTest_Bail("could not open the requested model");
		}
		size_t capacity = NativeExternalFile_SectorBytes(file);
		void *buffer = malloc(capacity);
		CTR_TEST_CHECK(buffer != NULL && NativeCharacterModel_Read(file, buffer, capacity), "the requested model is valid");
		free(buffer);
		NativeExternalFile_Close(file);
		return CtrTest_Summary();
	}
	CTR_TEST_SECTION("character model envelope");
	unsigned char model[CHARACTER_FIXTURE_MODEL_BYTES];
	CharacterModelFixture_Build(model, 0, false);
	CTR_TEST_CHECK(NativeCharacterModel_Validate(model, sizeof(model)), "a bounded group and relocated header are accepted");
	CTR_TEST_CHECK(!NativeCharacterModel_Validate(model, sizeof(model) - 1), "a truncated relocation table is rejected");
	model[4 + 18] = 0;
	CTR_TEST_CHECK(!NativeCharacterModel_Validate(model, sizeof(model)), "a model without headers is rejected");
	model[4 + 18] = 2;
	CTR_TEST_CHECK(!NativeCharacterModel_Validate(model, sizeof(model)), "headers extending into the pointer map are rejected");
	model[4 + 18] = 1;
	CtrTest_PutLE32(model + 4 + 20, 25);
	CTR_TEST_CHECK(!NativeCharacterModel_Validate(model, sizeof(model)), "unaligned headers are rejected");
	CtrTest_PutLE32(model + 4 + 20, 24);
	CtrTest_PutLE32(model + 8 + 24 + 64, 0);
	CTR_TEST_CHECK(!NativeCharacterModel_Validate(model, sizeof(model)), "the header pointer must be included in the relocation table");

	TestModelData();

	CTR_TEST_SECTION("character model file");
	char directory[1024], path[1200];
	CtrTestScratch_Open(directory, sizeof(directory), "test-character-model", "model.ctr");
	snprintf(path, sizeof(path), "%smodel.ctr", directory);
	CtrTest_PutLE32(model + 8 + 24 + 64, 20);
	FILE *stream = fopen(path, "wb");
	if (stream == NULL || fwrite(model, 1, sizeof(model), stream) != sizeof(model) || fclose(stream) != 0)
	{
		CtrTest_Bail("could not write model fixture");
	}
	struct NativeExternalFile *file = NativeExternalFile_Open(path);
	unsigned char buffer[2048];
	CTR_TEST_CHECK(file != NULL && NativeExternalFile_Size(file) == sizeof(model), "a model can be opened from a local directory");
	CTR_TEST_CHECK(!NativeCharacterModel_Read(file, buffer, sizeof(buffer) - 1), "an undersized destination is rejected");
	CTR_TEST_CHECK(NativeCharacterModel_Read(file, buffer, sizeof(buffer)), "a valid model can be read");
	CTR_TEST_CHECK(memcmp(model, buffer, sizeof(model)) == 0 && buffer[sizeof(buffer) - 1] == 0, "the source bytes and zero padding are preserved");
	NativeExternalFile_Close(file);
	TestModelRole(directory);
	TestCharacterMetadata(directory, path);
	TestCharacterManagement(directory, path);
	CtrTestScratch_Remove("test-character-model", "model.ctr");
	return CtrTest_Summary();
}
