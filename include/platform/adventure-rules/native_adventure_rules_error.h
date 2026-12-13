#ifndef NATIVE_ADVENTURE_RULES_ERROR_H
#define NATIVE_ADVENTURE_RULES_ERROR_H

enum
{
	NATIVE_ADVENTURE_RULES_ERROR_SIZE = 200,
};

// Why a rules file was refused.
struct NativeAdventureRulesError
{
	// Line of the offending value, 0 when it has none.
	int line;
	// In English, as the fields of the file are.
	char message[NATIVE_ADVENTURE_RULES_ERROR_SIZE];
	// The custom track the file needs and is not installed, empty when something else is wrong.
	char missingTrack[NATIVE_ADVENTURE_RULES_ERROR_SIZE];
};

#endif
