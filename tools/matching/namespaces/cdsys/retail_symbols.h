#ifndef CTR_MATCHING_CDSYS_RETAIL_SYMBOLS_H
#define CTR_MATCHING_CDSYS_RETAIL_SYMBOLS_H

#define CDSYS_XNF_MAGIC_ASM_NAME     "s_XINF"
// NOTE(aalhendi): This resident access opens the global page before reading
// the loaded header; retain that independently scheduled address lifetime.
#define CDSYS_READ_XNF_MAGIC(headerMagic, expectedMagic, header)                                                                          \
	do                                                                                                                                    \
	{                                                                                                                                     \
		u32 magicPage;                                                                                                                    \
		CTR_PSX_LOAD_SYMBOL_PAGE(magicPage, CDSYS_XNF_MAGIC_ASM_NAME);                                                                    \
		CTR_PSX_LOAD_WORD_AFTER(headerMagic, ((struct XNF *)(header))->magic, magicPage);                                                 \
		CTR_PSX_LOAD_WORD_FROM_PAGE_AFTER(expectedMagic, magicPage, CDSYS_XNF_MAGIC_ASM_NAME, CTR_ReadU32AlignedLE(s_XINF), headerMagic); \
	} while (0)

#include "../../retail_bindings.h"

#endif
