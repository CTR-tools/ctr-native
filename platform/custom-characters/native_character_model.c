#include <platform/custom-characters/native_character_model.h>
#include <platform/native_dram_validate.h>
#include <platform/native_external_file.h>
#include <render_bucket_scratch.h>
#include <SDL3/SDL.h>

#include <stdint.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

enum
{
	CHARACTER_MODEL_WORD_BYTES = 4,
	CHARACTER_MODEL_FILE_PREFIX_BYTES = 4,
	CHARACTER_MODEL_GROUP_BYTES = 24,
	CHARACTER_MODEL_HEADER_BYTES = 64,
	CHARACTER_MODEL_ID_OFFSET = 16,
	CHARACTER_MODEL_NO_ID = 0xffff,
	CHARACTER_MODEL_POSE_ID = 0x7ffe, /* any ID but the no-ID marker */
	CHARACTER_MODEL_COUNT_OFFSET = 18,
	CHARACTER_MODEL_HEADERS_OFFSET = 20,
	/* ModelHeader fields. */
	CHARACTER_MODEL_COMMANDS_OFFSET = 0x20,
	CHARACTER_MODEL_FRAME_OFFSET = 0x24,
	CHARACTER_MODEL_TEXTURES_OFFSET = 0x28,
	CHARACTER_MODEL_COLORS_OFFSET = 0x2c,
	CHARACTER_MODEL_DELTAS_OFFSET = 0x30,
	CHARACTER_MODEL_ANIMATION_COUNT_OFFSET = 0x34,
	CHARACTER_MODEL_ANIMATIONS_OFFSET = 0x38,
	/* ModelAnim and ModelFrame. */
	CHARACTER_MODEL_ANIMATION_BYTES = 0x18,
	CHARACTER_MODEL_ANIMATION_FRAMES_OFFSET = 0x10,
	CHARACTER_MODEL_ANIMATION_FRAME_SIZE_OFFSET = 0x12,
	CHARACTER_MODEL_ANIMATION_DELTAS_OFFSET = 0x14,
	CHARACTER_MODEL_ANIMATION_FRAME_MASK = 0x7fff,
	CHARACTER_MODEL_ANIMATION_INTERPOLATED = 0x8000,
	CHARACTER_MODEL_FRAME_BYTES = 0x1c,
	CHARACTER_MODEL_FRAME_VERTICES_OFFSET = 0x18,
	CHARACTER_MODEL_VERTEX_BYTES = 3,
	CHARACTER_MODEL_TEXTURE_LAYOUT_BYTES = 12,
	/* Draw command and delta fields, as RenderBucket decodes them. */
	CHARACTER_MODEL_COMMAND_COLOR_SHIFT = 7,
	CHARACTER_MODEL_COMMAND_COLOR_MASK = 0x1fc,
	CHARACTER_MODEL_COMMAND_TEXTURE_MASK = 0x1ff,
	CHARACTER_MODEL_COMMAND_KIND_SHIFT = 16,
	CHARACTER_MODEL_DELTA_X_SHIFT = 6,
	CHARACTER_MODEL_DELTA_Z_SHIFT = 3,
	CHARACTER_MODEL_DELTA_BITS_MASK = 7,
	CHARACTER_MODEL_DELTA_AXES = 3,
	CHARACTER_MODEL_STREAM_WORD_BITS = 32,
};

static const uint32_t CHARACTER_MODEL_COMMAND_END = 0xffffffffu;
static const uint32_t CHARACTER_MODEL_COMMAND_CACHED = 0x04000000u;

_Static_assert(RENDER_BUCKET_STACK_ENTRIES > 0xff, "the scratch stack covers every 8-bit command stack index");

/* The payload before relocation: a pointer field holds a payload offset when the
   pointer map lists it, and must be null otherwise. The loaded buffer ends after the map. */
struct CharacterModelData
{
	const unsigned char *payload;
	uint32_t size, loaded;
	bool *relocated;
};

/* What a header's command list reads. */
struct CharacterModelCommands
{
	uint32_t vertices, colorBytes, textures;
};

static bool CharacterModel_Fits(uint32_t start, uint64_t bytes, uint32_t limit)
{
	return start <= limit && bytes <= limit - start;
}

static bool CharacterModel_Word(const struct CharacterModelData *model, uint32_t offset, uint32_t *value)
{
	if (!CharacterModel_Fits(offset, CHARACTER_MODEL_WORD_BYTES, model->size)) { return false; }
	*value = NativeDramValidate_Read32(model->payload + offset);
	return true;
}

