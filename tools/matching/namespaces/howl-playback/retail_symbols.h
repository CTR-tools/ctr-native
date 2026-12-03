#ifndef CTR_MATCHING_HOWL_PLAYBACK_RETAIL_SYMBOLS_H
#define CTR_MATCHING_HOWL_PLAYBACK_RETAIL_SYMBOLS_H

#include "../../retail_bindings.h"

#define GAME_PLAYBACK_ENGINE_DISTORTIONS ctr_playbackEngineDistortions
#define GAME_PLAYBACK_CHANNEL_BACKUPS    ctr_playbackBackups

// NOTE(aalhendi): Playback accesses audio-enable through $gp.
extern u8 ctr_playbackAudioEnabled asm("240($28)");

// Canonical aggregate views retain the retail absolute bases.
extern s32 ctr_playbackEngineDistortions[0x100] asm("data+7180");
extern struct ChannelStats ctr_playbackBackups[NUM_SFX_CHANNELS] asm("sdata_static+12384");

#undef GAME_AUDIO_ENABLED
#define GAME_AUDIO_ENABLED ctr_playbackAudioEnabled

#endif
