#ifndef CTR_CHARACTER_RECORDS_H
#define CTR_CHARACTER_RECORDS_H

#include "character_policy.h"
#include <stdint.h>

// Records and ghosts keep the retail ID of the base, which retail and older builds
// read, plus a hash of the custom character's identity; zero means retail. The
// hash outlives the installation, so reinstalling a character restores it.
enum { CUSTOM_CHARACTER_RECORD_RETAIL = 0 };
static const uint64_t CUSTOM_CHARACTER_FNV_OFFSET = 0xcbf29ce484222325ull;
static const uint64_t CUSTOM_CHARACTER_FNV_PRIME = 0x100000001b3ull;

static inline uint64_t CustomCharacter_RecordIdentity(const char *identity)
{
	uint64_t hash = CUSTOM_CHARACTER_FNV_OFFSET;
	for (const unsigned char *c = (const unsigned char *)identity; *c != '\0'; c++)
	{
		hash = (hash ^ *c) * CUSTOM_CHARACTER_FNV_PRIME;
	}
	return hash != CUSTOM_CHARACTER_RECORD_RETAIL ? hash : 1;
}

static inline uint64_t CustomCharacter_DriverRecordIdentity(int driverID)
{
	return CustomCharacter_IsSelected(driverID) ? CustomCharacter_RecordIdentity(sdata->customCharacters[driverID].identity)
	                                            : CUSTOM_CHARACTER_RECORD_RETAIL;
}

// The installed character a record identity names, or NULL when it is retail,
// missing or has no usable base.
static inline const struct NativeCharacterMetadata *CustomCharacter_FindRecordIdentity(uint64_t identity)
{
	if (identity == CUSTOM_CHARACTER_RECORD_RETAIL) { return NULL; }
	for (size_t index = 0; index < NativeCharacterLibrary_Count(); index++)
	{
		const struct NativeCharacterMetadata *entry = CustomCharacter_GetMenuEntry(index);
		if (entry != NULL && CustomCharacter_RecordIdentity(entry->identity) == identity) { return entry; }
	}
	return NULL;
}

// A ghost carries the identity in the header bytes retail leaves unused, behind a tag.
struct CustomCharacterGhostIdentity
{
	u8 tag[4];
	u8 identity[sizeof(uint64_t)];
};

CTR_STATIC_ASSERT(sizeof(struct CustomCharacterGhostIdentity) <= sizeof(((struct GhostHeader *)0)->emptyPadding));

static const u8 s_customCharacterGhostTag[4] = {'C', 'C', 'H', 1};

static inline void CustomCharacter_WriteGhostIdentity(struct GhostHeader *ghost, int driverID)
{
	struct CustomCharacterGhostIdentity stored = {0};
	uint64_t identity = CustomCharacter_DriverRecordIdentity(driverID);
	memset(ghost->emptyPadding, 0, sizeof(ghost->emptyPadding));
	if (identity == CUSTOM_CHARACTER_RECORD_RETAIL) { return; }
	memcpy(stored.tag, s_customCharacterGhostTag, sizeof(stored.tag));
	memcpy(stored.identity, &identity, sizeof(identity));
	memcpy(ghost->emptyPadding, &stored, sizeof(stored));
}

static inline uint64_t CustomCharacter_GhostIdentity(const struct GhostHeader *ghost)
{
	struct CustomCharacterGhostIdentity stored;
	memcpy(&stored, ghost->emptyPadding, sizeof(stored));
	if (memcmp(stored.tag, s_customCharacterGhostTag, sizeof(stored.tag)) != 0) { return CUSTOM_CHARACTER_RECORD_RETAIL; }
	uint64_t identity;
	memcpy(&identity, stored.identity, sizeof(identity));
	return identity;
}

// The human ghost races as driver 1, as its installed custom character on that
// character's current base; a missing one shows the base the ghost recorded.
enum { CUSTOM_CHARACTER_GHOST_DRIVER = 1 };

static inline void CustomCharacter_SelectGhost(const struct GhostHeader *ghost)
{
	const struct NativeCharacterMetadata *entry = CustomCharacter_FindRecordIdentity(CustomCharacter_GhostIdentity(ghost));
	data.characterIDs[CUSTOM_CHARACTER_GHOST_DRIVER] = entry != NULL ? CustomCharacter_GetBaseID(entry->base) : ghost->characterID;
	CustomCharacter_Select(CUSTOM_CHARACTER_GHOST_DRIVER, entry);
}

// The ghost profiles' table: the listed card ghosts, then the one being saved.
enum { CUSTOM_CHARACTER_GHOST_PROFILE_SAVING = MEMCARD_GHOST_PROFILE_COUNT };

static inline void CustomCharacter_ClearListedGhostProfiles(void)
{
	memset(sdata->customGhostProfileIdentities, 0, MEMCARD_GHOST_PROFILE_COUNT * sizeof(sdata->customGhostProfileIdentities[0]));
}

static inline void CustomCharacter_SetGhostProfile(int index, const char *fileName, uint64_t identity)
{
	snprintf(sdata->customGhostProfileIdentities[index].fileName, sizeof(sdata->customGhostProfileIdentities[index].fileName), "%s", fileName);
	sdata->customGhostProfileIdentities[index].identity = identity;
}

static inline uint64_t CustomCharacter_GhostProfileIdentity(const char *fileName)
{
	for (size_t index = 0; index < len(sdata->customGhostProfileIdentities); index++)
	{
		const char *name = sdata->customGhostProfileIdentities[index].fileName;
		if (name[0] != '\0' && strncmp(name, fileName, sizeof(sdata->customGhostProfileIdentities[index].fileName)) == 0)
		{
			return sdata->customGhostProfileIdentities[index].identity;
		}
	}
	return CUSTOM_CHARACTER_RECORD_RETAIL;
}

#endif
