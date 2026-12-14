#ifndef CTR_MATCHING_RETAIL_BINDINGS_H
#define CTR_MATCHING_RETAIL_BINDINGS_H

// NOTE(aalhendi): Shared resident addresses for private matching bindings.
// Access widths and addressing forms may still differ by compilation unit.
// NOTE(aalhendi): Units that use the four-byte gp slot supply a link alias.
#ifndef "g_gameTrackerPtr"
#endif
#define RETAIL_CURR_SLOT_PAGE                0x80080000u
#define RETAIL_CURR_SLOT_LOW                 0x3a3cu
#define RETAIL_GHOST_TEMPLATE_LOW            0x5a30

// NOTE(aalhendi): LOAD_TenStages materializes these link addresses in a
// particular order. Keep the retail page and signed lows in the private ABI;
// native uses the corresponding GAME_* objects instead.
#define RETAIL_LOAD_PREFIX_PAGE              0x80090000
#define RETAIL_LOAD_PREFIX_ENDING_LOW        -12092
#define RETAIL_LOAD_PREFIX_INTRO_LOW         -12084
#define RETAIL_LOAD_PREFIX_SCREEN_LOW        -12076
#define RETAIL_LOAD_PREFIX_GARAGE_LOW        -12068
#define RETAIL_LOAD_PREFIX_HUB_LOW           -12060
#define RETAIL_LOAD_PREFIX_CREDIT_LOW        -12056
#define RETAIL_LOAD_DRIVER_CALLBACK_LOW      0x1b00

// NOTE(aalhendi): A per-unit CPU address avoids a live symbolic HIGH temporary
// across packet allocations; its type and storage remain the canonical GT slot.
#ifdef RETAIL_GAME_TRACKER_CPU_ADDRESS
#define GAME_TRACKER (*(__typeof__(&g_gameTrackerPtr))RETAIL_GAME_TRACKER_CPU_ADDRESS)
#else
#define GAME_TRACKER g_gameTrackerPtr
#endif
// NOTE(aalhendi): A named view of the same slot keeps address materialization
// separate in units that also use the numeric CPU-address view above.
#define GAME_TRACKER_SYMBOLIC g_gameTrackerPtr
// NOTE(aalhendi): Retain the page owner separately from the indexed table;
// unsplit loads otherwise merge these address producers in the HUD loop.
#define GAME_LOAD_UI_COLOR_TABLE(result)                                                            \
	do                                                                                              \
	{                                                                                               \
		void *colorPage;                                                                            \
		CTR_PSX_WITH_RETAIL_PAGE(colorPage, 0x80080000u, 0x1d70, g_ptrColor, (result) = colorPage); \
	} while (0)

// NOTE(aalhendi): Count is at 2048($gp); keep that ABI displacement out of game source.
#define GAME_AUDIO_BANK_COUNT_LOAD_AFTER(result, dependency) CTR_PSX_LOAD_GP_UNSIGNED_BYTE_AFTER(result, 2048, numAudioBanks, dependency)

// Consolidated resident matching bindings.
// --- cdsys/retail_symbols.h ---
// NOTE(aalhendi): This resident access opens the global page before reading
// the loaded header; retain that independently scheduled address lifetime.
#define CDSYS_READ_XNF_MAGIC(headerMagic, expectedMagic, header)                                                          \
	do                                                                                                                    \
	{                                                                                                                     \
		u32 magicPage;                                                                                                    \
		CTR_PSX_LOAD_SYMBOL_PAGE(magicPage, "s_XINF");                                                                    \
		CTR_PSX_LOAD_WORD_AFTER(headerMagic, ((struct XNF *)(header))->magic, magicPage);                                 \
		CTR_PSX_LOAD_WORD_FROM_PAGE_AFTER(expectedMagic, magicPage, "s_XINF", CTR_ReadU32AlignedLE(s_XINF), headerMagic); \
	} while (0)

// --- decal-font/retail_symbols.h ---
#define FONT_DRAW_POLY_GT4 fontDrawPolyGT4

// --- howl-level-audio/retail_symbols.h ---
#define GAME_LEVEL_AUDIO_TRACKER_LOAD_AFTER(result, dependency)                        \
	do                                                                                 \
	{                                                                                  \
		CTR_PSX_LOAD_SYMBOL_PAGE_AFTER(result, "g_gameTrackerPtr", dependency);        \
		CTR_PSX_LOAD_WORD_FROM_PAGE(result, result, "g_gameTrackerPtr", GAME_TRACKER); \
	} while (0)
