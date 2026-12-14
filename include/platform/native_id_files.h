#ifndef CTR_NATIVE_ID_FILES_H
#define CTR_NATIVE_ID_FILES_H

// Folders of player content that keep one file per entry, known by its file's name without the
// extension. It is an opaque 32-digit hexadecimal ID, which renaming an entry never changes, or,
// in a named folder, any name that a file can have.

#include <stdbool.h>
#include <stddef.h>

enum
{
	NATIVE_FILE_ID_SIZE = 33,
	NATIVE_FILE_NAME_SIZE = 256,
	NATIVE_ID_FILE_PATH_SIZE = 1024,
};

struct NativeIdFolder
{
	const char *name;
	// With its dot.
	const char *extension;
	bool named;
};

// False for an ID that is not one, so a path never leaves the folder.
bool NativeIdFiles_Path(const struct NativeIdFolder *folder, const char *id, char *path, size_t size);

// Picks an ID no file has and makes sure the folder is there. `id` is unchanged on failure.
bool NativeIdFiles_New(const struct NativeIdFolder *folder, char id[NATIVE_FILE_ID_SIZE]);

// The same for a named folder: takes `name`, as far as a file can have it, and numbers it when
// another file does. `current` is the entry's file, or empty for a new one.
bool NativeIdFiles_NewName(const struct NativeIdFolder *folder, const char *name, const char *current, char id[NATIVE_FILE_NAME_SIZE]);

typedef void (*NativeIdFileVisitor)(void *context, const char *id);
// Visits the folder's entries in no particular order, skipping files named otherwise.
bool NativeIdFiles_Visit(const struct NativeIdFolder *folder, NativeIdFileVisitor visitor, void *context);

#endif
