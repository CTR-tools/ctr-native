#include <shared/ctr_test_scratch.h>
#include <platform/custom-characters/native_character_model.c>
#include <platform/graphics/native_vram_extension.c>
#include <platform/custom-characters/native_character_textures.c>
#include <platform/custom-tracks/native_track_validate.c>
#include <platform/custom-characters/native_character_library.c>
#include <platform/custom-characters/native_character_import.c>
#include "character_import_fixture.h"

static void CharacterImportTest_Discovery(const char *root)
{
	CTR_TEST_SECTION("character detection, review and publication");
	char work[NATIVE_CHARACTER_PATH_BYTES], assets[NATIVE_CHARACTER_PATH_BYTES];
	CharacterImport_Path(work, root, "character-work");
	CharacterImport_Path(assets, root, "character-assets");
	SDL_CreateDirectory(work);
	SDL_CreateDirectory(assets);
	CharacterImportFixture_WriteRetail(work);
	SDL_AtomicInt cancel = {0};
	struct NativeCharacterImport *batch = NativeCharacterImport_Create(TestRetailSource);
	CTR_TEST_CHECK(NativeCharacterImport_DiscoverRetailSlots(batch, work, "Unchanged", &cancel) == LNG_RESULT_OK &&
	               NativeCharacterImport_Count(batch) == 0, "unchanged models produce no custom characters and do not block other detectors");
	NativeCharacterImport_Destroy(batch);
	CharacterImportFixture_WriteChanged(work);
	batch = NativeCharacterImport_Create(TestRetailSource);
	CTR_TEST_CHECK(NativeCharacterImport_DiscoverRetailSlots(batch, work, "Example", &cancel) == LNG_RESULT_OK &&
	               NativeCharacterImport_Count(batch) == 2, "changed variants are grouped by source character, independent of track discovery");
	const struct NativeCharacterImportCandidate *first = NativeCharacterImport_Get(batch, 0);
	const struct NativeCharacterImportCandidate *second = NativeCharacterImport_Get(batch, 1);
	if (first == NULL || second == NULL) { CtrTest_Bail("character fixtures were not discovered"); }
	CTR_TEST_CHECK(strcmp(first->metadata.base, "crash") == 0 && strstr(first->metadata.models[NATIVE_CHARACTER_MODEL_MED], "/models/med.ctr") != NULL &&
	               strcmp(first->metadata.models[NATIVE_CHARACTER_MODEL_HI], first->metadata.models[NATIVE_CHARACTER_MODEL_MED]) == 0 &&
	               strcmp(first->metadata.models[NATIVE_CHARACTER_MODEL_LOW], first->metadata.models[NATIVE_CHARACTER_MODEL_MED]) == 0,
	               "a MED-only replacement uses MED for HI and LOW rather than the retail fallback");
	CTR_TEST_CHECK(strcmp(second->metadata.base, "polar") == 0 && strstr(second->metadata.models[NATIVE_CHARACTER_MODEL_HI], "/models/hi.ctr") != NULL &&
	               strcmp(second->metadata.models[NATIVE_CHARACTER_MODEL_MED], second->metadata.models[NATIVE_CHARACTER_MODEL_HI]) == 0 &&
	               strcmp(second->metadata.models[NATIVE_CHARACTER_MODEL_LOW], second->metadata.models[NATIVE_CHARACTER_MODEL_HI]) == 0,
	               "missing details default to the highest-quality imported model");
	CTR_TEST_CHECK(strstr(second->metadata.models[NATIVE_CHARACTER_MODEL_PODIUM_WIN], "/models/podium_win.ctr") != NULL &&
	               strstr(second->metadata.models[NATIVE_CHARACTER_MODEL_PODIUM_WIN_2], "/models/podium_win_2.ctr") != NULL &&
	               first->metadata.models[NATIVE_CHARACTER_MODEL_PODIUM_WIN][0] == '\0',
	               "changed podium poses are imported for each VRAM variant; unchanged ones fall back to HI");
	char duplicate[2][NATIVE_CHARACTER_PATH_BYTES];
	SDL_PathInfo duplicateInfo;
	CharacterImport_Path(duplicate[0], second->metadata.directory, "models/low.ctr");
	CharacterImport_Path(duplicate[1], second->metadata.directory, "models/podium_lose_2.ctr");
	CTR_TEST_CHECK(strstr(second->metadata.models[NATIVE_CHARACTER_MODEL_PODIUM_LOSE], "/models/podium_lose.ctr") != NULL &&
	               strcmp(second->metadata.models[NATIVE_CHARACTER_MODEL_PODIUM_LOSE_2], second->metadata.models[NATIVE_CHARACTER_MODEL_PODIUM_LOSE]) == 0 &&
	               !SDL_GetPathInfo(duplicate[0], &duplicateInfo) && !SDL_GetPathInfo(duplicate[1], &duplicateInfo),
	               "byte-identical racing and podium variants share one imported file");
	CTR_TEST_CHECK(strcmp(first->metadata.mask, "aku") == 0 && strcmp(first->metadata.engine, "speed") == 0 &&
	               strcmp(second->metadata.mask, "aku") == 0 && strcmp(second->metadata.engine, "speed") == 0,
	               "mask and engine start from the source character's retail defaults");
	CTR_TEST_CHECK(strcmp(first->metadata.name, "Example crash") == 0 && first->metadata.shortName[0] == '\0' &&
	               strncmp(first->metadata.identity, "character:", 10) == 0 &&
	               strncmp(strrchr(first->metadata.directory, '/'), "/crash-", 7) == 0,
	               "an unrenamed character keeps the default name and is keyed by its source slot");
	CTR_TEST_CHECK(strcmp(second->metadata.name, "HATSUNE MIKU") == 0 && strcmp(second->metadata.shortName, "N. MIKU!") == 0,
	               "renamed display names are taken from the patched language file");
	CTR_TEST_CHECK(strcmp(second->metadata.identity, first->metadata.identity) != 0 &&
	               strncmp(strrchr(second->metadata.directory, '/'), "/n-miku-", 8) == 0,
	               "the package directory uses the normalized custom short name, and other models another identity");
	char identity[NATIVE_CHARACTER_TEXT_BYTES];
	SDL_strlcpy(identity, first->metadata.identity, sizeof(identity));
	struct NativeCharacterImportFields fields = {"Edited", "ED", "Author", "papu", "uka", "max", "off", "FF8000", "polar"};
	CTR_TEST_CHECK(NativeCharacterImport_Update(batch, 0, &fields, true) &&
	               strcmp(first->metadata.identity, identity) == 0 && strcmp(first->metadata.base, "papu") == 0 &&
	               strcmp(first->metadata.mask, "uka") == 0 && strcmp(first->metadata.engine, "max") == 0 &&
	               strcmp(first->metadata.skinOf, "polar") == 0 && first->sourceID == 0,
	               "review saves the skin and other fields without changing stable identity or source grouping");
	fields.skinOf = "custom:parent";
	CTR_TEST_CHECK(NativeCharacterImport_Update(batch, 0, &fields, true) && strcmp(first->metadata.skinOf, "custom:parent") == 0,
	               "review accepts a custom parent identity");
	fields.skinOf = "";
	CTR_TEST_CHECK(NativeCharacterImport_Update(batch, 0, &fields, true) && first->metadata.skinOf[0] == '\0',
	               "review can make a skin standalone again");
	fields.skinOf = "polar";
	CTR_TEST_CHECK(NativeCharacterImport_Update(batch, 0, &fields, true), "review can restore the retail parent");
	fields = (struct NativeCharacterImportFields){"Bad\nName", "", "", "polar", "aku", "speed", "", "", ""};
	CTR_TEST_CHECK(!NativeCharacterImport_Update(batch, 0, &fields, true) &&
	               strcmp(first->metadata.name, "Edited") == 0 && strcmp(first->metadata.mask, "uka") == 0,
	               "invalid review edits preserve the prepared metadata");
	char overlong[NATIVE_CHARACTER_TEXT_BYTES + 1] = {0};
	memset(overlong, 'x', sizeof(overlong) - 1);
	/* Proof against copying with silent truncation: the stored name must not change. */
	fields.name = overlong;
	CTR_TEST_CHECK(!NativeCharacterImport_Update(batch, 0, &fields, true) &&
	               strcmp(first->metadata.name, "Edited") == 0, "review rejects text longer than the manifest field");
	CTR_TEST_CHECK(NativeCharacterImport_SetModel(batch, 0, NATIVE_CHARACTER_MODEL_HI, "models/med.ctr") &&
	               strcmp(first->metadata.models[NATIVE_CHARACTER_MODEL_HI], first->metadata.models[NATIVE_CHARACTER_MODEL_MED]) == 0,
	               "import review can assign one available model to independent detail levels");
	CTR_TEST_CHECK(!NativeCharacterImport_SetModel(batch, 0, NATIVE_CHARACTER_MODEL_HI, "../outside.ctr") &&
	               !NativeCharacterImport_SetModel(batch, 0, NATIVE_CHARACTER_MODEL_HI, "missing.ctr") &&
	               strcmp(first->metadata.models[NATIVE_CHARACTER_MODEL_HI], first->metadata.models[NATIVE_CHARACTER_MODEL_MED]) == 0,
	               "invalid review model choices preserve the existing selection");
	CTR_TEST_CHECK(NativeCharacterImport_SetModel(batch, 0, NATIVE_CHARACTER_MODEL_HI, NULL) && first->metadata.models[NATIVE_CHARACTER_MODEL_HI][0] == '\0',
	               "import review can independently restore the retail fallback");
	CTR_TEST_CHECK(!NativeCharacterImport_SetModel(batch, 1, NATIVE_CHARACTER_MODEL_HI, "models/podium_win.ctr") &&
	               !NativeCharacterImport_SetModel(batch, 1, NATIVE_CHARACTER_MODEL_PODIUM_LOSE, "models/hi.ctr") &&
	               NativeCharacterImport_SetModel(batch, 1, NATIVE_CHARACTER_MODEL_PODIUM_LOSE, "models/podium_win.ctr"),
	               "racing details take racer models and podium roles take podium poses");
	CTR_TEST_CHECK(NativeCharacterImport_SetAnimation(batch, 0, NATIVE_CHARACTER_ANIMATION_JUMP, NATIVE_CHARACTER_SOURCE_FALLBACK) &&
	               !NativeCharacterImport_SetAnimation(batch, 0, NATIVE_CHARACTER_ANIMATION_TURN, NATIVE_CHARACTER_SOURCES) &&
	               first->metadata.animations[NATIVE_CHARACTER_ANIMATION_JUMP] == NATIVE_CHARACTER_SOURCE_FALLBACK &&
	               first->metadata.animations[NATIVE_CHARACTER_ANIMATION_TURN] == NATIVE_CHARACTER_SOURCE_CUSTOM,
	               "import review chooses each animation's source and rejects unknown sources");
	CTR_TEST_CHECK(NativeCharacterImport_SetVoices(batch, 0, NATIVE_CHARACTER_SOURCE_CUSTOM, true) &&
	               !NativeCharacterImport_SetVoices(batch, 0, NATIVE_CHARACTER_SOURCES, false) &&
	               first->metadata.voices == NATIVE_CHARACTER_SOURCE_CUSTOM && first->metadata.muteMissingVoices,
	               "import review chooses the voice source and silence for missing voices");
	struct NativeCharacterMetadata *snapshot = malloc(sizeof(*snapshot));
	if (snapshot == NULL) { CtrTest_Bail("cannot allocate metadata snapshot"); }
	CTR_TEST_CHECK(NativeCharacterLibrary_ReadMetadata(first->metadata.directory, snapshot) &&
	               strcmp(snapshot->name, "Edited") == 0 && snapshot->models[NATIVE_CHARACTER_MODEL_HI][0] == '\0' && snapshot->models[NATIVE_CHARACTER_MODEL_MED][0] != '\0' &&
	               strcmp(snapshot->mask, "uka") == 0 && strcmp(snapshot->engine, "max") == 0 && strcmp(snapshot->skinOf, "polar") == 0 &&
	               snapshot->animations[NATIVE_CHARACTER_ANIMATION_JUMP] == NATIVE_CHARACTER_SOURCE_FALLBACK &&
	               snapshot->animations[NATIVE_CHARACTER_ANIMATION_BUMP] == NATIVE_CHARACTER_SOURCE_CUSTOM &&
	               snapshot->voices == NATIVE_CHARACTER_SOURCE_CUSTOM && snapshot->muteMissingVoices,
	               "prepared manifests round trip through the library owner with explicit missing-detail fallback");
	CTR_TEST_CHECK(strcmp(snapshot->wheels, "off") == 0 && strcmp(snapshot->mapColor, "FF8000") == 0,
	               "the reviewed wheels and minimap colour are written to the manifest and read back");
	CharacterImport_Path(snapshot->iconPixels, snapshot->directory, "icon/pixels.bin");
	CharacterImport_Path(snapshot->iconClut, snapshot->directory, "icon/palette.bin");
	CharacterImport_Path(snapshot->shortVoices[1], snapshot->directory, "audio/hurt_short.sfx");
	CharacterImport_Path(snapshot->xaVoices[NATIVE_CHARACTER_XA_VOICES - 1], snapshot->directory, "audio/attack_2.xa");
	CTR_TEST_CHECK(NativeCharacterLibrary_WriteImportManifest(snapshot), "import manifests support optional portrait and voice resources");
	CTR_TEST_CHECK(NativeCharacterLibrary_ReadMetadata(first->metadata.directory, snapshot) &&
	               strstr(snapshot->iconPixels, "/icon/pixels.bin") != NULL &&
	               strstr(snapshot->iconClut, "/icon/palette.bin") != NULL &&
	               strstr(snapshot->shortVoices[1], "/audio/hurt_short.sfx") != NULL &&
	               strstr(snapshot->xaVoices[NATIVE_CHARACTER_XA_VOICES - 1], "/audio/attack_2.xa") != NULL,
	               "optional portrait and voice paths round trip as package-relative resources");
	CTR_TEST_CHECK(NativeCharacterLibrary_WriteImportManifest(&first->metadata), "the review snapshot can restore its staged metadata");
	free(snapshot);
	CTR_TEST_CHECK(NativeCharacterImport_Preflight(batch, assets) == LNG_RESULT_OK &&
	               NativeCharacterImport_Publish(batch, &cancel) == LNG_RESULT_OK,
	               "character-only publication does not require a selected track");
	CTR_TEST_CHECK(NativeCharacterImport_Preflight(batch, assets) == LNG_EXPANDED_CONTENT_CHARACTER_CONFLICT,
	               "an existing character destination cannot be overwritten");
	CTR_TEST_CHECK(NativeCharacterImport_Rollback(batch), "character rollback returns published packages to review staging");
	char relocated[NATIVE_CHARACTER_PATH_BYTES], manifest[NATIVE_CHARACTER_PATH_BYTES], duplicateManifest[NATIVE_CHARACTER_PATH_BYTES];
	CharacterImport_Path(relocated, assets, "characters/renamed-installation");
	SDL_CreateDirectory(relocated);
	CharacterImport_Path(manifest, first->metadata.directory, "character.ini");
	CharacterImport_Path(duplicateManifest, relocated, "character.ini");
	CTR_TEST_CHECK(SDL_CopyFile(manifest, duplicateManifest) &&
	               NativeCharacterImport_Preflight(batch, assets) == LNG_EXPANDED_CONTENT_CHARACTER_CONFLICT,
	               "identity collisions are rejected even when an installed package has a different directory name");
	NativeCharacterImport_ExcludeInstalled(batch, assets);
	CTR_TEST_CHECK(first->installed && !first->included && NativeCharacterImport_Get(batch, 1)->included &&
	               NativeCharacterImport_Preflight(batch, assets) == LNG_RESULT_OK,
	               "leaving out the installed characters lets the others be imported");
	batch->items[0].candidate.included = true;
	char content[NATIVE_CHARACTER_TEXT_BYTES];
	struct NativeCharacterMetadata *other = &batch->items[1].candidate.metadata;
	SDL_strlcpy(content, other->identity, sizeof(content));
	NativeExternalFile_RemoveTree(relocated);
	SDL_strlcpy(other->identity, batch->items[0].candidate.metadata.identity, sizeof(other->identity));
	batch->items[1].candidate.included = true;
	CTR_TEST_CHECK(NativeCharacterImport_Preflight(batch, assets) == LNG_EXPANDED_CONTENT_CHARACTER_CONFLICT, "one character cannot be installed twice");
	SDL_strlcpy(other->identity, content, sizeof(other->identity));
	SDL_SetAtomicInt(&cancel, 1);
	CTR_TEST_CHECK(NativeCharacterImport_Publish(batch, &cancel) == LNG_EXPANDED_PATCH_CANCELLED &&
	               NativeCharacterImport_Rollback(batch), "cancellation before publication preserves the staged character packages");
	SDL_SetAtomicInt(&cancel, 0);
	struct NativeCharacterImport *again = NativeCharacterImport_Create(TestRetailSource);
	CTR_TEST_CHECK(NativeCharacterImport_DiscoverRetailSlots(again, work, "Renamed Patch", &cancel) == LNG_RESULT_OK &&
	               strcmp(NativeCharacterImport_Get(again, 0)->metadata.identity, identity) == 0,
	               "renaming the patch file does not change a detected character's identity");
	NativeCharacterImport_Destroy(again);
	char changed[NATIVE_CHARACTER_PATH_BYTES];
	CharacterImport_Path(changed, work, "patched/models/cutscenes2.vrm");
	CtrTest_WriteFile(changed, "RETEXTURED", 10);
	again = NativeCharacterImport_Create(TestRetailSource);
	CTR_TEST_CHECK(NativeCharacterImport_DiscoverRetailSlots(again, work, "Retextured", &cancel) == LNG_RESULT_OK &&
	               NativeCharacterImport_Count(again) == 2 &&
	               NativeCharacterImport_Get(again, 1)->metadata.models[NATIVE_CHARACTER_MODEL_PODIUM_WIN][0] == '\0',
	               "podium poses are not imported when the patch retextures the cutscene VRAM");
	NativeCharacterImport_Destroy(again);
	CharacterImport_Path(changed, work, "patched/models/racers/hi/polar.ctr");
	CtrTest_WriteFile(changed, "invalid", 7);
	again = NativeCharacterImport_Create(TestRetailSource);
	CTR_TEST_CHECK(NativeCharacterImport_DiscoverRetailSlots(again, work, "Broken", &cancel) == LNG_RESULT_OK &&
	               NativeCharacterImport_Count(again) == 2 &&
	               strstr(NativeCharacterImport_Get(again, 1)->metadata.models[NATIVE_CHARACTER_MODEL_HI], "/models/low.ctr") != NULL,
	               "an invalid changed model is not imported; its role reuses the character's best valid model");
	NativeCharacterImport_Destroy(again);
	NativeCharacterImport_Destroy(batch);
}

