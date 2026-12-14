#ifndef NATIVE_ADVENTURE_RULES_TOML_H
#define NATIVE_ADVENTURE_RULES_TOML_H

// The text form of an adventure's rules: a TOML file with a schema version, the track each
// portal plays, the events, the doors' and hubs' requirements. Hubs and portals are numbered
// from 1, as the game has them. Decoding checks the structure and
// every reference but not whether the adventure can be finished; AdventureValidation answers
// that.

#include <game/adventure-rules/AdventureRules.h>
#include <platform/adventure-rules/native_adventure_details.h>
#include <platform/adventure-rules/native_adventure_rules_error.h>
#include <stddef.h>

enum
{
	NATIVE_ADVENTURE_RULES_TOML_VERSION = 2,
	// Files larger than this are refused before parsing.
	NATIVE_ADVENTURE_RULES_TOML_MAX_SIZE = 256 * 1024,
};

struct NativeTrackRegistry;

// Destinations are track identities (see track_identity.h); `tracks` holds the installed
// custom tracks and may be NULL. A destination that is not installed refuses the file, whose
// name and author can still be in `details`.
bool NativeAdventureRulesToml_Decode(const char *text, size_t length, const struct NativeTrackRegistry *tracks, struct AdventureRules *rules,
                                     struct NativeAdventureDetails *details, struct NativeAdventureRulesError *error);

// Writes the rules as text into `out`. Returns the length needed, which exceeds
// `capacity - 1` when the output was cut; the text is always terminated. Returns 0 when a
// destination has no identity in `tracks`.
size_t NativeAdventureRulesToml_Encode(const struct AdventureRules *rules, const struct NativeTrackRegistry *tracks, char *out, size_t capacity);

// The name and author a file can state before its rules. Returns the length as Encode does.
size_t NativeAdventureRulesToml_EncodeDetails(const struct NativeAdventureDetails *details, char *out, size_t capacity);

// Fingerprint of a file's bytes, kept by a slot to notice a file that changed under it.
uint32_t NativeAdventureRulesToml_Digest(const char *text, size_t length);

#endif
