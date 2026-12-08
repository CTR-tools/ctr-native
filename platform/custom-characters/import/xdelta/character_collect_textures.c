/* Included by the character importer. Rebuilds the VRAM a patch gave a character's
   model layouts and packs the texels they use into pages of the character's own,
   written as textures.ctx; see native_character_textures.h. */
#include <platform/custom-characters/native_character_textures.h>
#include <platform/custom-tracks/native_track_validate.h>

enum
{
	TEXTURE_VRAM_WIDTH = 1024,
	TEXTURE_VRAM_HEIGHT = 1024,
	TEXTURE_SET_MAGIC = 0x31565443, /* "CTV1" */
	TEXTURE_SET_HEADER_BYTES = 8,
	TEXTURE_SET_RECORD_BYTES = 16,
	TEXTURE_SET_LIMIT = 64,
	TEXTURE_SET_MAX_BYTES = 8 * 1024 * 1024,
	TEXTURE_LAYOUT_LIMIT = 1024,
	TEXTURE_LAYOUT_BYTES = 12,
	TEXTURE_PAGE_TEXELS = 256,
	TEXTURE_TEXELS_PER_WORD = 4,
	TEXTURE_MODE_SHIFT = 7,
	TEXTURE_MODE_MASK = 3,
	TEXTURE_PAGE_ROW_BIT = 0x10,
	TEXTURE_PAGE_COLUMN_MASK = 0xf,
	TEXTURE_CLUT_X_MASK = 0x3f,
	TEXTURE_CLUT_Y_SHIFT = 6,
	TEXTURE_BLOCK_LIMIT = 2048,
	TEXTURE_MODEL_LIMIT = NATIVE_CHARACTER_MODEL_DETAILS,
	TEXTURE_ICON_RECORDS = 2,
	TEXTURE_NO_ENTRY = -1,
};

/* One 1024x1024 image of VRAM; known marks the words some file wrote. */
struct TextureCanvas
{
	uint16_t *pixels;
	uint8_t *known;
};

static bool TextureCanvas_Create(struct TextureCanvas *canvas)
{
	canvas->pixels = calloc((size_t)TEXTURE_VRAM_WIDTH * TEXTURE_VRAM_HEIGHT, sizeof(*canvas->pixels));
	canvas->known = calloc((size_t)TEXTURE_VRAM_WIDTH * TEXTURE_VRAM_HEIGHT, sizeof(*canvas->known));
	return canvas->pixels != NULL && canvas->known != NULL;
}

static void TextureCanvas_Destroy(struct TextureCanvas *canvas)
{
	free(canvas->pixels);
	free(canvas->known);
	*canvas = (struct TextureCanvas){0};
}

static void TextureCanvas_Put(struct TextureCanvas *canvas, unsigned int x, unsigned int y, unsigned int width, unsigned int height,
    const unsigned char *pixels)
{
	for (unsigned int row = 0; row < height; row++)
	{
		for (unsigned int column = 0; column < width; column++)
		{
			size_t at = (size_t)(y + row) * TEXTURE_VRAM_WIDTH + x + column;
			canvas->pixels[at] = NativeBytes_ReadLE16(pixels + ((size_t)row * width + column) * 2);
			canvas->known[at] = 1;
		}
	}
}

static void TextureCanvas_PutImage(void *canvas, int x, int y, int width, int height, const unsigned char *pixels)
{
	TextureCanvas_Put(canvas, (unsigned int)x, (unsigned int)y, (unsigned int)width, (unsigned int)height, pixels);
}

/* Paints the images of a VRAM file. */
static void TextureCanvas_PaintVrm(struct TextureCanvas *canvas, const unsigned char *vrm, size_t size)
{
	NativeTrackValidate_VrmImages(vrm, size, TextureCanvas_PutImage, canvas);
}

/* A set of VRAM rectangles a patch's own loader uploads: "CTV1", a count, then
   x, y, width, height, offset and size of each rectangle, with its pixels after. */
struct TextureSet
{
	unsigned int entry;
	unsigned char *bytes;
	size_t size;
};

static bool TextureSet_Record(const struct TextureSet *set, size_t index, unsigned int rect[4], const unsigned char **pixels)
{
	const unsigned char *record = set->bytes + TEXTURE_SET_HEADER_BYTES + index * TEXTURE_SET_RECORD_BYTES;
	for (int i = 0; i < 4; i++) { rect[i] = NativeBytes_ReadLE16(record + i * 2); }
	uint32_t offset = NativeBytes_ReadLE32(record + 8), bytes = NativeBytes_ReadLE32(record + 12);
	if (rect[2] == 0 || rect[3] == 0 || rect[0] + rect[2] > TEXTURE_VRAM_WIDTH || rect[1] + rect[3] > TEXTURE_VRAM_HEIGHT ||
	    bytes != rect[2] * rect[3] * 2 || offset > set->size || bytes > set->size - offset) { return false; }
	*pixels = set->bytes + offset;
	return true;
}