static void CharacterImportTest_Record(unsigned char *out, const char *name, uint32_t sector, uint32_t size, bool directory)
{
	size_t length = strlen(name);
	out[0] = (unsigned char)(34 + length + (length % 2 == 0));
	out[25] = directory ? 2 : 0;
	out[32] = (unsigned char)length;
	memcpy(out + 33, name, length);
	CtrTest_PutLE32(out + 2, sector); CtrTest_PutLE32(out + 10, size);
}

static void CharacterImportTest_CharacterResources(const char *root)
{
	CTR_TEST_SECTION("portrait bounds and channel-isolated character XA");
	unsigned char icon[64] = {0}, pixels[CHARACTER_IMPORT_ICON_BYTES], palette[CHARACTER_IMPORT_PALETTE_BYTES];
	CtrTest_PutLE32(icon + 16, 32);
	icon[24] = icon[30] = NATIVE_CHARACTER_ICON_WIDTH - 1;
	icon[29] = icon[31] = NATIVE_CHARACTER_ICON_HEIGHT - 1;
	icon[22] = 0x80; icon[23] = 6; /* CLUT at (0,26). */
	enum { WIDTH = 32, HEIGHT = 27, BLOCK = 20 + WIDTH * HEIGHT * 2 };
	unsigned char vrm[4 + 4 + BLOCK + 4] = {0};
	CtrTest_PutLE32(vrm, 0x20); CtrTest_PutLE32(vrm + 4, BLOCK);
	vrm[8 + 16] = WIDTH; vrm[8 + 18] = HEIGHT;
	vrm[28] = 0x12; vrm[28 + 26 * WIDTH * 2] = 0x34;
	CTR_TEST_CHECK(CharacterResource_ReadIcon(icon, 32, vrm, sizeof(vrm), 0, pixels, palette) && pixels[0] == 0x12 && palette[0] == 0x34,
	               "portrait pixels and palette are read through descriptor coordinates rather than global byte differences");
	memcpy(icon + 32, icon, 32);
	CTR_TEST_CHECK(CharacterResource_Icon(icon, sizeof(icon), 0) == NULL,
	               "ambiguous portrait descriptors are not guessed");
	vrm[8 + 16] = 4;
	CTR_TEST_CHECK(!CharacterResource_ReadIcon(icon, 32, vrm, sizeof(vrm), 0, pixels, palette),
	               "portraits extending beyond a VRM image are rejected");
	vrm[8 + 16] = WIDTH;
	CTR_TEST_CHECK(!CharacterResource_ReadIcon(icon, 32, vrm, sizeof(vrm) - 8, 0, pixels, palette),
	               "truncated VRM images cannot be sampled");
	CTR_TEST_CHECK(CharacterResource_VoiceID(10, 0) == 200 && CharacterResource_VoiceID(10, 2) == 192 &&
	               CharacterResource_VoiceID(10, 15) == 205 && CharacterResource_VoiceID(6, 15) == 129 &&
	               CharacterResource_VoiceID(7, 0) == 133 && CharacterResource_VoiceID(6, NATIVE_CHARACTER_XA_VOICES) < 0,
	               "XA roles retain Roo's non-linear order and skip the unused placement lines");
	unsigned char image[28 * PATCH_DISC_RAW_BYTES] = {0};
	for (int sector = 0; sector < 28; sector++)
	{
		unsigned char *p = image + sector * PATCH_DISC_RAW_BYTES;
		memset(p + 1, 255, 10); p[15] = 2;
	}
	unsigned char *pvd = image + 16 * PATCH_DISC_RAW_BYTES + PATCH_DISC_DATA_OFFSET;
	pvd[0] = 1; pvd[6] = 1; memcpy(pvd + 1, "CD001", 5);
	CharacterImportTest_Record(pvd + 156, "", 20, PATCH_DISC_DATA_BYTES, true);
	CharacterImportTest_Record(image + 20 * PATCH_DISC_RAW_BYTES + PATCH_DISC_DATA_OFFSET, "XA", 21, PATCH_DISC_DATA_BYTES, true);
	CharacterImportTest_Record(image + 21 * PATCH_DISC_RAW_BYTES + PATCH_DISC_DATA_OFFSET, "ENG", 22, PATCH_DISC_DATA_BYTES, true);
	CharacterImportTest_Record(image + 22 * PATCH_DISC_RAW_BYTES + PATCH_DISC_DATA_OFFSET, "GAME", 23, PATCH_DISC_DATA_BYTES, true);
	CharacterImportTest_Record(image + 23 * PATCH_DISC_RAW_BYTES + PATCH_DISC_DATA_OFFSET, "S01.XA;1", 24, 4 * 2336, false);
	for (int sector = 24; sector < 28; sector++)
	{
		unsigned char *p = image + sector * PATCH_DISC_RAW_BYTES;
		p[16] = p[20] = 1; p[17] = p[21] = (unsigned char)(sector % 2 + 1);
		p[18] = p[22] = 0x64; p[24] = (unsigned char)sector;
	}
	char disc[NATIVE_CHARACTER_PATH_BYTES]; CharacterImport_Path(disc, root, "character-xa.bin");
	CtrTest_WriteFile(disc, image, sizeof(image));
	unsigned char xnf[76] = {0};
	memcpy(xnf, "XINF", 4); CtrTest_PutLE32(xnf + 4, 102); CtrTest_PutLE32(xnf + 8, 3);
	CtrTest_PutLE32(xnf + 12, 1); CtrTest_PutLE32(xnf + 16, 1); CtrTest_PutLE32(xnf + 52, 1);
	xnf[72] = 1; xnf[73] = 1; xnf[74] = 3;
	SDL_AtomicInt cancel = {0};
	struct CharacterResourceXA clip = CharacterResource_ReadXA(disc, xnf, sizeof(xnf), 0, &cancel);
	CTR_TEST_CHECK(clip.size == 2 * PATCH_DISC_RAW_BYTES && clip.bytes[24] == 24 && clip.bytes[PATCH_DISC_RAW_BYTES + 24] == 26,
	               "XA import isolates the selected channel and obeys the XNF raw-sector limit");
	if (clip.bytes == NULL) { CtrTest_Bail("XA fixture was not admitted"); }
	struct CharacterResourceXA relocated = {.size = clip.size + PATCH_DISC_RAW_BYTES};
	relocated.bytes = calloc(1, relocated.size);
	if (relocated.bytes == NULL) { CtrTest_Bail("cannot allocate relocated XA fixture"); }
	memcpy(relocated.bytes, clip.bytes, clip.size);
	relocated.bytes[12] = 17; relocated.bytes[17] = 3; relocated.bytes[21] = 3;
	CTR_TEST_CHECK(CharacterResource_XAEqual(&clip, &relocated),
	               "unchanged voice content is not imported just because its disc position, channel or trailing padding changed");
	relocated.bytes[24] ^= 1;
	CTR_TEST_CHECK(!CharacterResource_XAEqual(&clip, &relocated), "changed audio content is detected independently of padding");
	free(relocated.bytes);
	free(clip.bytes);
	CTR_TEST_CHECK(NativeXA_TrackEntry(xnf, 75, 2, 0) == NULL && NativeXA_TrackEntry(xnf, sizeof(xnf), 2, 1) == NULL,
	               "runtime and importer reject truncated and out-of-range XNF entries");
	struct NativeXATable table;
	uint32_t first, count;
	CTR_TEST_CHECK(NativeXA_Parse(xnf, sizeof(xnf), &table) == NATIVE_XA_OK &&
	               NativeXA_Category(&table, 2, &first, &count) == NATIVE_XA_OK && first == 0 && count == 1,
	               "shared XNF parser supplies the validated category to asset checks");
	CtrTest_PutLE32(xnf + 64, UINT32_MAX);
	CTR_TEST_CHECK(NativeXA_Category(&table, 2, &first, &count) == NATIVE_XA_RANGE &&
	               NativeXA_TrackEntry(xnf, sizeof(xnf), 2, 0) == NULL,
	               "asset validation and playback reject an overflowing category range");
	CtrTest_PutLE32(xnf + 64, 0);
	CtrTest_PutLE32(xnf + 12, UINT32_MAX);
	CTR_TEST_CHECK(NativeXA_Parse(xnf, sizeof(xnf), &table) == NATIVE_XA_POSITIONS,
	               "the shared parser identifies a truncated position table");
	CtrTest_PutLE32(xnf + 12, 1);
	CTR_TEST_CHECK(NativeXA_Parse(xnf, sizeof(xnf) - 1, &table) == NATIVE_XA_ENTRIES,
	               "the shared parser identifies a truncated track table");
	xnf[74] = 5;
	clip = CharacterResource_ReadXA(disc, xnf, sizeof(xnf), 0, &cancel);
	CTR_TEST_CHECK(clip.bytes == NULL, "XA import does not read beyond the referenced ISO file");
	xnf[74] = 3; SDL_SetAtomicInt(&cancel, 1);
	clip = CharacterResource_ReadXA(disc, xnf, sizeof(xnf), 0, &cancel);
	CTR_TEST_CHECK(clip.bytes == NULL, "cancellation releases a partially extracted XA voice");
	SDL_SetAtomicInt(&cancel, 0);
	struct CharacterResourceXACache cache[NATIVE_CHARACTER_XA_VOICES] = {0};
	const struct CharacterResourceVoices retailVoices = {0, -1};
	CTR_TEST_CHECK(CharacterResource_VoicesChanged(disc, disc, xnf, sizeof(xnf), xnf, sizeof(xnf), &retailVoices, &cancel, cache) == 0,
	               "an unchanged voice set retains retail fallback instead of bundling an unrelated source voice");
	const struct CharacterResourceVoices appendedVoices = {0, 0};
	for (int role = 0; role < NATIVE_CHARACTER_XA_VOICES; role++) { free(cache[role].clip.bytes); cache[role] = (struct CharacterResourceXACache){0}; }
	CTR_TEST_CHECK(CharacterResource_VoicesChanged(disc, disc, xnf, sizeof(xnf), xnf, sizeof(xnf), &appendedVoices, &cancel, cache) == 1,
	               "a character the patch appended always brings its voice lines");
	CharacterResource_FreeXACache(cache);
	memset(cache, 0, sizeof(cache));
	char patchedDisc[NATIVE_CHARACTER_PATH_BYTES]; CharacterImport_Path(patchedDisc, root, "character-xa-patched.bin");
	image[24 * PATCH_DISC_RAW_BYTES + 24] ^= 1;
	CtrTest_WriteFile(patchedDisc, image, sizeof(image));
	CTR_TEST_CHECK(CharacterResource_VoicesChanged(disc, patchedDisc, xnf, sizeof(xnf), xnf, sizeof(xnf), &retailVoices, &cancel, cache) == 1,
	               "one changed audio role admits the voice set for complete semantic-role extraction");
	CTR_TEST_CHECK(cache[0].read && cache[0].clip.bytes != NULL && cache[0].clip.bytes[24] == (unsigned char)(24 ^ 1),
	               "the changed patched clip is retained for publication rather than read twice");
	CharacterResource_FreeXACache(cache);
}

