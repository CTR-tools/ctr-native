#include <platform/adventure-rules/native_adventure_rules_storage.h>
#include <platform/adventure-rules/native_adventure_rules_toml.h>
#include <platform/custom-tracks/native_track_library.h>
#include <platform/native_ini.h>
#include <platform/native_memcard.h>
#include <SDL3/SDL.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum
{
	NATIVE_ADVENTURE_RULES_NAME_SIZE = 40,
	NATIVE_ADVENTURE_RULES_PATH_SIZE = 1024,
};

// The CTR save prefix makes card copies, as replays use, take these files along.
static bool NativeAdventureRulesStorage_Path(char *path, int size, int slot, int createDirectory)
{
	char name[NATIVE_ADVENTURE_RULES_NAME_SIZE];
	snprintf(name, sizeof(name), "BASCUS-94426-ADVENTURE%d.toml", slot + 1);
	return NativeMemcard_BuildPathFromDeviceName(path, size, name, createDirectory) != 0;
}

struct NativeAdventureRulesText
{
	char *text;
	size_t length;
};

static bool NativeAdventureRulesStorage_Write(FILE *file, const void *context)
{
	const struct NativeAdventureRulesText *contents = context;
	return fwrite(contents->text, 1, contents->length, file) == contents->length;
}

enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Save(int slot, const struct AdventureRules *rules, uint32_t *digest)
{
	struct NativeAdventureRulesText contents = {.text = malloc(NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE)};
	if (contents.text == NULL)
	{
		return NATIVE_ADVENTURE_RULES_IO_ERROR;
	}
	contents.length =
	    NativeAdventureRulesToml_Encode(rules, NativeTrackLibrary_Current(), contents.text, NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE);
	enum NativeAdventureRulesStorageResult result = NATIVE_ADVENTURE_RULES_INVALID;
	if (contents.length > 0 && contents.length < NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE)
	{
		char path[NATIVE_ADVENTURE_RULES_PATH_SIZE];
		result = NATIVE_ADVENTURE_RULES_IO_ERROR;
		if (NativeAdventureRulesStorage_Path(path, sizeof(path), slot, 1) && NativeIni_Save(path, NativeAdventureRulesStorage_Write, &contents))
		{
			*digest = NativeAdventureRulesToml_Digest(contents.text, contents.length);
			result = NATIVE_ADVENTURE_RULES_OK;
		}
	}
	free(contents.text);
	return result;
}

// Reads up to one byte past the size limit, which is enough to refuse a larger file.
static enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Read(int slot, struct NativeAdventureRulesText *contents)
{
	char path[NATIVE_ADVENTURE_RULES_PATH_SIZE];
	if (!NativeAdventureRulesStorage_Path(path, sizeof(path), slot, 0))
	{
		return NATIVE_ADVENTURE_RULES_IO_ERROR;
	}
	FILE *file = fopen(path, "rb");
	if (file == NULL)
	{
		return errno == ENOENT ? NATIVE_ADVENTURE_RULES_NOT_FOUND : NATIVE_ADVENTURE_RULES_IO_ERROR;
	}
	contents->length = fread(contents->text, 1, NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE + 1, file);
	bool failed = ferror(file) != 0;
	failed = fclose(file) != 0 || failed;
	return failed ? NATIVE_ADVENTURE_RULES_IO_ERROR : NATIVE_ADVENTURE_RULES_OK;
}

enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Load(int slot, uint32_t digest, struct AdventureRules *rules)
{
	// The extra byte terminates the text for the parser.
	struct NativeAdventureRulesText contents = {.text = calloc(1, NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE + 2)};
	if (contents.text == NULL)
	{
		return NATIVE_ADVENTURE_RULES_IO_ERROR;
	}
	enum NativeAdventureRulesStorageResult result = NativeAdventureRulesStorage_Read(slot, &contents);
	if (result == NATIVE_ADVENTURE_RULES_OK && NativeAdventureRulesToml_Digest(contents.text, contents.length) != digest)
	{
		result = NATIVE_ADVENTURE_RULES_CHANGED;
	}
	struct NativeAdventureRulesTomlError error;
	if (result == NATIVE_ADVENTURE_RULES_OK &&
	    !NativeAdventureRulesToml_Decode(contents.text, contents.length, NativeTrackLibrary_Current(), rules, &error))
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Adventure rules of slot %d, line %d: %s", slot + 1, error.line, error.message);
		result = NATIVE_ADVENTURE_RULES_INVALID;
	}
	free(contents.text);
	return result;
}

void NativeAdventureRulesStorage_Delete(int slot)
{
	char path[NATIVE_ADVENTURE_RULES_PATH_SIZE];
	if (NativeAdventureRulesStorage_Path(path, sizeof(path), slot, 0) && remove(path) != 0 && errno != ENOENT)
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot delete the adventure rules of slot %d", slot + 1);
	}
}
