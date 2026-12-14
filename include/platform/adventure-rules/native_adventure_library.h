#ifndef NATIVE_ADVENTURE_LIBRARY_H
#define NATIVE_ADVENTURE_LIBRARY_H

// The player's custom adventures: one rules file each in custom-adventures/, named after the
// adventure, with a number when several share a name. An entry's ID is its file's name without the
// extension. Saved games keep rules of their own.

#include <platform/adventure-rules/native_adventure_rules_storage.h>
#include <platform/native_id_files.h>

struct NativeAdventureEntry
{
	char id[NATIVE_FILE_NAME_SIZE];
	struct NativeAdventureDetails details;
	// Anything but OK is an entry that can only be deleted; `error` says why.
	enum NativeAdventureRulesStorageResult result;
	struct NativeAdventureRulesError error;
};

// Reads every entry, sorted by name, into an array to be freed by the caller. False when the
// folder cannot be read; an empty library has no array.
bool NativeAdventureLibrary_List(struct NativeAdventureEntry **entries, int *count);

// Restore the order after editing one entry and return its new index.
int NativeAdventureLibrary_Reposition(struct NativeAdventureEntry *entries, int count, int index);

// `rules` is only meaningful on NATIVE_ADVENTURE_RULES_OK.
enum NativeAdventureRulesStorageResult NativeAdventureLibrary_Load(const char *id, struct AdventureRules *rules, struct NativeAdventureDetails *details,
                                                                   struct NativeAdventureRulesError *error);

// An empty ID adds an entry and receives its ID; any other replaces an entry that must exist,
// whose ID changes when its file follows a new name.
// A failure leaves the ID and the file as they were.
enum NativeAdventureRulesStorageResult NativeAdventureLibrary_Save(char id[NATIVE_FILE_NAME_SIZE], const struct AdventureRules *rules,
                                                                   const struct NativeAdventureDetails *details);

// Deletes the file whatever is in it.
bool NativeAdventureLibrary_Delete(const char *id);

#endif
