#ifndef CTR_TRACK_IDENTITY_H
#define CTR_TRACK_IDENTITY_H

// The name a playable level keeps across installs, for files: "retail:<slug>" for a race
// track or arena of the game, "custom:<identity>" for an installed custom track.

#include <stdbool.h>

#define TRACK_IDENTITY_RETAIL_PREFIX "retail:"
#define TRACK_IDENTITY_CUSTOM_PREFIX "custom:"

struct NativeTrackRegistry;

// The runtime level ID an identity stands for; false when it is unknown or not installed.
bool TrackIdentity_Resolve(const char *identity, const struct NativeTrackRegistry *registry, int *levelID);

// The two parts of a level's identity; false when the level has none.
bool TrackIdentity_Of(int levelID, const struct NativeTrackRegistry *registry, const char **prefix, const char **name);

#endif