/* Only for offsets inside a structure already checked to fit. */
static unsigned int CharacterModel_Half(const struct CharacterModelData *model, uint32_t offset)
{
	return (unsigned int)model->payload[offset] | (unsigned int)model->payload[offset + 1] << 8;
}

/* *present is false for a null pointer. */
static bool CharacterModel_Pointer(const struct CharacterModelData *model, uint32_t offset, uint32_t *target, bool *present)
{
	if (offset % CHARACTER_MODEL_WORD_BYTES != 0 || !CharacterModel_Word(model, offset, target)) { return false; }
	*present = model->relocated[offset / CHARACTER_MODEL_WORD_BYTES];
	return *present ? *target < model->size : *target == 0;
}

/* A pointer to an aligned structure of the given size inside the payload. */
static bool CharacterModel_Structure(const struct CharacterModelData *model, uint32_t offset, uint32_t bytes,
    uint32_t *target, bool *present)
{
	return CharacterModel_Pointer(model, offset, target, present) &&
	       (!*present || (*target % CHARACTER_MODEL_WORD_BYTES == 0 && CharacterModel_Fits(*target, bytes, model->size)));
}

static void CharacterModel_UseColor(struct CharacterModelCommands *commands, uint32_t offset)
{
	if (offset + CHARACTER_MODEL_WORD_BYTES > commands->colorBytes) { commands->colorBytes = offset + CHARACTER_MODEL_WORD_BYTES; }
}

/* A terminated command list whose color count fits the scratch cache. */
static bool CharacterModel_ScanCommands(const struct CharacterModelData *model, uint32_t list, struct CharacterModelCommands *commands)
{
	uint32_t colors = 0, command = 0;
	if (!CharacterModel_Word(model, list, &colors) || colors > RENDER_BUCKET_COLOR_CACHE_ENTRIES) { return false; }
	for (uint32_t offset = list + CHARACTER_MODEL_WORD_BYTES;; offset += CHARACTER_MODEL_WORD_BYTES)
	{
		if (!CharacterModel_Word(model, offset, &command)) { return false; }
		if (command == CHARACTER_MODEL_COMMAND_END) { return true; }
		CharacterModel_UseColor(commands, (command >> CHARACTER_MODEL_COMMAND_COLOR_SHIFT) & CHARACTER_MODEL_COMMAND_COLOR_MASK);
		if (command >> CHARACTER_MODEL_COMMAND_KIND_SHIFT == 0)
		{
			/* A color-only command reads a second color. */
			CharacterModel_UseColor(commands, command & CHARACTER_MODEL_COMMAND_COLOR_MASK);
			continue;
		}
		uint32_t texture = command & CHARACTER_MODEL_COMMAND_TEXTURE_MASK;
		if (texture > commands->textures) { commands->textures = texture; }
		if ((command & CHARACTER_MODEL_COMMAND_CACHED) == 0) { commands->vertices++; }
	}
}

/* Bytes of one frame's vertex stream: packed bytes, or the delta bits of each vertex. */
static bool CharacterModel_StreamBytes(const struct CharacterModelData *model, uint32_t deltas, bool compressed,
    uint32_t vertices, uint64_t *bytes)
{
	if (!compressed)
	{
		*bytes = (uint64_t)vertices * CHARACTER_MODEL_VERTEX_BYTES;
		return true;
	}
	if (!CharacterModel_Fits(deltas, (uint64_t)vertices * CHARACTER_MODEL_WORD_BYTES, model->size)) { return false; }
	uint64_t bits = 0;
	for (uint32_t i = 0; i < vertices; i++)
	{
		uint32_t delta = NativeDramValidate_Read32(model->payload + deltas + i * CHARACTER_MODEL_WORD_BYTES);
		/* Each axis stores one bit more than its field. */
		bits += ((delta >> CHARACTER_MODEL_DELTA_X_SHIFT) & CHARACTER_MODEL_DELTA_BITS_MASK) +
		        ((delta >> CHARACTER_MODEL_DELTA_Z_SHIFT) & CHARACTER_MODEL_DELTA_BITS_MASK) +
		        (delta & CHARACTER_MODEL_DELTA_BITS_MASK) + CHARACTER_MODEL_DELTA_AXES;
	}
	*bytes = (bits + CHARACTER_MODEL_STREAM_WORD_BITS - 1) / CHARACTER_MODEL_STREAM_WORD_BITS * CHARACTER_MODEL_WORD_BYTES;
	return true;
}

/* Consecutive frames from first, each followed by its vertex stream. An interpolating
   draw also reads the frame after the current one, at the current frame's vertex offset;
   following adds that frame after the last. */
