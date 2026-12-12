#ifndef CTR_NATIVE_VRAM_EXTENSION_H
#define CTR_NATIVE_VRAM_EXTENSION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Places 4-bit textures in the VRAM extension below the PS1 rows, so retail data is never
   touched. Pages take the extension and palettes the last page of it. A model layout that
   is still to be placed is local: it names a page and a palette of its own images. */
enum
{
	NATIVE_VRAM_EXTENSION_PAGE_WIDTH = 64,   /* 16-bit words of a 4-bit page row */
	NATIVE_VRAM_EXTENSION_PAGE_HEIGHT = 256,
	NATIVE_VRAM_EXTENSION_PAGE_LIMIT = 31,
	NATIVE_VRAM_EXTENSION_PALETTE_WORDS = 16,
	NATIVE_VRAM_EXTENSION_PALETTE_LIMIT = 1024,
	/* Where the pools live: extension pages are 16 columns of two rows from this row.
	   The last page of the bank holds the palettes instead, four per row. */
	NATIVE_VRAM_EXTENSION_BANK_Y = 512,
	NATIVE_VRAM_EXTENSION_PALETTE_X = 960,
	NATIVE_VRAM_EXTENSION_PALETTE_Y = 768,
	NATIVE_VRAM_EXTENSION_PALETTE_COLUMNS = 4,
	/* Layout page bits: the extension bit selects the rows below the PS1 ones; a local
	   layout has the local bit, never used by retail layouts or patches, with the page
	   index in the low bits. The other bits (blend mode) are kept. */
	NATIVE_VRAM_EXTENSION_PAGE_BIT = 0x800,
	NATIVE_VRAM_EXTENSION_LOCAL_BIT = 0x1000,
	NATIVE_VRAM_EXTENSION_PAGE_MASK = 0x1f,
};

/* Pages are full rows of NATIVE_VRAM_EXTENSION_PAGE_WIDTH words, filled from the top. */
struct NativeVramExtensionImages
{
	unsigned int pageCount, paletteCount;
	uint16_t pageHeights[NATIVE_VRAM_EXTENSION_PAGE_LIMIT];
	const uint16_t *pages[NATIVE_VRAM_EXTENSION_PAGE_LIMIT]; /* pageHeights[i] * PAGE_WIDTH words */
	const uint16_t *palettes; /* paletteCount * PALETTE_WORDS words */
};

/* The VRAM a set of images holds; zeroed when it holds none. */
struct NativeVramExtensionPlace
{
	unsigned int paletteFirst, paletteCount;
	uint8_t pageSlot[NATIVE_VRAM_EXTENSION_PAGE_LIMIT];
	unsigned int pageCount;
};

typedef void (*NativeVramExtensionUpload)(int x, int y, int width, int height, const uint16_t *pixels);

/* Takes room for the images and uploads them. Without enough of it takes none. */
bool NativeVramExtension_Place(struct NativeVramExtensionPlace *place, const struct NativeVramExtensionImages *images,
                               NativeVramExtensionUpload upload);
void NativeVramExtension_Free(struct NativeVramExtensionPlace *place);

/* Points a model's local layouts, listed by offset, at their place. False when one names a
   page or palette the images do not have. */
bool NativeVramExtension_BindLayouts(const struct NativeVramExtensionPlace *place, void *model, const uint32_t *layouts, size_t count);

#endif