static void CharacterImportTest_WritePackage(const char *package, bool manifest, bool model)
{
	static const char ini[] = "[character]\nid = folder:test\nname = Folder Racer\nbase = crash\n[assets]\nhi = models/hi.ctr\n";
	char path[NATIVE_CHARACTER_PATH_BYTES];
	SDL_CreateDirectory(package);
	if (manifest && CharacterImport_Path(path, package, "character.ini")) { CtrTest_WriteFile(path, ini, sizeof(ini) - 1); }
	if (model)
	{
		CharacterImport_Path(path, package, "models");
		SDL_CreateDirectory(path);
		CharacterImportFixture_WriteModel(package, "models/hi.ctr", 7);
	}
	CharacterImport_Path(path, package, "audio");
	SDL_CreateDirectory(path);
	CharacterImport_Path(path, package, "audio/notes.txt");
	CtrTest_WriteFile(path, "x", 1);
}

static void CharacterImportTest_Folder(const char *root)
{
	CTR_TEST_SECTION("character folder packages");
	char work[NATIVE_CHARACTER_PATH_BYTES], assets[NATIVE_CHARACTER_PATH_BYTES], package[NATIVE_CHARACTER_PATH_BYTES];
	char path[NATIVE_CHARACTER_PATH_BYTES];
	SDL_AtomicInt cancel = {0};
	SDL_PathInfo info;
	CharacterImport_Path(work, root, "folder-work");
	CharacterImport_Path(assets, root, "folder-assets");
	CharacterImport_Path(package, root, "folder-racer");
	SDL_CreateDirectory(work);
	SDL_CreateDirectory(assets);
	CharacterImportTest_WritePackage(package, true, true);
	struct NativeCharacterImport *batch = NativeCharacterImport_Create(TestRetailSource);
	CTR_TEST_CHECK(NativeCharacterImport_AddFolder(batch, work, package, "folder-racer", &cancel) == LNG_RESULT_OK &&
	               NativeCharacterImport_Count(batch) == 1, "a package with a manifest and a model in models/ is staged for review");
	const struct NativeCharacterImportCandidate *candidate = NativeCharacterImport_Get(batch, 0);
	CTR_TEST_CHECK(candidate != NULL && strcmp(candidate->metadata.name, "Folder Racer") == 0 &&
	               strstr(candidate->metadata.directory, "folder-work/characters/folder-racer") != NULL &&
	               candidate->sourceID == NATIVE_CHARACTER_IMPORT_NO_SOURCE,
	               "the staged copy keeps the manifest metadata and has no disc source");
	CTR_TEST_CHECK(CharacterImport_Path(path, work, "characters/folder-racer/audio/notes.txt") && SDL_GetPathInfo(path, &info),
	               "the whole package tree is copied, not only its models");
	CTR_TEST_CHECK(NativeCharacterImport_Preflight(batch, assets) == LNG_RESULT_OK &&
	               NativeCharacterImport_Publish(batch, &cancel) == LNG_RESULT_OK &&
	               CharacterImport_Path(path, assets, "characters/folder-racer/character.ini") && SDL_GetPathInfo(path, &info) &&
	               CharacterImport_Path(path, package, "character.ini") && SDL_GetPathInfo(path, &info),
	               "publication installs the staged copy and leaves the source folder in place");
	NativeCharacterImport_Destroy(batch);

	char missing[NATIVE_CHARACTER_PATH_BYTES];
	CharacterImport_Path(missing, root, "folder-no-model");
	CharacterImportTest_WritePackage(missing, true, false);
	batch = NativeCharacterImport_Create(TestRetailSource);
	CTR_TEST_CHECK(NativeCharacterImport_AddFolder(batch, work, missing, "folder-no-model", &cancel) == LNG_EXPANDED_IMPORT_MISSING_FILES &&
	               NativeCharacterImport_Count(batch) == 0, "a package without a model in models/ is rejected");
	NativeCharacterImport_Destroy(batch);
	CharacterImport_Path(missing, root, "Plain Racer");
	CharacterImportTest_WritePackage(missing, false, true);
	CharacterImport_Path(path, missing, "audio/boost_short.sfx");
	CtrTest_WriteFile(path, "sfx", 3);
	CharacterImport_Path(path, missing, "audio/taunt_1.xa");
	CtrTest_WriteFile(path, "xa", 2);
	batch = NativeCharacterImport_Create(TestRetailSource);
	CTR_TEST_CHECK(NativeCharacterImport_AddFolder(batch, work, missing, "Plain Racer", &cancel) == LNG_RESULT_OK &&
	               NativeCharacterImport_Count(batch) == 1, "a package without character.ini is staged with default metadata");
	candidate = NativeCharacterImport_Get(batch, 0);
	CTR_TEST_CHECK(candidate != NULL && strcmp(candidate->metadata.name, "Plain Racer") == 0 && strcmp(candidate->metadata.base, "crash") == 0 &&
	               strncmp(candidate->metadata.identity, "character:", 10) == 0,
	               "defaults take the folder name, the first retail base and an identity from the content");
	CTR_TEST_CHECK(candidate != NULL && strstr(candidate->metadata.models[NATIVE_CHARACTER_MODEL_HI], "/models/hi.ctr") != NULL &&
	               strcmp(candidate->metadata.models[NATIVE_CHARACTER_MODEL_MED], candidate->metadata.models[NATIVE_CHARACTER_MODEL_HI]) == 0 &&
	               strcmp(candidate->metadata.models[NATIVE_CHARACTER_MODEL_LOW], candidate->metadata.models[NATIVE_CHARACTER_MODEL_HI]) == 0,
	               "models/hi.ctr becomes HI and the missing racer details reuse it");
	CTR_TEST_CHECK(candidate != NULL && strstr(candidate->metadata.shortVoices[0], "/audio/boost_short.sfx") != NULL &&
	               strstr(candidate->metadata.xaVoices[8], "/audio/taunt_1.xa") != NULL &&
	               candidate->metadata.shortVoices[1][0] == '\0' && candidate->metadata.xaVoices[0][0] == '\0',
	               "voices at the imported audio paths are assigned; missing ones stay empty");
	CTR_TEST_CHECK(CharacterImport_Path(path, work, "characters/Plain Racer/character.ini") && SDL_GetPathInfo(path, &info) &&
	               CharacterImport_Path(path, missing, "character.ini") && !SDL_GetPathInfo(path, &info),
	               "the manifest is written to the staged copy only, never the source folder");
	NativeCharacterImport_Destroy(batch);
	CharacterImport_Path(missing, root, "folder-bad-manifest");
	CharacterImportTest_WritePackage(missing, false, true);
	CharacterImport_Path(path, missing, "character.ini");
	CtrTest_WriteFile(path, "[character]\nname = No Identity\n", 31);
	batch = NativeCharacterImport_Create(TestRetailSource);
	CTR_TEST_CHECK(NativeCharacterImport_AddFolder(batch, work, missing, "folder-bad-manifest", &cancel) == LNG_EXPANDED_IMPORT_INVALID_METADATA_FILES,
	               "an existing but invalid character.ini is still rejected");
	NativeCharacterImport_Destroy(batch);
}

