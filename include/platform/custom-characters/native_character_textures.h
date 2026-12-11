#ifndef CTR_NATIVE_CHARACTER_TEXTURES_H
#define CTR_NATIVE_CHARACTER_TEXTURES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Textures a custom character brings, packed at import into 4-bit pages of its own and
   stored as textures.ctx beside the package's models/. Its model layouts name a local
   page and a local palette; binding a model assigns free VRAM to them, uploads the
   pixels and rewrites the layouts. Pages go to the VRAM extension below the PS1 rows
   and palettes to the last page of it, so retail data is never touched. */
enum
{
	NATIVE_CHARACTER_TEXTURE_PAGE_WIDTH = 64,   /* 16-bit words of a 4-bit page row */
	NATIVE_CHARACTER_TEXTURE_PAGE_HEIGHT = 256,
	NATIVE_CHARACTER_TEXTURE_PAGE_LIMIT = 31,
	NATIVE_CHARACTER_TEXTURE_PALETTE_WORDS = 16,
	NATIVE_CHARACTER_TEXTURE_PALETTE_LIMIT = 1024,
	/* Where the pools live: extension pages are 16 columns of two rows from this row.
	   The last page of the bank holds the palettes instead, four per row. */
	NATIVE_CHARACTER_TEXTURE_BANK_Y = 512,
	NATIVE_CHARACTER_TEXTURE_PALETTE_X = 960,
	NATIVE_CHARACTER_TEXTURE_PALETTE_Y = 768,
	NATIVE_CHARACTER_TEXTURE_PALETTE_COLUMNS = 4,
	/* Layout page bits: the extension bit selects the rows below the PS1 ones; a local
	   layout has the local bit, never used by retail layouts or patches, with the page
	   index in the low bits. The other bits (blend mode) are kept. */
	NATIVE_CHARACTER_TEXTURE_EXTENSION_BIT = 0x800,
	NATIVE_CHARACTER_TEXTURE_LOCAL_BIT = 0x1000,
	NATIVE_CHARACTER_TEXTURE_PAGE_MASK = 0x1f,
};

/* Pages are full rows of NATIVE_CHARACTER_TEXTURE_PAGE_WIDTH words; only the top
   `height` rows of each are stored. */
struct NativeCharacterTextureBundle
{
	unsigned int pageCount, paletteCount;
	uint16_t pageHeights[NATIVE_CHARACTER_TEXTURE_PAGE_LIMIT];
	const uint16_t *pages[NATIVE_CHARACTER_TEXTURE_PAGE_LIMIT]; /* pageHeights[i] * PAGE_WIDTH words */
	const uint16_t *palettes; /* paletteCount * NATIVE_CHARACTER_TEXTURE_PALETTE_WORDS words */
};

/* Package-relative name of the bundle. */
#define NATIVE_CHARACTER_TEXTURES_FILE "textures.ctx"

bool NativeCharacterTextures_Write(const char *path, const struct NativeCharacterTextureBundle *bundle);

typedef void (*NativeCharacterTextureUpload)(int x, int y, int width, int height, const uint16_t *pixels);

enum NativeCharacterTexturesBind
{
	NATIVE_CHARACTER_TEXTURES_FAILED, /* damaged bundle or VRAM full: the model must not be used */
	NATIVE_CHARACTER_TEXTURES_NONE,   /* the model names no local textures */
	NATIVE_CHARACTER_TEXTURES_BOUND,  /* its layouts were rewritten; pair with a Release */
};

/* Gives a model file that names local textures its VRAM, once per package while any
   model of it is bound, and rewrites its layouts. */
enum NativeCharacterTexturesBind NativeCharacterTextures_Bind(const char *modelPath, void *model, size_t size,
                                                              NativeCharacterTextureUpload upload);
/* Gives back one BOUND result for the package of modelPath; the last one frees its VRAM. */
void NativeCharacterTextures_Release(const char *modelPath);
/* Frees every package. */
void NativeCharacterTextures_Reset(void);

#endif
