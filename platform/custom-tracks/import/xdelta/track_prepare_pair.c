#ifndef CTR_NATIVE_TRACK_PREPARE_PAIR_C
#define CTR_NATIVE_TRACK_PREPARE_PAIR_C
/* Author, title and music of a candidate pair written to the prepared directory. Included by native_content_patch.c. */

/* Menu credits are free-form strings, not structured track metadata. Only
 * accept a complete NUL-terminated credit and refuse conflicting names. */
static int TrackPatch_FindAuthor(const unsigned char *data, size_t size, char author[PATCH_AUTHOR_BYTES])
{
	static const char prefix[] = "created by";
	if (data == NULL) { return 1; }
	for (size_t at = 0; at + sizeof(prefix) < size; at++)
	{
		if ((at != 0 && data[at - 1] != 0) || SDL_strncasecmp((const char *)data + at, prefix, sizeof(prefix) - 1) != 0)
		{
			continue;
		}
		size_t start = at + sizeof(prefix) - 1;
		if (data[start] == ':') { start++; }
		if (start >= size || data[start] != ' ') { continue; }
		while (start < size && data[start] == ' ') { start++; }
		size_t end = start;
		while (end < size && data[end] >= 32 && data[end] <= 126) { end++; }
		if (end >= size || data[end] != 0) { continue; }
		while (end > start && data[end - 1] == ' ') { end--; }
		size_t length = end - start;
		if (length == 0 || length >= PATCH_AUTHOR_BYTES) { continue; }
		char value[PATCH_AUTHOR_BYTES];
		memcpy(value, data + start, length);
		value[length] = '\0';
		if (author[0] != '\0' && SDL_strcasecmp(author, value) != 0) { return 0; }
		SDL_strlcpy(author, value, PATCH_AUTHOR_BYTES);
	}
	return 1;
}

static int TrackPatch_ReadAuthorFile(const char *path, char author[PATCH_AUTHOR_BYTES])
{
	SDL_PathInfo info;
	if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE || info.size > PATCH_AUTHOR_FILE_LIMIT) { return 0; }
	size_t size = 0;
	unsigned char *bytes = SDL_LoadFile(path, &size);
	if (bytes == NULL) { return 0; }
	int ok = TrackPatch_FindAuthor(bytes, size, author);
	SDL_free(bytes);
	return ok;
}

static enum ExpandedLngString TrackPatch_WriteAuthor(const char *prepared, const char *name, const struct PatchMusic *music)
{
	char author[PATCH_AUTHOR_BYTES] = {0};
	char directory[PATCH_PATH_BYTES], path[PATCH_PATH_BYTES];
	if (!TrackPatch_Path(directory, prepared, name) || !TrackPatch_Path(path, directory, "track.lev")) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
	if (!TrackPatch_FindAuthor(music->menu.data, music->menu.size, author) ||
	    !TrackPatch_FindAuthor(music->exe.data, music->exe.size, author) || !TrackPatch_ReadAuthorFile(path, author) || author[0] == '\0')
	{
		return LNG_TRACK_RESULT_OK;
	}
	struct NativeTrackRegistry *registry = NativeTrackRegistry_Create();
	if (registry == NULL || !NativeTrackLibrary_ReadDirectory(registry, directory, name))
	{
		NativeTrackRegistry_Destroy(registry);
		return LNG_EXPANDED_PATCH_READ_METADATA_FAILED;
	}
	const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE);
	int ok = track->author != NULL || NativeTrackLibrary_SetDetails(track, track->title, author);
	NativeTrackRegistry_Destroy(registry);
	return ok ? LNG_TRACK_RESULT_OK : LNG_EXPANDED_PATCH_WRITE_METADATA_FAILED;
}

static enum ExpandedLngString TrackPatch_WriteTitle(const char *prepared, const char *name, const char *title)
{
	char directory[PATCH_PATH_BYTES], manifest[PATCH_PATH_BYTES];
	if (!TrackPatch_Path(directory, prepared, name) || !TrackPatch_Path(manifest, directory, "track.ini")) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
	SDL_PathInfo existing;
	if (SDL_GetPathInfo(manifest, &existing)) { return LNG_TRACK_RESULT_OK; }
	FILE *file = fopen(manifest, "wb");
	if (file == NULL) { return LNG_EXPANDED_PATCH_WRITE_METADATA_FAILED; }
	int ok = fprintf(file, "title = %s\n", title) > 0;
	if (fclose(file) != 0) { ok = 0; }
	return ok ? LNG_TRACK_RESULT_OK : LNG_EXPANDED_PATCH_WRITE_METADATA_FAILED;
}

static int TrackPatch_WriteRetailMusic(const char *directory, const char *name, int level)
{
	struct NativeTrackRegistry *registry = NativeTrackRegistry_Create();
	int ok = registry != NULL && NativeTrackLibrary_ReadDirectory(registry, directory, name);
	if (ok)
	{
		const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE);
		ok = NativeTrackLibrary_SetMusic(track, level, 0);
	}
	NativeTrackRegistry_Destroy(registry);
	return ok;
}

/* Title and music of a prepared pair; an arena slot plays its arena's song. */
static enum ExpandedLngString TrackPatch_PrepareMusic(const char *prepared, const char *name, int pair, struct PatchMusic *music,
                                                      const struct TrackPatchUnlimited *unlimited)
{
	char directory[PATCH_PATH_BYTES], sca[PATCH_PATH_BYTES], title[256];
	if (!TrackPatch_Path(directory, prepared, name) || !TrackPatch_Path(sca, directory, "track.sca")) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
	bool arena = TrackPatch_ArenaPair(pair);
	int arenaIndex = (pair - PATCH_TRACK_COUNT) / PATCH_ARENA_LODS;
	bool titled = arena ? TrackPatchUnlimited_Title(unlimited, arenaIndex, title, sizeof(title))
	                    : PatchMusic_AllBinTrack(&music->exe, &music->all, pair, title, sizeof(title)) >= 0 && title[0] != '\0';
	if (titled)
	{
		enum ExpandedLngString error = TrackPatch_WriteTitle(prepared, name, title);
		if (error != LNG_TRACK_RESULT_OK) { return error; }
	}
	int level = arena ? PATCH_TRACK_COUNT + arenaIndex : PatchMusic_SelectLevel(music, pair);
	int retail = level >= 0 ? PatchMusic_RetailMatch(music, level) : -1;
	if (retail >= 0)
	{
		if (!TrackPatch_WriteRetailMusic(directory, name, retail)) { return LNG_EXPANDED_PATCH_SAVE_RETAIL_MUSIC_FAILED; }
	}
	else if (level >= 0 && PatchMusic_WriteSca(music, level, sca)) { music->generated++; }
	else { music->skipped++; }
	return LNG_TRACK_RESULT_OK;
}

#endif
