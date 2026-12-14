#include <platform/adventure-rules/native_adventure_library.h>

#include <platform/native_ini.h>
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

static const struct NativeIdFolder s_adventureFolder = {"custom-adventures", ".toml", true};

static void NativeAdventureLibrary_Count(void *context, const char *id)
{
	(void)id;
	++*(int *)context;
}

struct NativeAdventureList
{
	struct NativeAdventureEntry *entries;
	int count;
	int capacity;
};

static void NativeAdventureLibrary_Add(void *context, const char *id)
{
	struct NativeAdventureList *list = context;
	if (list->count == list->capacity)
	{
		return;
	}
	struct AdventureRules rules;
	struct NativeAdventureEntry *entry = &list->entries[list->count++];
	SDL_strlcpy(entry->id, id, sizeof(entry->id));
	entry->result = NativeAdventureLibrary_Load(id, &rules, &entry->details, &entry->error);
}

static int SDLCALL NativeAdventureLibrary_Compare(const void *a, const void *b)
{
	const struct NativeAdventureEntry *first = a;
	const struct NativeAdventureEntry *second = b;
	const int names = SDL_strcasecmp(first->details.name, second->details.name);
	return names != 0 ? names : strcmp(first->id, second->id);
}

int NativeAdventureLibrary_Reposition(struct NativeAdventureEntry *entries, int count, int index)
{
	const struct NativeAdventureEntry edited = entries[index];
	while (index > 0 && NativeAdventureLibrary_Compare(&edited, &entries[index - 1]) < 0)
	{
		entries[index] = entries[index - 1];
		index--;
	}
	while (index + 1 < count && NativeAdventureLibrary_Compare(&edited, &entries[index + 1]) > 0)
	{
		entries[index] = entries[index + 1];
		index++;
	}
	entries[index] = edited;
	return index;
}

bool NativeAdventureLibrary_List(struct NativeAdventureEntry **entries, int *count)
{
	struct NativeAdventureList list = {0};
	*entries = NULL;
	*count = 0;
	if (!NativeIdFiles_Visit(&s_adventureFolder, NativeAdventureLibrary_Count, &list.capacity))
	{
		return false;
	}
	if (list.capacity == 0)
	{
		return true;
	}
	list.entries = calloc((size_t)list.capacity, sizeof(*list.entries));
	if (list.entries == NULL)
	{
		return false;
	}
	if (!NativeIdFiles_Visit(&s_adventureFolder, NativeAdventureLibrary_Add, &list))
	{
		free(list.entries);
		return false;
	}
	SDL_qsort(list.entries, (size_t)list.count, sizeof(*list.entries), NativeAdventureLibrary_Compare);
	*entries = list.entries;
	*count = list.count;
	return true;
}

enum NativeAdventureRulesStorageResult NativeAdventureLibrary_Load(const char *id, struct AdventureRules *rules, struct NativeAdventureDetails *details,
                                                                   struct NativeAdventureRulesError *error)
{
	char path[NATIVE_ID_FILE_PATH_SIZE];
	memset(details, 0, sizeof(*details));
	memset(error, 0, sizeof(*error));
	if (!NativeIdFiles_Path(&s_adventureFolder, id, path, sizeof(path)))
	{
		return NATIVE_ADVENTURE_RULES_NOT_FOUND;
	}
	return NativeAdventureRulesStorage_Import(path, rules, details, error);
}

enum NativeAdventureRulesStorageResult NativeAdventureLibrary_Save(char id[NATIVE_FILE_NAME_SIZE], const struct AdventureRules *rules,
                                                                   const struct NativeAdventureDetails *details)
{
	char target[NATIVE_FILE_NAME_SIZE];
	char path[NATIVE_ID_FILE_PATH_SIZE];
	char current[NATIVE_ID_FILE_PATH_SIZE];
	SDL_PathInfo info;
	const bool adding = id[0] == '\0';
	if (!NativeIni_ValidText(details->name, sizeof(details->name), false) || !NativeIni_ValidText(details->author, sizeof(details->author), true))
	{
		return NATIVE_ADVENTURE_RULES_INVALID;
	}
	if (!adding && (!NativeIdFiles_Path(&s_adventureFolder, id, current, sizeof(current)) || !SDL_GetPathInfo(current, &info)))
	{
		return NATIVE_ADVENTURE_RULES_NOT_FOUND;
	}
	if (!NativeIdFiles_NewName(&s_adventureFolder, details->name, id, target) || !NativeIdFiles_Path(&s_adventureFolder, target, path, sizeof(path)))
	{
		return NATIVE_ADVENTURE_RULES_IO_ERROR;
	}
	const enum NativeAdventureRulesStorageResult result = NativeAdventureRulesStorage_Export(adding ? path : current, rules, details);
	// An entry that cannot move is saved all the same, in its old file.
	if (result == NATIVE_ADVENTURE_RULES_OK && (adding || SDL_RenamePath(current, path)))
	{
		memcpy(id, target, sizeof(target));
	}
	return result;
}

bool NativeAdventureLibrary_Delete(const char *id)
{
	char path[NATIVE_ID_FILE_PATH_SIZE];
	return NativeIdFiles_Path(&s_adventureFolder, id, path, sizeof(path)) && SDL_RemovePath(path);
}