// A new racer model that keeps the retail name, differing past the name's terminator.
static void CharacterImportTest_WriteRetailNamedModel(const char *work, const char *relative)
{
	unsigned char model[CHARACTER_FIXTURE_MODEL_BYTES];
	char path[NATIVE_CHARACTER_PATH_BYTES];
	CharacterModelFixture_Build(model, 0, false);
	model[4 + 2] = 'Z';
	if (!CharacterImport_Path(path, work, relative)) { CtrTest_Bail("character fixture path is too long"); }
	CtrTest_WriteFile(path, model, sizeof(model));
}

static void CharacterImportTest_RetailModels(const char *root)
{
	CTR_TEST_SECTION("only models equal to no retail model are imported");
	char work[NATIVE_CHARACTER_PATH_BYTES];
	CharacterImport_Path(work, root, "character-retail-models");
	SDL_CreateDirectory(work);
	CharacterImportFixture_WriteRetail(work);
	// Dingo's LOW is the only distinct retail model; Dingo itself stays unchanged.
	CharacterImportFixture_WriteModel(work, "original/models/racers/low/dingo.ctr", 'D');
	CharacterImportFixture_WriteModel(work, "patched/models/racers/low/dingo.ctr", 'D');
	CharacterImportFixture_WriteModel(work, "patched/models/racers/hi/joe.ctr", 'K');
	CharacterImportFixture_WriteModel(work, "patched/models/racers/med/joe.ctr", 'D');
	CharacterImportFixture_WriteModel(work, "patched/models/racers/hi/ngin.ctr", 'N');
	CharacterImportTest_WriteRetailNamedModel(work, "patched/models/racers/med/ngin.ctr");
	CharacterImportFixture_WriteModel(work, "patched/models/racers/hi/pura.ctr", 'D');
	SDL_AtomicInt cancel = {0};
	struct NativeCharacterImport *batch = NativeCharacterImport_Create(TestRetailSource);
	CTR_TEST_CHECK(NativeCharacterImport_DiscoverRetailSlots(batch, work, "Retail", &cancel) == LNG_RESULT_OK &&
	               NativeCharacterImport_Count(batch) == 2, "a slot whose models all equal retail ones is not discovered");
	const struct NativeCharacterMetadata *ngin = NULL, *joe = NULL;
	for (size_t i = 0; i < NativeCharacterImport_Count(batch); i++)
	{
		const struct NativeCharacterMetadata *metadata = &NativeCharacterImport_Get(batch, i)->metadata;
		if (strcmp(metadata->base, "ngin") == 0) { ngin = metadata; }
		if (strcmp(metadata->base, "joe") == 0) { joe = metadata; }
		CTR_TEST_CHECK(strcmp(metadata->base, "pura") != 0 && strcmp(metadata->base, "dingo") != 0,
		               "a slot with only retail models is not a candidate");
	}
	if (ngin == NULL || joe == NULL) { CtrTest_Bail("retail model fixtures were not discovered"); }
	CTR_TEST_CHECK(strstr(joe->models[NATIVE_CHARACTER_MODEL_HI], "/models/hi.ctr") != NULL &&
	               strcmp(joe->models[NATIVE_CHARACTER_MODEL_MED], joe->models[NATIVE_CHARACTER_MODEL_HI]) == 0,
	               "a MED equal to another character's retail model uses the imported HI");
	CTR_TEST_CHECK(strstr(ngin->models[NATIVE_CHARACTER_MODEL_MED], "/models/med.ctr") != NULL,
	               "a new MED keeping the retail name is imported");
	NativeCharacterImport_Destroy(batch);
}

