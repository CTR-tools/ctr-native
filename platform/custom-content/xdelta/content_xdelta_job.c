#ifndef CTR_NATIVE_CONTENT_XDELTA_JOB_C
#define CTR_NATIVE_CONTENT_XDELTA_JOB_C
/* The job that imports an Xdelta patch: extraction, the ordered attempts and installation.
 * Included by native_content_import.c after struct ContentImportJob. */

static enum ExpandedLngString XdeltaJob_Install(struct ContentImportJob *job, const char *prepared, const char *library)
{
	int selectedTracks = 0;
	size_t selectedCharacters = NativeCharacterImport_IncludedCount(job->characters);
	if (job->resultCount != 0)
	{
		struct NativeTrackRegistry *tracks = NativeTrackLibrary_Scan(prepared, NULL);
		if (tracks == NULL) { return LNG_EXPANDED_PATCH_READ_PREPARED_FAILED; }
		for (size_t i = 0; i < NativeTrackRegistry_Count(tracks); i++)
		{
			const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(tracks, NATIVE_TRACK_CUSTOM_ID_BASE + (int)i);
			if (track != NULL && TrackReview_Included(&job->tracks, track->identity)) { selectedTracks++; }
		}
		NativeTrackRegistry_Destroy(tracks);
	}
	if (selectedTracks == 0 && selectedCharacters == 0) { return LNG_EXPANDED_PATCH_NONE_SELECTED; }
	enum ExpandedLngString error = selectedCharacters != 0 ? NativeCharacterImport_Preflight(job->characters, job->assets) : LNG_RESULT_OK;
	if (error == LNG_RESULT_OK && selectedCharacters != 0) { error = NativeCharacterImport_Publish(job->characters, &job->cancel); }
	if (error == LNG_RESULT_OK && selectedTracks != 0) { error = TrackInstall_Prepared(&job->tracks, &job->cancel, prepared, library); }
	if (error == LNG_RESULT_OK && selectedTracks == 0 && SDL_GetAtomicInt(&job->cancel)) { error = LNG_EXPANDED_PATCH_CANCELLED; }
	if (error != LNG_RESULT_OK && !NativeCharacterImport_Rollback(job->characters)) { error = LNG_EXPANDED_PATCH_ROLLBACK_FAILED; }
	if (error == LNG_RESULT_OK) { job->installedTracks = selectedTracks != 0; }
	return error;
}

/* A failed track search keeps no partial tracks; characters are still searched. */
static enum ExpandedLngString XdeltaJob_DropTracks(struct ContentImportJob *job, const char *prepared, int *count,
    struct PatchMusic *music, enum ExpandedLngString error)
{
	job->trackError = error;
	*count = 0;
	music->generated = music->skipped = 0;
	if (!NativeExternalFile_RemoveTree(prepared) || !SDL_CreateDirectory(prepared)) { return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED; }
	return LNG_RESULT_OK;
}

/* A patch whose BIGFILE has more entries than retail loads content through code of its own. */
static bool XdeltaJob_AddsEntries(const char *work)
{
	char original[PATCH_PATH_BYTES], patched[PATCH_PATH_BYTES];
	return ContentImport_Path(original, work, "original.big") && ContentImport_Path(patched, work, "patched.big") &&
	       PatchExtract_BigCount(patched) > PatchExtract_BigCount(original);
}

static enum ExpandedLngString XdeltaJob_CheckCandidates(struct ContentImportJob *job, const char *work, int tracks)
{
	if (tracks != 0 || job->characterCount != 0) { return LNG_RESULT_OK; }
	job->emptyReviewError = job->trackError != LNG_RESULT_OK ? job->trackError :
	                        XdeltaJob_AddsEntries(work) ? LNG_EXPANDED_CONTENT_UNSUPPORTED_CUSTOM_CODE : LNG_EXPANDED_CONTENT_NO_CANDIDATES;
	return job->review && job->adventureFound ? LNG_RESULT_OK : job->emptyReviewError;
}

