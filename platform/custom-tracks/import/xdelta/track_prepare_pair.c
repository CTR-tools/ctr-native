#ifndef CTR_NATIVE_TRACK_PREPARE_PAIR_C
#define CTR_NATIVE_TRACK_PREPARE_PAIR_C
/* Author, title and music of a candidate pair written to the prepared directory. Included by native_content_import.c. */

/* Menu credits are free-form strings, not structured track metadata. Only
 * accept a complete NUL-terminated credit and refuse conflicting names. */
static int TrackPair_FindAuthor(const unsigned char *data, size_t size, char author[PATCH_AUTHOR_BYTES])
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

static int TrackPair_ReadAuthorFile(const char *path, char author[PATCH_AUTHOR_BYTES])
{
	SDL_PathInfo info;
	if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE || info.size > PATCH_AUTHOR_FILE_LIMIT) { return 0; }
	size_t size = 0;
	unsigned char *bytes = SDL_LoadFile(path, &size);
	if (bytes == NULL) { return 0; }
	int ok = TrackPair_FindAuthor(bytes, size, author);
	SDL_free(bytes);
	return ok;
}

/* A registry with only this prepared track, or NULL. */
static struct NativeTrackRegistry *TrackPair_Read(const char *directory, const char *name)
{
	struct NativeTrackRegistry *registry = NativeTrackRegistry_Create();
	if (registry != NULL && NativeTrackLibrary_ReadDirectory(registry, directory, name)) { return registry; }
	NativeTrackRegistry_Destroy(registry);
	return NULL;
}

static enum ExpandedLngString TrackPair_WriteAuthor(const char *prepared, const char *name, const struct PatchMusic *music)
{
	char author[PATCH_AUTHOR_BYTES] = {0};
	char directory[PATCH_PATH_BYTES], path[PATCH_PATH_BYTES];
	if (!ContentImport_Path(directory, prepared, name) || !ContentImport_Path(path, directory, "track.lev")) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
	if (!TrackPair_FindAuthor(music->menu.data, music->menu.size, author) ||
	    !TrackPair_FindAuthor(music->exe.data, music->exe.size, author) || !TrackPair_ReadAuthorFile(path, author) || author[0] == '\0')
	{
		return LNG_RESULT_OK;
	}
	struct NativeTrackRegistry *registry = TrackPair_Read(directory, name);
	if (registry == NULL) { return LNG_EXPANDED_PATCH_READ_METADATA_FAILED; }
	const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE);
	int ok = track->author != NULL || NativeTrackLibrary_SetDetails(track, track->title, author);
	NativeTrackRegistry_Destroy(registry);
	return ok ? LNG_RESULT_OK : LNG_EXPANDED_PATCH_WRITE_METADATA_FAILED;
}

static enum ExpandedLngString TrackPair_WriteTitle(const char *prepared, const char *name, const char *title)
{
	char directory[PATCH_PATH_BYTES];
	if (!ContentImport_Path(directory, prepared, name)) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
	struct NativeTrackRegistry *registry = TrackPair_Read(directory, name);
	if (registry == NULL) { return LNG_EXPANDED_PATCH_READ_METADATA_FAILED; }
	const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE);
	int ok = NativeTrackLibrary_SetDetails(track, title, track->author != NULL ? track->author : "");
	NativeTrackRegistry_Destroy(registry);
	return ok ? LNG_RESULT_OK : LNG_EXPANDED_PATCH_WRITE_METADATA_FAILED;
}

static int TrackPair_WriteRetailMusic(const char *directory, const char *name, int level)
{
	struct NativeTrackRegistry *registry = TrackPair_Read(directory, name);
	int ok = registry != NULL && NativeTrackLibrary_SetMusic(NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE), level, 0);
	NativeTrackRegistry_Destroy(registry);
	return ok;
}

/* Music of a prepared pair for the level it starts: the retail song it equals, else
 * a song file. A negative level, or a song that cannot be built, counts as skipped. */
static enum ExpandedLngString TrackPair_WriteMusic(const char *prepared, const char *name, int level, struct PatchMusic *music,
                                                    struct TrackOrigins *origins)
{
	char directory[PATCH_PATH_BYTES], sca[PATCH_PATH_BYTES];
	if (!ContentImport_Path(directory, prepared, name) || !ContentImport_Path(sca, directory, "track.sca")) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
	int retail = level >= 0 ? PatchMusic_RetailMatch(music, level) : -1;
	if (retail >= 0)
	{
		if (!TrackPair_WriteRetailMusic(directory, name, retail)) { return LNG_EXPANDED_PATCH_SAVE_RETAIL_MUSIC_FAILED; }
		origins->scored++;
	}
	else if (level >= 0 && PatchMusic_WriteSca(music, level, sca))
	{
		music->generated++;
		origins->scored++;
	}
	else { music->skipped++; }
	return LNG_RESULT_OK;
}

#endif
