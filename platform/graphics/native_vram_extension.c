#include <platform/graphics/native_vram_extension.h>
#include <platform/native_bytes.h>

#include <string.h>

enum
{
	/* TextureLayout fields, as the draw reads them. */
	VRAM_EXTENSION_LAYOUT_CLUT = 2,
	VRAM_EXTENSION_LAYOUT_PAGE = 6,
	VRAM_EXTENSION_PAGE_COLUMNS = 16,
	VRAM_EXTENSION_PAGE_ROW_BIT = 0x10,
	VRAM_EXTENSION_CLUT_Y_SHIFT = 6,
};

static bool s_pageUsed[NATIVE_VRAM_EXTENSION_PAGE_LIMIT];
static bool s_paletteUsed[NATIVE_VRAM_EXTENSION_PALETTE_LIMIT];

static bool VramExtension_FindPaletteRun(unsigned int count, unsigned int *first)
{
	unsigned int run = 0;
	for (unsigned int i = 0; i < NATIVE_VRAM_EXTENSION_PALETTE_LIMIT; i++)
	{
		run = s_paletteUsed[i] ? 0 : run + 1;
		if (run == count)
		{
			*first = i + 1 - count;
			return true;
		}
	}
	return false;
}

static void VramExtension_PaletteOrigin(unsigned int slot, int *x, int *y)
{
	*x = NATIVE_VRAM_EXTENSION_PALETTE_X + (int)(slot % NATIVE_VRAM_EXTENSION_PALETTE_COLUMNS) * NATIVE_VRAM_EXTENSION_PALETTE_WORDS;
	*y = NATIVE_VRAM_EXTENSION_PALETTE_Y + (int)(slot / NATIVE_VRAM_EXTENSION_PALETTE_COLUMNS);
}

void NativeVramExtension_Free(struct NativeVramExtensionPlace *place)
{
	for (unsigned int i = 0; i < place->pageCount; i++) { s_pageUsed[place->pageSlot[i]] = false; }
	for (unsigned int i = 0; i < place->paletteCount; i++) { s_paletteUsed[place->paletteFirst + i] = false; }
	memset(place, 0, sizeof(*place));
}

bool NativeVramExtension_Place(struct NativeVramExtensionPlace *place, const struct NativeVramExtensionImages *images,
                               NativeVramExtensionUpload upload)
{
	memset(place, 0, sizeof(*place));
	unsigned int first = 0;
	if (images->paletteCount != 0 && !VramExtension_FindPaletteRun(images->paletteCount, &first)) { return false; }
	for (size_t slot = 0; slot < NATIVE_VRAM_EXTENSION_PAGE_LIMIT && place->pageCount < images->pageCount; slot++)
	{
		if (!s_pageUsed[slot]) { place->pageSlot[place->pageCount++] = (uint8_t)slot; s_pageUsed[slot] = true; }
	}
	place->paletteFirst = first;
	place->paletteCount = images->paletteCount;
	for (unsigned int i = 0; i < place->paletteCount; i++) { s_paletteUsed[first + i] = true; }
	if (place->pageCount != images->pageCount)
	{
		NativeVramExtension_Free(place);
		return false;
	}
	for (unsigned int i = 0; i < images->pageCount; i++)
	{
		unsigned int slot = place->pageSlot[i];
		upload((int)(slot % VRAM_EXTENSION_PAGE_COLUMNS) * NATIVE_VRAM_EXTENSION_PAGE_WIDTH,
		       NATIVE_VRAM_EXTENSION_BANK_Y + (int)(slot / VRAM_EXTENSION_PAGE_COLUMNS) * NATIVE_VRAM_EXTENSION_PAGE_HEIGHT,
		       NATIVE_VRAM_EXTENSION_PAGE_WIDTH, images->pageHeights[i], images->pages[i]);
	}
	for (unsigned int i = 0; i < images->paletteCount; i++)
	{
		int x, y;
		VramExtension_PaletteOrigin(first + i, &x, &y);
		upload(x, y, NATIVE_VRAM_EXTENSION_PALETTE_WORDS, 1, images->palettes + (size_t)i * NATIVE_VRAM_EXTENSION_PALETTE_WORDS);
	}
	return true;
}

/* The page value layouts hold once bound. */
static uint16_t VramExtension_BoundPage(const struct NativeVramExtensionPlace *place, uint16_t local)
{
	unsigned int slot = place->pageSlot[local & NATIVE_VRAM_EXTENSION_PAGE_MASK];
	unsigned int bits = slot % VRAM_EXTENSION_PAGE_COLUMNS | (slot / VRAM_EXTENSION_PAGE_COLUMNS != 0 ? VRAM_EXTENSION_PAGE_ROW_BIT : 0);
	return (uint16_t)((local & ~(NATIVE_VRAM_EXTENSION_PAGE_MASK | NATIVE_VRAM_EXTENSION_LOCAL_BIT)) | bits |
	                  NATIVE_VRAM_EXTENSION_PAGE_BIT);
}

static uint16_t VramExtension_BoundClut(const struct NativeVramExtensionPlace *place, uint16_t local)
{
	int x, y;
	VramExtension_PaletteOrigin(place->paletteFirst + local, &x, &y);
	return (uint16_t)(x / NATIVE_VRAM_EXTENSION_PALETTE_WORDS | y << VRAM_EXTENSION_CLUT_Y_SHIFT);
}

bool NativeVramExtension_BindLayouts(const struct NativeVramExtensionPlace *place, void *model, const uint32_t *layouts, size_t count)
{
	for (size_t i = 0; i < count; i++)
	{
		unsigned char *layout = (unsigned char *)model + layouts[i];
		uint16_t page = (uint16_t)NativeBytes_ReadLE16(layout + VRAM_EXTENSION_LAYOUT_PAGE), clut = (uint16_t)NativeBytes_ReadLE16(layout + VRAM_EXTENSION_LAYOUT_CLUT);
		if ((page & NATIVE_VRAM_EXTENSION_PAGE_MASK) >= place->pageCount || clut >= place->paletteCount) { return false; }
		NativeBytes_WriteLE16(layout + VRAM_EXTENSION_LAYOUT_PAGE, VramExtension_BoundPage(place, page));
		NativeBytes_WriteLE16(layout + VRAM_EXTENSION_LAYOUT_CLUT, VramExtension_BoundClut(place, clut));
	}
	return true;
}
