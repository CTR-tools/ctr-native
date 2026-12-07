#ifndef CTR_MATCHING_MAIN_FREEZE_RETAIL_SYMBOLS_H
#define CTR_MATCHING_MAIN_FREEZE_RETAIL_SYMBOLS_H

// NOTE(aalhendi): The resident EXE links the shared trig table.
#define MAIN_FREEZE_TRIG_ASM_NAME         "g_trigApprox"
#define MAIN_FREEZE_NAMCO_ICON_OFFSETS    ctr_mainFreezeNamcoIconOffsets
#define MAIN_FREEZE_NAMCO_ROWS            ctr_mainFreezeNamcoRows
#define MAIN_FREEZE_NAMCO_ICON_COLORS     ctr_mainFreezeNamcoIconColors
#define MAIN_FREEZE_LOAD_TRIG_BASE(page, base, offset)                                         \
	do                                                                                         \
	{                                                                                          \
		CTR_PSX_LOAD_SYMBOL_PAGE_AFTER((page), MAIN_FREEZE_TRIG_ASM_NAME, (offset));           \
		CTR_PSX_ADD_SYMBOL_LOW((base), (page), MAIN_FREEZE_TRIG_ASM_NAME, (u8 *)g_trigApprox); \
	} while (0)
#define MAIN_FREEZE_LOAD_TRIG_PAGE(page)      CTR_PSX_LOAD_SYMBOL_PAGE((page), MAIN_FREEZE_TRIG_ASM_NAME)
#define MAIN_FREEZE_ADD_TRIG_LOW(base, page)  CTR_PSX_ADD_SYMBOL_LOW((base), (page), MAIN_FREEZE_TRIG_ASM_NAME, g_trigApprox)
#define MAIN_FREEZE_TRIANGLE_OPTIONS_ASM_NAME "raceConfig_unk80084290+4"
#define MAIN_FREEZE_LOAD_TRIANGLE_OPTIONS(page, base, dependency)                                                  \
	do                                                                                                             \
	{                                                                                                              \
		CTR_PSX_LOAD_SYMBOL_PAGE_AFTER((page), MAIN_FREEZE_TRIANGLE_OPTIONS_ASM_NAME, (dependency));               \
		CTR_PSX_ADD_SYMBOL_LOW((base), (page), MAIN_FREEZE_TRIANGLE_OPTIONS_ASM_NAME, &raceConfig_unk80084290[2]); \
	} while (0)

#include <common.h>

extern s16 ctr_mainFreezeNamcoIconOffsets[6] asm("unkNamcoGamepad_800842DC+36");
extern s16 ctr_mainFreezeNamcoRows[6] asm("unkNamcoGamepad_800842DC+12");
extern s16 ctr_mainFreezeNamcoIconColors[6] asm("unkNamcoGamepad_800842DC+24");

#endif
