#ifndef CTR_CHARACTER_SKINS_H
#define CTR_CHARACTER_SKINS_H

#include "character_policy.h"
#include <stdint.h>

// A family is a retail character or an active standalone custom one, together with the
// active skins listed under it. Bots field one member per family, and character select
// lists the parents. Keys are the retail ID, or GAME_CHARACTER_COUNT plus the library
// index of the custom parent; they stay valid until the library is refreshed.
// Consumers prepare the active roster first.
enum { CUSTOM_CHARACTER_FAMILY_NONE = -1 };

// A skin whose parent is unavailable is standalone.
static inline bool CustomCharacter_IsSkin(const struct NativeCharacterMetadata *entry)
{
	int retailID;
	const struct NativeCharacterMetadata *parent;
	return NativeCharacterLibrary_SkinParent(entry, &retailID, &parent);
}

static inline int CustomCharacter_CustomFamily(const struct NativeCharacterMetadata *entry)
{
	int retailID;
	const struct NativeCharacterMetadata *parent;
	if (NativeCharacterLibrary_SkinParent(entry, &retailID, &parent))
	{
		if (parent == NULL) { return retailID; }
		entry = parent;
	}
	size_t index = NativeCharacterLibrary_IndexOf(entry);
	return index != SIZE_MAX ? GAME_CHARACTER_COUNT + (int)index : CUSTOM_CHARACTER_FAMILY_NONE;
}

// custom is NULL for a retail character.
static inline int CustomCharacter_Family(int baseID, const struct NativeCharacterMetadata *custom)
{
	return custom != NULL ? CustomCharacter_CustomFamily(custom) : baseID;
}

// A custom driver whose character is no longer installed belongs to no family.
static inline int CustomCharacter_DriverFamily(int driverID)
{
	if (!CustomCharacter_IsSelected(driverID)) { return data.characterIDs[driverID]; }
	const struct NativeCharacterMetadata *custom = NativeCharacterLibrary_Find(sdata->customCharacters[driverID].identity);
	return custom != NULL ? CustomCharacter_CustomFamily(custom) : CUSTOM_CHARACTER_FAMILY_NONE;
}

// The parent's metadata; NULL for a retail family.
static inline const struct NativeCharacterMetadata *CustomCharacter_FamilyParent(int family)
{
	return family >= GAME_CHARACTER_COUNT ? NativeCharacterLibrary_Get((size_t)(family - GAME_CHARACTER_COUNT)) : NULL;
}

// The family's index-th skin in library order, or NULL past its last.
static inline const struct NativeCharacterMetadata *CustomCharacter_FamilySkin(int family, int index)
{
	for (int active = 0; active < CustomCharacter_ActiveCount(); active++)
	{
		const struct NativeCharacterMetadata *entry = CustomCharacter_AvailableEntry(active);
		if (CustomCharacter_IsSkin(entry) && CustomCharacter_CustomFamily(entry) == family && index-- == 0) { return entry; }
	}
	return NULL;
}

// The parent, then its skins.
static inline int CustomCharacter_FamilyMemberCount(int family)
{
	int count = 1;
	while (CustomCharacter_FamilySkin(family, count - 1) != NULL) { count++; }
	return count;
}

// Member 0 is the parent; NULL for a retail parent.
static inline const struct NativeCharacterMetadata *CustomCharacter_FamilyMember(int family, int index)
{
	return index == 0 ? CustomCharacter_FamilyParent(family) : CustomCharacter_FamilySkin(family, index - 1);
}

// Retail characters plus the active standalone custom ones: the families a race can field.
static inline int CustomCharacter_RosterCount(void)
{
	int count = GAME_CHARACTER_COUNT;
	for (int active = 0; active < CustomCharacter_ActiveCount(); active++)
	{
		if (!CustomCharacter_IsSkin(CustomCharacter_AvailableEntry(active))) { count++; }
	}
	return count;
}

#endif
