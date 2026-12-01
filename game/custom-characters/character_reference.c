#include <common.h>
#include <character_reference.h>
#include "character_adventure.h"
#include "character_records.h"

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

// A record shows its custom character while installed, otherwise its saved retail ID.
struct CharacterReference Character_FromHighScore(const struct HighScoreEntry *entry)
{
	const uint64_t *identity = GAMEPROG_HighScoreIdentity(entry);
	const struct NativeCharacterMetadata *custom = identity != NULL ? CustomCharacter_FindRecordIdentity(*identity) : NULL;
	return (struct CharacterReference){
		.baseID = (s16)entry->characterID,
		.identity = custom != NULL ? custom->identity : NULL,
	};
}

// A card ghost shows its custom character while installed, otherwise its saved retail ID.
struct CharacterReference Character_FromGhostProfile(const struct GhostProfile *profile)
{
	const struct NativeCharacterMetadata *custom = CustomCharacter_FindRecordIdentity(CustomCharacter_GhostProfileIdentity(profile->profile_name));
	return (struct CharacterReference){
		.baseID = profile->characterID,
		.identity = custom != NULL ? custom->identity : NULL,
	};
}

struct CharacterReference Character_FromAdventure(const struct AdvProgress *profile, int slot, int player)
{
	return (struct CharacterReference){
		.baseID = CustomCharacter_GetAdventureCharacterID(profile, slot, player),
		.identity = CustomCharacter_GetAdventureIdentity(profile, slot, player),
	};
}
