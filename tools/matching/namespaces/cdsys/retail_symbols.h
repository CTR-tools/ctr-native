#ifndef CTR_MATCHING_CDSYS_RETAIL_SYMBOLS_H
#define CTR_MATCHING_CDSYS_RETAIL_SYMBOLS_H

#define CDSYS_XNF_NAME               cdsysXnfName
#define CDSYS_EXTRA_NAME             cdsysExtraName
#define CDSYS_GAME_NAME              cdsysGameName
#define CDSYS_LANGUAGES              cdsysLanguages
#define CDSYS_AUDIO_META             cdsysAudioMeta
#define CDSYS_XNF_MAGIC              cdsysXnfMagic
#define CDSYS_XNF_MAGIC_ASM_NAME     "sdata_static+84"
// NOTE(aalhendi): This resident access opens the global page before reading
// the loaded header; retain that independently scheduled address lifetime.
#define CDSYS_READ_XNF_MAGIC(headerMagic, expectedMagic, header)                                                                                   \
	do                                                                                                                                             \
	{                                                                                                                                              \
		u32 magicPage;                                                                                                                             \
		CTR_PSX_LOAD_SYMBOL_PAGE(magicPage, CDSYS_XNF_MAGIC_ASM_NAME);                                                                             \
		CTR_PSX_LOAD_WORD_AFTER(headerMagic, ((struct XNF *)(header))->magic, magicPage);                                                          \
		CTR_PSX_LOAD_WORD_FROM_PAGE_AFTER(expectedMagic, magicPage, CDSYS_XNF_MAGIC_ASM_NAME, CTR_ReadU32AlignedLE(CDSYS_XNF_MAGIC), headerMagic); \
	} while (0)

#include "../../retail_bindings.h"

// NOTE(aalhendi): CDSYS opens the absolute slot, unlike the shared GP binding.
#undef GAME_LOAD_IN_PROGRESS
#define GAME_LOAD_IN_PROGRESS (cdsysLoadInProgress[0])

// Remaining arrays retain absolute addresses for status, settings and XA data.
extern s32 cdsysLoadInProgress[] asm("sdata_static+312");
extern char cdsysXnfName[16] asm("data+1628");
extern char cdsysExtraName[24] asm("data+1664");
extern char cdsysGameName[24] asm("data+1688");
extern char *cdsysLanguages[8] asm("data+1712");
extern struct AudioMeta cdsysAudioMeta[3] asm("data+1744");
extern char cdsysXnfMagic[8] asm(CDSYS_XNF_MAGIC_ASM_NAME);

#endif
