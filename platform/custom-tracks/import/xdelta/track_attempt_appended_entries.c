#ifndef CTR_NATIVE_TRACK_ATTEMPT_APPENDED_ENTRIES_C
#define CTR_NATIVE_TRACK_ATTEMPT_APPENDED_ENTRIES_C
/* Attempt: tracks added as new BIGFILE entries, recognized by content. Included by native_content_import.c. */

/* Level and quadblock layout of the retail LEV, which the renderer reads as is. */
enum { LEV_MESH_INFO_BYTES = 16, LEV_QUADBLOCK_BYTES = 0x5c, LEV_QUADBLOCK_TEXTURES = 0x1c, LEV_QUADBLOCK_TEXTURE_COUNT = 4,
       LEV_TEXTURE_ALIGNMENT = 4, LEV_TAGGED_TEXTURE_PERCENT_MAX = 25 };

/* Retail quadblocks point at aligned texture layouts. A LEV built for a patch's own
 * renderer tags most of them, which the game would read as garbage. */
static bool TrackAppended_RetailTextures(const unsigned char *lev, size_t size)
{
	const unsigned char *payload = lev + 4;
	size_t payloadSize = size - 4;
	uint32_t mesh = NativeBytes_ReadLE32(payload);
	if (mesh > payloadSize || payloadSize - mesh < LEV_MESH_INFO_BYTES) { return true; }
	uint32_t blocks = NativeBytes_ReadLE32(payload + mesh), array = NativeBytes_ReadLE32(payload + mesh + 12);
	if (array > payloadSize || blocks > (payloadSize - array) / LEV_QUADBLOCK_BYTES) { return true; }
	size_t pointers = 0, tagged = 0;
	for (uint32_t i = 0; i < blocks; i++)
	{
		const unsigned char *block = payload + array + (size_t)i * LEV_QUADBLOCK_BYTES;
		for (int j = 0; j < LEV_QUADBLOCK_TEXTURE_COUNT; j++)
		{
			uint32_t texture = NativeBytes_ReadLE32(block + LEV_QUADBLOCK_TEXTURES + j * 4);
			pointers += texture != 0;
			tagged += texture % LEV_TEXTURE_ALIGNMENT != 0;
		}
	}
	return tagged * 100 <= pointers * LEV_TAGGED_TEXTURE_PERCENT_MAX;
}

enum TrackAppendedEntryKind { TRACK_APPENDED_ENTRY_OTHER, TRACK_APPENDED_ENTRY_VRM, TRACK_APPENDED_ENTRY_LEV };

struct TrackAppendedEntry
{
	enum TrackAppendedEntryKind kind;
	bool claimed;
};

static enum TrackAppendedEntryKind TrackAppended_EntryKind(const char *big, unsigned int index)
{
	size_t size;
	unsigned char *bytes = PatchExtract_BigLoad(big, index, &size);
	enum TrackAppendedEntryKind kind = TRACK_APPENDED_ENTRY_OTHER;
	if (bytes != NULL && NativeTrackValidate_Vrm(bytes, size)) { kind = TRACK_APPENDED_ENTRY_VRM; }
	else if (bytes != NULL && !NativeCharacterModel_RacerNames(bytes, size, NULL, NULL) && NativeTrackValidate_Lev(bytes, size) &&
	         TrackAppended_RetailTextures(bytes, size)) { kind = TRACK_APPENDED_ENTRY_LEV; }
	SDL_free(bytes);
	return kind;
}

/* Custom loaders read their tracks from entries after the retail ones, as either
 * VRM then LEV or LEV then VRM. A LEV takes the unclaimed VRM before it, else after
 * it; a LEV with neither shares textures the entries do not name and is skipped. */
static int TrackAppended_AppendedVrm(struct TrackAppendedEntry *entries, unsigned int count, unsigned int lev)
{
	for (int step = -1; step <= 1; step += 2)
	{
		int neighbour = (int)lev + step;
		if (neighbour >= 0 && (unsigned int)neighbour < count && entries[neighbour].kind == TRACK_APPENDED_ENTRY_VRM &&
		    !entries[neighbour].claimed)
		{
			entries[neighbour].claimed = true;
			return neighbour;
		}
	}
	return -1;
}

