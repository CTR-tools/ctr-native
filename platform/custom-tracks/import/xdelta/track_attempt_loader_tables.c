#ifndef CTR_NATIVE_TRACK_ATTEMPT_LOADER_TABLES_C
#define CTR_NATIVE_TRACK_ATTEMPT_LOADER_TABLES_C
/* Attempt: tracks a custom loader names in BIGFILE index tables. Included by native_content_import.c. */

static SDL_EnumerationResult SDLCALL TrackLoaderTables_CheckPreparedPair(void *userdata, const char *directory, const char *name)
{
	struct TrackPairCheck *check = userdata;
	char dir[PATCH_PATH_BYTES], lev[PATCH_PATH_BYTES], vrm[PATCH_PATH_BYTES];
	if (!ContentImport_Path(dir, directory, name) || !ContentImport_Path(lev, dir, "track.lev") ||
	    !ContentImport_Path(vrm, dir, "track.vrm")) { check->failed = 1; return SDL_ENUM_FAILURE; }
	int a = PatchExtract_Different(check->lev, lev), b = PatchExtract_Different(check->vrm, vrm);
	if (a < 0 || b < 0) { check->failed = 1; return SDL_ENUM_FAILURE; }
	if (a == 0 && b == 0)
	{
		check->duplicate = 1;
		SDL_strlcpy(check->match, name, sizeof(check->match));
	}
	return SDL_ENUM_CONTINUE;
}

/* Scratch files a pair of BIGFILE entries is extracted to, from both images. */
struct TrackLoaderPair
{
	char original[PATCH_PATH_BYTES], patched[PATCH_PATH_BYTES], newDir[PATCH_PATH_BYTES];
	char oldLev[PATCH_PATH_BYTES], newLev[PATCH_PATH_BYTES], newVrm[PATCH_PATH_BYTES];
};

static bool TrackLoaderPair_Open(struct TrackLoaderPair *pair, const char *work)
{
	char oldDir[PATCH_PATH_BYTES];
	return ContentImport_Path(pair->original, work, "original.big") && ContentImport_Path(pair->patched, work, "patched.big") &&
	       ContentImport_Path(oldDir, work, "lod-original") && ContentImport_Path(pair->newDir, work, "lod-patched") &&
	       ContentImport_Path(pair->oldLev, oldDir, "data.lev") && ContentImport_Path(pair->newLev, pair->newDir, "data.lev") &&
	       ContentImport_Path(pair->newVrm, pair->newDir, "data.vrm") && SDL_CreateDirectory(oldDir) && SDL_CreateDirectory(pair->newDir);
}

/* Extracts the patched pair. Whether its level differs from retail: 0 or 1, or -1 on failure. */
static int TrackLoaderPair_Extract(const struct TrackLoaderPair *pair, unsigned int vrm, unsigned int lev)
{
	if (!PatchExtract_BigEntry(pair->original, lev, pair->oldLev) || !PatchExtract_BigEntry(pair->patched, vrm, pair->newVrm) ||
	    !PatchExtract_BigEntry(pair->patched, lev, pair->newLev)) { return -1; }
	return PatchExtract_Different(pair->oldLev, pair->newLev);
}

/* Supplemental strategy: a recognized custom loader names BIGFILE entries
 * directly. Different LODs of one retail slot can contain different tracks.
 * Unknown loaders return without adding anything, not a guessed LOD mapping. */
static enum ExpandedLngString TrackAttempt_LoaderTables(const char *patchName, SDL_AtomicInt *cancel, const char *work, int *count,
                                               const struct PatchMusic *music, struct TrackOrigins *origins)
{
	unsigned char vrm[27], lev[27];
	if (music == NULL || !PatchLoader_Files(&music->exe, vrm, lev)) { return LNG_RESULT_OK; }
	char prepared[PATCH_PATH_BYTES];
	struct TrackLoaderPair pair;
	if (!ContentImport_Path(prepared, work, "prepared") || !SDL_CreateDirectory(prepared) || !TrackLoaderPair_Open(&pair, work))
	{
		return LNG_EXPANDED_PATCH_PREPARE_EXTRA_FAILED;
	}
	for (int i = 0; i < 27; i++)
	{
		if (SDL_GetAtomicInt(cancel)) { return LNG_EXPANDED_PATCH_CANCELLED; }
		unsigned int id = vrm[i];
		/* Custom loaders also store tracks in the seven arena groups. Other
		 * BIGFILE groups are not necessarily LEV/VRM track pairs. */
		if (id >= PATCH_TRACK_GROUPS * PATCH_FILES_PER_GROUP) { continue; }
		int repeated = 0;
		for (int j = 0; j < i; j++) { if (vrm[j] == id && lev[j] == lev[i]) { repeated = 1; } }
		if (repeated) { continue; }
		int changedLev = TrackLoaderPair_Extract(&pair, id, lev[i]);
		if (changedLev < 0) { return LNG_EXPANDED_PATCH_EXTRACT_EXTRA_FAILED; }
		if (!changedLev) { continue; }
		/* The generic 1P scan or another loader entry may already have installed
		 * this exact pair in prepared; only merge duplicates within this patch. */
		struct TrackPairCheck check = {.lev = pair.newLev, .vrm = pair.newVrm};
		if (!SDL_EnumerateDirectory(prepared, TrackLoaderTables_CheckPreparedPair, &check) || check.failed)
		{
			return LNG_EXPANDED_PATCH_COMPARE_EXTRA_FAILED;
		}
		if (check.duplicate)
		{
			TrackOrigins_Add(origins, check.match, (int)id);
			continue;
		}
		char name[PATCH_NAME_BYTES];
		unsigned int group = id / PATCH_FILES_PER_GROUP;
		if (group < PATCH_TRACK_COUNT)
		{
			SDL_snprintf(name, sizeof(name), "%s-%s-lod%u", patchName, s_patchTrackSlots[group], id & 7);
		}
		else
		{
			SDL_snprintf(name, sizeof(name), "%s-slot%u-lod%u", patchName, group, id & 7);
		}
		enum ExpandedLngString error = NativeTrackImport_Directory(prepared, pair.newDir, name);
		if (error != LNG_RESULT_OK)
		{
			if (error == LNG_EXPANDED_IMPORT_INVALID_FILES || error == LNG_EXPANDED_IMPORT_INVALID_METADATA_FILES) { continue; }
			return error;
		}
		(*count)++;
		TrackOrigins_Add(origins, name, (int)id);
	}
	return LNG_RESULT_OK;
}

#endif