static size_t TextureSet_Count(const struct TextureSet *set)
{
	if (set->size < TEXTURE_SET_HEADER_BYTES || NativeBytes_ReadLE32(set->bytes) != TEXTURE_SET_MAGIC) { return 0; }
	size_t count = NativeBytes_ReadLE32(set->bytes + 4);
	return count <= (set->size - TEXTURE_SET_HEADER_BYTES) / TEXTURE_SET_RECORD_BYTES ? count : 0;
}

static void TextureSet_Paint(const struct TextureSet *set, struct TextureCanvas *canvas)
{
	for (size_t i = 0, count = TextureSet_Count(set); i < count; i++)
	{
		unsigned int rect[4];
		const unsigned char *pixels;
		if (TextureSet_Record(set, i, rect, &pixels)) { TextureCanvas_Put(canvas, rect[0], rect[1], rect[2], rect[3], pixels); }
	}
}

/* The retail shared VRAM before and after the patch, and the patch's own sets. */
struct TextureSources
{
	unsigned char *original, *patched;
	size_t originalSize, patchedSize;
	struct TextureSet sets[TEXTURE_SET_LIMIT];
	size_t setCount;
};

static SDL_EnumerationResult SDLCALL TextureSources_VisitSet(void *context, const char *directory, const char *name)
{
	struct TextureSources *sources = context;
	char path[NATIVE_CHARACTER_PATH_BYTES];
	const char *extension = strrchr(name, '.');
	if (extension == NULL || SDL_strcasecmp(extension, ".ctv") != 0 || sources->setCount == TEXTURE_SET_LIMIT) { return SDL_ENUM_CONTINUE; }
	SDL_PathInfo info;
	struct TextureSet *set = &sources->sets[sources->setCount];
	if (!CharacterImport_Path(path, directory, name) || !SDL_GetPathInfo(path, &info) || info.size > TEXTURE_SET_MAX_BYTES) { return SDL_ENUM_CONTINUE; }
	set->entry = (unsigned int)SDL_strtoul(name, NULL, 10);
	set->bytes = SDL_LoadFile(path, &set->size);
	if (set->bytes != NULL && TextureSet_Count(set) != 0) { sources->setCount++; }
	else { SDL_free(set->bytes); }
	return SDL_ENUM_CONTINUE;
}

static unsigned char *TextureSources_Load(const char *work, const char *relative, size_t *size)
{
	char path[NATIVE_CHARACTER_PATH_BYTES];
	SDL_PathInfo info;
	if (!CharacterImport_Path(path, work, relative) || !SDL_GetPathInfo(path, &info) || info.size > TEXTURE_SET_MAX_BYTES) { return NULL; }
	return SDL_LoadFile(path, size);
}

static void TextureSources_Free(struct TextureSources *sources)
{
	SDL_free(sources->original);
	SDL_free(sources->patched);
	for (size_t i = 0; i < sources->setCount; i++) { SDL_free(sources->sets[i].bytes); }
	*sources = (struct TextureSources){0};
}

/* The patch's sets are extracted by the content patch job as appended-textures/<entry>.ctv. */
static void TextureSources_Open(struct TextureSources *sources, const char *work)
{
	char directory[NATIVE_CHARACTER_PATH_BYTES];
	*sources = (struct TextureSources){0};
	sources->original = TextureSources_Load(work, "original/packs/shared.vrm", &sources->originalSize);
	sources->patched = TextureSources_Load(work, "patched/packs/shared.vrm", &sources->patchedSize);
	if (CharacterImport_Path(directory, work, "appended-textures")) { SDL_EnumerateDirectory(directory, TextureSources_VisitSet, sources); }
}

/* A model layout: where its four vertices sit in a texture page, and its palette. */
struct ModelLayout
{
	unsigned int model, offset, clut, page;
	unsigned int u[4], v[4];
	/* Texel rectangle, aligned to whole words, and the block it was packed into. */
	unsigned int left, top, right, bottom;
	int block;
	bool packed;
};

struct TextureBlock
{
	unsigned int page, left, top, right, bottom;
	unsigned int target, x, y;
};

static unsigned int ModelLayout_PageX(const struct ModelLayout *layout)
{
	return (layout->page & TEXTURE_PAGE_COLUMN_MASK) * NATIVE_CHARACTER_TEXTURE_PAGE_WIDTH;
}

static unsigned int ModelLayout_PageY(const struct ModelLayout *layout)
{
	return ((layout->page & TEXTURE_PAGE_ROW_BIT) != 0 ? TEXTURE_PAGE_TEXELS : 0) +
	       ((layout->page & NATIVE_CHARACTER_TEXTURE_EXTENSION_BIT) != 0 ? NATIVE_CHARACTER_TEXTURE_BANK_Y : 0);
}

