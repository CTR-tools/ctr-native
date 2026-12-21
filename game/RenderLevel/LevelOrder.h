#pragma once

#include <platform/graphics/native_order.h>
#include <platform/graphics/native_level_faces.h>

// The extended visibility union admits geometry hidden from the current camera.
// Keep its depth order, but let the camera's own surfaces occlude it.
struct LevelOrder
{
	const int *visible;
	size_t words;
	u32 slots[SCENE_VIEW_WORDS];
};

static struct LevelOrder levelOrder[len(((struct GameTracker *)0)->pushBuffer)];

static inline void LevelOrder_Begin(unsigned view, const int *visible, size_t blocks)
{
	struct LevelOrder *order = &levelOrder[view];
	order->visible = sceneOrder.root ? visible : NULL;
	if (order->visible)
	{
		order->words = (blocks + 31) / 32;
		SceneOrder_Clear(order->slots, len(order->slots));
	}
}

static inline u32 *LevelOrder_Slot(struct PushBuffer *pb, const struct QuadBlock *block, int depth)
{
	struct LevelOrder *order = &levelOrder[nativeLevelFaces.currentView];
	if (order->visible && block && (unsigned)depth < len(order->slots))
	{
		// Visibility words use the same MSB-first block IDs as the BSP reader.
		const u16 id = block->blockID;
		if ((id >> 5) < order->words && !((u32)order->visible[id >> 5] & (0x80000000u >> (id & 31))))
		{
			return &order->slots[depth];
		}
	}
	return &pb->ptrOT[depth];
}

static inline void LevelOrder_End(unsigned view, u32 *ot)
{
	struct LevelOrder *order = &levelOrder[view];
	if (order->visible)
	{
		// DrawSky prepends to this slot next, behind both layers.
		SceneOrder_PrependSlots(&ot[SCENE_VIEW_WORDS - 1], order->slots, len(order->slots));
		order->visible = NULL;
	}
}
