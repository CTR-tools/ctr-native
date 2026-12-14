#include "AdventureRulesFiles.h"

#include "AdventureSession.h"
#include "AdventureValidation.h"

#include <platform/adventure-rules/native_adventure_library.h>

static enum AdventureRulesImport AdventureRulesFiles_Check(enum NativeAdventureRulesStorageResult result, const struct AdventureRules *rules)
{
	if (result != NATIVE_ADVENTURE_RULES_OK)
	{
		return ADV_RULES_IMPORT_UNREADABLE;
	}
	return AdventureValidation_Playable(rules) ? ADV_RULES_IMPORTED : ADV_RULES_IMPORT_BLOCKED;
}

enum AdventureRulesImport AdventureRulesFiles_Import(const char *path, struct NativeAdventureRulesError *error)
{
	struct AdventureRules rules;
	struct NativeAdventureDetails details;
	char id[NATIVE_FILE_NAME_SIZE] = "";
	const enum AdventureRulesImport result = AdventureRulesFiles_Check(NativeAdventureRulesStorage_Import(path, &rules, &details, error), &rules);
	if (result != ADV_RULES_IMPORTED)
	{
		return result;
	}
	return NativeAdventureLibrary_Save(id, &rules, &details) == NATIVE_ADVENTURE_RULES_OK ? ADV_RULES_IMPORTED : ADV_RULES_IMPORT_NOT_SAVED;
}

enum AdventureRulesImport AdventureRulesFiles_LoadSaved(const char *id, struct NativeAdventureRulesError *error)
{
	struct AdventureRules rules;
	struct NativeAdventureDetails details;
	const enum AdventureRulesImport result = AdventureRulesFiles_Check(NativeAdventureLibrary_Load(id, &rules, &details, error), &rules);
	if (result == ADV_RULES_IMPORTED)
	{
		AdventureSession_BeginCustom(&rules);
		AdventureSession_SetDetails(&details);
	}
	return result;
}
