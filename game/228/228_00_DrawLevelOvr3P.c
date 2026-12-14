#include <common.h>
#include "../RenderLevel/DrawLevelOvr_shared.h"

static const struct DrawLevelOvrSplitConfig sDrawLevelOvr3PConfig = {
    .rdata = &R228,
    .bucketSetupBase = OVR228_RDATA_BUCKET_SETUP_BASE,
    .waterBspListPrimReserveBias = 0x1040,
    .splitGroundListBPrimReserveBias = 0x16c0,
    .terminalPrimReserveBias = 0x1a00,
    .waterBspListHandler = OVR228_RETAIL_LABEL_WATER_BSP_LIST_HANDLER,
    .waterRenderedHandler = OVR228_RETAIL_LABEL_WATER_RENDERED_HANDLER,
    .waterRenderedDefaultWrapper = OVR228_RETAIL_LABEL_WATER_RENDERED_DEFAULT_WRAPPER,
    .splitGroundListAHandler = OVR228_RETAIL_LABEL_SPLIT_GROUND_LIST_A_HANDLER,
    .splitGroundRenderedAHandler = OVR228_RETAIL_LABEL_SPLIT_GROUND_RENDERED_A_HANDLER,
    .splitGroundListBHandler = OVR228_RETAIL_LABEL_SPLIT_GROUND_LIST_B_HANDLER,
    .splitGroundRenderedBHandler = OVR228_RETAIL_LABEL_SPLIT_GROUND_RENDERED_B_HANDLER,
    .wideDynamicHandler = OVR228_RETAIL_LABEL_WIDE_DYNAMIC_HANDLER,
    .quad4x4RenderedHandler = OVR228_RETAIL_LABEL_QUAD_4X4_RENDERED_HANDLER,
};

void DrawLevelOvr3P(void *LevRenderList, struct PushBuffer *pb, struct BSP *bspList, struct PrimMem *primMem, const int *visFaceList0, const int *visFaceList1,
                    const int *visFaceList2, const struct TextureLayout *waterEnvMap)
{
	const int *visFaceLists[3] = {visFaceList0, visFaceList1, visFaceList2};

	DrawLevelOvrSplit_Run(&sDrawLevelOvr3PConfig, 3, LevRenderList, pb, bspList, primMem, visFaceLists, waterEnvMap);
}
