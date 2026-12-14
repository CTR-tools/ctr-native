#ifndef CTR_NATIVE_XDELTA_ATTEMPTS_C
#define CTR_NATIVE_XDELTA_ATTEMPTS_C
/* The ordered attempts an Xdelta patch is searched with, for tracks and for characters.
 * An attempt that recognizes nothing is not applicable and is skipped silently; one that
 * adds candidates has found them; an error stops the run. Included by native_content_import.c
 * after struct ContentImportJob. */

struct XdeltaRun
{
	struct ContentImportJob *job;
	const char *work;
	struct PatchMusic *music;
	struct TrackOrigins *origins;
	int *trackCount;
	bool named; /* bigtool's named extraction is available */
	size_t characterNames, characterIcons;
};

enum XdeltaOutcome { XDELTA_NOT_APPLICABLE, XDELTA_FOUND, XDELTA_FAILED };

/* count measures what the attempt produces: candidates for the ones that find them, the
   candidates holding a resource for the steps that complete them. */
struct XdeltaAttempt
{
	const char *name;
	enum ExpandedLngString label;
	enum ExpandedLngString (*run)(struct XdeltaRun *run);
	bool needsNamed;
	size_t (*count)(const struct XdeltaRun *run);
};

static const char *XdeltaOutcome_Name(enum XdeltaOutcome outcome)
{
	static const char *const names[] = {"not applicable", "found", "failed"};
	return names[outcome];
}

static size_t XdeltaRun_TrackCount(const struct XdeltaRun *run) { return (size_t)*run->trackCount; }
static size_t XdeltaRun_TitleCount(const struct XdeltaRun *run) { return (size_t)run->origins->titled; }
static size_t XdeltaRun_MusicCount(const struct XdeltaRun *run) { return (size_t)run->origins->scored; }
static size_t XdeltaRun_AdventureCount(const struct XdeltaRun *run) { return run->job->adventureFound ? NATIVE_IMPORT_ADVENTURE_STOPS : 0; }
static size_t XdeltaRun_CharacterNameCount(const struct XdeltaRun *run) { return run->characterNames; }
static size_t XdeltaRun_CharacterIconCount(const struct XdeltaRun *run) { return run->characterIcons; }
static size_t XdeltaRun_CharacterCount(const struct XdeltaRun *run) { return NativeCharacterImport_Count(run->job->characters); }

static bool XdeltaCharacter_HasShortVoice(const struct NativeCharacterMetadata *metadata)
{
	for (size_t i = 0; i < NATIVE_CHARACTER_SHORT_VOICES; i++)
	{
		if (metadata->shortVoices[i][0] != '\0') { return true; }
	}
	return false;
}

static bool XdeltaCharacter_HasPortraitOrVoiceLine(const struct NativeCharacterMetadata *metadata)
{
	for (size_t i = 0; i < NATIVE_CHARACTER_XA_VOICES; i++)
	{
		if (metadata->xaVoices[i][0] != '\0') { return true; }
	}
	return metadata->iconPixels[0] != '\0';
}

static bool XdeltaCharacter_HasTextures(const struct NativeCharacterMetadata *metadata)
{
	char path[PATCH_PATH_BYTES];
	SDL_PathInfo info;
	return ContentImport_Path(path, metadata->directory, NATIVE_CHARACTER_TEXTURES_FILE) && SDL_GetPathInfo(path, &info);
}

static size_t XdeltaRun_CharactersWith(const struct XdeltaRun *run, bool (*has)(const struct NativeCharacterMetadata *metadata))
{
	size_t total = 0;
	for (size_t i = 0, count = NativeCharacterImport_Count(run->job->characters); i < count; i++)
	{
		total += has(&NativeCharacterImport_Get(run->job->characters, i)->metadata) ? 1 : 0;
	}
	return total;
}

static size_t XdeltaRun_ShortVoiceCount(const struct XdeltaRun *run) { return XdeltaRun_CharactersWith(run, XdeltaCharacter_HasShortVoice); }
static size_t XdeltaRun_ResourceCount(const struct XdeltaRun *run) { return XdeltaRun_CharactersWith(run, XdeltaCharacter_HasPortraitOrVoiceLine); }
static size_t XdeltaRun_TextureCount(const struct XdeltaRun *run) { return XdeltaRun_CharactersWith(run, XdeltaCharacter_HasTextures); }

