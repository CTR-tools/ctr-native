#include "../CameraView.h"
#include <common.h>
#include <platform/custom-tracks/native_track_library.h>
#include "RenderLevelLod.h"

enum RenderListsScratchOffset
{
	RENDER_LISTS_CORNER_JUMP_TABLE_OFFSET = 0x84,
	RENDER_LISTS_STACK_OFFSET = 0xd0,
};

struct RenderListsScratchRecord
{
	BspChildId childID;
	s16 unused;
	struct BoundingBox box;
};

CTR_STATIC_ASSERT(sizeof(struct RenderListsScratchRecord) == 0x10);

static int RenderLists_IsVisible(const int *visLeafList, BspChildId childID)
{
	u32 rawChildID = (u16)childID;

	if (visLeafList == 0)
	{
		return 1;
	}

	return (((u32)visLeafList[(rawChildID >> 5) & 0x1ff] << (rawChildID & 0x1f)) & 0x80000000u) != 0;
}

static int RenderLists_BoxOverlapsPushBuffer(const struct BoundingBox *box, const struct BoundingBox *pbBox)
{
	return (box->min.x <= pbBox->max.x) && (pbBox->min.x <= box->max.x) && (box->min.y <= pbBox->max.y) && (pbBox->min.y <= box->max.y) &&
	       (box->min.z <= pbBox->max.z) && (pbBox->min.z <= box->max.z);
}

static void RenderLists_SelectBoxCorner(const struct BoundingBox *box, int cornerIndex, s16 *point)
{
	// NOTE(aalhendi): This is the exact corner order produced by retail helpers 0x80070310..0x8007037c: max/max/max through min/min/min by bit index.
	point[0] = (cornerIndex & 1) ? box->min.x : box->max.x;
	point[1] = (cornerIndex & 2) ? box->min.y : box->max.y;
	point[2] = (cornerIndex & 4) ? box->min.z : box->max.z;
}

static void RenderLists_Load1P2PGteState(struct PushBuffer *pb)
{
	if (!pb || g_config.renderer == RENDERER_NATIVE)
	{
		return;
	}
	gte_SetRotMatrix(&pb->matrix_ViewProj);
	gte_SetTransMatrix(&pb->matrix_ViewProj);
	// Retain the half-pixel origin of odd-sized split-screen viewports.
	CTC2((u32)(s32)pb->rect.w << 15, 24);
	CTC2((u32)(s32)pb->rect.h << 15, 25);
	gte_SetGeomScreen(pb->distanceToScreen_PREV);
}

static int RenderLists_FrustumRejectsCorner(const struct PushBufferFrustumPlane *plane, const s16 *point)
{
	if (g_config.renderer == RENDERER_NATIVE)
	{
		const s64 dot = (s64)plane->normal.x * point[0] + (s64)plane->normal.y * point[1] + (s64)plane->normal.z * point[2];
		return (dot >> 12) > 2 * plane->halfDistance;
	}

	// NOTE(aalhendi): Retail 0x80070290 tests the selected BSP corner with llv0bk and rejects when IR1 is positive.
	MTC2(CTR_PackS16Pair(point[0], point[1]), 0);
	MTC2((u32)(s32)point[2], 1);
	CTC2(CTR_PackS16Pair(plane->normal.x, plane->normal.y), 8);
	CTC2(CTR_PackS16Pair(plane->normal.z, plane->halfDistance), 9);
	CTC2((u32)(s32)(-2 * plane->halfDistance), 13);
	doCOP2(0x04a2012);

	return MFC2_S(9) > 0;
}

static int RenderLists_BoxPassesFrustum(struct PushBuffer *pb, const struct BoundingBox *box)
{
	s16 point[3];
	const struct PushBufferFrustumPlane *plane;

	if (pb == 0)
	{
		return 1;
	}

	for (int planeIndex = 0; planeIndex < 4; planeIndex++)
	{
		// NOTE(aalhendi): Retail tests planes in 1,3,0,2 order; each test is independent, so native preserves the plane/corner pairing in a simple loop.
		plane = &pb->frustumPlanes[planeIndex];
		RenderLists_SelectBoxCorner(box, pb->RenderListJmpIndex[planeIndex] & 7, point);

		if (RenderLists_FrustumRejectsCorner(plane, point))
		{
			return 0;
		}
	}

	return 1;
}

