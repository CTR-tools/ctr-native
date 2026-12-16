#ifndef NATIVE_LANGUAGE_DISC_H
#define NATIVE_LANGUAGE_DISC_H

#include <macros.h>
#include <platform/native_bytes.h>
#include <string.h>

enum NativeLanguageSlot
{
	NATIVE_LANGUAGE_ENGLISH = 1,
	NATIVE_LANGUAGE_FRENCH = 3,
	NATIVE_LANGUAGE_GERMAN,
	NATIVE_LANGUAGE_ITALIAN,
	NATIVE_LANGUAGE_SPANISH,
	NATIVE_LANGUAGE_DUTCH,
};

// Retail LNG text file: string count, table offset, then NUL-terminated strings.
enum { NATIVE_LANGUAGE_TEXT_HEADER_BYTES = 8 };

// Bounds-checked string lookup; NULL for a missing or malformed entry.
static inline const char *NativeLanguageDisc_TextString(const u8 *bytes, u32 size, int index)
{
	if (bytes == NULL || size < NATIVE_LANGUAGE_TEXT_HEADER_BYTES || index < 0)
	{
		return NULL;
	}
	u32 count = NativeBytes_ReadLE32(bytes);
	u32 table = NativeBytes_ReadLE32(bytes + 4);
	if ((u32)index >= count || table < NATIVE_LANGUAGE_TEXT_HEADER_BYTES || table > size || count > (size - table) / 4)
	{
		return NULL;
	}
	u32 offset = NativeBytes_ReadLE32(bytes + table + (u32)index * 4);
	if (offset < NATIVE_LANGUAGE_TEXT_HEADER_BYTES || offset >= table || memchr(bytes + offset, 0, table - offset) == NULL)
	{
		return NULL;
	}
	return (const char *)bytes + offset;
}

static inline const char *NativeLanguageDisc_VoiceCode(int slot)
{
	switch (slot)
	{
	case NATIVE_LANGUAGE_FRENCH: return "FRN";
	case NATIVE_LANGUAGE_GERMAN: return "GRM";
	case NATIVE_LANGUAGE_ITALIAN: return "ITL";
	case NATIVE_LANGUAGE_SPANISH: return "SPN";
	case NATIVE_LANGUAGE_DUTCH: return "DCH";
	default: return "ENG";
	}
}

// The caller owns *bytesOut and frees it with free(). Only European retail
// language slots are accepted; the base image remains the English source.
int NativeLanguageDisc_ReadText(int slot, u8 **bytesOut, u32 *sizeOut);
const char *NativeLanguageDisc_SelfName(int slot);
int NativeLanguageDisc_HasText(int slot);
int NativeLanguageDisc_HasAnyText(void);
// Returns an owned PAL XNF buffer and records availability for the language menu.
int NativeLanguageDisc_ReadVoiceIndex(int slot, u8 **bytes, int *size);
int NativeLanguageDisc_HasVoice(int slot);
int NativeLanguageDisc_PalIndex(int usIndex);
int NativeLanguageDisc_PalXaIndex(int category, int usIndex);

struct NativeLanguageVoiceSample
{
	u8 *data;
	u32 size;
	u16 pitch;
	u16 duration;
	u8 flags;
	u8 volume;
};

int NativeLanguageDisc_ReadVoiceSample(int language, int soundID, struct NativeLanguageVoiceSample *sample);

#endif
