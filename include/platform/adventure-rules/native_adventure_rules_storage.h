#ifndef NATIVE_ADVENTURE_RULES_STORAGE_H
#define NATIVE_ADVENTURE_RULES_STORAGE_H

// The rules file of each custom adventure slot. It sits beside the memory card and is named
// after the slot, so it is written, replaced and deleted with it.

#include <game/adventure-rules/AdventureRules.h>
#include <stdint.h>

enum NativeAdventureRulesStorageResult
{
	NATIVE_ADVENTURE_RULES_OK,
	NATIVE_ADVENTURE_RULES_NOT_FOUND,
	// The file is there but is not the one the digest was taken from.
	NATIVE_ADVENTURE_RULES_CHANGED,
	// Not a valid rules file here, which includes naming a track that is not installed.
	NATIVE_ADVENTURE_RULES_INVALID,
	NATIVE_ADVENTURE_RULES_IO_ERROR,
};

// Replaces the slot's file and returns the digest the slot keeps.
enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Save(int slot, const struct AdventureRules *rules, uint32_t *digest);

// `rules` is only meaningful on NATIVE_ADVENTURE_RULES_OK.
enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Load(int slot, uint32_t digest, struct AdventureRules *rules);

void NativeAdventureRulesStorage_Delete(int slot);

#endif
