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
	int *trackCount;
	bool named; /* bigtool's named extraction is available */
};

enum XdeltaOutcome { XDELTA_NOT_APPLICABLE, XDELTA_FOUND, XDELTA_FAILED };

struct XdeltaAttempt
{
	const char *name;
	enum ExpandedLngString (*run)(struct XdeltaRun *run);
	bool needsNamed;
};

static const char *XdeltaOutcome_Name(enum XdeltaOutcome outcome)
{
	static const char *const names[] = {"not applicable", "found", "failed"};
	return names[outcome];
}

static size_t XdeltaRun_TrackCount(const struct XdeltaRun *run) { return (size_t)*run->trackCount; }
static size_t XdeltaRun_CharacterCount(const struct XdeltaRun *run) { return NativeCharacterImport_Count(run->job->characters); }

static enum ExpandedLngString XdeltaAttempts_Run(struct XdeltaRun *run, const char *kind, const struct XdeltaAttempt *attempts,
    size_t count, size_t (*found)(const struct XdeltaRun *run))
{
	for (size_t i = 0; i < count; i++)
	{
		if (attempts[i].needsNamed && !run->named) { continue; }
		size_t before = found(run);
		enum ExpandedLngString error = attempts[i].run(run);
		size_t added = found(run) - before;
		enum XdeltaOutcome outcome = error != LNG_RESULT_OK ? XDELTA_FAILED : added != 0 ? XDELTA_FOUND : XDELTA_NOT_APPLICABLE;
		SDL_Log("Xdelta import, %s attempt %s: %s (%u)", kind, attempts[i].name, XdeltaOutcome_Name(outcome), (unsigned)added);
		if (error != LNG_RESULT_OK) { return error; }
	}
	return LNG_RESULT_OK;
}

static enum ExpandedLngString XdeltaTrack_NamedLevels(struct XdeltaRun *run)
{
	char patched[PATCH_PATH_BYTES];
	if (!ContentImport_Path(patched, run->work, "patched.bin")) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
	struct TrackUnlimited unlimited;
	TrackUnlimited_Open(&unlimited, patched, &run->job->cancel);
	enum ExpandedLngString error = TrackAttempt_NamedLevels(run->job->name, &run->job->cancel, run->work, run->trackCount, run->music, &unlimited);
	TrackUnlimited_Close(&unlimited);
	return error;
}

static enum ExpandedLngString XdeltaTrack_LoaderTables(struct XdeltaRun *run)
{
	return TrackAttempt_LoaderTables(run->job->name, &run->job->cancel, run->work, run->trackCount, run->music);
}

static enum ExpandedLngString XdeltaTrack_AppendedEntries(struct XdeltaRun *run)
{
	return TrackAttempt_AppendedEntries(run->job->name, &run->job->cancel, run->work, run->trackCount, run->music);
}

/* Tracks: the generic scan, then the loader-specific ones. Each prepares validated pairs
 * before publication, so a failure leaves the library untouched. */
static enum ExpandedLngString XdeltaAttempts_Tracks(struct XdeltaRun *run)
{
	static const struct XdeltaAttempt attempts[] = {
		{"named levels", XdeltaTrack_NamedLevels, true},
		{"loader tables", XdeltaTrack_LoaderTables, false},
		{"appended entries", XdeltaTrack_AppendedEntries, false},
	};
	return XdeltaAttempts_Run(run, "track", attempts, SDL_arraysize(attempts), XdeltaRun_TrackCount);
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

static enum ExpandedLngString XdeltaCharacter_Resources(struct XdeltaRun *run)
{
	return NativeCharacterImport_CollectResources(run->job->characters, run->work, &run->job->cancel);
}

static enum ExpandedLngString XdeltaCharacter_Textures(struct XdeltaRun *run)
{
	return NativeCharacterImport_CollectTextures(run->job->characters, run->work, &run->job->cancel);
}

/* Characters: the attempts that find them, each followed by the steps that complete
 * what the earlier ones found (short voices, then portraits, voice lines and textures).
 * Only named extraction can identify standalone racer resources. */
static enum ExpandedLngString XdeltaAttempts_Characters(struct XdeltaRun *run)
{
	static const struct XdeltaAttempt attempts[] = {
		{"retail slots", XdeltaCharacter_RetailSlots, false},
		{"short voices", XdeltaCharacter_ShortVoices, false},
		{"appended entries", XdeltaCharacter_AppendedEntries, false},
		{"portraits and voice lines", XdeltaCharacter_Resources, false},
		{"textures", XdeltaCharacter_Textures, false},
	};
	struct ContentImportJob *job = run->job;
	job->characters = NativeCharacterImport_Create(job->retail);
	if (job->characters == NULL) { return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED; }
	enum ExpandedLngString error = XdeltaAttempts_Run(run, "character", attempts, SDL_arraysize(attempts), XdeltaRun_CharacterCount);
	job->characterCount = NativeCharacterImport_Count(job->characters);
	return error;
}

#endif