static int RenderLists_ProjectDistance(struct PushBuffer *pb, const struct BoundingBox *box)
{
	s16 point[3];
	int distance;

	if (pb == 0)
	{
		return 0;
	}

	RenderLists_SelectBoxCorner(box, pb->RenderListJmpIndex[5] & 7, point);

	if (g_config.renderer == RENDERER_NATIVE)
	{
		const MATRIX *view = &pb->matrix_ViewProj;
		const s16 *z = view->m[2];
		const s64 depth = view->t[2] + (((s64)z[0] * point[0] + (s64)z[1] * point[1] + (s64)z[2] * point[2]) >> 12);
		return depth < 0 ? 0 : depth > UINT16_MAX ? UINT16_MAX : (int)depth;
	}
	CTR_GteLoadS16TripletV0(point);
	gte_rtps();
	gte_stsz(&distance);

	return distance;
}

static int RenderLists_Select1P2PSlot(const struct BSP *bsp, struct PushBuffer *pb, int lodDistanceThreshold, bool trackRomLod)
{
	int slotIndex;

	if ((bsp->flag & BSP_LEAF_FLAG_WATER) != 0)
	{
		slotIndex = RENDER_LIST_SLOT_WATER;
	}
	else if ((bsp->flag & BSP_RENDER_LEAF_FLAG_DYNAMIC_SUBDIV) != 0)
	{
		slotIndex = RENDER_LIST_SLOT_DYNAMIC_SUBDIV;
	}
	else if (RenderLists_ProjectDistance(pb, &bsp->box) > lodDistanceThreshold)
	{
		if (trackRomLod)
		{
			slotIndex = RENDER_LIST_SLOT_DYNAMIC_SUBDIV;
		}
		else
		{
			// Full-dynamic quads may not carry the subdivided grid data.
			slotIndex = RENDER_LIST_SLOT_FULL_DYNAMIC;
		}
	}
	else if ((bsp->flag & BSP_RENDER_LEAF_FLAG_4X4) != 0)
	{
		slotIndex = RENDER_LIST_SLOT_4X4;
	}
	else if ((bsp->flag & BSP_RENDER_LEAF_FLAG_4X1) != 0)
	{
		slotIndex = RENDER_LIST_SLOT_4X1;
	}
	else if ((bsp->flag & BSP_RENDER_LEAF_FLAG_4X2) != 0)
	{
		slotIndex = RENDER_LIST_SLOT_4X2;
	}
	else
	{
		slotIndex = RENDER_LIST_SLOT_DYNAMIC_SUBDIV;
	}

	NativeMemTrack_CountLeafSlot(slotIndex);

	return slotIndex;
}

static struct VisMemBspListNode **RenderLists_Get1P2PHead(void *LevRenderList, int slotIndex)
{
	if (slotIndex == RENDER_LIST_SLOT_FULL_DYNAMIC)
	{
		return (struct VisMemBspListNode **)((char *)LevRenderList + 0x28);
	}

	return (struct VisMemBspListNode **)((char *)LevRenderList + slotIndex * 8 + 4);
}

static int RenderLists_Select3P4PSlot(const struct BSP *bsp)
{
	if ((bsp->flag & BSP_LEAF_FLAG_WATER) != 0)
	{
		return 2;
	}

	if ((bsp->flag & BSP_RENDER_LEAF_FLAG_DYNAMIC_SUBDIV) != 0)
	{
		return 3;
	}

	if ((bsp->flag & BSP_RENDER_LEAF_FLAG_4X4) != 0)
	{
		return 0;
	}

	return 1;
}

static void RenderLists_LinkBsp(struct BSP *bspRoot, struct BSP *bsp, struct VisMemBspListNode **head, struct VisMemBspListNode *bspList)
{
	struct VisMemBspListNode *node;
	int bspIndex = bsp - bspRoot;

	node = &bspList[bspIndex];

	node->next = *head;
	*head = node;
}