static enum ExpandedLngString XdeltaAttempts_Run(struct XdeltaRun *run, const char *kind, const struct XdeltaAttempt *attempts,
    size_t count)
{
	for (size_t i = 0; i < count; i++)
	{
		if (attempts[i].needsNamed && !run->named) { continue; }
		size_t before = attempts[i].count(run);
		enum ExpandedLngString error = attempts[i].run(run);
		size_t added = attempts[i].count(run) - before;
		enum XdeltaOutcome outcome = error != LNG_RESULT_OK ? XDELTA_FAILED : added != 0 ? XDELTA_FOUND : XDELTA_NOT_APPLICABLE;
		SDL_Log("Xdelta import, %s attempt %s: %s (%u)", kind, attempts[i].name, XdeltaOutcome_Name(outcome), (unsigned)added);
		ContentImportProgress_Add(&run->job->progress, attempts[i].label, (int)added);
		if (error != LNG_RESULT_OK) { return error; }
	}
	return LNG_RESULT_OK;
}

static enum ExpandedLngString XdeltaTrack_NamedLevels(struct XdeltaRun *run)
{
	return TrackAttempt_NamedLevels(run->job->name, &run->job->cancel, run->work, run->trackCount, run->music, run->origins);
}

static enum ExpandedLngString XdeltaTrack_LoaderTables(struct XdeltaRun *run)
{
	return TrackAttempt_LoaderTables(run->job->name, &run->job->cancel, run->work, run->trackCount, run->music, run->origins);
}

static enum ExpandedLngString XdeltaTrack_AppendedEntries(struct XdeltaRun *run)
{
	return TrackAttempt_AppendedEntries(run->job->name, &run->job->cancel, run->work, run->trackCount, run->origins);
}

static enum ExpandedLngString XdeltaTrack_Titles(struct XdeltaRun *run)
{
	char patched[PATCH_PATH_BYTES], prepared[PATCH_PATH_BYTES];
	if (!ContentImport_Path(patched, run->work, "patched.bin") || !ContentImport_Path(prepared, run->work, "prepared"))
	{
		return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	}
	struct TrackUnlimited unlimited;
	TrackUnlimited_Open(&unlimited, patched, &run->job->cancel);
	enum ExpandedLngString error = TrackComplete_Titles(run->origins, prepared, run->music, &unlimited, &run->job->cancel);
	TrackUnlimited_Close(&unlimited);
	return error;
}

static enum ExpandedLngString XdeltaTrack_Music(struct XdeltaRun *run)
{
	char prepared[PATCH_PATH_BYTES];
	if (!ContentImport_Path(prepared, run->work, "prepared")) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
	return TrackComplete_Music(run->origins, prepared, run->music, &run->job->cancel);
}

static enum ExpandedLngString XdeltaAdventure_Campaign(struct XdeltaRun *run)
{
	struct ContentImportJob *job = run->job;
	job->adventureFound = XdeltaAdventure_Find(run->music, run->work, &job->cancel, &job->adventure);
	if (job->adventureFound)
	{
		XdeltaAdventure_FindBosses(run->music, job->characters, &job->adventure);
		SDL_utf8strlcpy(job->adventure.name, job->name, sizeof(job->adventure.name));
		for (char *p = job->adventure.name; *p; p++)
		{
			if (*p == '_') { *p = ' '; }
		}
	}
	return SDL_GetAtomicInt(&job->cancel) ? LNG_EXPANDED_PATCH_CANCELLED : LNG_RESULT_OK;
}

/* Tracks: the generic scan, then the loader-specific ones, each preparing validated pairs
 * before publication, so a failure leaves the library untouched. Then the steps that give
 * every prepared track its title and music, whichever attempt found it. */
static enum ExpandedLngString XdeltaAttempts_Tracks(struct XdeltaRun *run)
{
	static const struct XdeltaAttempt attempts[] = {
		{"named levels", LNG_EXPANDED_CONTENT_LOG_NAMED_LEVELS, XdeltaTrack_NamedLevels, true, XdeltaRun_TrackCount},
		{"loader tables", LNG_EXPANDED_CONTENT_LOG_LOADER_TABLES, XdeltaTrack_LoaderTables, false, XdeltaRun_TrackCount},
		{"appended entries", LNG_EXPANDED_CONTENT_LOG_APPENDED_TRACKS, XdeltaTrack_AppendedEntries, false, XdeltaRun_TrackCount},
		{"titles", LNG_EXPANDED_CONTENT_LOG_TRACK_TITLES, XdeltaTrack_Titles, false, XdeltaRun_TitleCount},
		{"music", LNG_EXPANDED_CONTENT_LOG_TRACK_MUSIC, XdeltaTrack_Music, false, XdeltaRun_MusicCount},
	};
	return XdeltaAttempts_Run(run, "track", attempts, SDL_arraysize(attempts));
}

static enum ExpandedLngString XdeltaCharacter_RetailSlots(struct XdeltaRun *run)
{
	return NativeCharacterImport_DiscoverRetailSlots(run->job->characters, run->work, run->job->name, &run->job->cancel);
}

static enum ExpandedLngString XdeltaCharacter_ShortVoices(struct XdeltaRun *run)
{
	return CharacterShortVoices_Collect(run->job->characters, run->music, &run->job->cancel);
}

