#ifndef CTR_NATIVE_RB_CHAOS_GHOST_H
#define CTR_NATIVE_RB_CHAOS_GHOST_H

struct Driver;
struct GameTracker;

bool Chaos_IsGhost(const struct Driver *driver);

// Starts and ends ghost drivers, once per unfrozen frame.
void Chaos_UpdateGhosts(struct GameTracker *gGT);

// Makes a ghost solid again, whether or not it is clear of other objects.
void Chaos_EndGhost(struct Driver *driver);

#endif