static enum ExpandedLngString XdeltaJob_Run(struct ContentImportJob *job, const char *work, int *count)
{
	/* Work only on temporary images: decode, extract both BIGFILEs, discover
	 * and validate candidates in prepared, then publish the whole batch. */
	char copy[PATCH_PATH_BYTES], patched[PATCH_PATH_BYTES], prepared[PATCH_PATH_BYTES], library[PATCH_PATH_BYTES];
	if (!ContentImport_Path(copy, work, "source.bin") || !ContentImport_Path(patched, work, "patched.bin") ||
	    !ContentImport_Path(prepared, work, "prepared") || !ContentImport_Path(library, job->assets, "tracks"))
	{
		return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	}
	enum ExpandedLngString error = PatchExtract_Images(job->assets, job->patch, work, &job->cancel, &job->progress);
	if (error != LNG_RESULT_OK) { return error; }
	struct PatchMusic music;
	PatchMusic_Open(&music, copy, patched, &job->cancel);
	unsigned char vrm[27], lev[27];
	int loaderTables = PatchLoader_Files(&music.exe, vrm, lev);
	bool extracted = PatchRetail_Extract(work, "original", job->retail, &job->cancel) &&
	                 PatchRetail_Extract(work, "patched", job->retail, &job->cancel);
	/* A recognized custom loader can still use direct indices without the retail layout. */
	if (!extracted && (!loaderTables || SDL_GetAtomicInt(&job->cancel)))
	{
		PatchMusic_Close(&music);
		return ContentImport_Error(&job->cancel, LNG_EXPANDED_PATCH_EXTRACT_BIGFILE_FAILED);
	}
	ContentImportProgress_Stage(&job->progress, NATIVE_CONTENT_IMPORT_TRACKS);
	*count = 0;
	if (!SDL_CreateDirectory(prepared)) { PatchMusic_Close(&music); return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED; }
	struct TrackOrigins origins = {0};
	struct XdeltaRun run = {.job = job, .work = work, .music = &music, .origins = &origins, .trackCount = count, .named = extracted};
	error = XdeltaAttempts_Tracks(&run);
	if (error != LNG_RESULT_OK && error != LNG_EXPANDED_PATCH_CANCELLED && extracted)
	{
		error = XdeltaJob_DropTracks(job, prepared, count, &music, error);
	}
	/* Phase two is independent of track discovery, including an empty track set.
	   Only named extraction can currently identify standalone racer resources. */
	if (error == LNG_RESULT_OK && extracted)
	{
		ContentImportProgress_Stage(&job->progress, NATIVE_CONTENT_IMPORT_CHARACTERS);
		error = XdeltaAttempts_Characters(&run);
	}
	if (error == LNG_RESULT_OK) { error = XdeltaAttempts_Adventure(&run); }
	if (error == LNG_RESULT_OK) { error = XdeltaJob_CheckCandidates(job, work, *count); }
	job->musicGenerated = music.generated;
	job->musicSkipped = music.skipped;
	PatchMusic_Close(&music);
	if (error != LNG_RESULT_OK) { return error; }
	if (job->review) { return LNG_RESULT_OK; }
	ContentImportProgress_Stage(&job->progress, NATIVE_CONTENT_IMPORT_INSTALL);
	job->resultCount = *count;
	return XdeltaJob_Install(job, prepared, library);
}

