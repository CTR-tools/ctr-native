#ifndef CTR_NATIVE_RB_CHAOS_CONTROLS_H
#define CTR_NATIVE_RB_CHAOS_CONTROLS_H

struct ChaosControlShuffle;
struct GamepadBuffer;
struct GameTracker;

void Chaos_UpdateControlAxes(void);
// Times the held items, once per frame.
void Chaos_UpdateButterfingers(struct GameTracker *gGT);
void Chaos_ShuffleControls(struct ChaosControlShuffle *controls, const struct GamepadBuffer *pad);

#endif