static unsigned int ModelLayout_ClutX(const struct ModelLayout *layout)
{
	return (layout->clut & TEXTURE_CLUT_X_MASK) * NATIVE_CHARACTER_TEXTURE_PALETTE_WORDS;
}

static unsigned int ModelLayout_ClutY(const struct ModelLayout *layout)
{
	return layout->clut >> TEXTURE_CLUT_Y_SHIFT;
}

/* Reads a layout of a model file; false for pages that are not 4-bit. */
static bool ModelLayout_Read(struct ModelLayout *layout, const unsigned char *bytes, unsigned int model, unsigned int offset)
{
	static const unsigned int uOffsets[4] = {0, 4, 8, 10}, vOffsets[4] = {1, 5, 9, 11};
	const unsigned char *at = bytes + offset;
	*layout = (struct ModelLayout){.model = model, .offset = offset, .clut = NativeBytes_ReadLE16(at + 2),
	                                 .page = NativeBytes_ReadLE16(at + 6), .block = -1};
	if (((layout->page >> TEXTURE_MODE_SHIFT) & TEXTURE_MODE_MASK) != 0) { return false; }
	layout->left = layout->top = TEXTURE_PAGE_TEXELS;
	for (int i = 0; i < 4; i++)
	{
		layout->u[i] = at[uOffsets[i]];
		layout->v[i] = at[vOffsets[i]];
		layout->left = SDL_min(layout->left, layout->u[i]);
		layout->right = SDL_max(layout->right, layout->u[i]);
		layout->top = SDL_min(layout->top, layout->v[i]);
		layout->bottom = SDL_max(layout->bottom, layout->v[i]);
	}
	/* Whole 16-bit words. */
	layout->left &= ~(unsigned int)(TEXTURE_TEXELS_PER_WORD - 1);
	layout->right |= TEXTURE_TEXELS_PER_WORD - 1;
	return true;
}

/* VRAM words a layout reads, in the canvas: its texel rectangle and its palette. */
static bool ModelLayout_Words(const struct ModelLayout *layout, unsigned int *x, unsigned int *y, unsigned int *width, unsigned int *height)
{
	*x = ModelLayout_PageX(layout) + layout->left / TEXTURE_TEXELS_PER_WORD;
	*y = ModelLayout_PageY(layout) + layout->top;
	*width = (layout->right - layout->left) / TEXTURE_TEXELS_PER_WORD + 1;
	*height = layout->bottom - layout->top + 1;
	return *x + *width <= TEXTURE_VRAM_WIDTH && *y + *height <= TEXTURE_VRAM_HEIGHT &&
	       ModelLayout_ClutX(layout) + NATIVE_CHARACTER_TEXTURE_PALETTE_WORDS <= TEXTURE_VRAM_WIDTH &&
	       ModelLayout_ClutY(layout) < TEXTURE_VRAM_HEIGHT;
}

static bool TextureCanvas_Known(const struct TextureCanvas *canvas, unsigned int x, unsigned int y, unsigned int width, unsigned int height)
{
	for (unsigned int row = 0; row < height; row++)
	{
		for (unsigned int column = 0; column < width; column++)
		{
			if (!canvas->known[(size_t)(y + row) * TEXTURE_VRAM_WIDTH + x + column]) { return false; }
		}
	}
	return true;
}

static bool TextureCanvas_Same(const struct TextureCanvas *a, const struct TextureCanvas *b, unsigned int x, unsigned int y,
    unsigned int width, unsigned int height)
{
	for (unsigned int row = 0; row < height; row++)
	{
		size_t at = (size_t)(y + row) * TEXTURE_VRAM_WIDTH + x;
		if (memcmp(a->known + at, b->known + at, width) != 0 || memcmp(a->pixels + at, b->pixels + at, width * sizeof(*a->pixels)) != 0) { return false; }
	}
	return true;
}

/* The words a layout reads exist on the canvas. */
static bool ModelLayout_Resolves(const struct ModelLayout *layout, const struct TextureCanvas *canvas)
{
	unsigned int x, y, width, height;
	return ModelLayout_Words(layout, &x, &y, &width, &height) && TextureCanvas_Known(canvas, x, y, width, height) &&
	       TextureCanvas_Known(canvas, ModelLayout_ClutX(layout), ModelLayout_ClutY(layout), NATIVE_CHARACTER_TEXTURE_PALETTE_WORDS, 1);
}

static bool ModelLayout_Differs(const struct ModelLayout *layout, const struct TextureCanvas *before, const struct TextureCanvas *after)
{
	unsigned int x, y, width, height;
	ModelLayout_Words(layout, &x, &y, &width, &height);
	return !TextureCanvas_Same(before, after, x, y, width, height) ||
	       !TextureCanvas_Same(before, after, ModelLayout_ClutX(layout), ModelLayout_ClutY(layout), NATIVE_CHARACTER_TEXTURE_PALETTE_WORDS, 1);
}

