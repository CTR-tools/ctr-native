#ifndef NATIVE_ADVENTURE_RULES_STORAGE_H
#define NATIVE_ADVENTURE_RULES_STORAGE_H

// Rules files: the one of each custom adventure slot, which sits beside the memory card and
// is named after the slot, so it is written, replaced and deleted with it, and the copies a
// player keeps wherever they like.

#include <game/adventure-rules/AdventureRules.h>
#include <platform/adventure-rules/native_adventure_details.h>
#include <platform/adventure-rules/native_adventure_rules_error.h>
#include <stdint.h>

enum NativeAdventureRulesStorageResult
{
	NATIVE_ADVENTURE_RULES_OK,
	NATIVE_ADVENTURE_RULES_NOT_FOUND,
	// The file is there but is not the one the digest was taken from.
	NATIVE_ADVENTURE_RULES_CHANGED,
	// Not a valid rules file here, which includes naming a track that is not installed.
	NATIVE_ADVENTURE_RULES_INVALID,
	NATIVE_ADVENTURE_RULES_IO_ERROR,
};

// Stage by digest. Only publish the new file after the card has committed that digest.
enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Save(int slot, const struct AdventureRules *rules, uint32_t *digest);
void NativeAdventureRulesStorage_Finish(int slot, const uint32_t *previous, const uint32_t *next, bool committed);

// `rules` is only meaningful on NATIVE_ADVENTURE_RULES_OK.
enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Load(int slot, uint32_t digest, struct AdventureRules *rules);

// A player's copy, at a UTF-8 path. Export adds ".toml" to a name without an extension and
// replaces the file only once the new one is complete. `details` can be NULL.
enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Export(const char *path, const struct AdventureRules *rules,
                                                                          const struct NativeAdventureDetails *details);

// `error` explains NATIVE_ADVENTURE_RULES_INVALID and is empty otherwise. `details` are read even
// from refused rules, as long as the file is TOML.
enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Import(const char *path, struct AdventureRules *rules,
                                                                          struct NativeAdventureDetails *details,
                                                                          struct NativeAdventureRulesError *error);

#endif
