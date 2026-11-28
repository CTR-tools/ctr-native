#include <common.h>
#include <custom-characters/character_resources.h>
#include <game/custom-characters/character_adventure.h>
#include <platform/native_renderer.h>
#include <game/DecalGlobal.h>

static struct CharacterIconCache
{
	struct Icon icon;
	char identity[sizeof(((struct CustomCharacterSelection *)0)->identity)];
	struct DecalIconTexture binding;
	struct CharacterIconCache *next;
} *s_characterIcons;

void LOAD_ResetCharacterIcons(void)
{
	while (s_characterIcons != NULL)
	{
		struct CharacterIconCache *entry = s_characterIcons;
		s_characterIcons = entry->next;
		DecalGlobal_UnregisterIconTexture(&entry->binding);
		free(entry);
	}
	NativeRenderer_ClearCharacterIcons();
}

static void LOAD_PrepareCharacterIcon(const char *identity, const char *pixelPath, const char *palettePath)
{
	for (struct CharacterIconCache *entry = s_characterIcons; entry != NULL; entry = entry->next)
	{
		if (strcmp(entry->identity, identity) == 0) { return; }
	}
	struct CharacterIconCache *entry = calloc(1, sizeof(*entry));
	if (entry == NULL) { return; }
	memcpy(entry->identity, identity, sizeof(entry->identity));
	entry->next = s_characterIcons;
	s_characterIcons = entry;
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

void LOAD_RefreshCharacterIcons(void)
{
	LOAD_ResetCharacterIcons();
	const struct NativeCharacterMetadata *entries[CHARACTER_SELECT_EXTRA_SLOT_CAPACITY];
	int count = CustomCharacter_PrepareAvailableEntries(entries, len(entries));
	for (int slot = 0; slot < count; slot++)
	{
		const struct NativeCharacterMetadata *entry = entries[slot];
		LOAD_PrepareCharacterIcon(entry->identity, entry->iconPixels, entry->iconClut);
	}
	LOAD_PrepareCharacterIcons();
}

void LOAD_FinalizeCharacterIcons(void)
{
	LOAD_ResetCharacterIcons();
	LOAD_PrepareCharacterIcons();
}

void LOAD_PrepareCharacterIcons(void)
{
	for (int driver = 0; driver < (int)len(sdata->customCharacters); driver++)
	{
		if (!CustomCharacter_IsSelected(driver)) { continue; }
		const struct CustomCharacterSelection *selection = &sdata->customCharacters[driver];
		LOAD_PrepareCharacterIcon(selection->identity, selection->iconPixels, selection->iconClut);
	}
	for (size_t index = 0; index < NativeCharacterLibrary_Count(); index++)
	{
		const struct NativeCharacterMetadata *entry = CustomCharacter_GetMenuEntry(index);
		if (entry == NULL) { continue; }
		if (CustomCharacter_AdventureUsesIdentity(entry->identity))
		{
			LOAD_PrepareCharacterIcon(entry->identity, entry->iconPixels, entry->iconClut);
		}
	}
}

struct Icon *LOAD_GetCharacterIcon(struct CharacterReference character)
{
	int baseID = character.baseID;
	const char *identity = character.identity;
	if (baseID < 0 || baseID >= GAME_CHARACTER_COUNT) { return NULL; }
	if (identity != NULL && identity[0] != '\0')
	{
		for (struct CharacterIconCache *entry = s_characterIcons; entry != NULL; entry = entry->next)
		{
			if (entry->binding.texture != 0 && strcmp(entry->identity, identity) == 0)
			{
				return &entry->icon;
			}
		}
	}
	return sdata->gGT->ptrIcons[GAME_CHARACTER_METADATA[baseID].iconID];
}