/* Distance of a set from the model's entry, preferring sets that follow it. */
static unsigned int TextureSet_Distance(unsigned int set, int entry)
{
	if (entry == TEXTURE_NO_ENTRY) { return set; }
	return (int)set > entry ? set - (unsigned int)entry : (unsigned int)entry - set + TEXTURE_SET_LIMIT * TEXTURE_SET_LIMIT;
}

static size_t TexturePlan_Resolved(const struct ModelLayout *layouts, size_t count, const struct TextureCanvas *canvas)
{
	size_t resolved = 0;
	for (size_t i = 0; i < count; i++) { resolved += ModelLayout_Resolves(&layouts[i], canvas); }
	return resolved;
}

/* The set that lets most layouts resolve beyond the canvas alone, the nearest to the model
   on a tie. Patches place the textures of a model they append after its entry. */
static const struct TextureSet *TextureSources_BestSet(const struct TextureSources *sources, const struct ModelLayout *layouts,
    size_t count, int entry, const struct TextureCanvas *canvas, struct TextureCanvas *scratch)
{
	const struct TextureSet *best = NULL;
	size_t bestResolved = TexturePlan_Resolved(layouts, count, canvas);
	for (size_t i = 0; i < sources->setCount; i++)
	{
		const struct TextureSet *set = &sources->sets[i];
		memcpy(scratch->known, canvas->known, (size_t)TEXTURE_VRAM_WIDTH * TEXTURE_VRAM_HEIGHT);
		TextureSet_Paint(set, scratch);
		size_t resolved = TexturePlan_Resolved(layouts, count, scratch);
		if (resolved > bestResolved || (best != NULL && resolved == bestResolved &&
		                                TextureSet_Distance(set->entry, entry) < TextureSet_Distance(best->entry, entry)))
		{
			best = set;
			bestResolved = resolved;
		}
	}
	return best;
}

static bool TextureBlock_Overlaps(const struct TextureBlock *a, const struct TextureBlock *b)
{
	return a->page == b->page && a->left <= b->right && b->left <= a->right && a->top <= b->bottom && b->top <= a->bottom;
}

static unsigned int TextureBlock_Width(const struct TextureBlock *block) { return block->right - block->left + 1; }
static unsigned int TextureBlock_Height(const struct TextureBlock *block) { return block->bottom - block->top + 1; }

/* Layouts of one source page whose rectangles touch share a block. */
static size_t TextureBlocks_Merge(struct TextureBlock *blocks, size_t count)
{
	for (bool merged = true; merged;)
	{
		merged = false;
		for (size_t i = 0; i < count; i++)
		{
			for (size_t j = i + 1; j < count; j++)
			{
				if (!TextureBlock_Overlaps(&blocks[i], &blocks[j])) { continue; }
				blocks[i].left = SDL_min(blocks[i].left, blocks[j].left);
				blocks[i].top = SDL_min(blocks[i].top, blocks[j].top);
				blocks[i].right = SDL_max(blocks[i].right, blocks[j].right);
				blocks[i].bottom = SDL_max(blocks[i].bottom, blocks[j].bottom);
				blocks[j--] = blocks[--count];
				merged = true;
			}
		}
	}
	return count;
}

static int TextureBlocks_Compare(const void *a, const void *b)
{
	const struct TextureBlock *x = a, *y = b;
	int height = (int)TextureBlock_Height(y) - (int)TextureBlock_Height(x);
	return height != 0 ? height : (int)TextureBlock_Width(y) - (int)TextureBlock_Width(x);
}

/* Shelf packing, tallest first, into as few pages as it takes; false past the page limit. */
static bool TextureBlocks_Pack(struct TextureBlock *blocks, size_t count, unsigned int *pages)
{
	unsigned int page = 0, cursor = 0, shelf = 0, shelfHeight = 0;
	qsort(blocks, count, sizeof(*blocks), TextureBlocks_Compare);
	for (size_t i = 0; i < count; i++)
	{
		unsigned int width = TextureBlock_Width(&blocks[i]), height = TextureBlock_Height(&blocks[i]);
		if (cursor + width > TEXTURE_PAGE_TEXELS)
		{
			shelf += shelfHeight;
			cursor = shelfHeight = 0;
		}
		if (shelf + height > TEXTURE_PAGE_TEXELS)
		{
			page++;
			cursor = shelf = shelfHeight = 0;
		}
		blocks[i].target = page;
		blocks[i].x = cursor;
		blocks[i].y = shelf;
		cursor += width;
		shelfHeight = SDL_max(shelfHeight, height);
	}
	*pages = count != 0 ? page + 1 : 0;
	return *pages <= NATIVE_CHARACTER_TEXTURE_PAGE_LIMIT;
}

