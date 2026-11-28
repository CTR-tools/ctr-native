#ifndef CTR_CHARACTER_ADVENTURE_H
#define CTR_CHARACTER_ADVENTURE_H

#include "character_policy.h"

// Adventure owns identities independently of the currently installed assets.
// A missing character can use its saved retail base without erasing that identity.
static inline void CustomCharacter_ResetAdventure(void)
{
	memset(&sdata->customCharacterAdventure, 0, sizeof(sdata->customCharacterAdventure));
}

static inline void CustomCharacter_ResetAdventureCard(void)
{
	memset(sdata->customCharacterAdventureSaved, 0, sizeof(sdata->customCharacterAdventureSaved));
}

static inline void CustomCharacter_CaptureAdventure(void)
{
	CustomCharacter_ResetAdventure();
	for (int player = 0; player < sdata->advMultiplayer.numPlayers; player++)
	{
		if (player >= (int)len(sdata->customCharacterAdventure.identity)) { break; }
		if (CustomCharacter_IsSelected(player))
		{
			memcpy(sdata->customCharacterAdventure.identity[player], sdata->customCharacters[player].identity,
			       sizeof(sdata->customCharacterAdventure.identity[player]));
		}
	}
}

static inline void CustomCharacter_ApplyAdventure(void)
{
	for (int player = 0; player < (int)len(sdata->customCharacterAdventure.identity); player++)
	{
		const char *identity = sdata->customCharacterAdventure.identity[player];
		const struct NativeCharacterMetadata *entry = NULL;
		if (player < sdata->advMultiplayer.numPlayers && identity[0] != '\0')
		{
			for (size_t index = 0; index < NativeCharacterLibrary_Count(); index++)
			{
				const struct NativeCharacterMetadata *candidate = CustomCharacter_GetMenuEntry(index);
				if (candidate != NULL && strcmp(candidate->identity, identity) == 0)
				{
					entry = candidate;
					break;
				}
			}
		}
		CustomCharacter_Select(player, entry);
		if (entry != NULL) { data.characterIDs[player] = CustomCharacter_GetBaseID(entry->base); }
	}
}

static inline void CustomCharacter_SaveAdventure(int slot)
{
	sdata->customCharacterAdventureSaved[slot] = sdata->customCharacterAdventure;
}

static inline void CustomCharacter_LoadAdventure(int slot)
{
	sdata->customCharacterAdventure = sdata->customCharacterAdventureSaved[slot];
	CustomCharacter_ApplyAdventure();
}

static inline void CustomCharacter_ClearAdventureSlot(int slot)
{
	memset(&sdata->customCharacterAdventureSaved[slot], 0, sizeof(sdata->customCharacterAdventureSaved[slot]));
}

static inline const char *CustomCharacter_GetAdventureIdentity(const struct AdvProgress *profile, int slot, int player)
{
	if (player < 0 || player >= (int)len(sdata->customCharacterAdventure.identity)) { return NULL; }
	if (profile == &sdata->advProgress) { return sdata->customCharacterAdventure.identity[player]; }
	if (slot < 0 || slot >= (int)len(sdata->customCharacterAdventureSaved)) { return NULL; }
	return sdata->customCharacterAdventureSaved[slot].identity[player];
}

static inline int CustomCharacter_GetAdventureCharacterID(const struct AdvProgress *profile, int slot, int player)
{
	if (profile == NULL || player < 0 || player >= ADV_MULTIPLAYER_NUM_PLAYERS_MAX) { return -1; }
	if (player == 0) { return profile->characterID; }
	const struct AdvMultiplayerSettings *settings;
	if (profile == &sdata->advProgress) { settings = &sdata->advMultiplayer; }
	else
	{
		if (slot < 0 || slot >= MEMCARD_ADV_PROFILE_COUNT || sdata->ptrToMemcardBuffer2 == NULL) { return -1; }
		settings = &((const struct MemcardData *)sdata->ptrToMemcardBuffer2)->extension.adventure[slot];
	}
	return SelectProfile_AdvMultiplayerPartner(settings);
}

static inline bool CustomCharacter_AdventureUsesIdentity(const char *identity)
{
	if (identity == NULL || identity[0] == '\0') { return false; }
	for (size_t player = 0; player < len(sdata->customCharacterAdventure.identity); player++)
	{
		if (strcmp(identity, sdata->customCharacterAdventure.identity[player]) == 0) { return true; }
		for (size_t slot = 0; slot < len(sdata->customCharacterAdventureSaved); slot++)
		{
			if (strcmp(identity, sdata->customCharacterAdventureSaved[slot].identity[player]) == 0) { return true; }
		}
	}
	return false;
}

#endif