static enum ExpandedLngString XdeltaCharacter_AppendedEntries(struct XdeltaRun *run)
{
	enum ExpandedLngString error = CharacterAppended_ExtractEntries(run->work, &run->job->cancel);
	return error != LNG_RESULT_OK ? error :
	       NativeCharacterImport_DiscoverAppendedEntries(run->job->characters, run->work, &run->job->cancel);
}

static enum ExpandedLngString XdeltaCharacter_Names(struct XdeltaRun *run)
{
	struct AdvcSkins *skins = calloc(1, sizeof(*skins));
	if (skins == NULL) { return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED; }
	enum ExpandedLngString error = LNG_RESULT_OK;
	if (PatchAdvc_Skins(&run->music->loaderTitles, skins))
	{
		error = NativeCharacterImport_NameAppended(run->job->characters, skins->names[0], sizeof(skins->names[0]), skins->count, &run->characterNames);
	}
	free(skins);
	return error;
}

static enum ExpandedLngString XdeltaCharacter_Icons(struct XdeltaRun *run)
{
	struct AdvcSkins *skins = calloc(1, sizeof(*skins));
	struct NativeCharacterImportIcon *icons = calloc(ADVC_SKIN_ENTRIES, sizeof(*icons));
	enum ExpandedLngString error = LNG_RESULT_OK;
	if (skins == NULL || icons == NULL) { error = LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED; }
	else if (PatchAdvc_Skins(&run->music->loaderTitles, skins))
	{
		for (size_t i = 0; i < skins->count; i++) { PatchAdvc_Portrait(&run->music->loaderTitles, skins->racer[i], skins->skin[i], &icons[i]); }
		error = NativeCharacterImport_IconAppended(run->job->characters, icons, skins->count, &run->characterIcons);
	}
	free(skins);
	free(icons);
	return error;
}

static enum ExpandedLngString XdeltaCharacter_Resources(struct XdeltaRun *run)
{
	return NativeCharacterImport_CollectResources(run->job->characters, run->work, &run->job->cancel);
}

static enum ExpandedLngString XdeltaCharacter_Textures(struct XdeltaRun *run)
{
	return NativeCharacterImport_CollectTextures(run->job->characters, run->work, &run->job->cancel);
}

/* Characters: the attempts that find them, each followed by the steps that complete
 * what the earlier ones found (short voices, then names, portraits, voice lines and textures).
 * Only named extraction can identify standalone racer resources. */
static enum ExpandedLngString XdeltaAttempts_Characters(struct XdeltaRun *run)
{
	static const struct XdeltaAttempt attempts[] = {
		{"retail slots", LNG_EXPANDED_CONTENT_LOG_RETAIL_SLOTS, XdeltaCharacter_RetailSlots, false, XdeltaRun_CharacterCount},
		{"short voices", LNG_EXPANDED_CONTENT_LOG_SHORT_VOICES, XdeltaCharacter_ShortVoices, false, XdeltaRun_ShortVoiceCount},
		{"appended entries", LNG_EXPANDED_CONTENT_LOG_APPENDED_CHARACTERS, XdeltaCharacter_AppendedEntries, false, XdeltaRun_CharacterCount},
		{"names", LNG_EXPANDED_CONTENT_LOG_CHARACTER_NAMES, XdeltaCharacter_Names, false, XdeltaRun_CharacterNameCount},
		{"portraits", LNG_EXPANDED_CONTENT_LOG_CHARACTER_PORTRAITS, XdeltaCharacter_Icons, false, XdeltaRun_CharacterIconCount},
		{"portraits and voice lines", LNG_EXPANDED_CONTENT_LOG_PORTRAITS_VOICES, XdeltaCharacter_Resources, false, XdeltaRun_ResourceCount},
		{"textures", LNG_EXPANDED_CONTENT_LOG_TEXTURES, XdeltaCharacter_Textures, false, XdeltaRun_TextureCount},
	};
	struct ContentImportJob *job = run->job;
	job->characters = NativeCharacterImport_Create(job->retail);
	if (job->characters == NULL) { return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED; }
	enum ExpandedLngString error = XdeltaAttempts_Run(run, "character", attempts, SDL_arraysize(attempts));
	job->characterCount = NativeCharacterImport_Count(job->characters);
	return error;
}

/* The adventure that plays the tracks and characters found before it. */
static enum ExpandedLngString XdeltaAttempts_Adventure(struct XdeltaRun *run)
{
	static const struct XdeltaAttempt attempt = {"campaign", LNG_EXPANDED_CONTENT_LOG_ADVENTURE, XdeltaAdventure_Campaign, false, XdeltaRun_AdventureCount};
	return XdeltaAttempts_Run(run, "adventure", &attempt, 1);
}

#endif
