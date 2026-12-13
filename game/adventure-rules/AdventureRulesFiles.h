#ifndef ADVENTURE_RULES_FILES_H
#define ADVENTURE_RULES_FILES_H

// The rules files a player uses while creating an adventure, from their library or anywhere else.
// The new adventure is already the active one, so importing replaces its rules.

#include <platform/adventure-rules/native_adventure_details.h>
#include <platform/adventure-rules/native_adventure_rules_error.h>
#include <stdbool.h>

enum AdventureRulesImport
{
	ADV_RULES_IMPORTED,
	// Not a rules file that works here, which includes naming a track that is not installed.
	ADV_RULES_IMPORT_UNREADABLE,
	// Some event or reward could never be earned.
	ADV_RULES_IMPORT_BLOCKED,
};

// A failed import changes nothing. `error` says what is wrong in an unreadable file, and is empty
// when the file could not even be opened.
enum AdventureRulesImport AdventureRulesFiles_Import(const char *path, struct NativeAdventureDetails *details, struct NativeAdventureRulesError *error);
enum AdventureRulesImport AdventureRulesFiles_LoadSaved(const char *id, struct NativeAdventureDetails *details, struct NativeAdventureRulesError *error);

// A path without an extension gets the rules files' one.
bool AdventureRulesFiles_Export(const char *path);

#endif