static void RenderLists_PushChild(struct BSP *bspRoot, const int *visLeafList, struct PushBuffer *pb, BspChildId childID,
                                  struct RenderListsScratchRecord **stack, struct RenderListsScratchRecord *stackEnd)
{
	struct BSP *child;
	struct RenderListsScratchRecord *record;

	if (childID < 0)
	{
		return;
	}

	if (!RenderLists_IsVisible(visLeafList, childID))
	{
		NativeMemTrack_CountLeafReject(NATIVE_MEMTRACK_LEAF_REJECTED_VISIBILITY);
		return;
	}

	child = &bspRoot[((u16)childID) & BSP_CHILD_ID_INDEX_MASK];
	if (!RenderLists_BoxOverlapsPushBuffer(&child->box, &pb->bbox))
	{
		NativeMemTrack_CountLeafReject(NATIVE_MEMTRACK_LEAF_REJECTED_BOX);
		return;
	}

	// Running out of stack drops the subtree under this node, not just the node.
	if (*stack >= stackEnd)
	{
		NativeMemTrack_CountLeafReject(NATIVE_MEMTRACK_LEAF_REJECTED_STACK);
		return;
	}

	record = *stack;
	record->childID = childID;
	record->unused = 0;
	record->box = child->box;
	*stack = record + 1;
}

static int RenderLists_Walk1P2P(struct BSP *bspRoot, const int *visLeafList, struct PushBuffer *pb, void *LevRenderList, struct VisMemBspListNode *bspList,
                                u8 numPlyr)
{
	struct RenderListsScratchRecord *stackBase = CTR_SCRATCHPAD_PTR(struct RenderListsScratchRecord, RENDER_LISTS_STACK_OFFSET);
	struct RenderListsScratchRecord *stackEnd = CTR_SCRATCHPAD_PTR(struct RenderListsScratchRecord, CTR_SCRATCHPAD_SIZE);
	struct RenderListsScratchRecord *stack = stackBase;
	struct BSP *branch = bspRoot;
	int lodDistanceThreshold = RenderLevelLod_BspThreshold(CTR_SCRATCHPAD_PTR(struct MainRenderLevelGeometryScratch, MAIN_RENDER_LEVEL_GEOMETRY_SCRATCH_OFFSET), numPlyr,
	                                                     g_config.increaseDrawDistance);
	int count = 0;

	if (bspRoot == 0 || pb == 0)
	{
		return 0;
	}

	const bool trackRomLod = numPlyr == 1 && GAME_TRACKER && GAME_TRACKER->levelID >= NATIVE_TRACK_CUSTOM_ID_BASE &&
	                         NativeTrackLibrary_TrackRomLod(NativeTrackRegistry_Get(NativeTrackLibrary_Current(), GAME_TRACKER->levelID));
	if ((bspRoot->flag & BSP_NODE_FLAG_LEAF) != 0)
	{
		int slotIndex = RenderLists_Select1P2PSlot(bspRoot, pb, lodDistanceThreshold, trackRomLod);

		RenderLists_LinkBsp(bspRoot, bspRoot, RenderLists_Get1P2PHead(LevRenderList, slotIndex), bspList);
		return 1;
	}

	for (;;)
	{
		RenderLists_PushChild(bspRoot, visLeafList, pb, branch->data.branch.childID[0], &stack, stackEnd);
		RenderLists_PushChild(bspRoot, visLeafList, pb, branch->data.branch.childID[1], &stack, stackEnd);

		while (stack != stackBase)
		{
			struct RenderListsScratchRecord record = *--stack;
			struct BSP *bsp = &bspRoot[((u16)record.childID) & BSP_CHILD_ID_INDEX_MASK];

			if (((u16)record.childID & BSP_CHILD_ID_LEAF_FLAG) == 0)
			{
				branch = bsp;
				goto nextBranch;
			}

			if (!RenderLists_BoxPassesFrustum(pb, &record.box))
			{
				NativeMemTrack_CountLeafReject(NATIVE_MEMTRACK_LEAF_REJECTED_FRUSTUM);
				continue;
			}

			int slotIndex = RenderLists_Select1P2PSlot(bsp, pb, lodDistanceThreshold, trackRomLod);
			RenderLists_LinkBsp(bspRoot, bsp, RenderLists_Get1P2PHead(LevRenderList, slotIndex), bspList);
			count++;
		}

		return count;

	nextBranch:
		continue;
	}
}

