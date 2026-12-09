#ifndef CTR_NATIVE_CHARACTER_ATTEMPT_MEMORY_PACK_C
#define CTR_NATIVE_CHARACTER_ATTEMPT_MEMORY_PACK_C
/* Attempt: racer models inside an "MP29" memory pack, an appended entry that holds the
 * models' in-memory images with absolute pointers instead of one model file each. Each
 * model is converted to a model file whose pointer map follows the model's structure:
 * a value-range scan would relocate words that only look like pointers. Included by
 * native_content_import.c. */

enum
{
	MEMORY_PACK_BASE = 0x80260000,
	MEMORY_PACK_FIRST_MODEL = 0x10,
	MEMORY_PACK_MAX_HEADERS = 8,
	MEMORY_PACK_MAX_MODELS = 64,
	MEMORY_PACK_NAME_BYTES = 16,
	MEMORY_PACK_HEADER_COUNT = 18,
	MEMORY_PACK_HEADERS = 20,
	MEMORY_PACK_ID = 16,
	MEMORY_PACK_ALIGNMENT = 4,
	MEMORY_PACK_NO_ID = 0xffff,
	MEMORY_PACK_HEADER_BYTES = 64,
	MEMORY_PACK_COMMANDS = 0x20,
	MEMORY_PACK_FRAMES = 0x24,
	MEMORY_PACK_LAYOUTS = 0x28,
	MEMORY_PACK_COLORS = 0x2c,
	MEMORY_PACK_DELTAS = 0x30,
	MEMORY_PACK_ANIMATION_COUNT = 0x34,
	MEMORY_PACK_ANIMATIONS = 0x38,
	MEMORY_PACK_ANIMTEX = 0x3c,
	MEMORY_PACK_ANIMATION_DELTAS = 0x14,
	MEMORY_PACK_LAYOUT_INDEX_MASK = 0x1ff
};

static const uint32_t MEMORY_PACK_COMMAND_END = UINT32_C(0xffffffff);

static const char MEMORY_PACK_MAGIC[] = "MP29";
static const char MEMORY_PACK_PLACEHOLDER[] = "empty";

struct MemoryPackModel
{
	const unsigned char *image; /* the model's bytes within the pack */
	size_t size;
	uint32_t base;              /* absolute address of image[0] */
	uint32_t *pointers;         /* offsets of the pointer words, ascending once finished */
	size_t pointerCount, pointerCapacity;
};

static uint32_t MemoryPack_Word(const struct MemoryPackModel *model, size_t offset)
{
	return NativeBytes_ReadLE32(model->image + offset);
}

/* Marks the word at offset as a pointer inside the model; its target offset, or SIZE_MAX. */
static size_t MemoryPack_Pointer(struct MemoryPackModel *model, size_t offset)
{
	if (offset > model->size || model->size - offset < sizeof(uint32_t)) { return SIZE_MAX; }
	uint32_t value = MemoryPack_Word(model, offset);
	if (value < model->base || value - model->base >= model->size || value % MEMORY_PACK_ALIGNMENT != 0) { return SIZE_MAX; }
	if (model->pointerCount == model->pointerCapacity) { return SIZE_MAX; }
	model->pointers[model->pointerCount++] = (uint32_t)offset;
	return value - model->base;
}

static int MemoryPack_CompareOffsets(const void *a, const void *b)
{
	uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
	return x < y ? -1 : x > y;
}

/* Highest texture layout index a command list refers to, after its first word; SIZE_MAX
   when the list is not terminated within the model. */
static size_t MemoryPack_LayoutCount(const struct MemoryPackModel *model, size_t commands)
{
	size_t most = 0;
	for (size_t at = commands; at + sizeof(uint32_t) <= model->size; at += sizeof(uint32_t))
	{
		uint32_t word = MemoryPack_Word(model, at);
		if (word == MEMORY_PACK_COMMAND_END) { return most; }
		if (at > commands && (word & MEMORY_PACK_LAYOUT_INDEX_MASK) > most) { most = word & MEMORY_PACK_LAYOUT_INDEX_MASK; }
	}
	return SIZE_MAX;
}

