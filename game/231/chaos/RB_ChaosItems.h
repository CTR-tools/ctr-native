#ifndef CTR_NATIVE_RB_CHAOS_ITEMS_H
#define CTR_NATIVE_RB_CHAOS_ITEMS_H

#include <stdbool.h>
#include <chaos/chaos_effect.h>

struct Driver;
struct Instance;

void Chaos_ClearItems(struct Driver *driver);
void Chaos_GiveRandomItem(struct Driver *driver);
// The last unfinished kart of one side targets the leader of the other.
void Chaos_SendWarpball(bool fromBots);
// False for an orb effect that would have nothing to launch.
bool Chaos_CanLaunchEffect(ChaosEffectId effect);
void Chaos_GiveWumpas(struct Driver *driver);
void Chaos_GiveMask(struct Driver *driver);
void Chaos_GiveShield(struct Driver *driver);
void Chaos_GiveReserves(struct Driver *driver);
void Chaos_UpgradeTurbo(struct Driver *driver);
void Chaos_ExplodeCrate(struct Driver *driver, struct Instance *crateInst);
void Chaos_TickWumpaDrain(int elapsedMS, struct Driver *driver);

#endif
