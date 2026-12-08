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
	if (a == 0 && b == 0) { check->duplicate = 1; }
	return SDL_ENUM_CONTINUE;
}

/* Supplemental strategy: a recognized custom loader names BIGFILE entries
 * directly. Different LODs of one retail slot can contain different tracks.
 * Unknown loaders return without adding anything, not a guessed LOD mapping. */
static enum ExpandedLngString TrackAttempt_LoaderTables(const char *patchName, SDL_AtomicInt *cancel, const char *work, int *count,
                                               struct PatchMusic *music)
{
	unsigned char vrm[27], lev[27];
	if (music == NULL || !PatchLoader_Files(&music->exe, vrm, lev)) { return LNG_RESULT_OK; }
	char original[PATCH_PATH_BYTES], patched[PATCH_PATH_BYTES], prepared[PATCH_PATH_BYTES];
	char oldDir[PATCH_PATH_BYTES], newDir[PATCH_PATH_BYTES], oldLev[PATCH_PATH_BYTES], oldVrm[PATCH_PATH_BYTES];
	char newLev[PATCH_PATH_BYTES], newVrm[PATCH_PATH_BYTES];
	if (!ContentImport_Path(original, work, "original.big") || !ContentImport_Path(patched, work, "patched.big") ||
	    !ContentImport_Path(prepared, work, "prepared") || !ContentImport_Path(oldDir, work, "lod-original") ||
	    !ContentImport_Path(newDir, work, "lod-patched") || !ContentImport_Path(oldLev, oldDir, "data.lev") ||
	    !ContentImport_Path(oldVrm, oldDir, "data.vrm") || !ContentImport_Path(newLev, newDir, "data.lev") ||
	    !ContentImport_Path(newVrm, newDir, "data.vrm") || !SDL_CreateDirectory(prepared) ||
	    !SDL_CreateDirectory(oldDir) || !SDL_CreateDirectory(newDir))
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
		if (!PatchExtract_BigEntry(original, id, oldVrm) || !PatchExtract_BigEntry(original, lev[i], oldLev) ||
		    !PatchExtract_BigEntry(patched, id, newVrm) || !PatchExtract_BigEntry(patched, lev[i], newLev))
		{
			return LNG_EXPANDED_PATCH_EXTRACT_EXTRA_FAILED;
		}
		int changedLev = PatchExtract_Different(oldLev, newLev), changedVrm = PatchExtract_Different(oldVrm, newVrm);
		if (changedLev < 0 || changedVrm < 0) { return LNG_EXPANDED_PATCH_COMPARE_EXTRA_FAILED; }
		if (!changedLev) { continue; }
		/* The generic 1P scan or another loader entry may already have installed
		 * this exact pair in prepared; only merge duplicates within this patch. */
		struct TrackPairCheck check = {newLev, newVrm, 0, 0};
		if (!SDL_EnumerateDirectory(prepared, TrackLoaderTables_CheckPreparedPair, &check) || check.failed)
		{
			return LNG_EXPANDED_PATCH_COMPARE_EXTRA_FAILED;
		}
		if (check.duplicate) { continue; }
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
		enum ExpandedLngString error = NativeTrackImport_Directory(prepared, newDir, name);
		if (error != LNG_RESULT_OK)
		{
			if (error == LNG_EXPANDED_IMPORT_INVALID_FILES || error == LNG_EXPANDED_IMPORT_INVALID_METADATA_FILES) { continue; }
			return error;
		}
		(*count)++;
		/* The file-index signature does not identify the runtime music level. */
		music->skipped++;
		char title[256];
		if (PatchLoader_Title(&music->exe, &music->loaderTitles, i, title, sizeof(title)))
		{
			enum ExpandedLngString titleError = TrackPair_WriteTitle(prepared, name, title);
			if (titleError != LNG_RESULT_OK) { return titleError; }
		}
	}
	return LNG_RESULT_OK;
}

#endif