static bool MemoryPack_Animations(struct MemoryPackModel *model, size_t header)
{
	uint32_t count = MemoryPack_Word(model, header + MEMORY_PACK_ANIMATION_COUNT);
	if (count == 0) { return true; }
	size_t list = MemoryPack_Pointer(model, header + MEMORY_PACK_ANIMATIONS);
	if (list == SIZE_MAX || count > model->size / sizeof(uint32_t)) { return false; }
	for (uint32_t i = 0; i < count; i++)
	{
		size_t animation = MemoryPack_Pointer(model, list + i * sizeof(uint32_t));
		if (animation == SIZE_MAX || animation > model->size) { return false; }
		if (animation + MEMORY_PACK_ANIMATION_DELTAS + sizeof(uint32_t) > model->size) { return false; }
		if (MemoryPack_Word(model, animation + MEMORY_PACK_ANIMATION_DELTAS) != 0 &&
		    MemoryPack_Pointer(model, animation + MEMORY_PACK_ANIMATION_DELTAS) == SIZE_MAX) { return false; }
	}
	return true;
}

static bool MemoryPack_Header(struct MemoryPackModel *model, size_t header)
{
	if (header > model->size || model->size - header < MEMORY_PACK_HEADER_BYTES) { return false; }
	size_t commands = MemoryPack_Pointer(model, header + MEMORY_PACK_COMMANDS);
	size_t layouts = MemoryPack_Pointer(model, header + MEMORY_PACK_LAYOUTS);
	if (commands == SIZE_MAX || layouts == SIZE_MAX || MemoryPack_Pointer(model, header + MEMORY_PACK_COLORS) == SIZE_MAX) { return false; }
	static const size_t optional[] = {MEMORY_PACK_FRAMES, MEMORY_PACK_DELTAS, MEMORY_PACK_ANIMTEX};
	for (size_t i = 0; i < SDL_arraysize(optional); i++)
	{
		if (MemoryPack_Word(model, header + optional[i]) != 0 && MemoryPack_Pointer(model, header + optional[i]) == SIZE_MAX) { return false; }
	}
	size_t layoutCount = MemoryPack_LayoutCount(model, commands);
	if (layoutCount == SIZE_MAX) { return false; }
	for (size_t i = 0; i < layoutCount; i++)
	{
		if (MemoryPack_Pointer(model, layouts + i * sizeof(uint32_t)) == SIZE_MAX) { return false; }
	}
	return MemoryPack_Animations(model, header);
}

/* The model's file: payload size, payload with pointers made relative, and the map. */
static unsigned char *MemoryPack_ModelFile(const unsigned char *image, size_t size, uint32_t base, size_t *fileSize)
{
	struct MemoryPackModel model = {image, size, base, NULL, 0, size / sizeof(uint32_t)};
	model.pointers = SDL_malloc(model.pointerCapacity * sizeof(uint32_t));
	if (model.pointers == NULL) { return NULL; }
	unsigned char *file = NULL;
	size_t headers = MemoryPack_Pointer(&model, MEMORY_PACK_HEADERS);
	unsigned int count = NativeBytes_ReadLE16(image + MEMORY_PACK_HEADER_COUNT);
	bool valid = headers != SIZE_MAX && count != 0 && count <= MEMORY_PACK_MAX_HEADERS;
	for (unsigned int i = 0; valid && i < count; i++) { valid = MemoryPack_Header(&model, headers + i * MEMORY_PACK_HEADER_BYTES); }
	if (valid)
	{
		qsort(model.pointers, model.pointerCount, sizeof(uint32_t), MemoryPack_CompareOffsets);
		size_t unique = 0;
		for (size_t i = 0; i < model.pointerCount; i++)
		{
			if (unique == 0 || model.pointers[unique - 1] != model.pointers[i]) { model.pointers[unique++] = model.pointers[i]; }
		}
		model.pointerCount = unique;
		*fileSize = sizeof(uint32_t) + size + sizeof(uint32_t) + unique * sizeof(uint32_t);
		file = SDL_malloc(*fileSize);
	}
	if (file != NULL)
	{
		NativeBytes_WriteLE32(file, (uint32_t)size);
		memcpy(file + sizeof(uint32_t), image, size);
		unsigned char *payload = file + sizeof(uint32_t);
		for (size_t i = 0; i < model.pointerCount; i++)
		{
			NativeBytes_WriteLE32(payload + model.pointers[i], MemoryPack_Word(&model, model.pointers[i]) - base);
		}
		unsigned char *map = payload + size;
		NativeBytes_WriteLE32(map, (uint32_t)(model.pointerCount * sizeof(uint32_t)));
		for (size_t i = 0; i < model.pointerCount; i++) { NativeBytes_WriteLE32(map + sizeof(uint32_t) * (i + 1), model.pointers[i]); }
	}
	SDL_free(model.pointers);
	return file;
}