#define GAME_LEVEL_AUDIO_CAMERA_ECHO(result, tracker, offset, index)                                                               \
	{                                                                                                                              \
		register struct GameTracker *indexedTracker CTR_PSX_REGISTER("$3") = (struct GameTracker *)((char *)(tracker) + (offset)); \
		(result) = indexedTracker->cameraDC[0].ptrQuadBlock->quadFlags;                                                            \
	}
#define GAME_LEVEL_AUDIO_CAMERA_QUAD_LOAD(result, tracker, offset, index)                                                          \
	{                                                                                                                              \
		register struct GameTracker *indexedTracker CTR_PSX_REGISTER("$3") = (struct GameTracker *)((char *)(tracker) + (offset)); \
		(result) = indexedTracker->cameraDC[0].ptrQuadBlock;                                                                       \
	}

// --- main-frame/retail_symbols.h ---
#define MAIN_FRAME_BOTS_UPDATE(tracker)     ctr_mainFrameBotsUpdate(tracker)
#define MAIN_FRAME_PARTICLE_UPDATE(tracker) ctr_mainFrameParticleUpdate(tracker)

// --- main-freeze/retail_symbols.h ---
// NOTE(aalhendi): The resident EXE links the shared trig table.
#define MAIN_FREEZE_NAMCO_ICON_OFFSETS      ctr_mainFreezeNamcoIconOffsets
#define MAIN_FREEZE_NAMCO_ROWS              ctr_mainFreezeNamcoRows
#define MAIN_FREEZE_NAMCO_ICON_COLORS       ctr_mainFreezeNamcoIconColors
#define MAIN_FREEZE_LOAD_TRIG_BASE(page, base, offset)                              \
	do                                                                              \
	{                                                                               \
		CTR_PSX_LOAD_SYMBOL_PAGE_AFTER((page), "g_trigApprox", (offset));           \
		CTR_PSX_ADD_SYMBOL_LOW((base), (page), "g_trigApprox", (u8 *)g_trigApprox); \
	} while (0)
#define MAIN_FREEZE_LOAD_TRIG_PAGE(page)     CTR_PSX_LOAD_SYMBOL_PAGE((page), "g_trigApprox")
#define MAIN_FREEZE_ADD_TRIG_LOW(base, page) CTR_PSX_ADD_SYMBOL_LOW((base), (page), "g_trigApprox", g_trigApprox)
#define MAIN_FREEZE_LOAD_TRIANGLE_OPTIONS(page, base, dependency)                                       \
	do                                                                                                  \
	{                                                                                                   \
		CTR_PSX_LOAD_SYMBOL_PAGE_AFTER((page), "raceConfig_unk80084290+4", (dependency));               \
		CTR_PSX_ADD_SYMBOL_LOW((base), (page), "raceConfig_unk80084290+4", &raceConfig_unk80084290[2]); \
	} while (0)

// --- main-game-end/retail_symbols.h ---
#define MAIN_LOAD_PROGRESS_PAGE_AFTER(page, mode)     CTR_PSX_LOAD_SYMBOL_PAGE_AFTER(page, "gameSave", mode)
#define MAIN_PROGRESS_FROM_PAGE(result, page)         CTR_PSX_ADD_SYMBOL_LOW(result, page, "gameSave", &gameSave.progress)
#define MAIN_LOAD_TROPY_PAGE(page)                    CTR_PSX_LOAD_SYMBOL_PAGE(page, "bitIndex_timeTrialFlags_saveData")
#define MAIN_LOAD_TROPY_LOW(result, page)             CTR_PSX_LOAD_UNSIGNED_HALF(result, page, 17724, ctr_mainGameEndTropyBit)
#define MAIN_READ_OXIDE_METADATA(metadata)            CTR_PSX_WITH_RETAIL_PAGE(metadata, 0x80080000, 17728, &ctr_mainGameEndOxideBit, *metadata)
#define MAIN_LOAD_TROPY_FLASH_PAGE_AFTER(page, flags) CTR_PSX_LOAD_SYMBOL_PAGE_AFTER(page, "bitIndex_timeTrialFlags_flashingText", flags)
#define MAIN_TROPY_FLASH_FROM_PAGE(page)              CTR_PSX_PAGE_LVALUE(u32, page, 17732, ctr_mainGameEndTropyFlash)
#define MAIN_LOAD_OXIDE_FLASH_PAGE_AFTER(page, flags) CTR_PSX_LOAD_SYMBOL_PAGE_AFTER(page, "bitIndex_timeTrialFlags_flashingText+4", flags)
#define MAIN_OXIDE_FLASH_FROM_PAGE(page)              CTR_PSX_PAGE_LVALUE(u32, page, 17736, ctr_mainGameEndOxideFlash)

// --- rectmenu/retail_symbols.h ---
#define RECTMENU_DRAW_GT4                             rectMenuDrawGT4