static bool CharacterModel_CheckFrames(const struct CharacterModelData *model, uint32_t first, uint32_t count,
    uint32_t frameSize, bool following, uint64_t streamBytes)
{
	uint32_t largestOffset = 0;
	uint64_t frame = first;
	for (uint32_t i = 0; i < count; i++, frame += frameSize)
	{
		uint32_t offset = 0;
		if (frame > model->size || !CharacterModel_Fits((uint32_t)frame, CHARACTER_MODEL_FRAME_BYTES, model->size) ||
		    !CharacterModel_Word(model, (uint32_t)frame + CHARACTER_MODEL_FRAME_VERTICES_OFFSET, &offset) ||
		    offset < CHARACTER_MODEL_FRAME_BYTES || !CharacterModel_Fits((uint32_t)frame, (uint64_t)offset + streamBytes, model->size))
		{
			return false;
		}
		if (offset > largestOffset) { largestOffset = offset; }
	}
	return !following || (frame <= model->size && CharacterModel_Fits((uint32_t)frame, (uint64_t)largestOffset + streamBytes, model->size));
}

static bool CharacterModel_CheckAnimation(const struct CharacterModelData *model, uint32_t anim, uint32_t vertices)
{
	uint32_t deltas = 0;
	bool compressed = false;
	uint64_t streamBytes = 0;
	if (!CharacterModel_Pointer(model, anim + CHARACTER_MODEL_ANIMATION_DELTAS_OFFSET, &deltas, &compressed) ||
	    !CharacterModel_StreamBytes(model, deltas, compressed, vertices, &streamBytes))
	{
		return false;
	}
	unsigned int frames = CharacterModel_Half(model, anim + CHARACTER_MODEL_ANIMATION_FRAMES_OFFSET);
	uint32_t count = frames & CHARACTER_MODEL_ANIMATION_FRAME_MASK;
	if (count == 0) { return true; }
	/* Interpolated animations store every other frame; an even count interpolates its
	   last frame towards the one after the stored frames. */
	bool following = false;
	if ((frames & CHARACTER_MODEL_ANIMATION_INTERPOLATED) != 0)
	{
		following = count % 2 == 0;
		count = ((count - 1) >> 1) + 1;
	}
	uint32_t frameSize = CharacterModel_Half(model, anim + CHARACTER_MODEL_ANIMATION_FRAME_SIZE_OFFSET);
	return CharacterModel_CheckFrames(model, anim + CHARACTER_MODEL_ANIMATION_BYTES, count, frameSize, following, streamBytes);
}

static bool CharacterModel_CheckAnimations(const struct CharacterModelData *model, uint32_t header, uint32_t vertices)
{
	uint32_t table = 0, count = 0;
	bool present = false;
	if (!CharacterModel_Pointer(model, header + CHARACTER_MODEL_ANIMATIONS_OFFSET, &table, &present) ||
	    !CharacterModel_Word(model, header + CHARACTER_MODEL_ANIMATION_COUNT_OFFSET, &count))
	{
		return false;
	}
	/* The draw indexes the table whenever the header counts animations. */
	if (!present) { return count == 0; }
	if (count > INT16_MAX || !CharacterModel_Fits(table, (uint64_t)count * CHARACTER_MODEL_WORD_BYTES, model->size)) { return false; }
	for (uint32_t i = 0; i < count; i++)
	{
		uint32_t anim = 0;
		bool exists = false;
		if (!CharacterModel_Structure(model, table + i * CHARACTER_MODEL_WORD_BYTES, CHARACTER_MODEL_ANIMATION_BYTES, &anim, &exists) ||
		    (exists && !CharacterModel_CheckAnimation(model, anim, vertices)))
		{
			return false;
		}
	}
	return true;
}

/* Every layout a command indexes; without a table, textured commands are skipped. */
static bool CharacterModel_CheckTextures(const struct CharacterModelData *model, uint32_t header, uint32_t used)
{
	uint32_t table = 0;
	bool present = false;
	if (!CharacterModel_Pointer(model, header + CHARACTER_MODEL_TEXTURES_OFFSET, &table, &present)) { return false; }
	for (uint32_t i = 0; present && i < used; i++)
	{
		uint32_t layout = 0;
		bool exists = false;
		if (!CharacterModel_Structure(model, table + i * CHARACTER_MODEL_WORD_BYTES, CHARACTER_MODEL_TEXTURE_LAYOUT_BYTES, &layout, &exists))
		{
			return false;
		}
	}
	return true;
}

