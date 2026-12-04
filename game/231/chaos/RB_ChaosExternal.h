#ifndef CTR_NATIVE_RB_CHAOS_EXTERNAL_H
#define CTR_NATIVE_RB_CHAOS_EXTERNAL_H

#include <stdbool.h>

bool Chaos_PollExternal(void);
// Republishes a catalogue marked dirty, only under shared External rules.
void Chaos_RefreshExternalEffects(void);

#endif
