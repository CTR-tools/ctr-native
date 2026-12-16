#ifndef CTR_NATIVE_XA_TABLE_H
#define CTR_NATIVE_XA_TABLE_H

#include <stddef.h>
#include <stdint.h>
#include <platform/native_bytes.h>

enum NativeXAResult { NATIVE_XA_OK, NATIVE_XA_HEADER, NATIVE_XA_POSITIONS, NATIVE_XA_ENTRIES, NATIVE_XA_RANGE };
enum { NATIVE_XA_EXTRA = 1, NATIVE_XA_GAME = 2, NATIVE_XA_CATEGORIES = 3 };
struct NativeXATable { const unsigned char *bytes; size_t entries; uint32_t tracks; };

static inline enum NativeXAResult NativeXA_Parse(const unsigned char *bytes, size_t size, struct NativeXATable *table)
{
	enum { HEADER = 68, ENTRY_BYTES = 4, VERSION = 102 };
	if (bytes == NULL || table == NULL || size < HEADER ||
	    NativeBytes_ReadLE32(bytes) != UINT32_C(0x464e4958) || NativeBytes_ReadLE32(bytes + 4) != VERSION ||
	    NativeBytes_ReadLE32(bytes + 8) != NATIVE_XA_CATEGORIES) { return NATIVE_XA_HEADER; }
	uint32_t files = NativeBytes_ReadLE32(bytes + 12), tracks = NativeBytes_ReadLE32(bytes + 16);
	if (files > (size - HEADER) / ENTRY_BYTES) { return NATIVE_XA_POSITIONS; }
	size_t entries = HEADER + (size_t)files * ENTRY_BYTES;
	if (tracks > (size - entries) / ENTRY_BYTES) { return NATIVE_XA_ENTRIES; }
	*table = (struct NativeXATable){bytes, entries, tracks};
	return NATIVE_XA_OK;
}

static inline enum NativeXAResult NativeXA_Category(const struct NativeXATable *table, int category,
    uint32_t *first, uint32_t *count)
{
	if (table == NULL || category < 0 || category >= NATIVE_XA_CATEGORIES || first == NULL || count == NULL) { return NATIVE_XA_RANGE; }
	*count = NativeBytes_ReadLE32(table->bytes + 44 + category * 4);
	*first = NativeBytes_ReadLE32(table->bytes + 56 + category * 4);
	return *first <= table->tracks && *count <= table->tracks - *first ? NATIVE_XA_OK : NATIVE_XA_RANGE;
}

// The category range has already been checked by NativeXA_Category.
static inline const unsigned char *NativeXA_EntryAt(const struct NativeXATable *table, uint32_t index)
{
	return table->bytes + table->entries + (size_t)index * 4;
}

/* Borrowed four-byte entry: channel, file number, LE sector limit. */
static inline const unsigned char *NativeXA_TrackEntry(const unsigned char *bytes, size_t size, int category, int track)
{
	struct NativeXATable table;
	uint32_t first, count;
	if (track < 0 || NativeXA_Parse(bytes, size, &table) != NATIVE_XA_OK ||
	    NativeXA_Category(&table, category, &first, &count) != NATIVE_XA_OK || (uint32_t)track >= count) { return NULL; }
	return NativeXA_EntryAt(&table, first + (uint32_t)track);
}

#endif
