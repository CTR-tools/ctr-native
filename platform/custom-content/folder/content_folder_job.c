#ifndef CTR_NATIVE_CONTENT_FOLDER_JOB_C
#define CTR_NATIVE_CONTENT_FOLDER_JOB_C
/* Review jobs for a track or character folder chosen by the user, without a patch. Included by native_content_import.c. */

/* Opens a folder review job with its temporary directory; name is the folder's last component. */
static enum ExpandedLngString ContentImport_BeginFolder(struct ContentImportJob *job, const char *assets, const char *source,
    char trimmed[PATCH_PATH_BYTES], const char **name)
{
	if (job->thread != NULL || job->reviewReady) { return LNG_EXPANDED_PATCH_ALREADY_ACTIVE; }
	if (assets == NULL || source == NULL || strlen(assets) >= sizeof(job->assets) || strlen(source) >= PATCH_PATH_BYTES)
	{
		return LNG_EXPANDED_PATCH_INVALID_PATH;
	}
	SDL_strlcpy(trimmed, source, PATCH_PATH_BYTES);
	*name = NativeTrackLibrary_FolderName(trimmed);
	if (**name == '\0') { return LNG_EXPANDED_IMPORT_INVALID_SOURCE; }
	memset(job, 0, sizeof(*job));
	SDL_strlcpy(job->assets, assets, sizeof(job->assets));
	int n = SDL_snprintf(job->work, sizeof(job->work), "%s/.import-folder-%llu", assets,
	                     (unsigned long long)SDL_GetTicksNS());
	SDL_PathInfo info;
	if (n < 0 || (size_t)n >= sizeof(job->work) || SDL_GetPathInfo(job->work, &info) || !SDL_CreateDirectory(job->work))
	{
		job->work[0] = '\0';
		return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED;
	}
	return LNG_RESULT_OK;
}

/* Publishes the prepared folder for review, or removes it with its error. */
static enum ExpandedLngString ContentImport_FinishFolder(struct ContentImportJob *job, enum ExpandedLngString error)
{
	if (error != LNG_RESULT_OK)
	{
		NativeCharacterImport_Destroy(job->characters);
		job->characters = NULL;
		if (!NativeExternalFile_RemoveTree(job->work)) { return LNG_EXPANDED_PATCH_TEMP_CLEANUP_FAILED; }
		job->work[0] = '\0';
		return error;
	}
	ContentImport_PrepareReview(job);
	job->reviewReady = 1;
	return LNG_RESULT_OK;
}

enum ExpandedLngString NativeContentImport_PrepareFolder(const char *assets, const char *source, NativeTrackMinimapSlowTerrain isSlow)
{
	struct ContentImportJob *job = &s_contentImportJob;
	char trimmed[PATCH_PATH_BYTES], prepared[PATCH_PATH_BYTES];
	const char *name;
	enum ExpandedLngString error = ContentImport_BeginFolder(job, assets, source, trimmed, &name);
	if (error != LNG_RESULT_OK) { return error; }
	error = ContentImport_Path(prepared, job->work, "prepared") ? NativeTrackImport_Directory(prepared, trimmed, name) : LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	job->resultCount = 1;
	job->isSlow = isSlow;
	return ContentImport_FinishFolder(job, error);
}

enum ExpandedLngString NativeContentImport_PrepareCharacterFolder(const char *assets, const char *source, NativeCharacterRetailLookup retail)
{
	struct ContentImportJob *job = &s_contentImportJob;
	char trimmed[PATCH_PATH_BYTES];
	const char *name;
	enum ExpandedLngString error = ContentImport_BeginFolder(job, assets, source, trimmed, &name);
	if (error != LNG_RESULT_OK) { return error; }
	job->characters = NativeCharacterImport_Create(retail);
	error = job->characters != NULL ? NativeCharacterImport_AddFolder(job->characters, job->work, trimmed, name, &job->cancel)
	                                : LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED;
	job->characterCount = NativeCharacterImport_Count(job->characters);
	return ContentImport_FinishFolder(job, error);
}

#endif
