#ifndef CTR_NATIVE_RB_CHAOS_VACUUM_H
#define CTR_NATIVE_RB_CHAOS_VACUUM_H

struct GameTracker;

// Slides nearby pickups, crates and resting mines into affected karts, once
// per unfrozen frame.
void Chaos_UpdateVacuum(struct GameTracker *gGT);

#endif
