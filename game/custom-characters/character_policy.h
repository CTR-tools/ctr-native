#ifndef CTR_CHARACTER_POLICY_H
#define CTR_CHARACTER_POLICY_H

#include <common.h>
#include <character_defaults.h>
#include <platform/custom-characters/native_character_import.h>
#include <platform/custom-characters/native_character_library.h>
#include <stdio.h>
#include <string.h>

// Retail racer name by retail ID, NULL past the roster.
static inline const char *CustomCharacter_RetailName(int id)
{
	return id >= 0 && id < GAME_CHARACTER_COUNT ? GAME_CHARACTER_METADATA[id].name_Debug : NULL;
}

// Manifest names of the default masks and engine classes.
static inline const char *CustomCharacter_MaskName(bool aku)
{
	return aku ? "aku" : "uka";
}

static inline const char *CustomCharacter_EngineName(int engine)
{
	static const char *const names[NUM_CLASSES] = {"balanced", "acceleration", "speed", "turn", "max"};
	return engine >= 0 && engine < NUM_CLASSES ? names[engine] : NULL;
}

// Importer lookup: the racer name matches CTR-tools' racer files, the display
// names index the English language file, and mask and engine are the retail defaults.
static inline bool CustomCharacter_ImportSource(int id, struct NativeCharacterRetailSource *source)
{
	const char *name = CustomCharacter_RetailName(id);
	if (name == NULL) { return false; }
	source->fileName = name;
	source->longName = GAME_CHARACTER_METADATA[id].name_LNG_long;
	source->shortName = GAME_CHARACTER_METADATA[id].name_LNG_short;
	source->mask = CustomCharacter_MaskName(Character_RetailUsesAku(id));
	source->engine = CustomCharacter_EngineName(GAME_CHARACTER_METADATA[id].engineID);
	return true;
}

static inline int CustomCharacter_GetBaseID(const char *base)
{
	if (base == NULL) { return -1; }
	for (int i = 0; i < GAME_CHARACTER_COUNT; i++)
	{
		const char *name = CustomCharacter_RetailName(i);
		if (name != NULL && strcmp(base, name) == 0) { return i; }
	}
	return -1;
}

// A missing or unknown name follows the retail base.
static inline int CustomCharacter_GetEngine(const struct NativeCharacterMetadata *entry)
{
	for (int engine = 0; engine < NUM_CLASSES; engine++)
	{
		if (strcmp(entry->engine, CustomCharacter_EngineName(engine)) == 0) { return engine; }
	}
	int base = CustomCharacter_GetBaseID(entry->base);
	return base >= 0 ? GAME_CHARACTER_METADATA[base].engineID : BALANCED;
}

static inline bool CustomCharacter_UsesAku(const struct NativeCharacterMetadata *entry)
{
	if (strcmp(entry->mask, CustomCharacter_MaskName(true)) == 0) { return true; }
	if (strcmp(entry->mask, CustomCharacter_MaskName(false)) == 0) { return false; }
	int base = CustomCharacter_GetBaseID(entry->base);
	return base >= 0 && Character_RetailUsesAku(base);
}

static inline const struct NativeCharacterMetadata *CustomCharacter_GetMenuEntry(size_t index)
{
	const struct NativeCharacterMetadata *entry = NativeCharacterLibrary_Get(index);
	return entry != NULL && CustomCharacter_GetBaseID(entry->base) >= 0 ? entry : NULL;
}

// Prepare at library/roster lifecycle boundaries. Display queries only consume
// this table; they never initialize preferences or perform file I/O.
static inline void CustomCharacter_PrepareLibrary(void)
{
	NativeCharacterLibrary_PrepareActive(CHARACTER_SELECT_EXTRA_SLOT_CAPACITY, CustomCharacter_GetBaseID);
}

// Shared active roster for selection and random opponents.
static inline int CustomCharacter_PrepareAvailableEntries(const struct NativeCharacterMetadata **entries, int capacity)
{
	CustomCharacter_PrepareLibrary();
	int count = (int)NativeCharacterLibrary_ActiveCount();
	if (count > capacity) { count = capacity; }
	for (int i = 0; i < count; i++) { entries[i] = NativeCharacterLibrary_GetActive((size_t)i); }
	return count;
}

static inline bool CustomCharacter_IsActive(const struct NativeCharacterMetadata *entry)
{
	return entry != NULL && entry->active;
}

// Enabling requires a free slot; defaults are resolved when the library is prepared.
static inline bool CustomCharacter_SetActive(const struct NativeCharacterMetadata *entry, bool active)
{
	CustomCharacter_PrepareLibrary();
	return NativeCharacterLibrary_SetActive(entry, active);
}

static inline int CustomCharacter_ActiveCount(void)
{
	return (int)NativeCharacterLibrary_ActiveCount();
}

