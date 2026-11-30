#include <platform/custom-characters/native_character_model.h>
#include <platform/native_dram_validate.h>
#include <platform/native_external_file.h>
#include <SDL3/SDL.h>

#include <stdint.h>

enum
{
	CHARACTER_MODEL_FILE_PREFIX_BYTES = 4,
	CHARACTER_MODEL_GROUP_BYTES = 24,
	CHARACTER_MODEL_HEADER_BYTES = 64,
	CHARACTER_MODEL_ID_OFFSET = 16,
	CHARACTER_MODEL_NO_ID = 0xffff,
	CHARACTER_MODEL_COUNT_OFFSET = 18,
	CHARACTER_MODEL_HEADERS_OFFSET = 20,
	CHARACTER_MODEL_ANIMATION_COUNT_OFFSET = 0x34,
};

int NativeCharacterModel_CheckEnvelope(const void *data, size_t size)
{
	if (!NativeDramValidate_PointerMap(data, size, CHARACTER_MODEL_GROUP_BYTES))
	{
		return 0;
	}
	const unsigned char *bytes = data;
	const unsigned char *group = bytes + CHARACTER_MODEL_FILE_PREFIX_BYTES;
	uint32_t payloadSize = NativeDramValidate_Read32(bytes);
	unsigned int count = (unsigned int)group[CHARACTER_MODEL_COUNT_OFFSET] |
	                     (unsigned int)group[CHARACTER_MODEL_COUNT_OFFSET + 1] << 8;
	uint32_t headers = NativeDramValidate_Read32(group + CHARACTER_MODEL_HEADERS_OFFSET);
	if (count == 0 || count > INT16_MAX || headers < CHARACTER_MODEL_GROUP_BYTES || headers % 4 != 0 ||
	    headers > payloadSize || count > (payloadSize - headers) / CHARACTER_MODEL_HEADER_BYTES)
	{
		return 0;
	}

	/* LOAD_RunPtrMap must relocate the group header pointer before use. */
	const unsigned char *map = group + payloadSize;
	uint32_t mapSize = NativeDramValidate_Read32(map);
	for (size_t i = 0; i < mapSize; i += 4)
	{
		if ((NativeDramValidate_Read32(map + 4 + i) & ~UINT32_C(3)) == CHARACTER_MODEL_HEADERS_OFFSET)
		{
			return 1;
		}
	}
	return 0;
}

int NativeCharacterModel_Read(struct NativeExternalFile *file, void *destination, size_t capacity)
{
	return NativeExternalFile_Read(file, destination, capacity) &&
	       NativeCharacterModel_CheckEnvelope(destination, NativeExternalFile_Size(file));
}

int NativeCharacterModel_AnimationCount(const char *path)
{
	unsigned char word[4];
	SDL_IOStream *stream = SDL_IOFromFile(path, "rb");
	if (stream == NULL) { return 0; }
	bool read = SDL_SeekIO(stream, CHARACTER_MODEL_FILE_PREFIX_BYTES + CHARACTER_MODEL_HEADERS_OFFSET, SDL_IO_SEEK_SET) >= 0 &&
	            SDL_ReadIO(stream, word, sizeof(word)) == sizeof(word);
	uint32_t headers = read ? NativeDramValidate_Read32(word) : 0;
	read = read && SDL_SeekIO(stream, CHARACTER_MODEL_FILE_PREFIX_BYTES + (Sint64)headers + CHARACTER_MODEL_ANIMATION_COUNT_OFFSET,
	                          SDL_IO_SEEK_SET) >= 0 && SDL_ReadIO(stream, word, sizeof(word)) == sizeof(word);
	SDL_CloseIO(stream);
	uint32_t count = read ? NativeDramValidate_Read32(word) : 0;
	return count <= INT16_MAX ? (int)count : 0;
}

bool NativeCharacterModel_IsPodiumPose(const char *path)
{
	unsigned char id[2];
	SDL_IOStream *stream = SDL_IOFromFile(path, "rb");
	if (stream == NULL) { return false; }
	bool read = SDL_SeekIO(stream, CHARACTER_MODEL_FILE_PREFIX_BYTES + CHARACTER_MODEL_ID_OFFSET, SDL_IO_SEEK_SET) >= 0 &&
	            SDL_ReadIO(stream, id, sizeof(id)) == sizeof(id);
	SDL_CloseIO(stream);
	return read && ((unsigned int)id[0] | (unsigned int)id[1] << 8) != CHARACTER_MODEL_NO_ID;
}
