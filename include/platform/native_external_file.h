#ifndef CTR_NATIVE_EXTERNAL_FILE_H
#define CTR_NATIVE_EXTERNAL_FILE_H

#include <stddef.h>
#include <stdio.h>

struct NativeExternalFile;
struct NativeExternalFile *NativeExternalFile_Open(const char *path);
size_t NativeExternalFile_Size(const struct NativeExternalFile *file);
size_t NativeExternalFile_SectorBytes(const struct NativeExternalFile *file);
int NativeExternalFile_Read(struct NativeExternalFile *file, void *destination, size_t capacity);
void NativeExternalFile_Close(struct NativeExternalFile *file);

// Creates a binary stream only if the path is absent; the caller closes it.
FILE *NativeExternalFile_CreateExclusive(const char *path);

// Normalizes separators and trailing slashes before comparing; rejects "." and "..".
int NativeExternalFile_IsImmediateChild(const char *root, const char *path);
// Removes a file or a directory and its contents. A missing path succeeds.
int NativeExternalFile_RemoveTree(const char *path);
// The path of name in a directory, or of name-2, name-3... when taken. False when it does not fit.
int NativeExternalFile_FreePath(char *out, size_t size, const char *directory, const char *name);

#endif