static inline void CustomCharacter_Select(int driverID, const struct NativeCharacterMetadata *entry)
{
	if (driverID < 0 || driverID >= (int)len(sdata->customCharacters)) { return; }
	struct CustomCharacterSelection *selection = &sdata->customCharacters[driverID];
	int baseID = entry != NULL ? CustomCharacter_GetBaseID(entry->base) : -1;
	if (baseID < 0)
	{
		memset(selection, 0, sizeof(*selection));
		selection->baseID = -1;
		return;
	}

	memcpy(selection->identity, entry->identity, sizeof(selection->identity));
	selection->baseID = baseID;
	selection->engine = CustomCharacter_GetEngine(entry);
	selection->maskAku = CustomCharacter_UsesAku(entry);
	for (int detail = 0; detail < NATIVE_CHARACTER_MODEL_DETAILS; detail++)
	{
		const char *path = NativeCharacterLibrary_ModelPath(entry, detail);
		snprintf(selection->modelPaths[detail], sizeof(selection->modelPaths[detail]), "%s", path != NULL ? path : "");
	}
	memcpy(selection->animations, entry->animations, sizeof(selection->animations));
	memcpy(selection->iconPixels, entry->iconPixels, sizeof(selection->iconPixels));
	memcpy(selection->iconClut, entry->iconClut, sizeof(selection->iconClut));
	memcpy(selection->audioDirectory, entry->directory, sizeof(selection->audioDirectory));
}

static inline void CustomCharacter_ClearDriversFrom(int driverID)
{
	for (; driverID < (int)len(sdata->customCharacters); driverID++)
	{
		CustomCharacter_Select(driverID, NULL);
	}
}

static inline void CustomCharacter_BackupSelections(void)
{
	memcpy(sdata->characterIDs_backup, data.characterIDs, sizeof(sdata->characterIDs_backup));
	memcpy(sdata->customCharactersBackup, sdata->customCharacters, sizeof(sdata->customCharactersBackup));
}

static inline void CustomCharacter_RestoreSelections(void)
{
	memcpy(data.characterIDs, sdata->characterIDs_backup, sizeof(sdata->characterIDs_backup));
	memcpy(sdata->customCharacters, sdata->customCharactersBackup, sizeof(sdata->customCharactersBackup));
	CustomCharacter_ClearDriversFrom(len(sdata->customCharactersBackup));
}

static inline const char *CustomCharacter_GetAudioDirectory(int driverID)
{
	if (!CustomCharacter_IsSelected(driverID) || sdata->customCharacters[driverID].audioDirectory[0] == '\0')
	{
		return NULL;
	}
	return sdata->customCharacters[driverID].audioDirectory;
}

// A retail sound ID alone cannot distinguish custom drivers from their base.
// Only explicitly owned requests may resolve custom voice resources.
static inline int CustomCharacter_GetAudioDriver(int baseID)
{
	int driver = sdata->customCharacterAudioDriver - 1;
	return CustomCharacter_IsSelected(driver) && sdata->customCharacters[driver].baseID == baseID ? driver : -1;
}

static inline int CustomCharacter_GetShortVoiceIndex(int soundID)
{
	enum { FIRST_VOICE = 28, SECOND_VOICE = 44 };
	int index = soundID >= SECOND_VOICE ? 1 : 0;
	int baseID = soundID - (index != 0 ? SECOND_VOICE : FIRST_VOICE);
	return baseID >= 0 && baseID < GAME_CHARACTER_COUNT && CustomCharacter_GetAudioDriver(baseID) >= 0 ? index : -1;
}

static inline const char *CustomCharacter_ResolveXAVoice(int categoryID, int xaID)
{
	enum { GAME_VOICES = 2 };
	if (categoryID != GAME_VOICES || xaID < 0)
	{
		return NULL;
	}
	for (int baseID = 0; baseID < GAME_CHARACTER_COUNT; baseID++)
	{
		int driver = CustomCharacter_GetAudioDriver(baseID);
		const char *directory = CustomCharacter_GetAudioDirectory(driver);
		if (directory == NULL) { continue; }
		int localIndex = 0;
		// Retail does not order every character's XA IDs alike.
		for (size_t set = 0; set < len(data.voiceData[baseID].voiceSet); set++)
		{
			const s16 *ids = data.voiceData[baseID].voiceSet[set].ptr;
			int count = data.voiceData[baseID].voiceSet[set].num;
			for (int i = 0; ids != NULL && i < count; i++)
			{
				if (ids[i] == xaID)
				{
					return NativeCharacterLibrary_GetVoicePath(directory, localIndex + i, 1);
				}
			}
			localIndex += count;
		}
	}
	return NULL;
}

#endif
