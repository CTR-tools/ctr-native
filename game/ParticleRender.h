#pragma once

#include <common.h>

static void Particle_RenderView(struct GameTracker *gGT, struct PushBuffer *pb, struct Particle *particle,
                                struct Instance *(*resolveOwner)(struct Instance *));
