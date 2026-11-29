#ifndef CTR_TEST_CHARACTER_IMPORT_FIXTURE_H
#define CTR_TEST_CHARACTER_IMPORT_FIXTURE_H

// CTR-tools racer extraction fixtures shared by the character import and
// content patch suites. Include after native_character_import.c.
#include <shared/ctr_test_files.h>

/* Stands in for the game's retail roster (GAME_CHARACTER_METADATA name_Debug). */
static const char *const s_testRetailNames[] = {
	"crash", "cortex", "tiny", "coco", "ngin", "dingo", "polar", "pura",
	"pinstripe", "papu", "roo", "joe", "ntropy", "pen", "fake", "oxide",
};

enum { CHARACTER_FIXTURE_SLOTS = SDL_arraysize(s_testRetailNames), CHARACTER_FIXTURE_TEXTS = CHARACTER_FIXTURE_SLOTS * 2 };

/* The fixture language file holds each slot's long then short display name. */
static bool TestRetailSource(int id, struct NativeCharacterRetailSource *source)
{
	if (id < 0 || id >= CHARACTER_FIXTURE_SLOTS) { return false; }
	source->fileName = s_testRetailNames[id];
	source->longName = id * 2;
	source->shortName = id * 2 + 1;
	source->mask = id % 2 == 0 ? "aku" : "uka";
	source->engine = id % 2 == 0 ? "speed" : "turn";
	return true;
}

int NativeAssets_BuildPath(const char *relative, char *out, size_t size)
{
	(void)relative; (void)out; (void)size;
	return 0;
}

enum { CHARACTER_FIXTURE_MODEL_BYTES = 4 + 24 + 64 + 8 };

/* Smallest model envelope accepted by NativeCharacterModel_Read; tag varies its content. */
static void CharacterImportFixture_Model(unsigned char *model, unsigned char tag)
{
	memset(model, 0, CHARACTER_FIXTURE_MODEL_BYTES);
	CtrTest_PutLE32(model, 24 + 64);
	model[4] = tag;
	model[4 + 18] = 1;
	CtrTest_PutLE32(model + 4 + 20, 24);
	CtrTest_PutLE32(model + 4 + 24 + 64, 4);
	CtrTest_PutLE32(model + 8 + 24 + 64, 20);
}

static void CharacterImportFixture_WriteModel(const char *work, const char *relative, unsigned char tag)
{
	unsigned char model[CHARACTER_FIXTURE_MODEL_BYTES];
	char path[NATIVE_CHARACTER_PATH_BYTES];
	CharacterImportFixture_Model(model, tag);
	if (!CharacterImport_Path(path, work, relative)) { CtrTest_Bail("character fixture path is too long"); }
	CtrTest_WriteFile(path, model, sizeof(model));
}

/* Writes a retail-format language file: count, table offset, strings, table. */
static void CharacterImportFixture_WriteText(const char *work, const char *relative, const char *const *strings)
{
	unsigned char bytes[4096] = {0};
	size_t at = NATIVE_LANGUAGE_TEXT_HEADER_BYTES;
	uint32_t offsets[CHARACTER_FIXTURE_TEXTS];
	for (int i = 0; i < CHARACTER_FIXTURE_TEXTS; i++)
	{
		size_t length = strlen(strings[i]) + 1;
		if (at + length > sizeof(bytes) - sizeof(offsets)) { CtrTest_Bail("character text fixture is too large"); }
		offsets[i] = (uint32_t)at;
		memcpy(bytes + at, strings[i], length);
		at += length;
	}
	at = (at + 3) & ~(size_t)3;
	CtrTest_PutLE32(bytes, CHARACTER_FIXTURE_TEXTS);
	CtrTest_PutLE32(bytes + 4, (uint32_t)at);
	for (int i = 0; i < CHARACTER_FIXTURE_TEXTS; i++) { CtrTest_PutLE32(bytes + at + i * 4, offsets[i]); }
	char directory[NATIVE_CHARACTER_PATH_BYTES], path[NATIVE_CHARACTER_PATH_BYTES];
	if (!CharacterImport_Path(path, work, relative)) { CtrTest_Bail("character text fixture path is too long"); }
	SDL_strlcpy(directory, path, sizeof(directory));
	*strrchr(directory, '/') = '\0';
	SDL_CreateDirectory(directory);
	CtrTest_WriteFile(path, bytes, at + sizeof(offsets));
}

/* Retail display names, optionally renaming Polar in the patched file. */
static void CharacterImportFixture_WriteNames(const char *work, const char *relative, bool renamePolar)
{
	enum { POLAR = 6 };
	char names[CHARACTER_FIXTURE_TEXTS][32];
	const char *strings[CHARACTER_FIXTURE_TEXTS];
	for (int slot = 0; slot < CHARACTER_FIXTURE_SLOTS; slot++)
	{
		SDL_snprintf(names[slot * 2], sizeof(names[0]), "RETAIL %s", s_testRetailNames[slot]);
		SDL_strlcpy(names[slot * 2 + 1], s_testRetailNames[slot], sizeof(names[0]));
	}
	if (renamePolar)
	{
		SDL_strlcpy(names[POLAR * 2], "HATSUNE MIKU", sizeof(names[0]));
		SDL_strlcpy(names[POLAR * 2 + 1], "N. MIKU!", sizeof(names[0]));
	}
	for (int i = 0; i < CHARACTER_FIXTURE_TEXTS; i++) { strings[i] = names[i]; }
	CharacterImportFixture_WriteText(work, relative, strings);
}

/* Identical original and patched HI/MED/LOW models and names for every retail slot. */
static void CharacterImportFixture_WriteRetail(const char *work)
{
	for (int side = 0; side < 2; side++)
	{
		for (size_t slot = 0; slot < SDL_arraysize(s_testRetailNames); slot++)
		{
			for (int detail = 0; detail < NATIVE_CHARACTER_MODEL_DETAILS; detail++)
			{
				char directory[NATIVE_CHARACTER_PATH_BYTES], relative[180];
				SDL_snprintf(relative, sizeof(relative), "%s/models/racers/%s", side ? "patched" : "original", NativeCharacterLibrary_ModelKey(detail));
				if (!CharacterImport_Path(directory, work, relative) || !SDL_CreateDirectory(directory))
				{
					CtrTest_Bail("cannot create character fixture directory");
				}
				SDL_snprintf(relative, sizeof(relative), "%s/models/racers/%s/%s.ctr", side ? "patched" : "original",
				             NativeCharacterLibrary_ModelKey(detail), s_testRetailNames[slot]);
				CharacterImportFixture_WriteModel(work, relative, 0);
			}
		}
	}
	CharacterImportFixture_WriteNames(work, "original/lang/en.lng", false);
	CharacterImportFixture_WriteNames(work, "patched/lang/en.lng", false);
}

/* Replaces Polar's HI and Crash's MED, yielding candidates for crash then polar.
   Only Polar is renamed. */
static void CharacterImportFixture_WriteChanged(const char *work)
{
	CharacterImportFixture_WriteModel(work, "patched/models/racers/hi/polar.ctr", 'X');
	CharacterImportFixture_WriteModel(work, "patched/models/racers/med/crash.ctr", 'Y');
	CharacterImportFixture_WriteNames(work, "patched/lang/en.lng", true);
}

#endif