/* Everything the draw and the animation rebuild read from one header. */
static bool CharacterModel_CheckHeader(const struct CharacterModelData *model, uint32_t header)
{
	struct CharacterModelCommands commands = {0};
	uint32_t list = 0, colors = 0, frame = 0, deltas = 0;
	bool hasList = false, hasColors = false, hasFrame = false, compressed = false;
	if (!CharacterModel_Pointer(model, header + CHARACTER_MODEL_COMMANDS_OFFSET, &list, &hasList) ||
	    !CharacterModel_Pointer(model, header + CHARACTER_MODEL_COLORS_OFFSET, &colors, &hasColors) ||
	    !CharacterModel_Pointer(model, header + CHARACTER_MODEL_FRAME_OFFSET, &frame, &hasFrame) ||
	    !CharacterModel_Pointer(model, header + CHARACTER_MODEL_DELTAS_OFFSET, &deltas, &compressed) ||
	    (hasList && !CharacterModel_ScanCommands(model, list, &commands)))
	{
		return false;
	}
	/* The colors a command uses may lie in the pointer map, still inside the loaded buffer. */
	if (hasColors && !CharacterModel_Fits(colors, commands.colorBytes, model->loaded)) { return false; }
	uint64_t streamBytes = 0;
	if (hasFrame && (!CharacterModel_StreamBytes(model, deltas, compressed, commands.vertices, &streamBytes) ||
	                 !CharacterModel_CheckFrames(model, frame, 1, 0, false, streamBytes)))
	{
		return false;
	}
	return CharacterModel_CheckTextures(model, header, commands.textures) &&
	       CharacterModel_CheckAnimations(model, header, commands.vertices);
}

/* Marks the pointers the relocation map lists; false when memory runs out. */
static bool CharacterModel_Open(struct CharacterModelData *model, const unsigned char *bytes, size_t size)
{
	*model = (struct CharacterModelData){.payload = bytes + CHARACTER_MODEL_FILE_PREFIX_BYTES,
	                                     .size = NativeDramValidate_Read32(bytes),
	                                     .loaded = (uint32_t)(size - CHARACTER_MODEL_FILE_PREFIX_BYTES)};
	model->relocated = calloc(model->size / CHARACTER_MODEL_WORD_BYTES + 1, sizeof(*model->relocated));
	if (model->relocated == NULL) { return false; }
	const unsigned char *map = model->payload + model->size;
	uint32_t mapSize = NativeDramValidate_Read32(map);
	for (uint32_t i = 0; i < mapSize; i += CHARACTER_MODEL_WORD_BYTES)
	{
		model->relocated[NativeDramValidate_Read32(map + CHARACTER_MODEL_WORD_BYTES + i) / CHARACTER_MODEL_WORD_BYTES] = true;
	}
	return true;
}

/* Runs after the pointer map has been checked against the payload. */
static bool CharacterModel_CheckData(const unsigned char *bytes, size_t size, uint32_t headers, unsigned int count)
{
	struct CharacterModelData model;
	if (!CharacterModel_Open(&model, bytes, size)) { return false; }
	bool valid = true;
	for (unsigned int i = 0; valid && i < count; i++)
	{
		valid = CharacterModel_CheckHeader(&model, headers + i * CHARACTER_MODEL_HEADER_BYTES);
	}
	free(model.relocated);
	return valid;
}

/* Adds the layouts one header's commands index that are not stored yet. */
static bool CharacterModel_AddLayouts(const struct CharacterModelData *model, uint32_t header, uint32_t *offsets,
    size_t capacity, size_t *count)
{
	struct CharacterModelCommands commands = {0};
	uint32_t list = 0, table = 0;
	bool hasList = false, hasTable = false;
	if (!CharacterModel_Pointer(model, header + CHARACTER_MODEL_COMMANDS_OFFSET, &list, &hasList) ||
	    !CharacterModel_Pointer(model, header + CHARACTER_MODEL_TEXTURES_OFFSET, &table, &hasTable) ||
	    (hasList && !CharacterModel_ScanCommands(model, list, &commands)))
	{
		return false;
	}
	for (uint32_t i = 0; hasTable && i < commands.textures; i++)
	{
		uint32_t layout = 0;
		bool exists = false;
		if (!CharacterModel_Pointer(model, table + i * CHARACTER_MODEL_WORD_BYTES, &layout, &exists)) { return false; }
		uint32_t offset = layout + CHARACTER_MODEL_FILE_PREFIX_BYTES;
		size_t known = 0;
		while (exists && known < *count && offsets[known] != offset) { known++; }
		if (!exists || known < *count) { continue; }
		if (*count == capacity) { return false; }
		offsets[(*count)++] = offset;
	}
	return true;
}