/* Writes a racer model of an appended BIGFILE entry: file name, draw header name. */
static void CharacterImportTest_WriteAppended(const char *work, const char *file, const char *name, const char *header, unsigned char tag)
{
	enum { NAME_OFFSET = 4, HEADER_OFFSET = 4 + 24 };
	unsigned char model[CHARACTER_FIXTURE_MODEL_BYTES];
	char path[NATIVE_CHARACTER_PATH_BYTES], relative[NATIVE_CHARACTER_PATH_BYTES];
	CharacterModelFixture_Build(model, tag, false);
	memset(model + NAME_OFFSET, 0, 16);
	memcpy(model + NAME_OFFSET, name, strlen(name));
	memcpy(model + HEADER_OFFSET, header, strlen(header));
	SDL_snprintf(relative, sizeof(relative), "appended-models/%s", file);
	CharacterImport_Path(path, work, relative);
	CtrTest_WriteFile(path, model, sizeof(model));
}

static const char *CharacterImportTest_Name(const struct NativeCharacterImport *batch, size_t index)
{
	const struct NativeCharacterImportCandidate *candidate = NativeCharacterImport_Get(batch, index);
	return candidate != NULL ? candidate->metadata.name : "";
}

/* A patch adds several skins of a racer as models of one name. */
static void CharacterImportTest_Skins(const char *root)
{
	CTR_TEST_SECTION("skins of one racer");
	char work[NATIVE_CHARACTER_PATH_BYTES], path[NATIVE_CHARACTER_PATH_BYTES];
	CharacterImport_Path(work, root, "skin-work");
	CharacterImport_Path(path, work, "appended-models");
	SDL_CreateDirectory(work);
	SDL_CreateDirectory(path);
	CharacterImportFixture_WriteRetail(work);
	CharacterImportTest_WriteAppended(work, "0620.ctr", "polarbot", "polarbot_hi", 0x41);
	CharacterImportTest_WriteAppended(work, "0621.ctr", "polarbot", "polarbot_hi", 0x42);
	CharacterImportTest_WriteAppended(work, "0622.ctr", "polarbot", "polarbot_hi", 0x43);
	SDL_AtomicInt cancel = {0};
	struct NativeCharacterImport *batch = NativeCharacterImport_Create(TestRetailSource);
	CTR_TEST_CHECK(NativeCharacterImport_DiscoverAppendedEntries(batch, work, &cancel) == LNG_RESULT_OK && NativeCharacterImport_Count(batch) == 3,
	               "a racing detail a name already has starts the next skin");
	size_t named = 99, iconed = 99;
	const char shortList[2][16] = {"Retro", "Kart"};
	CTR_TEST_CHECK(NativeCharacterImport_NameAppended(batch, shortList[0], sizeof(shortList[0]), 2, &named) == LNG_RESULT_OK && named == 0 &&
	               strcmp(CharacterImportTest_Name(batch, 0), "polarbot") == 0,
	               "a list that does not match the characters names none");
	const char names[3][16] = {"Retro", "Retro", "Neo"};
	CTR_TEST_CHECK(NativeCharacterImport_NameAppended(batch, names[0], sizeof(names[0]), 3, &named) == LNG_RESULT_OK && named == 3 &&
	               strcmp(CharacterImportTest_Name(batch, 0), "Polar Retro") == 0 &&
	               strcmp(CharacterImportTest_Name(batch, 1), "Polar Retro") == 0 &&
	               strcmp(CharacterImportTest_Name(batch, 2), "Neo") == 0,
	               "skins are named in disc order, a name shared by several racers gets the base in front");
	CTR_TEST_CHECK(NativeCharacterImport_Appended(batch, 2, 3) == NativeCharacterImport_Get(batch, 2) &&
	               NativeCharacterImport_Appended(batch, 0, 2) == NULL, "a skin is found by its position, unless the lists disagree");
	struct NativeCharacterImportIcon icons[3] = {0};
	icons[1].present = true;
	memset(icons[1].pixels, 0x11, sizeof(icons[1].pixels));
	CTR_TEST_CHECK(NativeCharacterImport_IconAppended(batch, icons, 3, &iconed) == LNG_RESULT_OK && iconed == 1 &&
	               NativeCharacterImport_Get(batch, 0)->metadata.iconPixels[0] == '\0' &&
	               NativeCharacterImport_Get(batch, 1)->metadata.iconPixels[0] != '\0',
	               "a portrait goes to the skin at its position");
	const struct NativeCharacterImportCandidate *first = NativeCharacterImport_Get(batch, 0);
	const char *folderName = first != NULL ? strrchr(first->metadata.directory, '/') : NULL;
	CTR_TEST_CHECK(folderName != NULL && strncmp(folderName + 1, "polarbot-", 9) == 0 && strlen(folderName + 1) == 9 + 16,
	               "an appended character's folder carries the hash of its models");
	NativeCharacterImport_Destroy(batch);

	CharacterImport_Path(work, root, "limit-work");
	CharacterImport_Path(path, work, "appended-models");
	SDL_CreateDirectory(work);
	SDL_CreateDirectory(path);
	CharacterImportFixture_WriteRetail(work);
	for (int i = 0; i < 105; i++)
	{
		char file[32];
		SDL_snprintf(file, sizeof(file), "%04d.ctr", 700 + i);
		CharacterImportTest_WriteAppended(work, file, "bulk", "bulk_hi", (unsigned char)(0x50 + i));
	}
	batch = NativeCharacterImport_Create(TestRetailSource);
	CTR_TEST_CHECK(NativeCharacterImport_DiscoverAppendedEntries(batch, work, &cancel) == LNG_RESULT_OK && NativeCharacterImport_Count(batch) > 1 && NativeCharacterImport_Count(batch) <= 100,
	               "models past the limit are left out without failing the import");
	NativeCharacterImport_Destroy(batch);
}

