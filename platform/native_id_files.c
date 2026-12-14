#include <platform/native_id_files.h>

#include <platform/native_assets.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

enum { NATIVE_ID_FILES_ATTEMPTS = 16, NATIVE_ID_FILES_NAME_ATTEMPTS = 1000 };

static bool NativeIdFiles_Directory(const struct NativeIdFolder *folder, char *directory, size_t size)
{
	const char *base = NativeAssets_GetBaseDir();
	if (base == NULL || base[0] == '\0')
	{
		return false;
	}
	int length = snprintf(directory, size, "%s/%s", base, folder->name);
	return length >= 0 && (size_t)length < size;
}

static bool NativeIdFiles_Valid(const struct NativeIdFolder *folder, const char *id)
{
	if (folder->named)
	{
		return id[0] != '\0' && id[0] != '.' && strpbrk(id, "/\\:") == NULL;
	}
	return strlen(id) == NATIVE_FILE_ID_SIZE - 1 && strspn(id, "0123456789abcdef") == NATIVE_FILE_ID_SIZE - 1;
}

bool NativeIdFiles_Path(const struct NativeIdFolder *folder, const char *id, char *path, size_t size)
{
	char directory[NATIVE_ID_FILE_PATH_SIZE];
	if (id == NULL || !NativeIdFiles_Valid(folder, id) || !NativeIdFiles_Directory(folder, directory, sizeof(directory)))
	{
		return false;
	}
	int length = snprintf(path, size, "%s/%s%s", directory, id, folder->extension);
	return length >= 0 && (size_t)length < size;
}

bool NativeIdFiles_New(const struct NativeIdFolder *folder, char id[NATIVE_FILE_ID_SIZE])
{
	char directory[NATIVE_ID_FILE_PATH_SIZE];
	if (!NativeIdFiles_Directory(folder, directory, sizeof(directory)) || !SDL_CreateDirectory(directory))
	{
		return false;
	}
	for (int i = 0; i < NATIVE_ID_FILES_ATTEMPTS; i++)
	{
		char candidate[NATIVE_FILE_ID_SIZE];
		char path[NATIVE_ID_FILE_PATH_SIZE];
		SDL_PathInfo info;
		snprintf(candidate, sizeof(candidate), "%08x%08x%08x%08x", SDL_rand_bits(), SDL_rand_bits(), SDL_rand_bits(), SDL_rand_bits());
		if (!NativeIdFiles_Path(folder, candidate, path, sizeof(path)))
		{
			return false;
		}
		if (!SDL_GetPathInfo(path, &info))
		{
			memcpy(id, candidate, sizeof(candidate));
			return true;
		}
	}
	return false;
}

// Replaces what some system refuses in a file's name.
static void NativeIdFiles_CleanName(char *name)
{
	for (char *c = name; *c != '\0'; c++)
	{
		if ((unsigned char)*c < ' ' || strchr("/\\:<>\"|?*", *c) != NULL || (c == name && *c == '.'))
		{
			*c = '_';
		}
	}
	for (size_t length = strlen(name); length > 0 && (name[length - 1] == ' ' || name[length - 1] == '.'); length--)
	{
		name[length - 1] = '\0';
	}
}

bool NativeIdFiles_NewName(const struct NativeIdFolder *folder, const char *name, const char *current, char id[NATIVE_FILE_NAME_SIZE])
{
	enum { NUMBER_SIZE = 8 };
	char directory[NATIVE_ID_FILE_PATH_SIZE];
	char base[NATIVE_FILE_NAME_SIZE - NUMBER_SIZE];
	if (!NativeIdFiles_Directory(folder, directory, sizeof(directory)) || !SDL_CreateDirectory(directory))
	{
		return false;
	}
	SDL_utf8strlcpy(base, name, sizeof(base));
	NativeIdFiles_CleanName(base);
	for (int number = 1; number < NATIVE_ID_FILES_NAME_ATTEMPTS; number++)
	{
		char candidate[NATIVE_FILE_NAME_SIZE];
		char path[NATIVE_ID_FILE_PATH_SIZE];
		char suffix[NUMBER_SIZE] = "";
		SDL_PathInfo info;
		if (number > 1)
		{
			SDL_snprintf(suffix, sizeof(suffix), " (%d)", number);
		}
		SDL_snprintf(candidate, sizeof(candidate), "%s%s", base, suffix);
		// Some systems ignore case, so a file never moves to change only that.
		const bool keeps = SDL_strcasecmp(candidate, current) == 0;
		if (!NativeIdFiles_Path(folder, candidate, path, sizeof(path)))
		{
			return false;
		}
		if (keeps || !SDL_GetPathInfo(path, &info))
		{
			SDL_strlcpy(id, keeps ? current : candidate, NATIVE_FILE_NAME_SIZE);
			return true;
		}
	}
	return false;
}

struct NativeIdFilesVisit
{
	const struct NativeIdFolder *folder;
	NativeIdFileVisitor visitor;
	void *context;
};

static SDL_EnumerationResult SDLCALL NativeIdFiles_VisitFile(void *userdata, const char *directory, const char *name)
{
	(void)directory;
	const struct NativeIdFilesVisit *visit = userdata;
	char id[NATIVE_FILE_NAME_SIZE];
	const size_t extension = strlen(visit->folder->extension);
	const size_t length = strlen(name);
	if (length <= extension || length - extension >= sizeof(id) || strcmp(name + length - extension, visit->folder->extension) != 0)
	{
		return SDL_ENUM_CONTINUE;
	}
	SDL_strlcpy(id, name, length - extension + 1);
	if (NativeIdFiles_Valid(visit->folder, id))
	{
		visit->visitor(visit->context, id);
	}
	return SDL_ENUM_CONTINUE;
}

bool NativeIdFiles_Visit(const struct NativeIdFolder *folder, NativeIdFileVisitor visitor, void *context)
{
	char directory[NATIVE_ID_FILE_PATH_SIZE];
	struct NativeIdFilesVisit visit = {folder, visitor, context};
	return NativeIdFiles_Directory(folder, directory, sizeof(directory)) && SDL_CreateDirectory(directory) &&
	       SDL_EnumerateDirectory(directory, NativeIdFiles_VisitFile, &visit);
}
