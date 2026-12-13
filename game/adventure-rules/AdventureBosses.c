#include "AdventureBosses.h"

#include "AdventureSession.h"

#include <game/custom-characters/character_policy.h>
#include <text/content_text.h>
#include <text/text_format.h>

enum
{
	ADVENTURE_BOSS_TITLE_WIDTH = SCREEN_WIDTH - 40,
};

const char *AdventureBosses_Name(const struct AdventureBoss *boss)
{
	return Character_Name((struct CharacterReference){.baseID = boss->character, .identity = boss->custom});
}

void AdventureBosses_FullName(const struct AdventureBoss *boss, char *buffer, size_t capacity)
{
	const struct NativeCharacterMetadata *custom = CustomCharacter_FindPlayable(boss->custom);
	if (custom == NULL)
	{
		snprintf(buffer, capacity, "%s", AdventureBosses_Name(boss));
		return;
	}
	char name[CUSTOM_CHARACTER_FULL_NAME_BYTES];
	CustomCharacter_FullName(custom, name, sizeof(name));
	ContentText_Copy(buffer, capacity, name);
}

const char *AdventureBosses_Challenge(int bossID, char *buffer, size_t capacity)
{
	const struct AdventureBoss *boss = AdventureSession_Boss(bossID);
	if (AdventureRules_OriginalBoss(boss) != ADV_BOSS_NONE)
	{
		return LANG_GetString(data.lng_challenge[AdventureSession_BossIdentity(bossID)]);
	}
	char name[ADVENTURE_BOSS_NAME_BYTES];
	ContentText_Copy(name, sizeof(name), AdventureBosses_Name(boss));
	const struct TextFormatValue values[] = {{"boss", name}};
	TextFormat_Apply(buffer, capacity, LANG_GetString(LNG_EXPANDED_ADVENTURE_BOSS_CHALLENGE), values, len(values));
	ContentText_Scroll(buffer, ADVENTURE_BOSS_TITLE_WIDTH, FONT_BIG, sdata->gGT->timer);
	return buffer;
}

void AdventureBosses_Field(int bossID, int driver)
{
	const struct AdventureBoss *boss = AdventureSession_Boss(bossID);
	const struct NativeCharacterMetadata *custom = CustomCharacter_FindPlayable(boss->custom);
	data.characterIDs[driver] = custom != NULL ? CustomCharacter_GetBaseID(custom->base) : boss->character;
	CustomCharacter_Select(driver, custom);
}