static void CharacterImportTest_Appended(const char *root)
{
	CTR_TEST_SECTION("racers appended to the BIGFILE");
	char work[NATIVE_CHARACTER_PATH_BYTES], path[NATIVE_CHARACTER_PATH_BYTES];
	CharacterImport_Path(work, root, "appended-work");
	CharacterImport_Path(path, work, "appended-models");
	SDL_CreateDirectory(work);
	SDL_CreateDirectory(path);
	CharacterImportFixture_WriteRetail(work);
	SDL_AtomicInt cancel = {0};
	struct NativeCharacterImport *batch = NativeCharacterImport_Create(TestRetailSource);
	CTR_TEST_CHECK(NativeCharacterImport_DiscoverAppendedEntries(batch, work, &cancel) == LNG_RESULT_OK &&
	               NativeCharacterImport_Count(batch) == 0, "a patch without appended racers adds none");
	NativeCharacterImport_Destroy(batch);
	CharacterImportTest_WriteAppended(work, "0608.ctr", "polarbot", "polarbot_hi", 0x31);
	CharacterImportTest_WriteAppended(work, "0609.ctr", "polarbot", "polarbot_med", 0x32);
	CharacterImportTest_WriteAppended(work, "0610.ctr", "polarbot_podium", "polarbot_podium_hi", 0x33);
	CharacterImportTest_WriteAppended(work, "0611.ctr", "plain", "plain", 0x34);
	CharacterImportTest_WriteAppended(work, "0614.ctr", "loner_podium", "loner_podium_hi", 0x36);
	CharacterImportFixture_WriteModel(work, "appended-models/0612.ctr", 0x35);
	CharacterImport_Path(path, work, "original/models/racers/hi/crash.ctr");
	size_t size = 0;
	unsigned char *retail = SDL_LoadFile(path, &size);
	CharacterImport_Path(path, work, "appended-models/0613.ctr");
	if (retail != NULL) { CtrTest_WriteFile(path, retail, size); }
	SDL_free(retail);
	batch = NativeCharacterImport_Create(TestRetailSource);
	CTR_TEST_CHECK(NativeCharacterImport_DiscoverAppendedEntries(batch, work, &cancel) == LNG_RESULT_OK &&
	               NativeCharacterImport_Count(batch) == 1,
	               "racing details of one name form one character; podium, unnamed, headerless and retail models are ignored");
	const struct NativeCharacterImportCandidate *candidate = NativeCharacterImport_Get(batch, 0);
	CTR_TEST_CHECK(candidate != NULL && strcmp(candidate->metadata.name, "polarbot") == 0 && strcmp(candidate->metadata.base, "polar") == 0 &&
	               strncmp(candidate->metadata.identity, "character:", 10) == 0 && candidate->included &&
	               candidate->sourceID == NATIVE_CHARACTER_IMPORT_NO_SOURCE,
	               "the base is guessed from the model name and the candidate has no source slot");
	CharacterImport_Path(path, candidate != NULL ? candidate->metadata.directory : work, "models/podium.ctr");
	CTR_TEST_CHECK(NativeCharacterModel_IsPodiumPose(path) &&
	               strstr(candidate->metadata.models[NATIVE_CHARACTER_MODEL_PODIUM_WIN], "/models/podium.ctr") != NULL &&
	               strcmp(candidate->metadata.models[NATIVE_CHARACTER_MODEL_PODIUM_LOSE_2], candidate->metadata.models[NATIVE_CHARACTER_MODEL_PODIUM_WIN]) == 0,
	               "a podium model joins its racer assigned to every podium role, and a podium alone is no character");
	CTR_TEST_CHECK(candidate != NULL && strstr(candidate->metadata.models[NATIVE_CHARACTER_MODEL_HI], "/models/hi.ctr") != NULL &&
	               strstr(candidate->metadata.models[NATIVE_CHARACTER_MODEL_MED], "/models/med.ctr") != NULL &&
	               strcmp(candidate->metadata.models[NATIVE_CHARACTER_MODEL_LOW], candidate->metadata.models[NATIVE_CHARACTER_MODEL_HI]) == 0,
	               "details come from the header names and missing ones reuse the best model");
	/* The set before the racer models holds a pixel and a palette rectangle per racer. */
	enum { ICON_WORDS = 11, ICON_ROWS = 26, ICON_BYTES = ICON_WORDS * ICON_ROWS * 2, PALETTE_BYTES = 32, SET_HEADER = 8 + 2 * 16 };
	unsigned char set[SET_HEADER + ICON_BYTES + PALETTE_BYTES] = {'C', 'T', 'V', '1', 2};
	const unsigned int rects[2][6] = {{512, 0, ICON_WORDS, ICON_ROWS, SET_HEADER, ICON_BYTES}, {1008, 511, 16, 1, SET_HEADER + ICON_BYTES, PALETTE_BYTES}};
	for (int i = 0; i < 2; i++)
	{
		unsigned char *record = set + 8 + i * 16;
		for (int field = 0; field < 6; field++)
		{
			unsigned int width = field < 4 ? 2 : 4;
			unsigned int offset = field < 4 ? field * 2 : 8 + (field - 4) * 4;
			for (unsigned int byte = 0; byte < width; byte++) { record[offset + byte] = (unsigned char)(rects[i][field] >> (8 * byte)); }
		}
	}
	memset(set + SET_HEADER, 0x5a, ICON_BYTES);
	CharacterImport_Path(path, work, "appended-textures");
	SDL_CreateDirectory(path);
	CharacterImport_Path(path, work, "appended-textures/0607.ctv");
	CtrTest_WriteFile(path, set, sizeof(set));
	CTR_TEST_CHECK(NativeCharacterImport_CollectTextures(batch, work, &cancel) == LNG_RESULT_OK && candidate != NULL &&
	               strstr(candidate->metadata.iconPixels, "/icon/pixels.bin") != NULL,
	               "a racer takes its portrait from the texture set before the racer models");
	NativeCharacterImport_Destroy(batch);
	SDL_AtomicInt stop = {1};
	batch = NativeCharacterImport_Create(TestRetailSource);
	CTR_TEST_CHECK(NativeCharacterImport_DiscoverAppendedEntries(batch, work, &stop) == LNG_EXPANDED_PATCH_CANCELLED, "appended discovery honours cancellation");
	NativeCharacterImport_Destroy(batch);
}

/* A texture layout of a fixture model: four texel corners, page and palette. */
struct TextureFixtureLayout
{
	unsigned char u[4], v[4];
	unsigned int page, clut;
};

static void TextureFixture_Put16(unsigned char *at, unsigned int value)
{
	at[0] = (unsigned char)value;
	at[1] = (unsigned char)(value >> 8);
}