/* Everything a character's models read, to repack. */
struct TexturePlan
{
	struct ModelLayout layouts[TEXTURE_LAYOUT_LIMIT];
	size_t layoutCount;
	struct TextureBlock blocks[TEXTURE_BLOCK_LIMIT];
	size_t blockCount;
	unsigned int pageCount;
	unsigned int palettes[NATIVE_CHARACTER_TEXTURE_PALETTE_LIMIT];
	size_t paletteCount;
};

/* The palette's local index, adding it on first use; -1 when the bundle is out of palettes. */
static int TexturePlan_Palette(struct TexturePlan *plan, const struct ModelLayout *layout)
{
	unsigned int key = layout->clut;
	for (size_t i = 0; i < plan->paletteCount; i++)
	{
		if (plan->palettes[i] == key) { return (int)i; }
	}
	if (plan->paletteCount == NATIVE_CHARACTER_TEXTURE_PALETTE_LIMIT) { return -1; }
	plan->palettes[plan->paletteCount] = key;
	return (int)plan->paletteCount++;
}

/* Groups the packable layouts into blocks and places them. */
static bool TexturePlan_Build(struct TexturePlan *plan)
{
	plan->blockCount = 0;
	for (size_t i = 0; i < plan->layoutCount; i++)
	{
		struct ModelLayout *layout = &plan->layouts[i];
		if (!layout->packed) { continue; }
		if (plan->blockCount == TEXTURE_BLOCK_LIMIT) { return false; }
		plan->blocks[plan->blockCount++] = (struct TextureBlock){.page = layout->page & (NATIVE_CHARACTER_TEXTURE_EXTENSION_BIT | TEXTURE_PAGE_ROW_BIT | TEXTURE_PAGE_COLUMN_MASK),
		    .left = layout->left, .top = layout->top, .right = layout->right, .bottom = layout->bottom};
	}
	plan->blockCount = TextureBlocks_Merge(plan->blocks, plan->blockCount);
	return TextureBlocks_Pack(plan->blocks, plan->blockCount, &plan->pageCount);
}

static const struct TextureBlock *TexturePlan_BlockOf(const struct TexturePlan *plan, const struct ModelLayout *layout)
{
	unsigned int page = layout->page & (NATIVE_CHARACTER_TEXTURE_EXTENSION_BIT | TEXTURE_PAGE_ROW_BIT | TEXTURE_PAGE_COLUMN_MASK);
	for (size_t i = 0; i < plan->blockCount; i++)
	{
		const struct TextureBlock *block = &plan->blocks[i];
		if (block->page == page && block->left <= layout->left && layout->right <= block->right && block->top <= layout->top && layout->bottom <= block->bottom)
		{
			return block;
		}
	}
	return NULL;
}

/* Rewrites a layout in its model file: moved vertices, a local page and a local palette. */
static bool TexturePlan_Rewrite(struct TexturePlan *plan, struct ModelLayout *layout, unsigned char *file)
{
	static const unsigned int uOffsets[4] = {0, 4, 8, 10}, vOffsets[4] = {1, 5, 9, 11};
	const struct TextureBlock *block = TexturePlan_BlockOf(plan, layout);
	int palette = TexturePlan_Palette(plan, layout);
	if (block == NULL || palette < 0) { return false; }
	unsigned char *at = file + layout->offset;
	for (int i = 0; i < 4; i++)
	{
		at[uOffsets[i]] = (unsigned char)(layout->u[i] - block->left + block->x);
		at[vOffsets[i]] = (unsigned char)(layout->v[i] - block->top + block->y);
	}
	unsigned int page = (layout->page & ~(unsigned int)(NATIVE_CHARACTER_TEXTURE_EXTENSION_BIT | NATIVE_CHARACTER_TEXTURE_PAGE_MASK)) |
	                    NATIVE_CHARACTER_TEXTURE_LOCAL_BIT | block->target;
	at[2] = (unsigned char)palette;
	at[3] = (unsigned char)(palette >> 8);
	at[6] = (unsigned char)page;
	at[7] = (unsigned char)(page >> 8);
	return true;
}

/* The page images and palettes the packed blocks read from the canvas. */
struct TextureImages
{
	uint16_t pages[NATIVE_CHARACTER_TEXTURE_PAGE_LIMIT][NATIVE_CHARACTER_TEXTURE_PAGE_WIDTH * NATIVE_CHARACTER_TEXTURE_PAGE_HEIGHT];
	uint16_t palettes[NATIVE_CHARACTER_TEXTURE_PALETTE_LIMIT * NATIVE_CHARACTER_TEXTURE_PALETTE_WORDS];
};

