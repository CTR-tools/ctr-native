#include <common.h>
#include <custom-characters/character_resources.h>
#include <game/custom-characters/character_adventure.h>
#include <platform/native_renderer.h>
#include <game/DecalGlobal.h>

struct CharacterIconCache
{
	struct Icon icon;
	char identity[sizeof(((struct CustomCharacterSelection *)0)->identity)];
	struct DecalIconTexture binding;
};

// Sorted pointers keep lookups logarithmic and registered icon addresses stable.
static struct CharacterIconCache **s_characterIcons;
static size_t s_characterIconCount;

static size_t LOAD_CharacterIconIndex(const char *identity)
{
	size_t first = 0, end = s_characterIconCount;
	while (first < end)
	{
		size_t middle = first + (end - first) / 2;
		if (strcmp(s_characterIcons[middle]->identity, identity) < 0) { first = middle + 1; }
		else { end = middle; }
	}
	return first;
}

void LOAD_ResetCharacterIcons(void)
{
	for (size_t i = 0; i < s_characterIconCount; i++)
	{
		struct CharacterIconCache *entry = s_characterIcons[i];
		DecalGlobal_UnregisterIconTexture(&entry->binding);
		free(entry);
	}
	free(s_characterIcons);
	s_characterIcons = NULL;
	s_characterIconCount = 0;
	NativeRenderer_ClearCharacterIcons();
}

static void LOAD_PrepareCharacterIcon(const char *identity, const char *pixelPath, const char *palettePath)
{
	size_t index = LOAD_CharacterIconIndex(identity);
	if (index < s_characterIconCount && strcmp(s_characterIcons[index]->identity, identity) == 0) { return; }
	struct CharacterIconCache *entry = calloc(1, sizeof(*entry));
	if (entry == NULL) { return; }
	void *table = realloc(s_characterIcons, (s_characterIconCount + 1) * sizeof(*s_characterIcons));
	if (table == NULL) { free(entry); return; }
	s_characterIcons = table;
	memcpy(entry->identity, identity, sizeof(entry->identity));
	memmove(&s_characterIcons[index + 1], &s_characterIcons[index], (s_characterIconCount - index) * sizeof(*s_characterIcons));
	s_characterIcons[index] = entry;
	s_characterIconCount++;
	u16 pixels[NATIVE_CHARACTER_ICON_WIDTH * NATIVE_CHARACTER_ICON_HEIGHT];
	if (NativeCharacterLibrary_ReadIconFiles(pixelPath, palettePath, pixels))
	{
		u32 texture = NativeRenderer_UploadCharacterIcon(pixels);
		DecalGlobal_RegisterIconTexture(&entry->binding, &entry->icon, texture);
	}
	struct Icon *icon = &entry->icon;
	icon->texLayout.u1 = icon->texLayout.u3 = NATIVE_CHARACTER_ICON_WIDTH - 1;
	icon->texLayout.v2 = icon->texLayout.v3 = NATIVE_CHARACTER_ICON_HEIGHT - 1;
	icon->texLayout.tpage = 0x100;
}

void LOAD_PrepareCharacterMetadataIcon(const struct NativeCharacterMetadata *entry)
{
	if (entry != NULL) { LOAD_PrepareCharacterIcon(entry->identity, entry->iconPixels, entry->iconClut); }
}

void LOAD_RefreshCharacterIcons(void)
{
	LOAD_ResetCharacterIcons();
	LOAD_PrepareCharacterIcons();
}

// Level loading and checkpoint restore rebuild the same set as a menu refresh.
void LOAD_FinalizeCharacterIcons(void)
{
	if ((sdata->gGT->gameMode1 & MAIN_MENU) == 0)
	{
		LOAD_RefreshCharacterIcons();
	}
}

void LOAD_PrepareCharacterIcons(void)
{
	for (int driver = 0; driver < (int)len(sdata->customCharacters); driver++)
	{
		if (!CustomCharacter_IsSelected(driver)) { continue; }
		const struct CustomCharacterSelection *selection = &sdata->customCharacters[driver];
		LOAD_PrepareCharacterIcon(selection->identity, selection->iconPixels, selection->iconClut);
	}
	// Every installed character, active or not: saved profiles and content
	// management resolve portraits outside the active roster.
	for (size_t index = 0; index < NativeCharacterLibrary_Count(); index++)
	{
		const struct NativeCharacterMetadata *entry = CustomCharacter_GetMenuEntry(index);
		if (entry != NULL) { LOAD_PrepareCharacterIcon(entry->identity, entry->iconPixels, entry->iconClut); }
	}
}

struct Icon *LOAD_GetCharacterIcon(struct CharacterReference character)
{
	int baseID = character.baseID;
	const char *identity = character.identity;
	if (baseID < 0 || baseID >= GAME_CHARACTER_COUNT) { return NULL; }
	if (identity != NULL && identity[0] != '\0')
	{
		size_t index = LOAD_CharacterIconIndex(identity);
		if (index < s_characterIconCount)
		{
			struct CharacterIconCache *entry = s_characterIcons[index];
			if (entry->binding.texture != 0 && strcmp(entry->identity, identity) == 0)
			{
				return &entry->icon;
			}
		}
	}
	return sdata->gGT->ptrIcons[GAME_CHARACTER_METADATA[baseID].iconID];
}