size_t NativeCharacterModel_TextureLayouts(const void *data, size_t size, uint32_t *offsets, size_t capacity)
{
	const unsigned char *bytes = data;
	struct CharacterModelData model;
	if (!NativeCharacterModel_Validate(data, size) || !CharacterModel_Open(&model, bytes, size)) { return 0; }
	const unsigned char *group = bytes + CHARACTER_MODEL_FILE_PREFIX_BYTES;
	unsigned int count = (unsigned int)group[CHARACTER_MODEL_COUNT_OFFSET] | (unsigned int)group[CHARACTER_MODEL_COUNT_OFFSET + 1] << 8;
	uint32_t headers = NativeDramValidate_Read32(group + CHARACTER_MODEL_HEADERS_OFFSET);
	size_t stored = 0;
	bool ok = true;
	for (unsigned int i = 0; ok && i < count; i++)
	{
		ok = CharacterModel_AddLayouts(&model, headers + i * CHARACTER_MODEL_HEADER_BYTES, offsets, capacity, &stored);
	}
	free(model.relocated);
	return ok ? stored : 0;
}

/* A model name is letters, digits and underscores, null padded to its 16 bytes. */
static bool CharacterModel_Name(const unsigned char *bytes, char out[NATIVE_CHARACTER_MODEL_NAME_BYTES])
{
	enum { NAME_BYTES = NATIVE_CHARACTER_MODEL_NAME_BYTES - 1, NAME_MIN = 3 };
	size_t length = 0;
	while (length < NAME_BYTES && (isalnum(bytes[length]) || bytes[length] == '_')) { length++; }
	for (size_t i = length; i < NAME_BYTES; i++)
	{
		if (bytes[i] != 0) { return false; }
	}
	if (length < NAME_MIN) { return false; }
	if (out != NULL)
	{
		memcpy(out, bytes, length);
		out[length] = '\0';
	}
	return true;
}

bool NativeCharacterModel_RacerNames(const void *data, size_t size, char name[NATIVE_CHARACTER_MODEL_NAME_BYTES],
                                     char header[NATIVE_CHARACTER_MODEL_NAME_BYTES])
{
	if (data == NULL || size < CHARACTER_MODEL_FILE_PREFIX_BYTES + CHARACTER_MODEL_HEADERS_OFFSET + CHARACTER_MODEL_WORD_BYTES) { return false; }
	const unsigned char *payload = (const unsigned char *)data + CHARACTER_MODEL_FILE_PREFIX_BYTES;
	size_t payloadSize = size - CHARACTER_MODEL_FILE_PREFIX_BYTES;
	if (!CharacterModel_Name(payload, name) ||
	    (payload[CHARACTER_MODEL_ID_OFFSET] | payload[CHARACTER_MODEL_ID_OFFSET + 1] << 8) != CHARACTER_MODEL_NO_ID)
	{
		return false;
	}
	if (header == NULL) { return true; }
	uint32_t at = NativeDramValidate_Read32(payload + CHARACTER_MODEL_HEADERS_OFFSET);
	return at <= payloadSize && payloadSize - at >= NATIVE_CHARACTER_MODEL_NAME_BYTES - 1 && CharacterModel_Name(payload + at, header);
}

bool NativeCharacterModel_MarkPodiumPose(void *data, size_t size)
{
	if (data == NULL || size < CHARACTER_MODEL_FILE_PREFIX_BYTES + CHARACTER_MODEL_ID_OFFSET + 2) { return false; }
	unsigned char *id = (unsigned char *)data + CHARACTER_MODEL_FILE_PREFIX_BYTES + CHARACTER_MODEL_ID_OFFSET;
	id[0] = CHARACTER_MODEL_POSE_ID & 0xff;
	id[1] = CHARACTER_MODEL_POSE_ID >> 8;
	return true;
}

int NativeCharacterModel_Validate(const void *data, size_t size)
{
	if (size > UINT32_MAX || !NativeDramValidate_PointerMap(data, size, CHARACTER_MODEL_GROUP_BYTES))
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
			return CharacterModel_CheckData(bytes, size, headers, count);
		}
	}
	return 0;
}

int NativeCharacterModel_Read(struct NativeExternalFile *file, void *destination, size_t capacity)
{
	return NativeExternalFile_Read(file, destination, capacity) &&
	       NativeCharacterModel_Validate(destination, NativeExternalFile_Size(file));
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
