#include <common.h>
#include "../RenderLevel/DrawLevelOvr_shared.h"

static const struct DrawLevelOvrSplitConfig sDrawLevelOvr4PConfig = {
    .rdata = &R229,
    .bucketSetupBase = OVR229_RDATA_BUCKET_SETUP_BASE,
    .waterBspListPrimReserveBias = 0x1d40,
    .splitGroundListBPrimReserveBias = 0x23c0,
    .terminalPrimReserveBias = 0x2700,
    .waterBspListHandler = OVR229_RETAIL_LABEL_WATER_BSP_LIST_HANDLER,
    .waterRenderedHandler = OVR229_RETAIL_LABEL_WATER_RENDERED_HANDLER,
    .waterRenderedDefaultWrapper = OVR229_RETAIL_LABEL_WATER_RENDERED_DEFAULT_WRAPPER,
    .splitGroundListAHandler = OVR229_RETAIL_LABEL_SPLIT_GROUND_LIST_A_HANDLER,
    .splitGroundRenderedAHandler = OVR229_RETAIL_LABEL_SPLIT_GROUND_RENDERED_A_HANDLER,
    .splitGroundListBHandler = OVR229_RETAIL_LABEL_SPLIT_GROUND_LIST_B_HANDLER,
    .splitGroundRenderedBHandler = OVR229_RETAIL_LABEL_SPLIT_GROUND_RENDERED_B_HANDLER,
    .wideDynamicHandler = OVR229_RETAIL_LABEL_WIDE_DYNAMIC_HANDLER,
    .quad4x4RenderedHandler = OVR229_RETAIL_LABEL_QUAD_4X4_RENDERED_HANDLER,
};

void DrawLevelOvr4P(void *LevRenderList, struct PushBuffer *pb, struct BSP *bspList, struct PrimMem *primMem, const int *visFaceList0, const int *visFaceList1,
                    const int *visFaceList2, const int *visFaceList3, const struct TextureLayout *waterEnvMap)
{
	const int *visFaceLists[4] = {visFaceList0, visFaceList1, visFaceList2, visFaceList3};

	DrawLevelOvrSplit_Run(&sDrawLevelOvr4PConfig, 4, LevRenderList, pb, bspList, primMem, visFaceLists, waterEnvMap);
}
