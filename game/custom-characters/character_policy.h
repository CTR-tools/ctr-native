#ifndef CTR_CHARACTER_POLICY_H
#define CTR_CHARACTER_POLICY_H

#include <common.h>
#include <character_defaults.h>
#include <character_reference.h>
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

static inline const char *CustomCharacter_WheelsName(bool wheels)
{
	return wheels ? "on" : "off";
}

static inline const char *CustomCharacter_EngineName(int engine)
{
	static const char *const names[NUM_CLASSES] = {"balanced", "acceleration", "speed", "turn", "max"};
	return engine >= 0 && engine < NUM_CLASSES ? names[engine] : NULL;
}

// Importer lookup: the racer name names the extracted racer files, the display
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

// A missing or unknown value follows the retail base.
static inline bool CustomCharacter_HasWheels(const struct NativeCharacterMetadata *entry)
{
	if (strcmp(entry->wheels, CustomCharacter_WheelsName(true)) == 0) { return true; }
	if (strcmp(entry->wheels, CustomCharacter_WheelsName(false)) == 0) { return false; }
	return CustomCharacter_GetBaseID(entry->base) != NITROS_OXIDE;
}

enum { CUSTOM_CHARACTER_MAP_COLOR_DIGITS = 6, CUSTOM_CHARACTER_MAP_COLOR_BYTES = CUSTOM_CHARACTER_MAP_COLOR_DIGITS + 1 };

// Exactly six hex digits, as 0xRRGGBB.
static inline bool CustomCharacter_ParseMapColor(const char *text, u32 *rgb)
{
	if (strlen(text) != CUSTOM_CHARACTER_MAP_COLOR_DIGITS) { return false; }
	u32 value = 0;
	for (int i = 0; i < CUSTOM_CHARACTER_MAP_COLOR_DIGITS; i++)
	{
		const char digit = text[i];
		const int nibble = digit >= '0' && digit <= '9' ? digit - '0' : digit >= 'a' && digit <= 'f' ? digit - 'a' + 10 :
		                   digit >= 'A' && digit <= 'F' ? digit - 'A' + 10 : -1;
		if (nibble < 0) { return false; }
		value = value << 4 | (u32)nibble;
	}
	*rgb = value;
	return true;
}

static inline void CustomCharacter_FormatMapColor(char out[CUSTOM_CHARACTER_MAP_COLOR_BYTES], u32 rgb)
{
	snprintf(out, CUSTOM_CHARACTER_MAP_COLOR_BYTES, "%06X", (unsigned)(rgb & 0xffffffu));
}