static enum ExpandedLngString TrackAppended_ImportAppended(const char *patchName, const char *patched, const char *prepared,
    const char *directory, unsigned int firstIndex, unsigned int lev, unsigned int vrm, int *count, struct TrackOrigins *origins)
{
	char levPath[PATCH_PATH_BYTES], vrmPath[PATCH_PATH_BYTES], name[PATCH_NAME_BYTES];
	if (!ContentImport_Path(levPath, directory, "data.lev") || !ContentImport_Path(vrmPath, directory, "data.vrm"))
	{
		return LNG_EXPANDED_PATCH_PREPARE_EXTRA_FAILED;
	}
	if (!PatchExtract_BigEntry(patched, firstIndex + lev, levPath) || !PatchExtract_BigEntry(patched, firstIndex + vrm, vrmPath))
	{
		return LNG_EXPANDED_PATCH_EXTRACT_EXTRA_FAILED;
	}
	struct TrackPairCheck check = {.lev = levPath, .vrm = vrmPath};
	if (!SDL_EnumerateDirectory(prepared, TrackLoaderTables_CheckPreparedPair, &check) || check.failed)
	{
		return LNG_EXPANDED_PATCH_COMPARE_EXTRA_FAILED;
	}
	if (check.duplicate)
	{
		TrackOrigins_Add(origins, check.match, (int)(firstIndex + vrm));
		return LNG_RESULT_OK;
	}
	SDL_snprintf(name, sizeof(name), "%s-entry%u", patchName, firstIndex + lev);
	enum ExpandedLngString error = NativeTrackImport_Directory(prepared, directory, name);
	if (error == LNG_EXPANDED_IMPORT_INVALID_FILES || error == LNG_EXPANDED_IMPORT_INVALID_METADATA_FILES) { return LNG_RESULT_OK; }
	if (error == LNG_RESULT_OK)
	{
		(*count)++;
		TrackOrigins_Add(origins, name, (int)(firstIndex + vrm));
	}
	return error;
}

/* Supplemental strategy for patches that keep every retail slot and add their tracks
 * as new BIGFILE entries, loaded by code of their own. Entries are recognized by
 * content, as no loader signature is known. Music and titles are not recovered. */
static enum ExpandedLngString TrackAttempt_AppendedEntries(const char *patchName, SDL_AtomicInt *cancel, const char *work, int *count,
                                                         struct TrackOrigins *origins)
{
	char original[PATCH_PATH_BYTES], patched[PATCH_PATH_BYTES], prepared[PATCH_PATH_BYTES], directory[PATCH_PATH_BYTES];
	if (!ContentImport_Path(original, work, "original.big") || !ContentImport_Path(patched, work, "patched.big") ||
	    !ContentImport_Path(prepared, work, "prepared") || !ContentImport_Path(directory, work, "appended"))
	{
		return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	}
	unsigned int retail = PatchExtract_BigCount(original), total = PatchExtract_BigCount(patched);
	if (retail == 0 || total <= retail) { return LNG_RESULT_OK; }
	unsigned int appended = total - retail;
	struct TrackAppendedEntry *entries = SDL_calloc(appended, sizeof(*entries));
	if (entries == NULL || !SDL_CreateDirectory(prepared) || !SDL_CreateDirectory(directory))
	{
		SDL_free(entries);
		return LNG_EXPANDED_PATCH_PREPARE_EXTRA_FAILED;
	}
	enum ExpandedLngString error = LNG_RESULT_OK;
	for (unsigned int i = 0; i < appended && error == LNG_RESULT_OK; i++)
	{
		entries[i].kind = SDL_GetAtomicInt(cancel) ? TRACK_APPENDED_ENTRY_OTHER : TrackAppended_EntryKind(patched, retail + i);
		if (SDL_GetAtomicInt(cancel)) { error = LNG_EXPANDED_PATCH_CANCELLED; }
	}
	for (unsigned int i = 0; i < appended && error == LNG_RESULT_OK && *count < PATCH_TRACK_LIMIT; i++)
	{
		int vrm = entries[i].kind == TRACK_APPENDED_ENTRY_LEV ? TrackAppended_AppendedVrm(entries, appended, i) : -1;
		if (vrm >= 0)
		{
			error = TrackAppended_ImportAppended(patchName, patched, prepared, directory, retail, i, (unsigned int)vrm, count, origins);
		}
		if (SDL_GetAtomicInt(cancel)) { error = LNG_EXPANDED_PATCH_CANCELLED; }
	}
	SDL_free(entries);
	return error;
}

struct TrackInstallPublish
{
	const struct TrackReviewSelection *selection;
	SDL_AtomicInt *cancel;
	struct NativeTrackRegistry *prepared;
	const char *library;
	enum ExpandedLngString error;
	char installed[PATCH_TRACK_LIMIT][PATCH_PATH_BYTES];
	int count;
};

#endif
