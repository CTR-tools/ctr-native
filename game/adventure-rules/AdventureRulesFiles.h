#ifndef ADVENTURE_RULES_FILES_H
#define ADVENTURE_RULES_FILES_H

// The rules files a player can use: those of their library, which can become the new adventure,
// and those from anywhere else, which can join it. Both must be possible to complete.

#include <platform/adventure-rules/native_adventure_rules_error.h>

enum AdventureRulesImport
{
	ADV_RULES_IMPORTED,
	// Not a rules file that works here, which includes naming a track that is not installed.
	ADV_RULES_IMPORT_UNREADABLE,
	// Some event or reward could never be earned.
	ADV_RULES_IMPORT_BLOCKED,
	ADV_RULES_IMPORT_NOT_SAVED,
};

// Adds a file to the library, or makes an entry of the library the new adventure. A failure changes nothing. `error` says what is wrong in an
// unreadable file, and is empty when the file could not even be opened.
enum AdventureRulesImport AdventureRulesFiles_Import(const char *path, struct NativeAdventureRulesError *error);
enum AdventureRulesImport AdventureRulesFiles_LoadSaved(const char *id, struct NativeAdventureRulesError *error);

#endif
