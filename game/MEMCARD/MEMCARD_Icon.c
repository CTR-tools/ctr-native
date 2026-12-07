#include <common.h>

int memcardIcon_CrashHead[0x40] CTR_PSX_MATCH_SECTION(".data.memcardIcon_CrashHead") = {
    // 0x00114353:
    // 'S', 'C', icon display flag 0x11, block-count seed 0.
    // MEMCARD_Save overwrites byte 3 with the computed block count before create/write.
    0x00114353, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0xf4d9f819, 0xffddff2d,
    0xfb99ffff, 0xec1698c6, 0x83ff8c63, 0xd812dcb4, 0xbc2dd193, 0xb00ade36, 0x34432100, 0x00000005, 0x43443200, 0x00000053, 0x63336520, 0x00000053, 0x86388627,
    0x77777758, 0x98389827, 0x77777558, 0x4444432a, 0x7777a534, 0x4444432a, 0xbbbb5344, 0x5885432a, 0xbbbb3444, 0x8854332b, 0xbba54444, 0x4443352b, 0xbc544444,
    0x3333552d, 0xc5344443, 0x333552ed, 0x55444443, 0x335552cd, 0xc5333333, 0x55552cdd, 0xdd555555, 0xfd52cdff, 0xfdde5222, 0xffffffff, 0xffffffff,
};
int memcardIcon_Ghost[0x40] CTR_PSX_MATCH_SECTION(".data.memcardIcon_Ghost") = {
    // 0x00114353:
    // 'S', 'C', icon display flag 0x11, block-count seed 0.
    // MEMCARD_Save overwrites byte 3 with the computed block count before create/write.
    0x00114353, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x84b2fca0, 0x8959886c,
    0xfbdf8422, 0x8525adad, 0xbe18ce9d, 0x9cf1e8a0, 0xbc61e2f8, 0xc881b596, 0x21110000, 0x30002112, 0x11111000, 0x33221121, 0x12200000, 0x21344411, 0x20000000,
    0x02131442, 0x44400000, 0x02211543, 0x65233330, 0x08836753, 0x47132000, 0x88994753, 0x1122aaaa, 0xa9bbb931, 0x333aaaaa, 0xab266b93, 0x99331dcc, 0xae2996b9,
    0xeee314df, 0xf82c5c6b, 0x222fffff, 0xf82c55c6, 0xefffffff, 0xf8888889, 0xeebfffff, 0xfee9999e, 0x889bdddd, 0xdddeee88, 0xdddddddd, 0xdddddddd,
};
int memcardIcon_PsyqHand[0x40] CTR_PSX_MATCH_SECTION(".data.memcardIcon_PsyqHand") = {
    // 0x00114353:
    // 'S', 'C', icon display flag 0x11, block-count seed 0.
    // MEMCARD_Save overwrites byte 3 with the computed block count before create/write.
    0x00114353, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x7fff0000, 0x03e07c00,
    0x31b52973, 0x5b1d469c, 0x7bdf6f7f, 0x03c07800, 0x001e7bc0, 0x03ff781e, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0x9fffffff,
    0xffffffff, 0x89ffffff, 0xffffff56, 0x778fffff, 0xffffff56, 0x7579ffff, 0xffffff56, 0x56778fff, 0xffff7886, 0x767578ff, 0xfff67779, 0x565678ff, 0xff576676,
    0x65677fff, 0xff577556, 0x76566fff, 0xff567777, 0x7777ffff, 0xfff56677, 0x7776ffff, 0xffff5566, 0x777fffff, 0xfffff566, 0x777fffff, 0xfffff566,
};

void MEMCARD_SetIcon(int icon)
{
	register int *src CTR_PSX_REGISTER("$2");
	register int *dst CTR_PSX_REGISTER("$3");
	register int *srcEnd CTR_PSX_REGISTER("$4");
	register u32 dstPage CTR_PSX_REGISTER("$2");
	int word0;
	int word1;
	int word2;
	int word3;

	// NOTE(aalhendi): Retail forms the hand-icon address from its 0x8008 page.
	CTR_PSX_LOAD_SYMBOL_PAGE(dstPage, "memcardIcon_PsyqHand");
	dst = &CTR_PSX_PAGE_LVALUE(int, dstPage, 0x57a0, GAME_MEMCARD_ICON_HAND[0]);
	if (((u32)icon << 16) != 0)
	{
		src = &GAME_MEMCARD_ICON_CRASH[0];
	}
	else
	{
		src = &GAME_MEMCARD_ICON_GHOST[0];
	}

	srcEnd = src + 0x40;

	do
	{
		word0 = src[0];
		word1 = src[1];
		word2 = src[2];
		word3 = src[3];
		dst[0] = word0;
		dst[1] = word1;
		dst[2] = word2;
		dst[3] = word3;
		// NOTE(aalhendi): Keep all four stores ahead of the source-pointer increment.
		CTR_PSX_MEMORY_BARRIER();
		src += 4;
		dst += 4;
	} while (src != srcEnd);
}