static void TextureImages_Fill(struct TextureImages *images, const struct TexturePlan *plan, const struct TextureCanvas *canvas,
    struct NativeCharacterTextureBundle *bundle)
{
	*bundle = (struct NativeCharacterTextureBundle){.pageCount = plan->pageCount, .paletteCount = (unsigned int)plan->paletteCount,
	                                                .palettes = images->palettes};
	for (size_t i = 0; i < plan->blockCount; i++)
	{
		const struct TextureBlock *block = &plan->blocks[i];
		unsigned int sourceX = ((block->page & TEXTURE_PAGE_COLUMN_MASK) * NATIVE_CHARACTER_TEXTURE_PAGE_WIDTH) + block->left / TEXTURE_TEXELS_PER_WORD;
		unsigned int sourceY = ((block->page & TEXTURE_PAGE_ROW_BIT) != 0 ? TEXTURE_PAGE_TEXELS : 0) +
		                       ((block->page & NATIVE_CHARACTER_TEXTURE_EXTENSION_BIT) != 0 ? NATIVE_CHARACTER_TEXTURE_BANK_Y : 0) + block->top;
		for (unsigned int row = 0; row < TextureBlock_Height(block); row++)
		{
			memcpy(&images->pages[block->target][(size_t)(block->y + row) * NATIVE_CHARACTER_TEXTURE_PAGE_WIDTH + block->x / TEXTURE_TEXELS_PER_WORD],
			       &canvas->pixels[(size_t)(sourceY + row) * TEXTURE_VRAM_WIDTH + sourceX],
			       TextureBlock_Width(block) / TEXTURE_TEXELS_PER_WORD * sizeof(uint16_t));
		}
		bundle->pageHeights[block->target] = (uint16_t)SDL_max(bundle->pageHeights[block->target], block->y + TextureBlock_Height(block));
	}
	for (unsigned int page = 0; page < plan->pageCount; page++) { bundle->pages[page] = images->pages[page]; }
	for (size_t i = 0; i < plan->paletteCount; i++)
	{
		struct ModelLayout key = {.clut = plan->palettes[i]};
		memcpy(&images->palettes[i * NATIVE_CHARACTER_TEXTURE_PALETTE_WORDS],
		       &canvas->pixels[(size_t)ModelLayout_ClutY(&key) * TEXTURE_VRAM_WIDTH + ModelLayout_ClutX(&key)],
		       NATIVE_CHARACTER_TEXTURE_PALETTE_WORDS * sizeof(uint16_t));
	}
}

/* A character's racer models, each file once. */
struct TextureModels
{
	char paths[TEXTURE_MODEL_LIMIT][NATIVE_CHARACTER_PATH_BYTES];
	unsigned char *bytes[TEXTURE_MODEL_LIMIT];
	size_t sizes[TEXTURE_MODEL_LIMIT];
	unsigned int count;
};

static void TextureModels_Free(struct TextureModels *models)
{
	for (unsigned int i = 0; i < models->count; i++) { SDL_free(models->bytes[i]); }
	models->count = 0;
}

static bool TextureModels_Load(struct TextureModels *models, const struct NativeCharacterMetadata *metadata)
{
	models->count = 0;
	for (int detail = 0; detail < NATIVE_CHARACTER_MODEL_DETAILS; detail++)
	{
		const char *path = NativeCharacterLibrary_ModelPath(metadata, detail);
		bool known = false;
		for (unsigned int i = 0; path != NULL && i < models->count; i++) { known |= strcmp(models->paths[i], path) == 0; }
		if (path == NULL || known) { continue; }
		SDL_strlcpy(models->paths[models->count], path, sizeof(models->paths[0]));
		models->bytes[models->count] = SDL_LoadFile(path, &models->sizes[models->count]);
		if (models->bytes[models->count] == NULL) { TextureModels_Free(models); return false; }
		models->count++;
	}
	return models->count != 0;
}

static bool TexturePlan_Collect(struct TexturePlan *plan, const struct TextureModels *models)
{
	plan->layoutCount = 0;
	for (unsigned int model = 0; model < models->count; model++)
	{
		uint32_t offsets[TEXTURE_LAYOUT_LIMIT];
		size_t count = NativeCharacterModel_TextureLayouts(models->bytes[model], models->sizes[model], offsets, SDL_arraysize(offsets));
		for (size_t i = 0; i < count; i++)
		{
			struct ModelLayout layout;
			if (offsets[i] > models->sizes[model] - TEXTURE_LAYOUT_BYTES) { return false; }
			/* Layouts of other color modes, or already local, stay where they are. */
			if (!ModelLayout_Read(&layout, models->bytes[model], model, offsets[i]) || (layout.page & NATIVE_CHARACTER_TEXTURE_LOCAL_BIT) != 0) { continue; }
			if (plan->layoutCount == TEXTURE_LAYOUT_LIMIT) { return false; }
			plan->layouts[plan->layoutCount++] = layout;
		}
	}
	return true;
}

