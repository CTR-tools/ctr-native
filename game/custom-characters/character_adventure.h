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
			entry = NativeCharacterLibrary_Find(identity);
			if (entry != NULL && CustomCharacter_GetBaseID(entry->base) < 0) { entry = NULL; }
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

// Default engine of an Adventure racer: its installed custom character's, otherwise its retail character's.
static inline int CustomCharacter_GetAdventureEngine(const struct AdvProgress *profile, int slot, int player)
{
	const char *identity = CustomCharacter_GetAdventureIdentity(profile, slot, player);
	const struct NativeCharacterMetadata *entry = identity != NULL && identity[0] != '\0' ? NativeCharacterLibrary_Find(identity) : NULL;
	if (entry != NULL && CustomCharacter_GetBaseID(entry->base) >= 0) { return CustomCharacter_GetEngine(entry); }
	int character = CustomCharacter_GetAdventureCharacterID(profile, slot, player);
	return character >= 0 && character < GAME_CHARACTER_COUNT ? GAME_CHARACTER_METADATA[character].engineID : BALANCED;
}

#endif
