#include "AdventureRulesFiles.h"

#include "AdventureSession.h"
#include "AdventureValidation.h"

#include <platform/adventure-rules/native_adventure_rules_storage.h>

enum AdventureRulesImport AdventureRulesFiles_Import(const char *path, struct NativeAdventureRulesError *error)
{
	struct AdventureRules rules;
	if (NativeAdventureRulesStorage_Import(path, &rules, error) != NATIVE_ADVENTURE_RULES_OK)
	{
		return ADV_RULES_IMPORT_UNREADABLE;
	}
	if (!AdventureValidation_Playable(&rules))
	{
		return ADV_RULES_IMPORT_BLOCKED;
	}
	AdventureSession_BeginCustom(&rules);
	return ADV_RULES_IMPORTED;
}

bool AdventureRulesFiles_Export(const char *path)
{
	return NativeAdventureRulesStorage_Export(path, AdventureSession_Rules()) == NATIVE_ADVENTURE_RULES_OK;
}