static int SDLCALL XdeltaJob_Worker(void *userdata)
{
	struct ContentImportJob *job = userdata;
	char work[PATCH_PATH_BYTES];
	int length = SDL_snprintf(work, sizeof(work), "%s/.import-xdelta-%llu", job->assets,
	                          (unsigned long long)SDL_GetTicksNS());
	SDL_PathInfo info;
	enum ExpandedLngString error = LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED;
	int count = 0;
	if (length >= 0 && length < (int)sizeof(work) && !SDL_GetPathInfo(work, &info) && SDL_CreateDirectory(work))
	{
		error = XdeltaJob_Run(job, work, &count);
		job->resultCount = count;
		if (error == LNG_RESULT_OK && job->review && !SDL_GetAtomicInt(&job->cancel))
		{
			SDL_strlcpy(job->work, work, sizeof(job->work));
			ContentImport_PrepareReview(job);
			job->reviewReady = 1;
		}
		else
		{
			if (error == LNG_RESULT_OK && job->review) { error = LNG_EXPANDED_PATCH_CANCELLED; }
			ContentImportProgress_Stage(&job->progress, NATIVE_CONTENT_IMPORT_CLEANUP);
			int removed = NativeExternalFile_RemoveTree(work);
			if (!removed) { error = LNG_EXPANDED_PATCH_TEMP_CLEANUP_FAILED; }
			NativeCharacterImport_Destroy(job->characters);
			job->characters = NULL;
		}
	}
	job->succeeded = error == LNG_RESULT_OK;
	if (error != LNG_RESULT_OK) { job->result = error; }
	else if (job->reviewReady)
	{
		job->result = job->characterCount != 0 || count == 0 ? LNG_EXPANDED_CONTENT_READY : LNG_EXPANDED_PATCH_READY_COUNT;
	}
	else if (job->characterCount != 0) { job->result = LNG_EXPANDED_CONTENT_IMPORTED; }
	else if (job->musicSkipped != 0)
	{
		job->result = LNG_RESULT_SKIPPED;
	}
	else { job->result = LNG_EXPANDED_PATCH_IMPORTED_MUSIC_COUNT; }
	ContentImportProgress_Add(&job->progress, job->succeeded ? LNG_EXPANDED_CONTENT_LOG_DONE : LNG_EXPANDED_CONTENT_LOG_FAILED, 0);
	SDL_SetAtomicInt(&job->done, 1);
	return 0;
}

static int XdeltaJob_Start(const char *assets, const char *patch, int review, NativeCharacterRetailLookup retail,
                           NativeTrackMinimapSlowTerrain isSlow)
{
	struct ContentImportJob *job = &s_contentImportJob;
	if (job->thread != NULL || job->reviewReady || assets == NULL || patch == NULL || strlen(assets) >= sizeof(job->assets) ||
	    strlen(patch) >= sizeof(job->patch))
	{
		return 0;
	}
	memset(job, 0, sizeof(*job));
	job->review = review;
	job->retail = retail;
	job->isSlow = isSlow;
	SDL_strlcpy(job->assets, assets, sizeof(job->assets));
	SDL_strlcpy(job->patch, patch, sizeof(job->patch));
	const char *name = patch;
	for (const char *p = patch; *p; p++)
	{
		if (*p == '/' || *p == '\\') { name = p + 1; }
	}
	size_t length = strlen(name);
	if (length <= 7 || SDL_strcasecmp(name + length - 7, ".xdelta") != 0 || length - 7 > sizeof(job->name) - 24)
	{
		return 0;
	}
	memcpy(job->name, name, length - 7);
	/* Keep display-independent directory/identity names valid for local import. */
	for (char *p = job->name; *p; p++)
	{
		if ((unsigned char)*p < 32 || strchr(":<>\"|?*", *p) != NULL || (p == job->name && *p == '.')) { *p = '_'; }
	}
	job->thread = SDL_CreateThread(XdeltaJob_Worker, "content-xdelta", job);
	return job->thread != NULL;
}

int NativeContentImport_Start(const char *assets, const char *patch, NativeCharacterRetailLookup retail)
{
	return XdeltaJob_Start(assets, patch, 0, retail, NULL);
}

int NativeContentImport_StartReview(const char *assets, const char *patch, NativeCharacterRetailLookup retail,
                                    NativeTrackMinimapSlowTerrain isSlow)
{
	return XdeltaJob_Start(assets, patch, 1, retail, isSlow);
}

#endif