// The entry's own minimap dot colour; false when missing or malformed, which follows the base.
static inline bool CustomCharacter_GetMapColor(const struct NativeCharacterMetadata *entry, u32 *rgb)
{
	return CustomCharacter_ParseMapColor(entry->mapColor, rgb);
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

// The installed character with this identity, NULL without one that can race.
static inline const struct NativeCharacterMetadata *CustomCharacter_FindPlayable(const char *identity)
{
	const struct NativeCharacterMetadata *entry = identity != NULL && identity[0] != '\0' ? NativeCharacterLibrary_Find(identity) : NULL;
	return entry != NULL && CustomCharacter_GetBaseID(entry->base) >= 0 ? entry : NULL;
}

enum { CUSTOM_CHARACTER_FULL_NAME_BYTES = 2 * NATIVE_CHARACTER_TEXT_BYTES + sizeof(" - ") - 2 };

// The name of the character a skin is saved under, installed or retail, even while one of the
// two is inactive. NULL for anyone who is not a skin, or whose parent is gone.
static inline const char *CustomCharacter_SkinParentName(const struct NativeCharacterMetadata *entry)
{
	if (entry->skinOf[0] == '\0') { return NULL; }
	const struct NativeCharacterMetadata *parent = NativeCharacterLibrary_Find(entry->skinOf);
	if (parent != NULL) { return parent != entry ? parent->name : NULL; }
	const int retail = CustomCharacter_GetBaseID(entry->skinOf);
	return retail >= 0 ? LANG_GetString(GAME_CHARACTER_METADATA[retail].name_LNG_long) : NULL;
}

// "parent - skin" for a skin, otherwise the character's own name.
static inline void CustomCharacter_FullName(const struct NativeCharacterMetadata *entry, char *out, size_t size)
{
	const char *parentName = CustomCharacter_SkinParentName(entry);
	if (parentName != NULL) { snprintf(out, size, "%s - %s", parentName, entry->name); }
	else { snprintf(out, size, "%s", entry->name); }
}

// What the game calls a character: a skin goes by its parent's name.
static inline const char *Character_Name(struct CharacterReference character)
{
	const struct NativeCharacterMetadata *custom = CustomCharacter_FindPlayable(character.identity);
	if (custom == NULL) { return LANG_GetString(GAME_CHARACTER_METADATA[character.baseID].name_LNG_long); }
	const char *parentName = CustomCharacter_SkinParentName(custom);
	return parentName != NULL ? parentName : custom->name;
}

// Prepare at library/roster lifecycle boundaries. Display queries only consume
// this table; they never initialize preferences or perform file I/O.
static inline void CustomCharacter_PrepareLibrary(void)
{
	NativeCharacterLibrary_PrepareActive(CustomCharacter_GetBaseID);
}

// Shared active roster for selection and random opponents, in library order:
// prepare it, then read the entries by index.
static inline int CustomCharacter_PrepareAvailableCount(void)
{
	CustomCharacter_PrepareLibrary();
	return (int)NativeCharacterLibrary_ActiveCount();
}

static inline const struct NativeCharacterMetadata *CustomCharacter_AvailableEntry(int index)
{
	return NativeCharacterLibrary_GetActive((size_t)index);
}

static inline bool CustomCharacter_IsActive(const struct NativeCharacterMetadata *entry)
{
	return entry != NULL && entry->active;
}

// Defaults are resolved when the library is prepared.
static inline bool CustomCharacter_SetActive(const struct NativeCharacterMetadata *entry, bool active)
{
	CustomCharacter_PrepareLibrary();
	return NativeCharacterLibrary_SetActive(entry, active);
}

static inline int CustomCharacter_ActiveCount(void)
{
	return (int)NativeCharacterLibrary_ActiveCount();
}

// Snapshot of an entry's racing resources; no entry, or one without a valid base, clears it.
static inline void CustomCharacter_MakeSelection(struct CustomCharacterSelection *selection, const struct NativeCharacterMetadata *entry)
{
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
	selection->wheels = CustomCharacter_HasWheels(entry);
	selection->hasMapColor = CustomCharacter_GetMapColor(entry, &selection->mapColor);
	for (int detail = 0; detail < NATIVE_CHARACTER_MODEL_DETAILS; detail++)
	{
		const char *path = NativeCharacterLibrary_ModelPath(entry, detail);
		snprintf(selection->modelPaths[detail], sizeof(selection->modelPaths[detail]), "%s", path != NULL ? path : "");
	}
	memcpy(selection->animations, entry->animations, sizeof(selection->animations));
	selection->voices = entry->voices;
	selection->muteMissingVoices = entry->muteMissingVoices;
	memcpy(selection->iconPixels, entry->iconPixels, sizeof(selection->iconPixels));
	memcpy(selection->iconClut, entry->iconClut, sizeof(selection->iconClut));
	memcpy(selection->audioDirectory, entry->directory, sizeof(selection->audioDirectory));
}

static inline void CustomCharacter_Select(int driverID, const struct NativeCharacterMetadata *entry)
{
	if (driverID < 0 || driverID >= (int)len(sdata->customCharacters)) { return; }
	CustomCharacter_MakeSelection(&sdata->customCharacters[driverID], entry);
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

// What one of a custom character's voices plays.
enum CustomCharacterVoice
{
	CUSTOM_CHARACTER_VOICE_RETAIL,
	CUSTOM_CHARACTER_VOICE_CUSTOM,
	CUSTOM_CHARACTER_VOICE_MUTE,
};

// Applies the voice choices to whether the package has the voice.
static inline enum CustomCharacterVoice CustomCharacter_VoiceChoice(int source, bool muteMissing, bool present)
{
	if (source == NATIVE_CHARACTER_SOURCE_CUSTOM && present) { return CUSTOM_CHARACTER_VOICE_CUSTOM; }
	bool mute = source == NATIVE_CHARACTER_SOURCE_CUSTOM ? muteMissing : source == NATIVE_CHARACTER_SOURCE_OFF;
	return mute ? CUSTOM_CHARACTER_VOICE_MUTE : CUSTOM_CHARACTER_VOICE_RETAIL;
}

// Short voices of the menu preview cache apart from every driver's.
enum { CUSTOM_CHARACTER_VOICE_PREVIEW_SLOT = len(((struct sData *)0)->customCharacters),
       CUSTOM_CHARACTER_VOICE_SLOTS };

// Whose voices a base speaks with: the entry a menu previews, or the custom
// character of the driver owning the request.
struct CustomCharacterVoiceOwner
{
	const struct NativeCharacterMetadata *entry;
	const char *directory;
	int source;
	bool muteMissing;
	int slot;
};

static inline bool CustomCharacter_DriverVoiceOwner(int driver, struct CustomCharacterVoiceOwner *owner)
{
	const char *directory = CustomCharacter_GetAudioDirectory(driver);
	if (directory == NULL) { return false; }
	const struct CustomCharacterSelection *selection = &sdata->customCharacters[driver];
	*owner = (struct CustomCharacterVoiceOwner){NULL, directory, selection->voices, selection->muteMissingVoices, driver};
	return true;
}

static inline bool CustomCharacter_VoiceOwner(int baseID, struct CustomCharacterVoiceOwner *owner)
{
	const struct NativeCharacterMetadata *preview = sdata->customCharacterVoicePreview;
	if (preview != NULL && CustomCharacter_GetBaseID(preview->base) == baseID)
	{
		*owner = (struct CustomCharacterVoiceOwner){preview, preview->directory, preview->voices, preview->muteMissingVoices,
		                                            CUSTOM_CHARACTER_VOICE_PREVIEW_SLOT};
		return true;
	}
	return CustomCharacter_DriverVoiceOwner(CustomCharacter_GetAudioDriver(baseID), owner);
}

// The owner's voice for a character-local index; *path is its file when custom.
static inline enum CustomCharacterVoice CustomCharacter_OwnerVoice(const struct CustomCharacterVoiceOwner *owner, int index, bool xa,
                                                                  const char **path)
{
	const char *file = owner->entry != NULL ? NativeCharacterLibrary_VoicePath(owner->entry, index, xa) :
	                                          NativeCharacterLibrary_GetVoicePath(owner->directory, index, xa);
	enum CustomCharacterVoice voice = CustomCharacter_VoiceChoice(owner->source, owner->muteMissing, file != NULL);
	*path = voice == CUSTOM_CHARACTER_VOICE_CUSTOM ? file : NULL;
	return voice;
}

enum { CUSTOM_CHARACTER_FIRST_SHORT_VOICE = 28, CUSTOM_CHARACTER_SECOND_SHORT_VOICE = 44 };

// Retail sound of a base's short voice.
static inline int CustomCharacter_ShortVoiceSound(int baseID, int index)
{
	return (index != 0 ? CUSTOM_CHARACTER_SECOND_SHORT_VOICE : CUSTOM_CHARACTER_FIRST_SHORT_VOICE) + baseID;
}

// A short voice sound's base and local index, or -1 for any other sound.
static inline int CustomCharacter_ShortVoiceIndex(int soundID, int *baseID)
{
	int index = soundID >= CUSTOM_CHARACTER_SECOND_SHORT_VOICE ? 1 : 0;
	*baseID = soundID - CustomCharacter_ShortVoiceSound(0, index);
	return *baseID >= 0 && *baseID < GAME_CHARACTER_COUNT ? index : -1;
}

static inline int CustomCharacter_GetShortVoiceIndex(int soundID)
{
	int baseID;
	struct CustomCharacterVoiceOwner owner;
	int index = CustomCharacter_ShortVoiceIndex(soundID, &baseID);
	return index >= 0 && CustomCharacter_VoiceOwner(baseID, &owner) ? index : -1;
}

// What a short voice sound plays for its owner; retail when it has none.
static inline enum CustomCharacterVoice CustomCharacter_ShortVoice(int soundID, struct CustomCharacterVoiceOwner *owner, const char **path)
{
	int baseID;
	int index = CustomCharacter_ShortVoiceIndex(soundID, &baseID);
	*path = NULL;
	if (index < 0 || !CustomCharacter_VoiceOwner(baseID, owner)) { return CUSTOM_CHARACTER_VOICE_RETAIL; }
	return CustomCharacter_OwnerVoice(owner, index, false, path);
}

static inline bool CustomCharacter_ShortVoiceMuted(int soundID)
{
	struct CustomCharacterVoiceOwner owner;
	const char *path;
	return CustomCharacter_ShortVoice(soundID, &owner, &path) == CUSTOM_CHARACTER_VOICE_MUTE;
}

// Character-local index of a retail XA voice in a base's sets, or -1. Retail does
// not order every character's XA IDs alike. The unused race placement lines
// after the custom roles stay retail.
static inline int CustomCharacter_XAVoiceIndex(int baseID, int xaID)
{
	int localIndex = 0;
	for (size_t set = 0; set < len(data.voiceData[baseID].voiceSet); set++)
	{
		const s16 *ids = data.voiceData[baseID].voiceSet[set].ptr;
		int count = data.voiceData[baseID].voiceSet[set].num;
		for (int i = 0; ids != NULL && i < count; i++)
		{
			if (ids[i] == xaID) { return localIndex + i < NATIVE_CHARACTER_XA_VOICES ? localIndex + i : -1; }
		}
		localIndex += count;
	}
	return -1;
}

// Retail XA voice at a base's character-local index, or -1.
static inline int CustomCharacter_XAVoiceID(int baseID, int index)
{
	for (size_t set = 0; index >= 0 && set < len(data.voiceData[baseID].voiceSet); set++)
	{
		const s16 *ids = data.voiceData[baseID].voiceSet[set].ptr;
		int count = data.voiceData[baseID].voiceSet[set].num;
		if (index < count) { return ids != NULL ? ids[index] : -1; }
		index -= count;
	}
	return -1;
}

// What a game XA voice plays for the owner of its character; retail when none owns it.
static inline enum CustomCharacterVoice CustomCharacter_XAVoice(int categoryID, int xaID, const char **path)
{
	enum { GAME_VOICES = 2 };
	*path = NULL;
	if (categoryID != GAME_VOICES || xaID < 0) { return CUSTOM_CHARACTER_VOICE_RETAIL; }
	for (int baseID = 0; baseID < GAME_CHARACTER_COUNT; baseID++)
	{
		struct CustomCharacterVoiceOwner owner;
		int index = CustomCharacter_XAVoiceIndex(baseID, xaID);
		if (index >= 0 && CustomCharacter_VoiceOwner(baseID, &owner)) { return CustomCharacter_OwnerVoice(&owner, index, true, path); }
	}
	return CUSTOM_CHARACTER_VOICE_RETAIL;
}

static inline const char *CustomCharacter_ResolveXAVoice(int categoryID, int xaID)
{
	const char *path;
	CustomCharacter_XAVoice(categoryID, xaID, &path);
	return path;
}

static inline bool CustomCharacter_XAVoiceMuted(int categoryID, int xaID)
{
	const char *path;
	return CustomCharacter_XAVoice(categoryID, xaID, &path) == CUSTOM_CHARACTER_VOICE_MUTE;
}

#endif
