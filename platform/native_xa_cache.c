// Included by native_audio.c. Only the startup worker populates retail banks.
// Later roster jobs work only on private character files.
#include <game/HOWL/VoiceIds.h>
#include <platform/custom-characters/native_character_library.h>

struct XaCachedClip
{
	struct NativeAudioXaTrackInfo info;
	struct NativeAudioXaPreparedStream stream;
};

struct XaVoiceBank
{
	struct XaCachedClip *clips;
	u32 count;
};

struct XaCharacterClip
{
	struct XaCharacterClip *next;
	struct XaCachedClip clip;
	char path[NATIVE_AUDIO_CUSTOM_PATH_BYTES];
};

static struct XaVoiceBank s_voiceBanks[NATIVE_LANGUAGE_DUTCH + 1][NATIVE_XA_CATEGORIES];
static struct XaCharacterClip *s_characterClips;
static SDL_Thread *s_voicePreload;

internal int NativeAudio_UseClip(const struct XaCachedClip *clip, struct NativeAudioXaTrackInfo *info, struct NativeAudioXaSource *source)
{
	if (clip->stream.sectors == NULL) { return 0; }
	*info = clip->info;
	*source = (struct NativeAudioXaSource){.cached = &clip->stream};
	return 1;
}

internal int NativeAudio_FindCachedVoice(int language, int category, int track, struct NativeAudioXaTrackInfo *info, struct NativeAudioXaSource *source)
{
	if ((unsigned)language > NATIVE_LANGUAGE_DUTCH || (unsigned)category >= NATIVE_XA_CATEGORIES) { return 0; }
	const struct XaVoiceBank *bank = &s_voiceBanks[language][category];
	return (u32)track < bank->count && NativeAudio_UseClip(&bank->clips[track], info, source);
}

internal int NativeAudio_FindCachedCharacter(const char *path, struct NativeAudioXaTrackInfo *info, struct NativeAudioXaSource *source)
{
	if (!NativeAudio_FinishCharacterVoices(false)) { return 0; }
	for (const struct XaCharacterClip *item = s_characterClips; item != NULL; item = item->next)
	{
		if (strcmp(item->path, path) == 0) { return NativeAudio_UseClip(&item->clip, info, source); }
	}
	return 0;
}

// The worker owns a snapshot of the selected paths. No library or driver
// pointers survive a refresh, and it never shares a file cursor with the game.
static struct NativeTask *s_characterTask;

internal void NativeAudio_ReadCharacterClips(void *context)
{
	for (struct XaCharacterClip *item = context; item != NULL; item = item->next)
	{
		if (item->clip.stream.sectors != NULL) { continue; }
		struct NativeAudioXaSource source;
		struct NativeAudioXaTrackInfo *info = &item->clip.info;
		if (NativeAudio_OpenCharacterFile(item->path, info, &source))
		{
			NativeAudio_PrepareXAStream(&source, info->channelFilter, info->numSectors, &item->clip.stream);
			NativeAudio_XaSourceClose(&source);
		}
	}
}

bool NativeAudio_FinishCharacterVoices(bool wait)
{
	// Replay frame counts must not depend on host I/O latency.
	if (!wait && !NativeTask_IsDone(s_characterTask) && !NativeAudio_IsDeterministicRenderMode()) { return false; }
	NativeTask_Finish(s_characterTask);
	s_characterTask = NULL;
	return true;
}

void NativeAudio_LoadCharacterVoices(const char *const *paths, size_t count)
{
	NativeAudio_FinishCharacterVoices(true);

	// Reuse only the intersection of consecutive rosters. A library refresh
	// can replace a file in place, so paths alone are not sufficient then.
	static unsigned generation;
	unsigned current = NativeCharacterLibrary_Generation();
	struct XaCharacterClip *old = s_characterClips;
	s_characterClips = NULL;
	bool needsRead = false;
	for (size_t i = 0; i < count; i++)
	{
		const char *path = paths[i];
		if (path == NULL || strlen(path) >= NATIVE_AUDIO_CUSTOM_PATH_BYTES) { continue; }
		struct XaCharacterClip *item = s_characterClips;
		while (item != NULL && strcmp(item->path, path) != 0) { item = item->next; }
		if (item != NULL) { continue; }

		struct XaCharacterClip **match = &old;
		while (*match != NULL && strcmp((*match)->path, path) != 0) { match = &(*match)->next; }
		if (generation == current && *match != NULL)
		{
			item = *match;
			*match = item->next;
		}
		else
		{
			item = calloc(1, sizeof(*item));
			if (item == NULL) { break; }
			memcpy(item->path, path, strlen(path) + 1);
		}
		if (item->clip.stream.sectors == NULL) { needsRead = true; }
		item->next = s_characterClips;
		s_characterClips = item;
	}
	generation = current;
	while (old != NULL)
	{
		struct XaCharacterClip *item = old;
		old = item->next;
		NativeAudio_XaPreparedStreamClose(&item->clip.stream);
		free(item);
	}
	if (needsRead)
	{
		s_characterTask = NativeTask_Start(NativeAudio_ReadCharacterClips, s_characterClips);
	}
}

