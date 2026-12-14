#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include <platform/native_external_file.h>
#include <SDL3/SDL.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32)
#include <io.h>
#include <sys/stat.h>
#else
#include <unistd.h>
#endif

enum { NATIVE_EXTERNAL_FILE_SECTOR_SIZE = 2048 };

struct NativeExternalFile
{
	FILE *stream;
	size_t size;
	size_t sectorBytes;
};

struct NativeExternalFile *NativeExternalFile_Open(const char *path)
{
	if (path == NULL)
	{
		return NULL;
	}
	FILE *stream = fopen(path, "rb");
	if (stream == NULL)
	{
		return NULL;
	}
	if (fseek(stream, 0, SEEK_END) != 0)
	{
		fclose(stream);
		return NULL;
	}
	long length = ftell(stream);
	if (length <= 0 || length > INT_MAX - (NATIVE_EXTERNAL_FILE_SECTOR_SIZE - 1) || fseek(stream, 0, SEEK_SET) != 0)
	{
		fclose(stream);
		return NULL;
	}
	struct NativeExternalFile *file = malloc(sizeof(*file));
	if (file == NULL)
	{
		fclose(stream);
		return NULL;
	}
	file->stream = stream;
	file->size = (size_t)length;
	file->sectorBytes = (file->size + NATIVE_EXTERNAL_FILE_SECTOR_SIZE - 1) / NATIVE_EXTERNAL_FILE_SECTOR_SIZE * NATIVE_EXTERNAL_FILE_SECTOR_SIZE;
	return file;
}

size_t NativeExternalFile_Size(const struct NativeExternalFile *file)
{
	return file != NULL ? file->size : 0;
}

size_t NativeExternalFile_SectorBytes(const struct NativeExternalFile *file)
{
	return file != NULL ? file->sectorBytes : 0;
}

int NativeExternalFile_Read(struct NativeExternalFile *file, void *destination, size_t capacity)
{
	if (file == NULL || destination == NULL || capacity < file->sectorBytes || fseek(file->stream, 0, SEEK_SET) != 0)
	{
		return 0;
	}
	if (fread(destination, 1, file->size, file->stream) != file->size || fgetc(file->stream) != EOF || ferror(file->stream))
	{
		return 0;
	}
	memset((unsigned char *)destination + file->size, 0, file->sectorBytes - file->size);
	return 1;
}

void NativeExternalFile_Close(struct NativeExternalFile *file)
{
	if (file != NULL)
	{
		fclose(file->stream);
		free(file);
	}
}

FILE *NativeExternalFile_CreateExclusive(const char *path)
{
	// Windows' C runtime does not implement fopen's C11 "x" mode.
#if defined(_WIN32)
	int descriptor = _open(path, _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY, _S_IREAD | _S_IWRITE);
	FILE *file = descriptor < 0 ? NULL : _fdopen(descriptor, "wb");
#else
	int descriptor = open(path, O_WRONLY | O_CREAT | O_EXCL, 0666);
	FILE *file = descriptor < 0 ? NULL : fdopen(descriptor, "wb");
#endif
	if (descriptor >= 0 && file == NULL)
	{
		int error = errno;
#if defined(_WIN32)
		_close(descriptor);
#else
		close(descriptor);
#endif
		remove(path);
		errno = error;
	}
	return file;
}

enum { NATIVE_EXTERNAL_FILE_PATH_BYTES = 1024 };

static int NativeExternalFile_Normalize(const char *path, char *out, size_t capacity)
{
	size_t written = 0;
	for (size_t i = 0; path[i] != '\0'; i++)
	{
		char c = path[i] == '\\' ? '/' : path[i];
		if (c == '/' && written > 0 && out[written - 1] == '/') { continue; }
		if (written + 1 >= capacity) { return 0; }
		out[written++] = c;
	}
	while (written > 1 && out[written - 1] == '/') { written--; }
	out[written] = '\0';
	return written > 0;
}

int NativeExternalFile_IsImmediateChild(const char *root, const char *path)
{
	char normalizedRoot[NATIVE_EXTERNAL_FILE_PATH_BYTES], normalizedPath[NATIVE_EXTERNAL_FILE_PATH_BYTES];
	if (root == NULL || path == NULL || !NativeExternalFile_Normalize(root, normalizedRoot, sizeof(normalizedRoot)) ||
	    !NativeExternalFile_Normalize(path, normalizedPath, sizeof(normalizedPath)))
	{
		return 0;
	}
	size_t rootLength = strlen(normalizedRoot);
	if (strncmp(normalizedPath, normalizedRoot, rootLength) != 0 || normalizedPath[rootLength] != '/')
	{
		return 0;
	}
	const char *name = normalizedPath + rootLength + 1;
	return name[0] != '\0' && strchr(name, '/') == NULL && strcmp(name, ".") != 0 && strcmp(name, "..") != 0;
}

static SDL_EnumerationResult SDLCALL NativeExternalFile_RemoveEntry(void *userdata, const char *directory, const char *name)
{
	(void)userdata;
	char path[NATIVE_EXTERNAL_FILE_PATH_BYTES];
	int length = SDL_snprintf(path, sizeof(path), "%s/%s", directory, name);
	return length >= 0 && (size_t)length < sizeof(path) && NativeExternalFile_RemoveTree(path) ? SDL_ENUM_CONTINUE : SDL_ENUM_FAILURE;
}

int NativeExternalFile_RemoveTree(const char *path)
{
	SDL_PathInfo info;
	if (path == NULL || !SDL_GetPathInfo(path, &info))
	{
		return path != NULL;
	}
	if (info.type == SDL_PATHTYPE_DIRECTORY && !SDL_EnumerateDirectory(path, NativeExternalFile_RemoveEntry, NULL))
	{
		return 0;
	}
	return SDL_RemovePath(path);
}

int NativeExternalFile_FreePath(char *out, size_t size, const char *directory, const char *name)
{
	SDL_PathInfo existing;
	int length = SDL_snprintf(out, size, "%s/%s", directory, name);
	for (int copy = 2; length >= 0 && (size_t)length < size; copy++)
	{
		if (!SDL_GetPathInfo(out, &existing)) { return 1; }
		length = SDL_snprintf(out, size, "%s/%s-%d", directory, name, copy);
	}
	return 0;
}
