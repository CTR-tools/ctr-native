#include <common.h>
#include <character_reference.h>
#include "character_adventure.h"

struct CharacterReference Character_FromSavedID(int characterID)
{
	return (struct CharacterReference){.baseID = characterID};
}

struct CharacterReference Character_FromDriver(int driver)
{
	if (driver < 0 || driver >= (int)len(data.characterIDs)) { return Character_FromSavedID(-1); }
	return (struct CharacterReference){
		.baseID = data.characterIDs[driver],
		.identity = CustomCharacter_IsSelected(driver) ? sdata->customCharacters[driver].identity : NULL,
	};
}

struct CharacterReference Character_FromAdventure(const struct AdvProgress *profile, int slot, int player)
{
	return (struct CharacterReference){
		.baseID = CustomCharacter_GetAdventureCharacterID(profile, slot, player),
		.identity = CustomCharacter_GetAdventureIdentity(profile, slot, player),
	};
}