internal void NativeAudio_ClearVoiceCache(void)
{
	NativeAudio_LoadCharacterVoices(NULL, 0);
	for (int language = 0; language <= NATIVE_LANGUAGE_DUTCH; language++)
	{
		for (int category = 0; category < NATIVE_XA_CATEGORIES; category++)
		{
			struct XaVoiceBank *bank = &s_voiceBanks[language][category];
			for (u32 i = 0; i < bank->count; i++) { NativeAudio_XaPreparedStreamClose(&bank->clips[i].stream); }
			free(bank->clips);
			*bank = (struct XaVoiceBank){0};
		}
	}
}

// Read the shared prefix once, then use the normal channel filter and decoder
// metadata for each clip. A failed preload leaves the on-demand path available.
internal void NativeAudio_PreloadXaFile(int language, int category, int file, int limit, struct XaVoiceBank *bank)
{
	char path[128];
	struct NativeAudioXaSource source;
	enum NativeDiscImageId disc = language == NATIVE_LANGUAGE_ENGLISH ? NATIVE_DISC_IMAGE_BASE : NATIVE_DISC_IMAGE_EUROPE;
	if (!NativeAudio_BuildXAPath(path, sizeof(path), category, file, language) ||
	    !NativeAudio_XaSourceOpenOn(path, disc, &source)) { return; }

	int count = limit < source.totalSectors ? limit : source.totalSectors;
	u8 *bytes = malloc((size_t)count * source.sectorSize);
	if (bytes != NULL && NativeAudio_XaSourceReadSectors(&source, 0, count, bytes))
	{
		source.resident = bytes;
		for (u32 i = 0; i < bank->count; i++)
		{
			struct XaCachedClip *clip = &bank->clips[i];
			if (clip->info.fileNumber == file && clip->info.numSectors > 0)
			{
				NativeAudio_PrepareXAStream(&source, clip->info.channelFilter, clip->info.numSectors, &clip->stream);
			}
		}
	}
	free(bytes);
	NativeAudio_XaSourceClose(&source);
}

internal void NativeAudio_PreloadBank(const struct NativeXATable *table, int language, int category)
{
	u32 first, count;
	if (NativeXA_Category(table, category, &first, &count) != NATIVE_XA_OK || count == 0) { return; }
	struct XaVoiceBank *bank = &s_voiceBanks[language][category];
	bank->clips = calloc(count, sizeof(*bank->clips));
	if (bank->clips == NULL) { return; }
	bank->count = count;
	int limits[UINT8_MAX + 1] = {0};
	for (u32 i = 0; i < count; i++)
	{
		if (category == NATIVE_XA_EXTRA && i != XA_WRONG_WAY_GOOD && i != XA_WRONG_WAY_EVIL) { continue; }
		struct NativeAudioXaTrackInfo *info = &bank->clips[i].info;
		const u8 *entry = NativeXA_EntryAt(table, first + i);
		if (NativeAudio_ParseXATrack(entry, info) && info->numSectors > limits[info->fileNumber])
		{
			limits[info->fileNumber] = info->numSectors;
		}
	}
	for (int file = 0; file <= UINT8_MAX; file++)
	{
		if (limits[file] > 0) { NativeAudio_PreloadXaFile(language, category, file, limits[file], bank); }
	}
}

internal int SDLCALL NativeAudio_PreloadVoices(void *unused)
{
	(void)unused;
	for (int language = NATIVE_LANGUAGE_ENGLISH; language <= NATIVE_LANGUAGE_DUTCH; language++)
	{
		if (language != NATIVE_LANGUAGE_ENGLISH && language < NATIVE_LANGUAGE_FRENCH) { continue; }
		struct NativeAssetsByteBuffer xnf;
		if (!NativeAudio_ReadXNF(language, &xnf)) { continue; }
		struct NativeXATable table;
		if (NativeXA_Parse(xnf.data, xnf.size, &table) == NATIVE_XA_OK)
		{
			NativeAudio_PreloadBank(&table, language, NATIVE_XA_GAME);
			NativeAudio_PreloadBank(&table, language, NATIVE_XA_EXTRA);
		}
		NativeAssets_FreeBytes(&xnf);
	}
	return 0;
}

void NativeAudio_BeginVoicePreload(void)
{
	s_voicePreload = SDL_CreateThread(NativeAudio_PreloadVoices, "XA preload", NULL);
	if (s_voicePreload == NULL) { NativeAudio_PreloadVoices(NULL); }
}

void NativeAudio_FinishVoicePreload(void)
{
	if (s_voicePreload != NULL)
	{
		SDL_WaitThread(s_voicePreload, NULL);
		s_voicePreload = NULL;
	}
}
