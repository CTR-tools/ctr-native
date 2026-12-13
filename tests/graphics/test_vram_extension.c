#include <shared/ctr_test.h>
#include <platform/graphics/native_vram_extension.c>

enum { LAYOUT_BYTES = 12, BLEND_BITS = 0x60 };

static int s_uploads;

static void CountUpload(int x, int y, int width, int height, const uint16_t *pixels)
{
	(void)x; (void)width; (void)height; (void)pixels;
	s_uploads += y >= NATIVE_VRAM_EXTENSION_BANK_Y;
}

static bool AnyUsed(void)
{
	bool used = false;
	for (size_t i = 0; i < NATIVE_VRAM_EXTENSION_PAGE_LIMIT; i++) { used |= s_pageUsed[i]; }
	for (size_t i = 0; i < NATIVE_VRAM_EXTENSION_PALETTE_LIMIT; i++) { used |= s_paletteUsed[i]; }
	return used;
}

int main(void)
{
	static const uint16_t texels[NATIVE_VRAM_EXTENSION_PAGE_WIDTH], palettes[2 * NATIVE_VRAM_EXTENSION_PALETTE_WORDS];
	const struct NativeVramExtensionImages images = {
	    .pageCount = 1, .paletteCount = 2, .pageHeights = {1}, .pages = {texels}, .palettes = palettes};
	struct NativeVramExtensionPlace first, second, third;

	CTR_TEST_SECTION("two owners share the extension");
	CTR_TEST_CHECK(NativeVramExtension_Place(&first, &images, CountUpload) && NativeVramExtension_Place(&second, &images, CountUpload) &&
	               s_uploads == 6 && first.pageSlot[0] != second.pageSlot[0] && second.paletteFirst >= first.paletteFirst + first.paletteCount,
	               "each gets a page and palettes of its own");
	unsigned char layout[LAYOUT_BYTES] = {0};
	const uint32_t offset = 0;
	NativeBytes_WriteLE16(layout + VRAM_EXTENSION_LAYOUT_PAGE, NATIVE_VRAM_EXTENSION_LOCAL_BIT | BLEND_BITS);
	NativeBytes_WriteLE16(layout + VRAM_EXTENSION_LAYOUT_CLUT, 1);
	CTR_TEST_CHECK(NativeVramExtension_BindLayouts(&second, layout, &offset, 1) &&
	               NativeBytes_ReadLE16(layout + VRAM_EXTENSION_LAYOUT_PAGE) == (NATIVE_VRAM_EXTENSION_PAGE_BIT | BLEND_BITS | second.pageSlot[0]) &&
	               NativeBytes_ReadLE16(layout + VRAM_EXTENSION_LAYOUT_CLUT) == VramExtension_BoundClut(&second, 1),
	               "a local layout gets the real page and palette and keeps its blend mode");
	NativeBytes_WriteLE16(layout + VRAM_EXTENSION_LAYOUT_CLUT, images.paletteCount);
	CTR_TEST_CHECK(!NativeVramExtension_BindLayouts(&second, layout, &offset, 1), "a palette the images do not have is refused");

	CTR_TEST_SECTION("exhaustion and release");
	struct NativeVramExtensionImages large = {.pageCount = NATIVE_VRAM_EXTENSION_PAGE_LIMIT};
	for (unsigned int i = 0; i < large.pageCount; i++) { large.pages[i] = texels; }
	NativeVramExtension_Free(&first);
	CTR_TEST_CHECK(!NativeVramExtension_Place(&third, &large, CountUpload) && third.pageCount == 0 && s_pageUsed[second.pageSlot[0]] &&
	               !s_pageUsed[0], "a set that does not fit takes nothing and leaves the other owner alone");
	NativeVramExtension_Free(&second);
	NativeVramExtension_Free(&second);
	CTR_TEST_CHECK(!AnyUsed(), "freeing gives everything back, and freeing twice is harmless");
	return CtrTest_Summary();
}