// --- ui-cup-standings/retail_symbols.h ---
#define GAME_CUP_TRACK_FORMAT                         ctr_cupTrackFormat
#define GAME_CUP_LOAD_CHARACTER_METADATA(result)                                                  \
	do                                                                                            \
	{                                                                                             \
		void *page;                                                                               \
		CTR_PSX_WITH_RETAIL_PAGE(page, 0x80080000u, 0x6d84, MetaDataCharacters, (result) = page); \
	} while (0)
#define GAME_CUP_LOAD_CHARACTER_IDS(result)                                                   \
	do                                                                                        \
	{                                                                                         \
		void *page;                                                                           \
		CTR_PSX_WITH_RETAIL_PAGE(page, 0x80080000u, 0x6e84, g_characterIDs, (result) = page); \
	} while (0)
#define GAME_CUP_SELECT_DRIVER_ICON(tracker, iconID)                                 \
	({                                                                               \
		struct GameTracker *iconTracker = (tracker);                                 \
		s16 iconValue = (iconID);                                                    \
		s32 iconByteOffset = (s32)iconValue * (s32)sizeof(iconTracker->ptrIcons[0]); \
		u8 *iconBase = (u8 *)iconTracker;                                            \
		CTR_PSX_DEPEND_VALUE(iconByteOffset, iconValue);                             \
		iconBase += iconByteOffset;                                                  \
		*(struct Icon **)(iconBase + offsetof(struct GameTracker, ptrIcons));        \
	})

// --- ui-draw-num/retail_symbols.h ---
#define UI_NUM_DRAW_POLY_GT4                       uiNumDrawPolyGT4

// --- vehicle/retail_symbols.h ---
#define VEH_TUMBLE_INIT_PAGE                       0x80070000
#define VEH_TUMBLE_INIT_FROM_PAGE(page)            ((DriverFunc)((u32)(page) - 32092))
#define VEH_LOAD_CHARACTER_IDS_PAGE(page)          CTR_PSX_LOAD_SYMBOL_PAGE((page), "g_characterIDs")
#define VEH_ADD_CHARACTER_IDS_LOW(result, page)    CTR_PSX_ADD_SYMBOL_LOW((result), (page), "g_characterIDs", g_characterIDs)
#define VEH_BAKED_GTE_PHYS_ENTRY(index)            ((void *)(u32)veh_bakedGteMathWords[(index) * 2])
#define VEH_BAKED_GTE_NUM_ENTRIES(index)           ((int)veh_bakedGteMathWords[((index) * 2) + 1])
#define VEH_TRIG_APPROX(index)                     veh_trigApprox[(index)]
#define VEH_PICKUP_SHOOT_NOW_DISPATCH(weaponId)    goto *veh_pickupShootNowJumpTable[(weaponId)]
#define VEH_CONVERT_VEC_TO_SPEED(driver, velocity) veh_convertVecToSpeedThreeArgs((driver), (velocity), 0)
#define VEH_MAP_TO_RANGE_STAGED_FIFTH(value, inputMin, inputMax, outputMin, outputMax) veh_mapToRangeFourArgs((value), (inputMin), (inputMax), (outputMin))
#define VEH_EMITTER_JOG_CON2                                                           veh_emitterJogCon2
#define VEH_EMITTER_JOG_CON1_CURRENT_DRIVER(driver, value, duration) \
	do                                                               \
	{                                                                \
		register struct Driver *driverArg __asm__("$4");             \
		__asm__("" : "=r"(driverArg));                               \
		veh_emitterJogCon1(driverArg, (value), (duration));          \
	} while (0)
#define VEH_LOAD_META_PHYS_BASE(result, page)                               \
	do                                                                      \
	{                                                                       \
		CTR_PSX_LOAD_SYMBOL_PAGE((page), "g_metaPhys");                     \
		CTR_PSX_ADD_SYMBOL_LOW((result), (page), "g_metaPhys", g_metaPhys); \
	} while (0)
#define VEH_LOAD_GAME_TRACKER(result)                                                      \
	do                                                                                     \
	{                                                                                      \
		CTR_PSX_LOAD_SYMBOL_PAGE((result), "g_gameTrackerPtr");                            \
		CTR_PSX_LOAD_WORD_FROM_PAGE((result), (result), "g_gameTrackerPtr", GAME_TRACKER); \
	} while (0)

#include <common.h>

