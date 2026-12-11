#include <common.h>

#define RACECONFIG_OPTIONS_LOADED sdata->boolHasLoadedOptions

// config.ini keeps the audio options; the memory card's copy is only the fallback until they are saved there.
bool RaceConfig_ApplyAudioConfig(void)
{
	if (!g_config.audioSaved)
	{
		return false;
	}

	howl_VolumeSet(HOWL_VOLUME_TYPE_FX, (u8)g_config.audioFxVolume);
	howl_VolumeSet(HOWL_VOLUME_TYPE_MUSIC, (u8)g_config.audioMusicVolume);
	howl_VolumeSet(HOWL_VOLUME_TYPE_VOICE, (u8)g_config.audioVoiceVolume);
	howl_ModeSet(g_config.audioStereo);

	return true;
}

void RaceConfig_StoreAudioConfig(void)
{
	g_config.audioFxVolume = howl_VolumeGet(HOWL_VOLUME_TYPE_FX) & CONFIG_AUDIO_VOLUME_MAX;
	g_config.audioMusicVolume = howl_VolumeGet(HOWL_VOLUME_TYPE_MUSIC) & CONFIG_AUDIO_VOLUME_MAX;
	g_config.audioVoiceVolume = howl_VolumeGet(HOWL_VOLUME_TYPE_VOICE) & CONFIG_AUDIO_VOLUME_MAX;
	g_config.audioStereo = howl_ModeGet() != 0;
	g_config.audioSaved = true;
}

void RaceConfig_LoadGameOptions(void)
{
	struct GameSave *save = &GAME_SAVE;

	if (RACECONFIG_OPTIONS_LOADED != 0)
	{
		return;
	}

	RACECONFIG_OPTIONS_LOADED = 1;

	if (RaceConfig_ApplyAudioConfig())
	{
		return;
	}

	// Without audio in config.ini the card's values apply and are adopted, so the file never receives the defaults.
	for (s16 i = 0; i < GAME_OPTIONS_VOLUME_COUNT; i++)
	{
		howl_VolumeSet(i, (u8)save->options.volumes[i]);
	}

	howl_ModeSet((u8)save->options.audioMode & 1);
	RaceConfig_StoreAudioConfig();
}
