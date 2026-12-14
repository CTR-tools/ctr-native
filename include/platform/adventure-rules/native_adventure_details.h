#ifndef NATIVE_ADVENTURE_DETAILS_H
#define NATIVE_ADVENTURE_DETAILS_H

#include <custom-content/content_limits.h>

enum
{
	// Room for every character a menu accepts, at up to four bytes each in UTF-8.
	NATIVE_ADVENTURE_TEXT_SIZE = CONTENT_METADATA_TEXT_CHARACTERS * 4 + 1,
};

// What a rules file says about itself. It is not part of the rules, so a saved game never has
// it; both are empty when the file says nothing.
struct NativeAdventureDetails
{
	char name[NATIVE_ADVENTURE_TEXT_SIZE];
	char author[NATIVE_ADVENTURE_TEXT_SIZE];
};

#endif
