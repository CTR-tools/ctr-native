#include <platform/custom-characters/native_character_model.h>
#include <platform/custom-characters/native_character_textures.h>
#include <platform/native_bytes.h>
#include <SDL3/SDL.h>

#include <string.h>

enum
{
	TEXTURES_MAGIC = 0x31585443, /* "CTX1" */
	TEXTURES_HEADER_BYTES = 12,  /* magic, page count, palette count */
	TEXTURES_PACKAGE_LIMIT = 24,
	TEXTURES_PATH_BYTES = 1024,
	TEXTURES_LAYOUT_LIMIT = 1024,
	TEXTURES_FILE_LIMIT = 4 * 1024 * 1024,
	/* TextureLayout fields, as the draw reads them. */
	TEXTURES_LAYOUT_BYTES = 12,
	TEXTURES_LAYOUT_PAGE = 6,
	TEXTURES_WORD_BYTES = 2,
};

/* The file is the header, one u16 height per page, then the pages' words and the palettes'. */
bool NativeCharacterTextures_Write(const char *path, const struct NativeVramExtensionImages *bundle)
{
	size_t words = (size_t)bundle->paletteCount * NATIVE_VRAM_EXTENSION_PALETTE_WORDS;
	if (bundle->pageCount > NATIVE_VRAM_EXTENSION_PAGE_LIMIT || bundle->paletteCount > NATIVE_VRAM_EXTENSION_PALETTE_LIMIT) { return false; }
	for (unsigned int i = 0; i < bundle->pageCount; i++)
	{
		if (bundle->pageHeights[i] > NATIVE_VRAM_EXTENSION_PAGE_HEIGHT) { return false; }
		words += (size_t)bundle->pageHeights[i] * NATIVE_VRAM_EXTENSION_PAGE_WIDTH;
	}
	size_t headerBytes = TEXTURES_HEADER_BYTES + (size_t)bundle->pageCount * TEXTURES_WORD_BYTES;
	size_t total = headerBytes + words * TEXTURES_WORD_BYTES;
	unsigned char *bytes = SDL_malloc(total), *at = bytes;
	if (bytes == NULL) { return false; }
	NativeBytes_WriteLE32(at, TEXTURES_MAGIC);
	NativeBytes_WriteLE32(at + 4, bundle->pageCount);
	NativeBytes_WriteLE32(at + 8, bundle->paletteCount);
	at += TEXTURES_HEADER_BYTES;
	for (unsigned int i = 0; i < bundle->pageCount; i++, at += TEXTURES_WORD_BYTES) { NativeBytes_WriteLE16(at, bundle->pageHeights[i]); }
	for (unsigned int i = 0; i < bundle->pageCount; i++)
	{
		for (size_t j = 0; j < (size_t)bundle->pageHeights[i] * NATIVE_VRAM_EXTENSION_PAGE_WIDTH; j++, at += TEXTURES_WORD_BYTES)
		{
			NativeBytes_WriteLE16(at, bundle->pages[i][j]);
		}
	}
	for (size_t j = 0; j < (size_t)bundle->paletteCount * NATIVE_VRAM_EXTENSION_PALETTE_WORDS; j++, at += TEXTURES_WORD_BYTES)
	{
		NativeBytes_WriteLE16(at, bundle->palettes[j]);
	}
	bool ok = SDL_SaveFile(path, bytes, total);
	SDL_free(bytes);
	return ok;
}

/* A bundle read from its file, its words converted to host order in one allocation. */
struct TexturesBundle
{
	struct NativeVramExtensionImages view;
	uint16_t *words;
};

static void Textures_FreeBundle(struct TexturesBundle *bundle)
{
	SDL_free(bundle->words);
	bundle->words = NULL;
}

static bool Textures_LoadBundle(const char *path, struct TexturesBundle *bundle)
{
	*bundle = (struct TexturesBundle){0};
	struct NativeVramExtensionImages *view = &bundle->view;
	size_t size = 0;
	SDL_PathInfo info;
	if (!SDL_GetPathInfo(path, &info) || info.size > TEXTURES_FILE_LIMIT) { return false; }
	unsigned char *file = SDL_LoadFile(path, &size);
	bool ok = file != NULL && size >= TEXTURES_HEADER_BYTES && NativeBytes_ReadLE32(file) == TEXTURES_MAGIC;
	if (ok)
	{
		view->pageCount = NativeBytes_ReadLE32(file + 4);
		view->paletteCount = NativeBytes_ReadLE32(file + 8);
		ok = view->pageCount <= NATIVE_VRAM_EXTENSION_PAGE_LIMIT && view->paletteCount <= NATIVE_VRAM_EXTENSION_PALETTE_LIMIT;
	}
	size_t at = TEXTURES_HEADER_BYTES + (size_t)view->pageCount * TEXTURES_WORD_BYTES, words = (size_t)view->paletteCount * NATIVE_VRAM_EXTENSION_PALETTE_WORDS;
	ok = ok && at <= size;
	for (unsigned int i = 0; ok && i < view->pageCount; i++)
	{
		view->pageHeights[i] = (uint16_t)NativeBytes_ReadLE16(file + TEXTURES_HEADER_BYTES + i * TEXTURES_WORD_BYTES);
		ok = view->pageHeights[i] <= NATIVE_VRAM_EXTENSION_PAGE_HEIGHT;
		words += (size_t)view->pageHeights[i] * NATIVE_VRAM_EXTENSION_PAGE_WIDTH;
	}
	ok = ok && words * TEXTURES_WORD_BYTES == size - at;
	bundle->words = ok ? SDL_malloc(words * sizeof(*bundle->words) + 1) : NULL;
	if (bundle->words != NULL)
	{
		for (size_t i = 0; i < words; i++) { bundle->words[i] = (uint16_t)NativeBytes_ReadLE16(file + at + i * TEXTURES_WORD_BYTES); }
		const uint16_t *next = bundle->words;
		for (unsigned int i = 0; i < view->pageCount; i++)
		{
			view->pages[i] = next;
			next += (size_t)view->pageHeights[i] * NATIVE_VRAM_EXTENSION_PAGE_WIDTH;
		}
		view->palettes = next;
	}
	SDL_free(file);
	return bundle->words != NULL;
}