/* A racer model whose only header draws one textured command for each layout. */
static size_t TextureFixture_Model(unsigned char *file, const struct TextureFixtureLayout *layouts, unsigned int count)
{
	enum { GROUP = 24, HEADER = 64, ID = 16, COUNT = 18, HEADERS = 20, COMMANDS = 0x20, TEXTURES = 0x28, LAYOUT_BYTES = 12 };
	const unsigned int commands = GROUP + HEADER, table = commands + 8 + 4 * count, first = table + 4 * count;
	const unsigned int payload = first + LAYOUT_BYTES * count;
	unsigned char *p = file + 4;
	memset(file, 0, 4 + payload + 4 + 4 * (3 + count));
	CtrTest_PutLE32(file, payload);
	memcpy(p, "texcar", 6);
	TextureFixture_Put16(p + ID, 0xffff);
	TextureFixture_Put16(p + COUNT, 1);
	CtrTest_PutLE32(p + HEADERS, GROUP);
	memcpy(p + GROUP, "texcar_hi", 9);
	CtrTest_PutLE32(p + GROUP + COMMANDS, commands);
	CtrTest_PutLE32(p + GROUP + TEXTURES, table);
	for (unsigned int i = 0; i < count; i++)
	{
		CtrTest_PutLE32(p + commands + 4 + 4 * i, 0x10000u | (i + 1));
		CtrTest_PutLE32(p + table + 4 * i, first + LAYOUT_BYTES * i);
		unsigned char *layout = p + first + LAYOUT_BYTES * i;
		const struct TextureFixtureLayout *l = &layouts[i];
		static const int uOffsets[4] = {0, 4, 8, 10}, vOffsets[4] = {1, 5, 9, 11};
		for (int j = 0; j < 4; j++) { layout[uOffsets[j]] = l->u[j]; layout[vOffsets[j]] = l->v[j]; }
		TextureFixture_Put16(layout + 2, l->clut);
		TextureFixture_Put16(layout + 6, l->page);
	}
	CtrTest_PutLE32(p + commands + 4 + 4 * count, 0xffffffffu);
	unsigned char *map = p + payload;
	CtrTest_PutLE32(map, 4 * (3 + count));
	CtrTest_PutLE32(map + 4, HEADERS);
	CtrTest_PutLE32(map + 8, GROUP + COMMANDS);
	CtrTest_PutLE32(map + 12, GROUP + TEXTURES);
	for (unsigned int i = 0; i < count; i++) { CtrTest_PutLE32(map + 16 + 4 * i, table + 4 * i); }
	return 4 + payload + 4 + 4 * (3 + count);
}

/* A multi-image VRAM file with one image per rectangle; pixel (x, y) holds a value derived from both. */
static size_t TextureFixture_Vrm(unsigned char *file, const unsigned int (*rects)[4], unsigned int count)
{
	size_t at = 0;
	CtrTest_PutLE32(file + at, 0x20);
	at += 4;
	for (unsigned int i = 0; i < count; i++)
	{
		unsigned int x = rects[i][0], y = rects[i][1], w = rects[i][2], h = rects[i][3];
		CtrTest_PutLE32(file + at, 20 + w * h * 2);
		memset(file + at + 4, 0, 20);
		for (int j = 0; j < 4; j++) { TextureFixture_Put16(file + at + 4 + 12 + 2 * j, rects[i][j]); }
		for (unsigned int row = 0; row < h; row++)
		{
			for (unsigned int column = 0; column < w; column++)
			{
				TextureFixture_Put16(file + at + 24 + 2 * (row * w + column), 0x8000 | (((x + column) * 0x111 + (y + row) * 0x1357) & 0x7fff));
			}
		}
		at += 4 + 20 + w * h * 2;
	}
	CtrTest_PutLE32(file + at, 0);
	return at + 4;
}

static uint16_t s_textureVram[1024 * 1024];
static int s_textureUploads;

static void TextureFixture_Upload(int x, int y, int width, int height, const uint16_t *pixels)
{
	s_textureUploads++;
	for (int row = 0; row < height; row++) { memcpy(&s_textureVram[(size_t)(y + row) * 1024 + x], pixels + row * width, width * sizeof(*pixels)); }
}

/* The colour a layout gives a texel, read from the fixture's VRAM image. */
static unsigned int TextureFixture_Color(const uint16_t *vram, unsigned int page, unsigned int clut, unsigned int u, unsigned int v)
{
	unsigned int x = (page & 15) * 64 + u / 4, y = ((page & 16) != 0 ? 256 : 0) + ((page & 0x800) != 0 ? 512 : 0) + v;
	unsigned int index = (vram[(size_t)y * 1024 + x] >> ((u & 3) * 4)) & 15;
	return vram[(size_t)(clut >> 6) * 1024 + (clut & 63) * 16 + index];
}

static unsigned int TextureFixture_Corner(const unsigned char *layout, int corner, bool v)
{
	static const int uOffsets[4] = {0, 4, 8, 10}, vOffsets[4] = {1, 5, 9, 11};
	return layout[v ? vOffsets[corner] : uOffsets[corner]];
}

