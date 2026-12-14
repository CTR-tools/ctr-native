#ifndef CTR_NATIVE_HASH_H
#define CTR_NATIVE_HASH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* 64-bit FNV-1a, to tell file contents apart. */
#define NATIVE_HASH_SEED UINT64_C(14695981039346656037)

static inline uint64_t NativeHash_Bytes(uint64_t hash, const void *bytes, size_t size)
{
	const unsigned char *p = bytes;
	for (size_t i = 0; i < size; i++) { hash = (hash ^ p[i]) * UINT64_C(1099511628211); }
	return hash;
}

static inline bool NativeHash_File(const char *path, uint64_t *result)
{
	FILE *file = fopen(path, "rb");
	if (file == NULL) { return false; }
	unsigned char buffer[8192];
	uint64_t hash = NATIVE_HASH_SEED;
	size_t count;
	while ((count = fread(buffer, 1, sizeof(buffer), file)) != 0) { hash = NativeHash_Bytes(hash, buffer, count); }
	const bool read = !ferror(file);
	fclose(file);
	*result = hash;
	return read;
}

#endif