/* The VRAM a bound package holds. */
struct TexturesPackage
{
	char path[TEXTURES_PATH_BYTES];
	unsigned int refs;
	struct NativeVramExtensionPlace place;
};

static struct TexturesPackage s_packages[TEXTURES_PACKAGE_LIMIT];

static void Textures_Free(struct TexturesPackage *package)
{
	NativeVramExtension_Free(&package->place);
	memset(package, 0, sizeof(*package));
}

void NativeCharacterTextures_Reset(void)
{
	for (size_t i = 0; i < TEXTURES_PACKAGE_LIMIT; i++) { Textures_Free(&s_packages[i]); }
}

/* models/ is the folder the package's model files sit in. */
static bool Textures_BundlePath(const char *modelPath, char *out, size_t size)
{
	static const char models[] = "models";
	const char *name = modelPath != NULL ? strrchr(modelPath, '/') : NULL;
	const char *back = modelPath != NULL ? strrchr(modelPath, '\\') : NULL;
	name = back != NULL && (name == NULL || back > name) ? back : name;
	if (name == NULL) { return false; }
	size_t length = (size_t)(name - modelPath);
	if (length < sizeof(models) || SDL_strncasecmp(modelPath + length - (sizeof(models) - 1), models, sizeof(models) - 1) != 0) { return false; }
	length -= sizeof(models) - 1;
	return length + sizeof(NATIVE_CHARACTER_TEXTURES_FILE) < size &&
	       SDL_snprintf(out, size, "%.*s%s", (int)length, modelPath, NATIVE_CHARACTER_TEXTURES_FILE) > 0;
}

static struct TexturesPackage *Textures_Find(const char *path)
{
	for (size_t i = 0; i < TEXTURES_PACKAGE_LIMIT; i++)
	{
		if (s_packages[i].refs != 0 && strcmp(s_packages[i].path, path) == 0) { return &s_packages[i]; }
	}
	return NULL;
}

/* Layouts that name local textures, listed once. */
static size_t Textures_LocalLayouts(const unsigned char *model, size_t size, uint32_t *layouts)
{
	size_t count = NativeCharacterModel_TextureLayouts(model, size, layouts, TEXTURES_LAYOUT_LIMIT), local = 0;
	for (size_t i = 0; i < count; i++)
	{
		if (layouts[i] <= size - TEXTURES_LAYOUT_BYTES && (NativeBytes_ReadLE16(model + layouts[i] + TEXTURES_LAYOUT_PAGE) & NATIVE_VRAM_EXTENSION_LOCAL_BIT) != 0)
		{
			layouts[local++] = layouts[i];
		}
	}
	return local;
}

enum NativeCharacterTexturesBind NativeCharacterTextures_Bind(const char *modelPath, void *model, size_t size,
                                                              NativeVramExtensionUpload upload)
{
	uint32_t layouts[TEXTURES_LAYOUT_LIMIT];
	size_t count = Textures_LocalLayouts(model, size, layouts);
	if (count == 0) { return NATIVE_CHARACTER_TEXTURES_NONE; }
	char path[TEXTURES_PATH_BYTES];
	if (!Textures_BundlePath(modelPath, path, sizeof(path))) { return NATIVE_CHARACTER_TEXTURES_FAILED; }
	struct TexturesPackage *package = Textures_Find(path);
	if (package == NULL)
	{
		struct TexturesBundle bundle;
		for (size_t i = 0; i < TEXTURES_PACKAGE_LIMIT && package == NULL; i++)
		{
			if (s_packages[i].refs == 0) { package = &s_packages[i]; }
		}
		if (package == NULL || !Textures_LoadBundle(path, &bundle)) { return NATIVE_CHARACTER_TEXTURES_FAILED; }
		memset(package, 0, sizeof(*package));
		SDL_strlcpy(package->path, path, sizeof(package->path));
		bool ok = NativeVramExtension_Place(&package->place, &bundle.view, upload);
		Textures_FreeBundle(&bundle);
		if (!ok) { return NATIVE_CHARACTER_TEXTURES_FAILED; }
	}
	if (!NativeVramExtension_BindLayouts(&package->place, model, layouts, count))
	{
		if (package->refs == 0) { Textures_Free(package); }
		return NATIVE_CHARACTER_TEXTURES_FAILED;
	}
	package->refs++;
	return NATIVE_CHARACTER_TEXTURES_BOUND;
}

void NativeCharacterTextures_Release(const char *modelPath)
{
	char path[TEXTURES_PATH_BYTES];
	struct TexturesPackage *package = Textures_BundlePath(modelPath, path, sizeof(path)) ? Textures_Find(path) : NULL;
	if (package != NULL && --package->refs == 0) { Textures_Free(package); }
}
