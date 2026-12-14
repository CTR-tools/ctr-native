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
	NATIVE_ADVENTURE_RULES_NAME_SIZE = 48,
	NATIVE_ADVENTURE_RULES_PATH_SIZE = 1024,
};

// The CTR save prefix makes card copies, as replays use, take these files along.
static bool NativeAdventureRulesStorage_Path(char *path, int size, int slot, const uint32_t *digest, int createDirectory)
{
	char name[NATIVE_ADVENTURE_RULES_NAME_SIZE];
	if (digest)
	{
		snprintf(name, sizeof(name), "BASCUS-94426-ADVENTURE%d.%08x", slot + 1, (unsigned)*digest);
	}
	else
	{
		snprintf(name, sizeof(name), "BASCUS-94426-ADVENTURE%d.toml", slot + 1);
	}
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

// The rules as text, after the details when there are any, to be freed by the caller. NULL with
// `result` saying why.
static char *NativeAdventureRulesStorage_Encode(const struct AdventureRules *rules, const struct NativeAdventureDetails *details, size_t *length,
                                                enum NativeAdventureRulesStorageResult *result)
{
	char *text = malloc(NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE);
	*result = NATIVE_ADVENTURE_RULES_IO_ERROR;
	if (text == NULL)
	{
		return NULL;
	}
	const size_t detailsLength = details != NULL ? NativeAdventureRulesToml_EncodeDetails(details, text, NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE) : 0;
	const size_t rulesLength =
	    NativeAdventureRulesToml_Encode(rules, NativeTrackLibrary_Current(), text + detailsLength, NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE - detailsLength);
	*length = detailsLength + rulesLength;
	if (rulesLength == 0 || *length >= NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE)
	{
		*result = NATIVE_ADVENTURE_RULES_INVALID;
		free(text);
		return NULL;
	}
	*result = NATIVE_ADVENTURE_RULES_OK;
	return text;
}

// `name` says whose file it is in the log.
static bool NativeAdventureRulesStorage_Decode(const char *name, const char *text, size_t length, struct AdventureRules *rules,
                                               struct NativeAdventureDetails *details,
                                               struct NativeAdventureRulesError *error)
{
	if (NativeAdventureRulesToml_Decode(text, length, NativeTrackLibrary_Current(), rules, details, error))
	{
		return true;
	}
	SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Adventure rules of %s, line %d: %s", name, error->line, error->message);
	return false;
}

enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Save(int slot, const struct AdventureRules *rules, uint32_t *digest)
{
	enum NativeAdventureRulesStorageResult result;
	struct NativeAdventureRulesText contents;
	contents.text = NativeAdventureRulesStorage_Encode(rules, NULL, &contents.length, &result);
	if (contents.text == NULL)
	{
		return result;
	}
	char path[NATIVE_ADVENTURE_RULES_PATH_SIZE];
	*digest = NativeAdventureRulesToml_Digest(contents.text, contents.length);
	if (!NativeAdventureRulesStorage_Path(path, sizeof(path), slot, digest, 1) || !NativeIni_Save(path, NativeAdventureRulesStorage_Write, &contents))
	{
		result = NATIVE_ADVENTURE_RULES_IO_ERROR;
	}
	free(contents.text);
	return result;
}

// SDL's file functions take UTF-8 paths, which the C runtime does not on Windows.
enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Export(const char *path, const struct AdventureRules *rules,
                                                                          const struct NativeAdventureDetails *details)
{
	enum NativeAdventureRulesStorageResult result;
	size_t length = 0;
	char *text = NativeAdventureRulesStorage_Encode(rules, details, &length, &result);
	if (text == NULL)
	{
		return result;
	}
	char temporary[NATIVE_ADVENTURE_RULES_PATH_SIZE];
	int temporaryLength = snprintf(temporary, sizeof(temporary), "%s.tmp", path);
	result = NATIVE_ADVENTURE_RULES_IO_ERROR;
	if (temporaryLength > 0 && (size_t)temporaryLength < sizeof(temporary) && SDL_SaveFile(temporary, text, length))
	{
		if (SDL_RenamePath(temporary, path))
		{
			result = NATIVE_ADVENTURE_RULES_OK;
		}
		else
		{
			SDL_RemovePath(temporary);
		}
	}
	free(text);
	return result;
}

static void NativeAdventureRulesStorage_NameAfterFile(struct NativeAdventureDetails *details, const char *path)
{
	const char *name = path;
	for (const char *separator = SDL_strpbrk(path, "/\\"); separator != NULL; separator = SDL_strpbrk(name, "/\\"))
	{
		name = separator + 1;
	}
	const char *extension = SDL_strrchr(name, '.');
	const size_t size = (extension != NULL ? (size_t)(extension - name) : strlen(name)) + 1;
	SDL_utf8strlcpy(details->name, name, SDL_min(size, sizeof(details->name)));
}

enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Import(const char *path, struct AdventureRules *rules,
                                                                          struct NativeAdventureDetails *details,
                                                                          struct NativeAdventureRulesError *error)
{
	memset(details, 0, sizeof(*details));
	memset(error, 0, sizeof(*error));
	size_t length = 0;
	char *text = SDL_LoadFile(path, &length);
	if (text == NULL)
	{
		return NATIVE_ADVENTURE_RULES_IO_ERROR;
	}
	enum NativeAdventureRulesStorageResult result = NATIVE_ADVENTURE_RULES_INVALID;
	if (NativeAdventureRulesStorage_Decode(path, text, length, rules, details, error))
	{
		result = NATIVE_ADVENTURE_RULES_OK;
	}
	if (details->name[0] == '\0')
	{
		NativeAdventureRulesStorage_NameAfterFile(details, path);
	}
	SDL_free(text);
	return result;
}

// Reads up to one byte past the size limit, which is enough to refuse a larger file.
static enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Read(int slot, uint32_t digest, bool staged,
                                                                             struct NativeAdventureRulesText *contents)
{
	char path[NATIVE_ADVENTURE_RULES_PATH_SIZE];
	if (!NativeAdventureRulesStorage_Path(path, sizeof(path), slot, staged ? &digest : NULL, 0))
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
	if (failed)
	{
		return NATIVE_ADVENTURE_RULES_IO_ERROR;
	}
	contents->text[contents->length] = '\0';
	return NativeAdventureRulesToml_Digest(contents->text, contents->length) == digest ? NATIVE_ADVENTURE_RULES_OK : NATIVE_ADVENTURE_RULES_CHANGED;
}

enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Load(int slot, uint32_t digest, struct AdventureRules *rules)
{
	// The extra byte terminates the text for the parser.
	struct NativeAdventureRulesText contents = {.text = calloc(1, NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE + 2)};
	if (contents.text == NULL)
	{
		return NATIVE_ADVENTURE_RULES_IO_ERROR;
	}
	// The card may have committed just before an interruption or a failed final rename.
	enum NativeAdventureRulesStorageResult result = NativeAdventureRulesStorage_Read(slot, digest, false, &contents);
	if (result != NATIVE_ADVENTURE_RULES_OK && NativeAdventureRulesStorage_Read(slot, digest, true, &contents) == NATIVE_ADVENTURE_RULES_OK)
	{
		result = NATIVE_ADVENTURE_RULES_OK;
	}
	struct NativeAdventureDetails details;
	struct NativeAdventureRulesError error;
	char name[NATIVE_ADVENTURE_RULES_NAME_SIZE];
	snprintf(name, sizeof(name), "slot %d", slot + 1);
	if (result == NATIVE_ADVENTURE_RULES_OK && !NativeAdventureRulesStorage_Decode(name, contents.text, contents.length, rules, &details, &error))
	{
		result = NATIVE_ADVENTURE_RULES_INVALID;
	}
	free(contents.text);
	return result;
}

static void NativeAdventureRulesStorage_Delete(int slot, const uint32_t *digest)
{
	char path[NATIVE_ADVENTURE_RULES_PATH_SIZE];
	if (NativeAdventureRulesStorage_Path(path, sizeof(path), slot, digest, 0) && remove(path) != 0 && errno != ENOENT)
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot delete the adventure rules of slot %d", slot + 1);
	}
}

void NativeAdventureRulesStorage_Finish(int slot, const uint32_t *previous, const uint32_t *next, bool committed)
{
	const uint32_t *obsolete = committed ? previous : next;
	if (obsolete && (!previous || !next || *previous != *next))
	{
		NativeAdventureRulesStorage_Delete(slot, obsolete);
	}
	if (!committed)
	{
		return;
	}
	if (!next)
	{
		NativeAdventureRulesStorage_Delete(slot, NULL);
		return;
	}
	char staged[NATIVE_ADVENTURE_RULES_PATH_SIZE], target[NATIVE_ADVENTURE_RULES_PATH_SIZE];
	if (!NativeAdventureRulesStorage_Path(staged, sizeof(staged), slot, next, 0) ||
	    !NativeAdventureRulesStorage_Path(target, sizeof(target), slot, NULL, 0) || !SDL_RenamePath(staged, target))
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Adventure slot %d kept its rules under digest %08x", slot + 1, (unsigned)*next);
	}
}
