#include <ctr_compiler.h>
#include <macros.h>

const u8 RenderBucket_KeyRelicBrightness[0x80] CTR_PSX_MATCH_SECTION(".data.renderbucket_brightness") = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x02, 0x02, 0x02, 0x02,
    0x02, 0x02, 0x02, 0x03, 0x03, 0x03, 0x03, 0x03, 0x04, 0x04, 0x04, 0x04, 0x05, 0x05, 0x05, 0x06, 0x06, 0x07, 0x07, 0x08, 0x08, 0x09, 0x09, 0x0a, 0x0b, 0x0b,
    0x0c, 0x0d, 0x0e, 0x0f, 0x10, 0x11, 0x12, 0x13, 0x14, 0x16, 0x17, 0x19, 0x1a, 0x1c, 0x1e, 0x20, 0x22, 0x24, 0x27, 0x29, 0x2c, 0x2f, 0x32, 0x35, 0x38, 0x3c,
    0x40, 0x44, 0x48, 0x4c, 0x51, 0x56, 0x5c, 0x62, 0x68, 0x6e, 0x75, 0x7c, 0x84, 0x8c, 0x95, 0x9e, 0xa8, 0xb3, 0xbe, 0xc9, 0xd5, 0xe3, 0xf0, 0xff,
};

#ifndef CTR_NATIVE
// NOTE(aalhendi): Retail RenderBucket copies overlapping 8-word windows from
// this 22-entry kernel dispatch table at 0x8008a428..0x8008a480 into
// scratchpad. Native dispatches through typed C helpers instead.
extern const u8 RenderBucket_InstSetupLightColor[];
extern const u8 RenderBucket_InstSetupColor[];
extern const u8 RenderBucket_InstSetupZeroColor[];
extern const u8 RenderBucket_InstSetupFadeColor[];
extern const u8 RenderBucket_DrawInstPrim_Normal[];
extern const u8 RenderBucket_DrawInstPrim_DepthFade[];
extern const u8 RenderBucket_DrawInstPrim_KeyRelicToken[];
extern const u8 RenderBucket_DrawInstPrim_ReflectiveMetallic[];
extern const u8 RenderBucket_DrawInstPrim_ClampDepth[];
extern const u8 RenderBucket_DrawInstPrim_Ghost[];
extern const u8 RenderBucket_InstSetup_ReflectionTint[];
extern const u8 RenderBucket_InstSetup_DimShiftSxy[];
extern const u8 RenderBucket_WaterSplitInterpWhite[];
extern const u8 RenderBucket_WaterSplitInterpColor[];

const u8 *const RenderBucket_DispatchTables[22] CTR_PSX_MATCH_SECTION(".data.renderbucket_dispatch") = {
    RenderBucket_InstSetupColor,
    RenderBucket_InstSetupZeroColor,
    RenderBucket_InstSetupLightColor,
    RenderBucket_InstSetupLightColor,
    RenderBucket_InstSetupColor,
    RenderBucket_InstSetupColor,
    RenderBucket_InstSetupFadeColor,
    RenderBucket_DrawInstPrim_Normal + 0x1c,
    RenderBucket_DrawInstPrim_DepthFade,
    RenderBucket_DrawInstPrim_KeyRelicToken,
    RenderBucket_DrawInstPrim_ReflectiveMetallic,
    RenderBucket_DrawInstPrim_ClampDepth,
    RenderBucket_DrawInstPrim_Normal,
    RenderBucket_DrawInstPrim_Ghost,
    RenderBucket_InstSetup_ReflectionTint,
    RenderBucket_InstSetup_ReflectionTint + 0x2c,
    RenderBucket_InstSetup_DimShiftSxy,
    RenderBucket_InstSetup_ReflectionTint + 0x40,
    RenderBucket_WaterSplitInterpColor,
    RenderBucket_WaterSplitInterpColor,
    RenderBucket_WaterSplitInterpWhite,
    RenderBucket_WaterSplitInterpColor,
};
#endif
