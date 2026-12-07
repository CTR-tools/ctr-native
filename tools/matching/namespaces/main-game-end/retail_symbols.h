#ifndef CTR_MAIN_GAME_END_RETAIL_SYMBOLS_H
#define CTR_MAIN_GAME_END_RETAIL_SYMBOLS_H
#include "tools/matching/retail_bindings.h"
extern u16 ctr_mainGameEndTropyBit asm("bitIndex_timeTrialFlags_saveData");
extern u16 ctr_mainGameEndOxideBit asm("bitIndex_timeTrialFlags_saveData+4");
extern u32 ctr_mainGameEndTropyFlash asm("bitIndex_timeTrialFlags_flashingText");
extern u32 ctr_mainGameEndOxideFlash asm("bitIndex_timeTrialFlags_flashingText+4");
#define MAIN_LOAD_PROGRESS_PAGE_AFTER(page, mode)     CTR_PSX_LOAD_SYMBOL_PAGE_AFTER(page, "gameSave", mode)
#define MAIN_PROGRESS_FROM_PAGE(result, page)         CTR_PSX_ADD_SYMBOL_LOW(result, page, "gameSave", &gameSave.progress)
#define MAIN_LOAD_TROPY_PAGE(page)                    CTR_PSX_LOAD_SYMBOL_PAGE(page, "bitIndex_timeTrialFlags_saveData")
#define MAIN_LOAD_TROPY_LOW(result, page)             CTR_PSX_LOAD_UNSIGNED_HALF(result, page, 17724, ctr_mainGameEndTropyBit)
#define MAIN_READ_OXIDE_METADATA(metadata)            CTR_PSX_WITH_RETAIL_PAGE(metadata, 0x80080000, 17728, &ctr_mainGameEndOxideBit, *metadata)
#define MAIN_LOAD_TROPY_FLASH_PAGE_AFTER(page, flags) CTR_PSX_LOAD_SYMBOL_PAGE_AFTER(page, "bitIndex_timeTrialFlags_flashingText", flags)
#define MAIN_TROPY_FLASH_FROM_PAGE(page)              CTR_PSX_PAGE_LVALUE(u32, page, 17732, ctr_mainGameEndTropyFlash)
#define MAIN_LOAD_OXIDE_FLASH_PAGE_AFTER(page, flags) CTR_PSX_LOAD_SYMBOL_PAGE_AFTER(page, "bitIndex_timeTrialFlags_flashingText+4", flags)
#define MAIN_OXIDE_FLASH_FROM_PAGE(page)              CTR_PSX_PAGE_LVALUE(u32, page, 17736, ctr_mainGameEndOxideFlash)

#endif