static int RenderLists_Walk3P4P(struct BSP *bspRoot, const int *visLeafList, struct PushBuffer *pb, void *LevRenderList, struct VisMemBspListNode *bspList)
{
	struct RenderListsScratchRecord *stackBase = CTR_SCRATCHPAD_PTR(struct RenderListsScratchRecord, RENDER_LISTS_STACK_OFFSET);
	struct RenderListsScratchRecord *stackEnd = CTR_SCRATCHPAD_PTR(struct RenderListsScratchRecord, CTR_SCRATCHPAD_SIZE);
	struct RenderListsScratchRecord *stack = stackBase;
	struct BSP *branch = bspRoot;
	int count = 0;

	if (bspRoot == 0 || pb == 0)
	{
		return 0;
	}

	if ((bspRoot->flag & BSP_NODE_FLAG_LEAF) != 0)
	{
		int slotIndex = RenderLists_Select3P4PSlot(bspRoot);
		struct VisMemBspListNode **head = (struct VisMemBspListNode **)((char *)LevRenderList + slotIndex * 8 + 4);

		RenderLists_LinkBsp(bspRoot, bspRoot, head, bspList);
		return 1;
	}

	for (;;)
	{
		RenderLists_PushChild(bspRoot, visLeafList, pb, branch->data.branch.childID[0], &stack, stackEnd);
		RenderLists_PushChild(bspRoot, visLeafList, pb, branch->data.branch.childID[1], &stack, stackEnd);

		while (stack != stackBase)
		{
			struct RenderListsScratchRecord record = *--stack;
			struct BSP *bsp = &bspRoot[((u16)record.childID) & BSP_CHILD_ID_INDEX_MASK];

			if (((u16)record.childID & BSP_CHILD_ID_LEAF_FLAG) == 0)
			{
				branch = bsp;
				goto nextBranch;
			}

			if (!RenderLists_BoxPassesFrustum(pb, &record.box))
			{
				NativeMemTrack_CountLeafReject(NATIVE_MEMTRACK_LEAF_REJECTED_FRUSTUM);
				continue;
			}

			int slotIndex = RenderLists_Select3P4PSlot(bsp);
			struct VisMemBspListNode **head = (struct VisMemBspListNode **)((char *)LevRenderList + slotIndex * 8 + 4);

			RenderLists_LinkBsp(bspRoot, bsp, head, bspList);
			count++;
		}

		return count;

	nextBranch:
		continue;
	}
}

// NOTE(aalhendi): Retail corner helpers 0x80070308..0x80070384 are represented by RenderLists_SelectBoxCorner.
void RenderLists_PreInit()
{
	static const u32 renderListJumpTable[] = {
	    0x80070310, 0x80070320, 0x80070330, 0x80070340, 0x8007034c, 0x8007035c, 0x8007036c, 0x8007037c,
	};
	u32 *scratchJumpTable = CTR_SCRATCHPAD_PTR(u32, RENDER_LISTS_CORNER_JUMP_TABLE_OFFSET);

	for (int i = 0; i < 8; i++)
	{
		scratchJumpTable[i] = renderListJumpTable[i];
	}
}

int RenderLists_Init1P2P(struct BSP *bspRoot, int *visLeafList, struct PushBuffer *pb, u32 LevRenderList, void *bspList, u8 numPlyr)
{
	RenderLists_Load1P2PGteState(pb);
	return RenderLists_Walk1P2P(bspRoot, visLeafList, pb, (void *)LevRenderList, bspList, numPlyr);
}

int RenderLists_Init3P4P(struct BSP *bspRoot, int *visLeafList, struct PushBuffer *pb, u32 LevRenderList, void *bspList)
{
	RenderLists_Load1P2PGteState(pb);
	return RenderLists_Walk3P4P(bspRoot, visLeafList, pb, (void *)LevRenderList, bspList);
}
