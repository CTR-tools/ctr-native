#include <common.h>

struct RacingWheelData g_rwd[4] CTR_PSX_MATCH_SECTION(".data.g_rwd") = {{0x80, 7, 0x5F}, {0x80, 7, 0x5F}, {0x80, 7, 0x5F}, {0x80, 7, 0x5F}};

b16 boolHasLoadedOptions CTR_PSX_MATCH_SECTION(".sbss.boolHasLoadedOptions") = 0;

void RaceConfig_LoadGameOptions(void)
{
	struct GameSave *save;
	s16 i;

	if (boolHasLoadedOptions != 0)
	{
		return;
	}

	boolHasLoadedOptions = 1;
	i = 0;
	save = &GAME_SAVE;

	for (; i < GAME_OPTIONS_VOLUME_COUNT; i++)
	{
		// NOTE(aalhendi): Index-first addition preserves the retail address operands.
		howl_VolumeSet(i, (u8) * (i + save->options.volumes));
		// Retail refreshes the wheel settings after each volume channel.
		memcpy(&g_rwd[0], &save->options.rwd[0], sizeof(g_rwd));
	}

	GAME_TRACKER->gameMode1 |= GAME_SAVE.options.gameMode1_vibrationFlags & GAME_MODE_VIBRATION_MASK;
	howl_ModeSet((u8)GAME_SAVE.options.audioMode & 1);
}

void RaceConfig_SaveGameOptions(void)
{
	s16 i = 0;
	struct GameSave *save = &GAME_SAVE;

	for (; i < GAME_OPTIONS_VOLUME_COUNT; i++)
	{
		*(i + save->options.volumes) = howl_VolumeGet(i) & 0xff;
	}

	memcpy(&GAME_SAVE.options.rwd[0], &g_rwd[0], sizeof(g_rwd));
	GAME_SAVE.options.gameMode1_vibrationFlags = GAME_TRACKER->gameMode1 & GAME_MODE_VIBRATION_MASK;
	GAME_SAVE.options.audioMode = (u8)howl_ModeGet() != 0;
}