// NOTE(aalhendi): Bind SDK pointer storage, not MMIO pointees. Declare these
// before hwregs.h; GCC 2.8.1 keeps the first declaration's section and name.
extern volatile u8 *psxCdReg0 CTR_PSX_MATCH_SECTION(".data");
extern volatile u8 *psxCdReg1 asm("psxSdkCdReg1") CTR_PSX_MATCH_SECTION(".data");
extern volatile u8 *psxCdReg2 CTR_PSX_MATCH_SECTION(".data");
extern volatile u8 *psxCdReg3 CTR_PSX_MATCH_SECTION(".data");
extern volatile u16 *psxSpuRegs asm("psxSdkCdSpuReg") CTR_PSX_MATCH_SECTION(".data");

// Consolidated resident extern declarations.
// --- decal-font/retail_symbols.h ---
// NOTE(aalhendi): Retail copies byte-aligned colors into the outgoing arguments.
// This call site also keeps full-word blending and scale arguments.
extern void fontDrawPolyGT4(struct Icon *icon, s32 x, s32 y, struct PrimMem *prim, u32 *ot, Color color0, Color color1, Color color2, Color color3,
                            s32 transparency, s32 scale) asm("DecalHUD_DrawPolyGT4");

// --- main-frame/retail_symbols.h ---
// NOTE(aalhendi): These resident calls carry the current tracker in a0.
extern void ctr_mainFrameBotsUpdate(struct GameTracker *) asm("BOTS_UpdateGlobals");
extern void ctr_mainFrameParticleUpdate(struct GameTracker *) asm("Particle_UpdateAllParticles");

// --- main-freeze/retail_symbols.h ---
extern s16 ctr_mainFreezeNamcoIconOffsets[6] asm("unkNamcoGamepad_800842DC+36");
extern s16 ctr_mainFreezeNamcoRows[6] asm("unkNamcoGamepad_800842DC+12");
extern s16 ctr_mainFreezeNamcoIconColors[6] asm("unkNamcoGamepad_800842DC+24");

// --- main-game-end/retail_symbols.h ---
extern u16 ctr_mainGameEndTropyBit asm("bitIndex_timeTrialFlags_saveData");
extern u16 ctr_mainGameEndOxideBit asm("bitIndex_timeTrialFlags_saveData+4");
extern u32 ctr_mainGameEndTropyFlash asm("bitIndex_timeTrialFlags_flashingText");
extern u32 ctr_mainGameEndOxideFlash asm("bitIndex_timeTrialFlags_flashingText+4");

// --- psx-spu-setters/retail_symbols.h ---
// NOTE(aalhendi): SDK setters and CD initialization own distinct stored register pointers.
extern volatile u16 *psxSpuSdkRegs CTR_PSX_MATCH_SECTION(".data");

// --- rectmenu/retail_symbols.h ---
// NOTE(aalhendi): This wrapper zero-extends the byte transparency and sign-extends
// the short scale into caller-wide arguments; DecalHUD consumes their low bits.
extern void rectMenuDrawGT4(struct Icon *icon, s32 posX, s32 posY, struct PrimMem *primMem, u32 *ot, Color color0, Color color1, Color color2, Color color3,
                            s32 transparency, s32 scale) asm("DecalHUD_DrawPolyGT4");

// --- ui-cup-standings/retail_symbols.h ---
// NOTE(aalhendi): This format is the existing nine-byte UI_RaceStart owner,
// not a second string definition in the Cup input/draw unit.
extern char ctr_cupTrackFormat[9] asm("rdata+5896");

// --- ui-draw-num/retail_symbols.h ---
// NOTE(aalhendi): This caller copies packed colors and passes full-word scale/blending arguments.
extern void uiNumDrawPolyGT4(struct Icon *icon, s32 x, s32 y, struct PrimMem *prim, u32 *ot, Color color0, Color color1, Color color2, Color color3,
                             s32 transparency, s32 scale) asm("DecalHUD_DrawPolyGT4");

// --- vehicle/retail_symbols.h ---
// NOTE(aalhendi): Share address expressions between C bindings and scheduled assembly.
extern CtrPackedU32 veh_bakedGteMathWords[BAKED_GTE_MATRIX_COUNT * 2] asm("bakedGteMath");
extern CtrPackedU32 veh_trigApprox[0x400] asm("g_trigApprox");
extern void *const veh_pickupShootNowJumpTable[] asm("rdata+6648");

// NOTE(aalhendi): These aliases preserve retail call sites where a value was
// already staged in an argument register or the fifth stack-argument slot.
extern void veh_convertVecToSpeedThreeArgs(struct Driver *driver, Vec3 *velocity, int unusedThirdArg) asm("VehPhysCrash_ConvertVecToSpeed");
extern int veh_mapToRangeFourArgs(int value, int inputMin, int inputMax, int outputMin) asm("VehCalc_MapToRange");
extern void veh_emitterJogCon1() asm("GAMEPAD_JogCon1");
extern void veh_emitterJogCon2() asm("GAMEPAD_JogCon2");

#endif