/* Marks the layouts the canvases can resolve; whether any of them reads new texels. */
static bool TexturePlan_Select(struct TexturePlan *plan, const struct TextureCanvas *before, const struct TextureCanvas *after)
{
	bool changed = false;
	for (size_t i = 0; i < plan->layoutCount; i++)
	{
		struct ModelLayout *layout = &plan->layouts[i];
		layout->packed = ModelLayout_Resolves(layout, after);
		changed |= layout->packed && ModelLayout_Differs(layout, before, after);
	}
	return changed;
}

/* Rewrites the model files and writes the bundle; the files are only replaced once every
   layout has been placed. */
static bool TexturePlan_Commit(struct TexturePlan *plan, struct TextureModels *models, const struct TextureCanvas *canvas, const char *bundlePath)
{
	for (size_t i = 0; i < plan->layoutCount; i++)
	{
		struct ModelLayout *layout = &plan->layouts[i];
		if (layout->packed && !TexturePlan_Rewrite(plan, layout, models->bytes[layout->model])) { return false; }
	}
	struct TextureImages *images = calloc(1, sizeof(*images));
	struct NativeCharacterTextureBundle bundle;
	bool ok = images != NULL;
	if (ok)
	{
		TextureImages_Fill(images, plan, canvas, &bundle);
		ok = NativeCharacterTextures_Write(bundlePath, &bundle);
	}
	for (unsigned int i = 0; ok && i < models->count; i++)
	{
		ok = SDL_SaveFile(models->paths[i], models->bytes[i], models->sizes[i]);
	}
	free(images);
	return ok;
}

/* Repacks the textures of one character's racer models into the package, when the
   patch changed any of them. A character that cannot be repacked keeps its models
   as they were. */
static void TexturePlan_Pack(const struct NativeCharacterMetadata *metadata, const struct TextureSources *sources, int entry)
{
	struct TextureCanvas before = {0}, after = {0};
	struct TextureModels models = {0};
	struct TexturePlan *plan = calloc(1, sizeof(*plan));
	char bundlePath[NATIVE_CHARACTER_PATH_BYTES];
	if (plan != NULL && (sources->patched != NULL || sources->setCount != 0) && TextureModels_Load(&models, metadata) &&
	    CharacterImport_Path(bundlePath, metadata->directory, NATIVE_CHARACTER_TEXTURES_FILE) &&
	    TextureCanvas_Create(&before) && TextureCanvas_Create(&after) && TexturePlan_Collect(plan, &models))
	{
		TextureCanvas_PaintVrm(&before, sources->original, sources->originalSize);
		TextureCanvas_PaintVrm(&after, sources->patched != NULL ? sources->patched : sources->original, sources->patched != NULL ? sources->patchedSize : sources->originalSize);
		struct TextureCanvas scratch = {0};
		const struct TextureSet *set = TextureCanvas_Create(&scratch) ?
		    TextureSources_BestSet(sources, plan->layouts, plan->layoutCount, entry, &after, &scratch) : NULL;
		TextureCanvas_Destroy(&scratch);
		if (set != NULL) { TextureSet_Paint(set, &after); }
		if (TexturePlan_Select(plan, &before, &after) && TexturePlan_Build(plan))
		{
			TexturePlan_Commit(plan, &models, &after, bundlePath);
		}
	}
	TextureModels_Free(&models);
	TextureCanvas_Destroy(&before);
	TextureCanvas_Destroy(&after);
	free(plan);
}

/* The retail shared VRAM before and after the patch, to tell whether a model the patch left
   alone is drawn with other texels. */
struct TextureRetail
{
	struct TextureSources sources;
	struct TextureCanvas before, after;
};

static void TextureRetail_Close(struct TextureRetail *retail)
{
	if (retail == NULL) { return; }
	TextureSources_Free(&retail->sources);
	TextureCanvas_Destroy(&retail->before);
	TextureCanvas_Destroy(&retail->after);
	free(retail);
}

/* NULL when the extraction has no shared VRAM on either side, so nothing can differ. */
static struct TextureRetail *TextureRetail_Open(const char *work)
{
	struct TextureRetail *retail = calloc(1, sizeof(*retail));
	if (retail == NULL) { return NULL; }
	TextureSources_Open(&retail->sources, work);
	if (retail->sources.original == NULL || retail->sources.patched == NULL || !TextureCanvas_Create(&retail->before) ||
	    !TextureCanvas_Create(&retail->after))
	{
		TextureRetail_Close(retail);
		return NULL;
	}
	TextureCanvas_PaintVrm(&retail->before, retail->sources.original, retail->sources.originalSize);
	TextureCanvas_PaintVrm(&retail->after, retail->sources.patched, retail->sources.patchedSize);
	return retail;
}

