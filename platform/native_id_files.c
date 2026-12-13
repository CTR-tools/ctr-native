#include <platform/native_id_files.h>

#include <platform/native_assets.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

enum { NATIVE_ID_FILES_ATTEMPTS = 16 };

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

bool NativeIdFiles_Path(const struct NativeIdFolder *folder, const char *id, char *path, size_t size)
{
	char directory[NATIVE_ID_FILE_PATH_SIZE];
	if (id == NULL || strlen(id) != NATIVE_FILE_ID_SIZE - 1 || strspn(id, "0123456789abcdef") != NATIVE_FILE_ID_SIZE - 1 ||
	    !NativeIdFiles_Directory(folder, directory, sizeof(directory)))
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
	char id[NATIVE_FILE_ID_SIZE];
	char path[NATIVE_ID_FILE_PATH_SIZE];
	if (strlen(name) < sizeof(id) - 1 || strcmp(name + sizeof(id) - 1, visit->folder->extension) != 0)
	{
		return SDL_ENUM_CONTINUE;
	}
	memcpy(id, name, sizeof(id) - 1);
	id[sizeof(id) - 1] = '\0';
	if (NativeIdFiles_Path(visit->folder, id, path, sizeof(path)))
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
