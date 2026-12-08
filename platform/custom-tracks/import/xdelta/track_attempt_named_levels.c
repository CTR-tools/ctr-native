#ifndef CTR_NATIVE_TRACK_ATTEMPT_NAMED_LEVELS_C
#define CTR_NATIVE_TRACK_ATTEMPT_NAMED_LEVELS_C
/* Attempt: tracks that bigtool names, compared with retail. Included by native_content_import.c. */

/* Generic strategy: compare bigtool's named 1P circuit and arena LOD pairs against
 * retail. This also handles single-track patches without knowing their custom loader. */
static enum ExpandedLngString TrackAttempt_NamedLevels(const char *patchName, SDL_AtomicInt *cancel, const char *work, int *count,
    struct PatchMusic *music, const struct TrackUnlimited *unlimited)
{
	char original[PATCH_PATH_BYTES], patched[PATCH_PATH_BYTES], prepared[PATCH_PATH_BYTES];
	if (!ContentImport_Path(original, work, "original/levels") ||
	    !ContentImport_Path(patched, work, "patched/levels") ||
	    !ContentImport_Path(prepared, work, "prepared"))
	{
		return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	}
	*count = 0;
	unsigned char loaderVrm[27], loaderLev[27];
	int loaderTables = music != NULL && PatchLoader_Files(&music->exe, loaderVrm, loaderLev);
	int accepted[PATCH_PAIR_COUNT];
	char singleName[PATCH_NAME_BYTES] = {0};
	for (int i = 0; i < PATCH_PAIR_COUNT; i++)
	{
		if (SDL_GetAtomicInt(cancel)) { return LNG_EXPANDED_PATCH_CANCELLED; }
		char a[PATCH_PATH_BYTES], b[PATCH_PATH_BYTES];
		if (!TrackSlots_PairFile(a, original, i, "data.lev") || !TrackSlots_PairFile(b, patched, i, "data.lev"))
		{
			return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
		}
		int changedLev = PatchExtract_Different(a, b);
		if (!TrackSlots_PairFile(a, original, i, "data.vrm") || !TrackSlots_PairFile(b, patched, i, "data.vrm"))
		{
			return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
		}
		int changedVrm = PatchExtract_Different(a, b);
		if (changedLev < 0 || changedVrm < 0)
		{
			/* A recognized custom loader may not have a bigtool-compatible layout;
			 * its explicitly referenced pairs are checked separately below. */
			if (loaderTables) { continue; }
			return LNG_EXPANDED_PATCH_MISSING_CIRCUITS;
		}
		/* A changed VRM alone retextures the retail circuit; only new geometry is a track. */
		if (!changedLev) { continue; }
		int duplicate = TrackSlots_DuplicatePair(patched, i, accepted, *count);
		if (duplicate < 0) { return LNG_EXPANDED_PATCH_COMPARE_CIRCUITS_FAILED; }
		if (duplicate) { continue; }
		char relative[96], slot[64], source[PATCH_PATH_BYTES], name[PATCH_NAME_BYTES];
		TrackSlots_PairNames(i, relative, sizeof(relative), slot, sizeof(slot));
		if (!ContentImport_Path(source, patched, relative)) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
		SDL_snprintf(name, sizeof(name), "%s-%s", patchName, slot);
		enum ExpandedLngString error = NativeTrackImport_Directory(prepared, source, name);
		if (error != LNG_RESULT_OK)
		{
			bool tolerated = loaderTables || TrackSlots_ArenaPair(i);
			if (tolerated && (error == LNG_EXPANDED_IMPORT_INVALID_FILES || error == LNG_EXPANDED_IMPORT_INVALID_METADATA_FILES)) { continue; }
			return error;
		}
		SDL_strlcpy(singleName, name, sizeof(singleName));
		if (music != NULL)
		{
			error = TrackPair_PrepareMusic(prepared, name, i, music, unlimited);
			if (error != LNG_RESULT_OK) { return error; }
		}
		accepted[(*count)++] = i;
	}
	/* A global menu credit cannot be attributed to one of several circuits. */
	return *count == 1 && music != NULL ? TrackPair_WriteAuthor(prepared, singleName, music) : LNG_RESULT_OK;
}

struct TrackPairCheck
{
	const char *lev, *vrm;
	int duplicate, failed;
};

#endif