static void CharacterImportTest_Textures(const char *root)
{
	CTR_TEST_SECTION("character textures");
	enum { PALETTE_Y = 300, PAGE = 2, LAYOUTS = 3 };
	char work[NATIVE_CHARACTER_PATH_BYTES], folder[NATIVE_CHARACTER_PATH_BYTES], path[NATIVE_CHARACTER_PATH_BYTES];
	CharacterImport_Path(work, root, "texture-work");
	CharacterImport_Path(folder, root, "texture-package");
	CharacterImport_Path(path, work, "original/packs");
	SDL_CreateDirectory(work);
	SDL_CreateDirectory(path);
	CharacterImport_Path(path, work, "patched/packs");
	SDL_CreateDirectory(path);
	static unsigned char vrm[4096], model[4096];
	const unsigned int retailRects[1][4] = {{896, 0, 4, 4}};
	const unsigned int patchedRects[3][4] = {{896, 0, 4, 4}, {128, 0, 8, 16}, {0, PALETTE_Y, 16, 1}};
	CharacterImport_Path(path, work, "original/packs/shared.vrm");
	CtrTest_WriteFile(path, vrm, TextureFixture_Vrm(vrm, retailRects, 1));
	CharacterImport_Path(path, work, "patched/packs/shared.vrm");
	CtrTest_WriteFile(path, vrm, TextureFixture_Vrm(vrm, patchedRects, 3));
	const unsigned int clut = PALETTE_Y << 6;
	const struct TextureFixtureLayout layouts[LAYOUTS] = {
		{{0, 31, 0, 31}, {0, 0, 7, 7}, PAGE, clut},
		{{16, 31, 16, 31}, {8, 8, 15, 15}, PAGE, clut | 0},
		{{0, 3, 0, 3}, {0, 0, 3, 3}, 5, clut}, /* reads texels no file has: left alone */
	};
	char models[NATIVE_CHARACTER_PATH_BYTES];
	CharacterImport_Path(models, folder, "models");
	SDL_CreateDirectory(folder);
	SDL_CreateDirectory(models);
	CharacterImport_Path(path, models, "hi.ctr");
	CtrTest_WriteFile(path, model, TextureFixture_Model(model, layouts, LAYOUTS));
	SDL_AtomicInt cancel = {0};
	struct NativeCharacterImport *batch = NativeCharacterImport_Create(TestRetailSource);
	CTR_TEST_CHECK(NativeCharacterImport_AddFolder(batch, work, folder, "texcar", &cancel) == LNG_RESULT_OK &&
	               NativeCharacterImport_CollectTextures(batch, work, &cancel) == LNG_RESULT_OK,
	               "a character whose layouts read texels the patch added is repacked");
	const struct NativeCharacterImportCandidate *candidate = NativeCharacterImport_Get(batch, 0);
	const char *hi = candidate != NULL ? NativeCharacterLibrary_ModelPath(&candidate->metadata, NATIVE_CHARACTER_MODEL_HI) : NULL;
	size_t size = 0;
	unsigned char *packed = hi != NULL ? SDL_LoadFile(hi, &size) : NULL;
	char bundle[NATIVE_CHARACTER_PATH_BYTES];
	SDL_PathInfo info;
	CTR_TEST_CHECK(candidate != NULL && packed != NULL && CharacterImport_Path(bundle, candidate->metadata.directory, NATIVE_CHARACTER_TEXTURES_FILE) &&
	               SDL_GetPathInfo(bundle, &info) && NativeCharacterModel_Validate(packed, size),
	               "the package holds its textures and a model that still validates");
	uint32_t offsets[LAYOUTS];
	CTR_TEST_CHECK(packed != NULL && NativeCharacterModel_TextureLayouts(packed, size, offsets, LAYOUTS) == LAYOUTS &&
	               (packed[offsets[0] + 7] & 0x10) != 0 && (packed[offsets[1] + 7] & 0x10) != 0 && (packed[offsets[2] + 7] & 0x10) == 0 &&
	               packed[offsets[2] + 6] == 5,
	               "resolved layouts name local pages and the unresolved one is untouched");
	memset(s_textureVram, 0, sizeof(s_textureVram));
	NativeCharacterTextures_Reset();
	unsigned char *first = packed != NULL ? memcpy(malloc(size), packed, size) : NULL;
	enum NativeCharacterTexturesBind bound = first != NULL ? NativeCharacterTextures_Bind(hi, first, size, TextureFixture_Upload) : NATIVE_CHARACTER_TEXTURES_FAILED;
	CTR_TEST_CHECK(bound == NATIVE_CHARACTER_TEXTURES_BOUND && s_textureUploads > 0, "binding uploads the textures");
	/* The source image, to compare every texel's colour. */
	static uint16_t source[1024 * 1024];
	for (unsigned int i = 0; i < 3; i++)
	{
		for (unsigned int row = 0; row < patchedRects[i][3]; row++)
		{
			for (unsigned int column = 0; column < patchedRects[i][2]; column++)
			{
				unsigned int x = patchedRects[i][0] + column, y = patchedRects[i][1] + row;
				source[(size_t)y * 1024 + x] = (uint16_t)(0x8000 | ((x * 0x111 + y * 0x1357) & 0x7fff));
			}
		}
	}
	bool same = first != NULL && bound == NATIVE_CHARACTER_TEXTURES_BOUND;
	for (int l = 0; same && l < 2; l++)
	{
		const unsigned char *layout = first + offsets[l];
		unsigned int page = layout[6] | layout[7] << 8, newClut = layout[2] | layout[3] << 8;
		same = (page & 0x800) != 0 && (page & 0x1000) == 0 && (newClut >> 6) >= 768 && (newClut & 63) >= 60;
		/* Every vertex moved by the same offset, and every texel between them keeps its colour. */
		int du = (int)TextureFixture_Corner(layout, 0, false) - layouts[l].u[0], dv = (int)TextureFixture_Corner(layout, 0, true) - layouts[l].v[0];
		for (int corner = 1; corner < 4; corner++)
		{
			same = same && (int)TextureFixture_Corner(layout, corner, false) - layouts[l].u[corner] == du &&
			       (int)TextureFixture_Corner(layout, corner, true) - layouts[l].v[corner] == dv;
		}
		unsigned int minU = layouts[l].u[0], maxU = layouts[l].u[1], minV = layouts[l].v[0], maxV = layouts[l].v[2];
		for (unsigned int u = minU; same && u <= maxU; u++)
		{
			for (unsigned int v = minV; same && v <= maxV; v++)
			{
				same = TextureFixture_Color(s_textureVram, page, newClut, (unsigned int)((int)u + du), (unsigned int)((int)v + dv)) ==
				       TextureFixture_Color(source, PAGE, clut, u, v);
			}
		}
	}
	CTR_TEST_CHECK(same, "after binding, the corners of each layout read the colours the patch gave them");
	int uploads = s_textureUploads;
	unsigned char *second = packed != NULL ? memcpy(malloc(size), packed, size) : NULL;
	CTR_TEST_CHECK(second != NULL && NativeCharacterTextures_Bind(hi, second, size, TextureFixture_Upload) == NATIVE_CHARACTER_TEXTURES_BOUND &&
	               s_textureUploads == uploads && memcmp(first + offsets[0], second + offsets[0], 12) == 0,
	               "another model of the same package shares its pages and palettes");
	NativeCharacterTextures_Release(hi);
	NativeCharacterTextures_Release(hi);
	bool freed = true;
	for (size_t i = 0; i < SDL_arraysize(s_pageUsed); i++) { freed &= !s_pageUsed[i]; }
	for (size_t i = 0; i < SDL_arraysize(s_paletteUsed); i++) { freed &= !s_paletteUsed[i]; }
	CTR_TEST_CHECK(freed, "the last release gives the pages and palettes back");
	free(first);
	free(second);
	SDL_free(packed);
	NativeCharacterImport_Destroy(batch);
}

/* A racer model the patch leaves alone is still a custom character when its layouts read
   other texels, and a patch that appends no entries has no appended racers. */
static void CharacterImportTest_Retextured(const char *root)
{
	CTR_TEST_SECTION("retail models drawn with other textures");
	enum { PALETTE_Y = 300, PAGE = 2, LAYOUTS = 2, CHANGED_WORD = 44 };
	char work[NATIVE_CHARACTER_PATH_BYTES], path[NATIVE_CHARACTER_PATH_BYTES];
	CharacterImport_Path(work, root, "retexture-work");
	SDL_CreateDirectory(work);
	CharacterImportFixture_WriteRetail(work);
	static unsigned char model[4096], vrm[4096], changed[4096];
	const struct TextureFixtureLayout layouts[LAYOUTS] = {
		{{0, 3, 0, 3}, {0, 0, 3, 3}, PAGE, PALETTE_Y << 6},
		{{4, 7, 4, 7}, {0, 0, 3, 3}, PAGE, PALETTE_Y << 6},
	};
	const unsigned int rects[2][4] = {{128, 0, 8, 16}, {0, PALETTE_Y, 16, 1}};
	size_t modelSize = TextureFixture_Model(model, layouts, LAYOUTS);
	size_t vrmSize = TextureFixture_Vrm(vrm, rects, 2);
	memcpy(changed, vrm, vrmSize);
	changed[CHANGED_WORD] ^= 1;
	const char *sides[2] = {"original", "patched"};
	for (int side = 0; side < 2; side++)
	{
		char relative[160];
		SDL_snprintf(relative, sizeof(relative), "%s/packs", sides[side]);
		CharacterImport_Path(path, work, relative);
		SDL_CreateDirectory(path);
		SDL_snprintf(relative, sizeof(relative), "%s/models/racers/hi/crash.ctr", sides[side]);
		CharacterImport_Path(path, work, relative);
		CtrTest_WriteFile(path, model, modelSize);
		SDL_snprintf(relative, sizeof(relative), "%s/packs/shared.vrm", sides[side]);
		CharacterImport_Path(path, work, relative);
		CtrTest_WriteFile(path, side == 1 ? changed : vrm, vrmSize);
	}
	SDL_AtomicInt cancel = {0};
	struct NativeCharacterImport *batch = NativeCharacterImport_Create(TestRetailSource);
	const struct NativeCharacterImportCandidate *candidate = NULL;
	CTR_TEST_CHECK(NativeCharacterImport_DiscoverRetailSlots(batch, work, "Retextured", &cancel) == LNG_RESULT_OK &&
	               NativeCharacterImport_Count(batch) == 1 && (candidate = NativeCharacterImport_Get(batch, 0)) != NULL &&
	               strcmp(candidate->metadata.base, "crash") == 0 &&
	               strstr(candidate->metadata.models[NATIVE_CHARACTER_MODEL_HI], "/models/hi.ctr") != NULL,
	               "a model equal to retail is imported when its texels changed");
	NativeCharacterImport_Destroy(batch);
	CharacterImport_Path(path, work, "patched/packs/shared.vrm");
	CtrTest_WriteFile(path, vrm, vrmSize);
	batch = NativeCharacterImport_Create(TestRetailSource);
	CTR_TEST_CHECK(NativeCharacterImport_DiscoverRetailSlots(batch, work, "Retextured", &cancel) == LNG_RESULT_OK &&
	               NativeCharacterImport_Count(batch) == 0, "a model equal to retail with the same texels is not");
	NativeCharacterImport_Destroy(batch);
	batch = NativeCharacterImport_Create(TestRetailSource);
	CTR_TEST_CHECK(NativeCharacterImport_DiscoverAppendedEntries(batch, work, &cancel) == LNG_RESULT_OK &&
	               NativeCharacterImport_Count(batch) == 0, "a patch that appends no entries adds no appended racers");
	NativeCharacterImport_Destroy(batch);
}

int main(void)
{
	/* Shared disc reader: the content patch job extracts BIGFILE, this suite does not. */
	(void)PatchDisc_ExtractBig;
	char root[NATIVE_CHARACTER_PATH_BYTES];
	CtrTestScratch_Open(root, sizeof(root), "test-character-import", NULL);
	NativeExternalFile_RemoveTree(root);
	SDL_CreateDirectory(root);
	CharacterImportTest_Discovery(root);
	CharacterImportTest_RetailModels(root);
	CharacterImportTest_CharacterResources(root);
	CharacterImportTest_Folder(root);
	CharacterImportTest_Appended(root);
	CharacterImportTest_Skins(root);
	CharacterImportTest_Textures(root);
	CharacterImportTest_Retextured(root);
	NativeExternalFile_RemoveTree(root);
	CtrTestScratch_Remove("test-character-import", NULL);
	return CtrTest_Summary();
}