/* A model starts with its name, the no-ID marker, a header count and a pointer into the pack. */
static bool MemoryPack_ModelAt(const unsigned char *pack, size_t size, size_t offset)
{
	if (offset + MEMORY_PACK_HEADERS + sizeof(uint32_t) > size) { return false; }
	const unsigned char *name = pack + offset;
	size_t length = 0;
	while (length < MEMORY_PACK_NAME_BYTES && name[length] != 0 && name[length] >= ' ' && name[length] < 0x7f) { length++; }
	if (length == 0 || length == MEMORY_PACK_NAME_BYTES) { return false; }
	for (size_t i = length; i < MEMORY_PACK_NAME_BYTES; i++)
	{
		if (name[i] != 0) { return false; }
	}
	uint32_t pointer = NativeBytes_ReadLE32(pack + offset + MEMORY_PACK_HEADERS);
	return NativeBytes_ReadLE16(pack + offset + MEMORY_PACK_ID) == MEMORY_PACK_NO_ID &&
	       NativeBytes_ReadLE16(pack + offset + MEMORY_PACK_HEADER_COUNT) != 0 &&
	       pointer >= MEMORY_PACK_BASE + offset && pointer - MEMORY_PACK_BASE < size &&
	       SDL_strcasecmp((const char *)name, MEMORY_PACK_PLACEHOLDER) != 0;
}

/* Writes each model of an MP29 entry as <entry>-<n>.ctr; models up to the next one's start. */
static bool MemoryPack_ExtractModels(const unsigned char *pack, size_t size, unsigned int entry, const char *directory)
{
	if (size <= MEMORY_PACK_FIRST_MODEL || memcmp(pack, MEMORY_PACK_MAGIC, sizeof(MEMORY_PACK_MAGIC) - 1) != 0) { return true; }
	size_t starts[MEMORY_PACK_MAX_MODELS];
	size_t found = 0;
	for (size_t at = MEMORY_PACK_FIRST_MODEL; at < size && found < MEMORY_PACK_MAX_MODELS; at += MEMORY_PACK_ALIGNMENT)
	{
		if (MemoryPack_ModelAt(pack, size, at)) { starts[found++] = at; }
	}
	for (size_t i = 0; i < found; i++)
	{
		size_t end = i + 1 < found ? starts[i + 1] : size;
		size_t fileSize = 0;
		unsigned char *file = MemoryPack_ModelFile(pack + starts[i], end - starts[i], MEMORY_PACK_BASE + (uint32_t)starts[i], &fileSize);
		if (file == NULL) { continue; }
		char name[32], path[PATCH_PATH_BYTES];
		SDL_snprintf(name, sizeof(name), "%04u-%02u.ctr", entry, (unsigned int)i);
		bool written = ContentImport_Path(path, directory, name) && SDL_SaveFile(path, file, fileSize);
		SDL_free(file);
		if (!written) { return false; }
	}
	return true;
}

#endif