/* Whether a layout of the model reads texels or a palette the patch changed; the changed
   texels are mixed into hash so that different retextures get different identities. */
static bool TextureRetail_Retextured(const struct TextureRetail *retail, const char *modelPath, uint64_t *hash)
{
	size_t size = 0;
	unsigned char *bytes = retail != NULL ? SDL_LoadFile(modelPath, &size) : NULL;
	if (bytes == NULL) { return false; }
	uint32_t offsets[TEXTURE_LAYOUT_LIMIT];
	size_t count = NativeCharacterModel_TextureLayouts(bytes, size, offsets, SDL_arraysize(offsets));
	bool retextured = false;
	for (size_t i = 0; i < count; i++)
	{
		struct ModelLayout layout;
		if (offsets[i] > size - TEXTURE_LAYOUT_BYTES || !ModelLayout_Read(&layout, bytes, 0, offsets[i]) ||
		    (layout.page & NATIVE_CHARACTER_TEXTURE_LOCAL_BIT) != 0 || !ModelLayout_Resolves(&layout, &retail->after) ||
		    !ModelLayout_Differs(&layout, &retail->before, &retail->after))
		{
			continue;
		}
		unsigned int x, y, width, height;
		ModelLayout_Words(&layout, &x, &y, &width, &height);
		for (unsigned int row = 0; row < height; row++)
		{
			for (unsigned int column = 0; column < width; column++)
			{
				unsigned int word = retail->after.pixels[(size_t)(y + row) * TEXTURE_VRAM_WIDTH + x + column];
				*hash = CharacterImport_HashByte(CharacterImport_HashByte(*hash, word & 0xff), word >> 8);
			}
		}
		retextured = true;
	}
	SDL_free(bytes);
	return retextured;
}

/* A patch loads its portraits from the set just before its racer models: one pixel and one
   palette rectangle per racer, in racer order. */
static bool TextureSources_StageIcon(struct CharacterImportItem *item, const struct TextureSources *sources)
{
	const struct TextureSet *set = NULL;
	for (size_t i = 0; i < sources->setCount; i++)
	{
		const struct TextureSet *candidate = &sources->sets[i];
		if (candidate->entry < (unsigned int)item->entry && (set == NULL || candidate->entry > set->entry)) { set = candidate; }
	}
	if (set == NULL) { return false; }
	size_t index = (size_t)item->entry - set->entry - 1;
	unsigned int pixelRect[4], paletteRect[4];
	const unsigned char *pixels, *palette;
	if (index >= TextureSet_Count(set) / TEXTURE_ICON_RECORDS ||
	    !TextureSet_Record(set, index * TEXTURE_ICON_RECORDS, pixelRect, &pixels) ||
	    !TextureSet_Record(set, index * TEXTURE_ICON_RECORDS + 1, paletteRect, &palette) ||
	    pixelRect[2] != NATIVE_CHARACTER_ICON_WIDTH / TEXTURE_TEXELS_PER_WORD || pixelRect[3] != NATIVE_CHARACTER_ICON_HEIGHT ||
	    paletteRect[2] != CHARACTER_IMPORT_PALETTE_BYTES / 2 || paletteRect[3] != 1) { return false; }
	struct NativeCharacterMetadata *entry = &item->candidate.metadata;
	char directory[NATIVE_CHARACTER_PATH_BYTES];
	return CharacterImport_Path(directory, entry->directory, "icon") && SDL_CreateDirectory(directory) &&
	       CharacterImport_Path(entry->iconPixels, directory, "pixels.bin") && CharacterImport_Path(entry->iconClut, directory, "palette.bin") &&
	       CharacterImport_Write(entry->iconPixels, NULL, 0, pixels, CHARACTER_IMPORT_ICON_BYTES) &&
	       CharacterImport_Write(entry->iconClut, NULL, 0, palette, CHARACTER_IMPORT_PALETTE_BYTES) &&
	       NativeCharacterLibrary_WriteImportManifest(entry);
}

enum ExpandedLngString NativeCharacterImport_CollectTextures(struct NativeCharacterImport *batch, const char *work, SDL_AtomicInt *cancel)
{
	if (batch == NULL) { return LNG_EXPANDED_PATCH_READ_PREPARED_FAILED; }
	struct TextureSources sources;
	TextureSources_Open(&sources, work);
	for (size_t i = 0; i < batch->count && !SDL_GetAtomicInt(cancel); i++)
	{
		struct CharacterImportItem *item = &batch->items[i];
		if (item->appended) { TextureSources_StageIcon(item, &sources); }
		TexturePlan_Pack(&item->candidate.metadata, &sources, item->appended ? item->entry : TEXTURE_NO_ENTRY);
	}
	TextureSources_Free(&sources);
	return SDL_GetAtomicInt(cancel) ? LNG_EXPANDED_PATCH_CANCELLED : LNG_RESULT_OK;
}
