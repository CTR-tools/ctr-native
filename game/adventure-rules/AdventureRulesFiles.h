#ifndef ADVENTURE_RULES_FILES_H
#define ADVENTURE_RULES_FILES_H

// The rules files a player imports and exports while creating an adventure. The new
// adventure is already the active one, so importing replaces its rules.

#include <stdbool.h>

enum AdventureRulesImport
{
	ADV_RULES_IMPORTED,
	// Not a rules file that works here, which includes naming a track that is not installed.
	ADV_RULES_IMPORT_UNREADABLE,
	// Some event or reward could never be earned.
	ADV_RULES_IMPORT_BLOCKED,
};

// A failed import changes nothing.
enum AdventureRulesImport AdventureRulesFiles_Import(const char *path);

// A path without an extension gets the rules files' one.
bool AdventureRulesFiles_Export(const char *path);

#endif
