#ifndef NATIVE_ADVENTURE_RULES_TOML_H
#define NATIVE_ADVENTURE_RULES_TOML_H

// The text form of an adventure's rules: a TOML file with a schema version, the track each
// portal plays, the events, the doors' and hubs' requirements. Hubs and portals are numbered
// from 1, as the game has them. Decoding checks the structure and
// every reference but not whether the adventure can be finished; AdventureValidation answers
// that.

#include <game/adventure-rules/AdventureRules.h>
#include <stddef.h>

enum
{
	NATIVE_ADVENTURE_RULES_TOML_VERSION = 2,
	// Files larger than this are refused before parsing.
	NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE = 256 * 1024,
	NATIVE_ADVENTURE_RULES_TOML_MESSAGE_SIZE = 200,
};

struct NativeAdventureRulesTomlError
{
	// Line of the offending value, 0 when it has none.
	int line;
	char message[NATIVE_ADVENTURE_RULES_TOML_MESSAGE_SIZE];
};

struct NativeTrackRegistry;

// Destinations are track identities (see track_identity.h); `tracks` holds the installed
// custom tracks and may be NULL. A destination that is not installed refuses the file.
bool NativeAdventureRulesToml_Decode(const char *text, size_t length, const struct NativeTrackRegistry *tracks, struct AdventureRules *rules,
                                     struct NativeAdventureRulesTomlError *error);

// Writes the rules as text into `out`. Returns the length needed, which exceeds
// `capacity - 1` when the output was cut; the text is always terminated. Returns 0 when a
// destination has no identity in `tracks`.
size_t NativeAdventureRulesToml_Encode(const struct AdventureRules *rules, const struct NativeTrackRegistry *tracks, char *out, size_t capacity);

// Fingerprint of a file's bytes, kept by a slot to notice a file that changed under it.
uint32_t NativeAdventureRulesToml_Digest(const char *text, size_t length);

#endif
