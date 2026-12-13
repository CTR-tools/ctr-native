#include "AdventureRulesFiles.h"

#include "AdventureSession.h"
#include "AdventureValidation.h"

#include <platform/adventure-rules/native_adventure_library.h>

// Makes rules just read the new adventure's, when they can be completed.
static enum AdventureRulesImport AdventureRulesFiles_Begin(enum NativeAdventureRulesStorageResult result, const struct AdventureRules *rules,
                                                           const struct NativeAdventureDetails *details)
{
	if (result != NATIVE_ADVENTURE_RULES_OK)
	{
		return ADV_RULES_IMPORT_UNREADABLE;
	}
	if (!AdventureValidation_Playable(rules))
	{
		return ADV_RULES_IMPORT_BLOCKED;
	}
	AdventureSession_BeginCustom(rules);
	AdventureSession_SetDetails(details);
	return ADV_RULES_IMPORTED;
}

enum AdventureRulesImport AdventureRulesFiles_Import(const char *path, struct NativeAdventureRulesError *error)
{
	struct AdventureRules rules;
	struct NativeAdventureDetails details;
	const enum NativeAdventureRulesStorageResult result = NativeAdventureRulesStorage_Import(path, &rules, &details, error);
	return AdventureRulesFiles_Begin(result, &rules, &details);
}

enum AdventureRulesImport AdventureRulesFiles_LoadSaved(const char *id, struct NativeAdventureRulesError *error)
{
	struct AdventureRules rules;
	struct NativeAdventureDetails details;
	const enum NativeAdventureRulesStorageResult result = NativeAdventureLibrary_Load(id, &rules, &details, error);
	return AdventureRulesFiles_Begin(result, &rules, &details);
}

bool AdventureRulesFiles_Export(const char *path)
{
	return NativeAdventureRulesStorage_Export(path, AdventureSession_Rules(), NULL) == NATIVE_ADVENTURE_RULES_OK;
}
