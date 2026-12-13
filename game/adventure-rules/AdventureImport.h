#ifndef ADVENTURE_IMPORT_H
#define ADVENTURE_IMPORT_H

// Rebuilds the adventure of an imported patch on the original campaign: only what the portals,
// garages and gem cups play, and who waits in the garages, changes.

#include "AdventureRules.h"

#include <platform/custom-content/native_content_import.h>

enum AdventureImportResult
{
	ADV_IMPORT_READY,
	// The patch plays the original campaign.
	ADV_IMPORT_UNCHANGED,
	// One of its tracks is not installed.
	ADV_IMPORT_TRACK_MISSING,
	// Some event or reward could never be earned.
	ADV_IMPORT_BLOCKED,
};

// Needs the installed tracks. A boss whose character is not installed races as the retail one.
enum AdventureImportResult AdventureImport_Build(const struct NativeImportAdventure *adventure, struct AdventureRules *rules);

#endif
