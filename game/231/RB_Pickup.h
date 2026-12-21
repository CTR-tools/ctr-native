#ifndef RB_PICKUP_H
#define RB_PICKUP_H

#include <common.h>
#include "../RenderLevel/ViewProjection.h"
#include <ctr_gte_transfer.h>

// NOTE(aalhendi): GTE screen coordinates are a word-aligned packed pair. The
// union exposes the signed halves without pointer casts that break native aliasing.
union RBPickupScreen
{
	u32 packed;
	s16 coords[2];
};

// Pickup HUD effects use the collecting driver's camera.
static inline void RB_Pickup_Project(struct Driver *driver, SVec4 *pos, union RBPickupScreen *screen)
{
	struct PushBuffer *pb = &GAME_TRACKER->pushBuffer[driver->driverID];
	if (g_config.renderer == RENDERER_NATIVE)
	{
		screen->packed = ViewProjection_World(pb, CTR_PackS16Pair(pos->x, pos->y), pos->z).screen.value;
		return;
	}
	CTR_GteSetRotMatrix(&pb->matrix_ViewProj);
	CTR_GteSetTransMatrix(&pb->matrix_ViewProj);
	CTR_GteLoadPositionV0(pos);
	gte_rtps();
	CTR_GteStorePositionXY(screen->coords);
}

#endif
