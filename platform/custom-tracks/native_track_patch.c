#ifndef CTR_NATIVE_TRACK_PATCH_C
#define CTR_NATIVE_TRACK_PATCH_C
/* Tracks of an extracted patch: discovery into a prepared directory, the review's
 * choices and publication to the library. Included by native_content_patch.c
 * after native_patch_extract.c. */

enum { TRACK_PATCH_IDENTITY_BYTES = 256 };

struct TrackPatchMusicChoice { char track[TRACK_PATCH_IDENTITY_BYTES], source[TRACK_PATCH_IDENTITY_BYTES]; };

/* Review choices by stable track identity: tracks left out and chosen music. */
struct TrackPatchSelection
{
	struct TrackPatchMusicChoice musicChoices[PATCH_TRACK_LIMIT];
	int musicChoiceCount;
	char excluded[PATCH_TRACK_LIMIT][TRACK_PATCH_IDENTITY_BYTES];
	int excludedCount;
};

static int TrackPatch_Included(const struct TrackPatchSelection *selection, const char *identity)
{
	for (int i = 0; identity != NULL && i < selection->excludedCount; i++)
	{
		if (strcmp(selection->excluded[i], identity) == 0) { return 0; }
	}
	return 1;
}

static const char *TrackPatch_MusicChoice(const struct TrackPatchSelection *selection, const char *identity)
{
	for (int i = 0; identity != NULL && i < selection->musicChoiceCount; i++)
	{
		if (strcmp(selection->musicChoices[i].track, identity) == 0) { return selection->musicChoices[i].source; }
	}
	return NULL;
}

static bool TrackPatch_ValidIdentity(const char *identity)
{
	return identity != NULL && identity[0] != '\0' && strlen(identity) < TRACK_PATCH_IDENTITY_BYTES;
}

static int TrackPatch_SetIncluded(struct TrackPatchSelection *selection, const char *identity, int included)
{
	if (!TrackPatch_ValidIdentity(identity)) { return 0; }
	int i = 0;
	while (i < selection->excludedCount && strcmp(selection->excluded[i], identity) != 0) { i++; }
	if (included)
	{
		if (i < selection->excludedCount)
		{
			memcpy(selection->excluded[i], selection->excluded[--selection->excludedCount], sizeof(selection->excluded[i]));
		}
		return 1;
	}
	if (i == selection->excludedCount)
	{
		if (i == PATCH_TRACK_LIMIT) { return 0; }
		SDL_strlcpy(selection->excluded[i], identity, sizeof(selection->excluded[i]));
		selection->excludedCount++;
	}
	return 1;
}

/* A NULL source clears the choice. */
static int TrackPatch_SetMusic(struct TrackPatchSelection *selection, const char *identity, const char *source)
{
	if (!TrackPatch_ValidIdentity(identity) || (source != NULL && !TrackPatch_ValidIdentity(source))) { return 0; }
	int i = 0;
	while (i < selection->musicChoiceCount && strcmp(selection->musicChoices[i].track, identity) != 0) { i++; }
	if (source == NULL)
	{
		if (i < selection->musicChoiceCount) { selection->musicChoices[i] = selection->musicChoices[--selection->musicChoiceCount]; }
		return 1;
	}
	if (i == selection->musicChoiceCount)
	{
		if (i == PATCH_TRACK_LIMIT) { return 0; }
		selection->musicChoiceCount++;
	}
	SDL_strlcpy(selection->musicChoices[i].track, identity, sizeof(selection->musicChoices[i].track));
	SDL_strlcpy(selection->musicChoices[i].source, source, sizeof(selection->musicChoices[i].source));
	return 1;
}

/* CTR-tools r14's NTSC-U BIGFILE names, in retail level order. Only the 1P
 * circuit pair belongs in the current Time Trial library, not relic, split
 * screen, hubs, overlays or modified executable code. */
static const char *const s_patchTrackSlots[PATCH_TRACK_COUNT] = {
	"proto8", "proto9", "desert2", "island1", "temple1", "temple2",
	"tube1", "blimp1", "sewer1", "cave1", "castle1", "labs1",
	"ice1", "space", "coco1", "arena2", "secret1", "secret2"
};

/* Battle arenas and their LOD folders. Patches such as CTR Unlimited store
 * custom circuits in these slots. Nothing in a LEV reliably tells a circuit from
 * an arena (retail arenas have bot paths, custom circuits often lack them), so a
 * changed arena pair is offered for review like any other candidate. */
enum { PATCH_ARENA_COUNT = 7, PATCH_ARENA_LODS = 4, PATCH_PAIR_COUNT = PATCH_TRACK_COUNT + PATCH_ARENA_COUNT * PATCH_ARENA_LODS };
/* In retail level order: arena n is level PATCH_TRACK_COUNT + n. */
static const char *const s_patchArenaSlots[PATCH_ARENA_COUNT] = {
	"nitro_court", "rampage_ruins", "parking_lot", "skull_rock", "north_bowl", "rocky_road", "lab_basement"
};

#include "native_track_patch_unlimited.c"

static bool TrackPatch_ArenaPair(int pair) { return pair >= PATCH_TRACK_COUNT; }

/* A candidate pair's folder under levels/ and its name in the patch: the 1P
 * circuits first, then every arena LOD. */
static void TrackPatch_PairNames(int pair, char *directory, size_t directorySize, char *name, size_t nameSize)
{
	if (!TrackPatch_ArenaPair(pair))
	{
		SDL_snprintf(directory, directorySize, "tracks/%s/1P", s_patchTrackSlots[pair]);
		SDL_strlcpy(name, s_patchTrackSlots[pair], nameSize);
		return;
	}
	int arena = (pair - PATCH_TRACK_COUNT) / PATCH_ARENA_LODS, lod = (pair - PATCH_TRACK_COUNT) % PATCH_ARENA_LODS + 1;
	SDL_snprintf(directory, directorySize, "battle/%s/%d", s_patchArenaSlots[arena], lod);
	SDL_snprintf(name, nameSize, "%s-lod%d", s_patchArenaSlots[arena], lod);
}

static bool TrackPatch_PairFile(char out[PATCH_PATH_BYTES], const char *levels, int pair, const char *file)
{
	char directory[96], name[64], relative[128];
	TrackPatch_PairNames(pair, directory, sizeof(directory), name, sizeof(name));
	SDL_snprintf(relative, sizeof(relative), "%s/%s", directory, file);
	return TrackPatch_Path(out, levels, relative);
}

/* Only merge exact LEV/VRM pairs within this patch; an existing library entry
 * may have its own metadata, music, records or intended identity. */
static int TrackPatch_DuplicatePair(const char *patched, int pair, const int *accepted, int acceptedCount)
{
	char currentLev[PATCH_PATH_BYTES], currentVrm[PATCH_PATH_BYTES];
	if (!TrackPatch_PairFile(currentLev, patched, pair, "data.lev") || !TrackPatch_PairFile(currentVrm, patched, pair, "data.vrm")) { return -1; }
	for (int i = 0; i < acceptedCount; i++)
	{
		char otherLev[PATCH_PATH_BYTES], otherVrm[PATCH_PATH_BYTES];
		if (!TrackPatch_PairFile(otherLev, patched, accepted[i], "data.lev") ||
		    !TrackPatch_PairFile(otherVrm, patched, accepted[i], "data.vrm")) { return -1; }
		int lev = TrackPatch_Different(currentLev, otherLev);
		int vrm = TrackPatch_Different(currentVrm, otherVrm);
		if (lev < 0 || vrm < 0) { return -1; }
		if (lev == 0 && vrm == 0) { return 1; }
	}
	return 0;
}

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

/* Generic strategy: compare bigtool's named 1P circuit and arena LOD pairs against
 * retail. This also handles single-track patches without knowing their custom loader. */
static enum ExpandedLngString TrackPatch_Collect(const char *patchName, SDL_AtomicInt *cancel, const char *work, int *count,
    struct PatchMusic *music, const struct TrackPatchUnlimited *unlimited)
{
	char original[PATCH_PATH_BYTES], patched[PATCH_PATH_BYTES], prepared[PATCH_PATH_BYTES];
	if (!TrackPatch_Path(original, work, "original/levels") ||
	    !TrackPatch_Path(patched, work, "patched/levels") ||
	    !TrackPatch_Path(prepared, work, "prepared"))
	{
		return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	}
	*count = 0;
	unsigned char adventureVrm[27], adventureLev[27];
	int adventureLoader = music != NULL && PatchMusic_AdventureFiles(&music->exe, adventureVrm, adventureLev);
	int accepted[PATCH_PAIR_COUNT];
	char singleName[PATCH_NAME_BYTES] = {0};
	for (int i = 0; i < PATCH_PAIR_COUNT; i++)
	{
		if (SDL_GetAtomicInt(cancel)) { return LNG_EXPANDED_PATCH_CANCELLED; }
		char a[PATCH_PATH_BYTES], b[PATCH_PATH_BYTES];
		if (!TrackPatch_PairFile(a, original, i, "data.lev") || !TrackPatch_PairFile(b, patched, i, "data.lev"))
		{
			return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
		}
		int changedLev = TrackPatch_Different(a, b);
		if (!TrackPatch_PairFile(a, original, i, "data.vrm") || !TrackPatch_PairFile(b, patched, i, "data.vrm"))
		{
			return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
		}
		int changedVrm = TrackPatch_Different(a, b);
		if (changedLev < 0 || changedVrm < 0)
		{
			/* A recognized adventure may not have a bigtool-compatible layout;
			 * its explicitly referenced pairs are checked separately below. */
			if (adventureLoader) { continue; }
			return LNG_EXPANDED_PATCH_MISSING_CIRCUITS;
		}
		/* A changed VRM alone retextures the retail circuit; only new geometry is a track. */
		if (!changedLev) { continue; }
		int duplicate = TrackPatch_DuplicatePair(patched, i, accepted, *count);
		if (duplicate < 0) { return LNG_EXPANDED_PATCH_COMPARE_CIRCUITS_FAILED; }
		if (duplicate) { continue; }
		char relative[96], slot[64], source[PATCH_PATH_BYTES], name[PATCH_NAME_BYTES];
		TrackPatch_PairNames(i, relative, sizeof(relative), slot, sizeof(slot));
		if (!TrackPatch_Path(source, patched, relative)) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
		SDL_snprintf(name, sizeof(name), "%s-%s", patchName, slot);
		enum ExpandedLngString error = NativeTrackImport_Directory(prepared, source, name);
		if (error != LNG_TRACK_RESULT_OK)
		{
			bool tolerated = adventureLoader || TrackPatch_ArenaPair(i);
			if (tolerated && (error == LNG_EXPANDED_IMPORT_INVALID_FILES || error == LNG_EXPANDED_IMPORT_INVALID_METADATA_FILES)) { continue; }
			return error;
		}
		SDL_strlcpy(singleName, name, sizeof(singleName));
		if (music != NULL)
		{
			error = TrackPatch_PrepareMusic(prepared, name, i, music, unlimited);
			if (error != LNG_TRACK_RESULT_OK) { return error; }
		}
		accepted[(*count)++] = i;
	}
	/* A global menu credit cannot be attributed to one of several circuits. */
	return *count == 1 && music != NULL ? TrackPatch_WriteAuthor(prepared, singleName, music) : LNG_TRACK_RESULT_OK;
}

/* Extract a BIGFILE entry independently of bigtool's LOD directory names. */
static int TrackPatch_BigEntry(const char *big, unsigned int index, const char *output)
{
	FILE *in = fopen(big, "rb");
	if (in == NULL) { return 0; }
	unsigned char header[8], entry[8], buffer[8192];
	int ok = fread(header, 1, sizeof(header), in) == sizeof(header) && index < NativeBytes_ReadLE32(header + 4) &&
	         index < 4096 && fseek(in, 8 + (long)index * 8, SEEK_SET) == 0 && fread(entry, 1, sizeof(entry), in) == sizeof(entry);
	uint32_t sector = ok ? NativeBytes_ReadLE32(entry) : 0, size = ok ? NativeBytes_ReadLE32(entry + 4) : 0;
	uint64_t start = (uint64_t)sector * PATCH_DISC_DATA_BYTES;
	if (size == 0 || size > 64 * 1024 * 1024 || start > INT32_MAX ||
	    fseek(in, 0, SEEK_END) != 0) { ok = 0; }
	long length = ok ? ftell(in) : -1;
	if (length < 0 || start + size > (uint64_t)length || fseek(in, (long)start, SEEK_SET) != 0) { ok = 0; }
	FILE *out = ok ? fopen(output, "wb") : NULL;
	if (out == NULL) { ok = 0; }
	for (uint32_t left = size; ok && left != 0;)
	{
		size_t n = left < sizeof(buffer) ? left : sizeof(buffer);
		ok = fread(buffer, 1, n, in) == n && fwrite(buffer, 1, n, out) == n;
		left -= (uint32_t)n;
	}
	if (out != NULL && fclose(out) != 0) { ok = 0; }
	fclose(in);
	return ok;
}

struct TrackPatchPairCheck
{
	const char *lev, *vrm;
	int duplicate, failed;
};

static SDL_EnumerationResult SDLCALL TrackPatch_CheckPreparedPair(void *userdata, const char *directory, const char *name)
{
	struct TrackPatchPairCheck *check = userdata;
	char dir[PATCH_PATH_BYTES], lev[PATCH_PATH_BYTES], vrm[PATCH_PATH_BYTES];
	if (!TrackPatch_Path(dir, directory, name) || !TrackPatch_Path(lev, dir, "track.lev") ||
	    !TrackPatch_Path(vrm, dir, "track.vrm")) { check->failed = 1; return SDL_ENUM_FAILURE; }
	int a = TrackPatch_Different(check->lev, lev), b = TrackPatch_Different(check->vrm, vrm);
	if (a < 0 || b < 0) { check->failed = 1; return SDL_ENUM_FAILURE; }
	if (a == 0 && b == 0) { check->duplicate = 1; }
	return SDL_ENUM_CONTINUE;
}

/* Supplemental strategy: a recognized adventure loader names BIGFILE entries
 * directly. Different LODs of one retail slot can contain different tracks.
 * Unknown loaders return without adding anything, not a guessed LOD mapping. */
static enum ExpandedLngString TrackPatch_CollectAdventure(const char *patchName, SDL_AtomicInt *cancel, const char *work, int *count,
                                               struct PatchMusic *music)
{
	unsigned char vrm[27], lev[27];
	if (music == NULL || !PatchMusic_AdventureFiles(&music->exe, vrm, lev)) { return LNG_TRACK_RESULT_OK; }
	char original[PATCH_PATH_BYTES], patched[PATCH_PATH_BYTES], prepared[PATCH_PATH_BYTES];
	char oldDir[PATCH_PATH_BYTES], newDir[PATCH_PATH_BYTES], oldLev[PATCH_PATH_BYTES], oldVrm[PATCH_PATH_BYTES];
	char newLev[PATCH_PATH_BYTES], newVrm[PATCH_PATH_BYTES];
	if (!TrackPatch_Path(original, work, "original.big") || !TrackPatch_Path(patched, work, "patched.big") ||
	    !TrackPatch_Path(prepared, work, "prepared") || !TrackPatch_Path(oldDir, work, "lod-original") ||
	    !TrackPatch_Path(newDir, work, "lod-patched") || !TrackPatch_Path(oldLev, oldDir, "data.lev") ||
	    !TrackPatch_Path(oldVrm, oldDir, "data.vrm") || !TrackPatch_Path(newLev, newDir, "data.lev") ||
	    !TrackPatch_Path(newVrm, newDir, "data.vrm") || !SDL_CreateDirectory(prepared) ||
	    !SDL_CreateDirectory(oldDir) || !SDL_CreateDirectory(newDir))
	{
		return LNG_EXPANDED_PATCH_PREPARE_EXTRA_FAILED;
	}
	for (int i = 0; i < 27; i++)
	{
		if (SDL_GetAtomicInt(cancel)) { return LNG_EXPANDED_PATCH_CANCELLED; }
		unsigned int id = vrm[i];
		/* Adventure loaders also store tracks in the seven arena groups. Other
		 * BIGFILE groups are not necessarily LEV/VRM track pairs. */
		if (id >= PATCH_TRACK_GROUPS * PATCH_FILES_PER_GROUP) { continue; }
		int repeated = 0;
		for (int j = 0; j < i; j++) { if (vrm[j] == id && lev[j] == lev[i]) { repeated = 1; } }
		if (repeated) { continue; }
		if (!TrackPatch_BigEntry(original, id, oldVrm) || !TrackPatch_BigEntry(original, lev[i], oldLev) ||
		    !TrackPatch_BigEntry(patched, id, newVrm) || !TrackPatch_BigEntry(patched, lev[i], newLev))
		{
			return LNG_EXPANDED_PATCH_EXTRACT_EXTRA_FAILED;
		}
		int changedLev = TrackPatch_Different(oldLev, newLev), changedVrm = TrackPatch_Different(oldVrm, newVrm);
		if (changedLev < 0 || changedVrm < 0) { return LNG_EXPANDED_PATCH_COMPARE_EXTRA_FAILED; }
		if (!changedLev) { continue; }
		/* The generic 1P scan or another loader entry may already have installed
		 * this exact pair in prepared; only merge duplicates within this patch. */
		struct TrackPatchPairCheck check = {newLev, newVrm, 0, 0};
		if (!SDL_EnumerateDirectory(prepared, TrackPatch_CheckPreparedPair, &check) || check.failed)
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
		if (error != LNG_TRACK_RESULT_OK)
		{
			if (error == LNG_EXPANDED_IMPORT_INVALID_FILES || error == LNG_EXPANDED_IMPORT_INVALID_METADATA_FILES) { continue; }
			return error;
		}
		(*count)++;
		/* The file-index signature does not identify the runtime music level. */
		music->skipped++;
		char title[256];
		if (PatchMusic_AdventureTitle(&music->exe, &music->adventure, i, title, sizeof(title)))
		{
			enum ExpandedLngString titleError = TrackPatch_WriteTitle(prepared, name, title);
			if (titleError != LNG_TRACK_RESULT_OK) { return titleError; }
		}
	}
	return LNG_TRACK_RESULT_OK;
}

struct TrackPatchPublish
{
	const struct TrackPatchSelection *selection;
	SDL_AtomicInt *cancel;
	struct NativeTrackRegistry *prepared;
	const char *library;
	enum ExpandedLngString error;
	char installed[PATCH_TRACK_LIMIT][PATCH_PATH_BYTES];
	int count;
};

static SDL_EnumerationResult SDLCALL TrackPatch_Publish(void *userdata, const char *directory, const char *name)
{
	struct TrackPatchPublish *publish = userdata;
	char source[PATCH_PATH_BYTES], target[PATCH_PATH_BYTES];
	if (SDL_GetAtomicInt(publish->cancel))
	{
		publish->error = LNG_EXPANDED_PATCH_CANCELLED;
	}
	else if (publish->count == PATCH_TRACK_LIMIT || !TrackPatch_Path(source, directory, name) ||
	         !TrackPatch_Path(target, publish->library, name))
	{
		publish->error = LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	}
	else
	{
		char lev[PATCH_PATH_BYTES];
		const struct NativeTrackMetadata *preparedTrack = NULL;
		if (TrackPatch_Path(lev, source, "track.lev"))
		{
			for (size_t i = 0; i < NativeTrackRegistry_Count(publish->prepared); i++)
			{
				const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(publish->prepared, NATIVE_TRACK_CUSTOM_ID_BASE + (int)i);
				if (track != NULL && strcmp(track->levPath, lev) == 0) { preparedTrack = track; break; }
			}
		}
		if (preparedTrack == NULL) { publish->error = LNG_EXPANDED_PATCH_READ_PREPARED_FAILED; return SDL_ENUM_FAILURE; }
		if (!TrackPatch_Included(publish->selection, preparedTrack->identity)) { return SDL_ENUM_CONTINUE; }
		publish->error = NativeTrackImport_Directory(publish->library, source, name);
		if (publish->error == LNG_TRACK_RESULT_OK)
		{
			SDL_strlcpy(publish->installed[publish->count++], target, PATCH_PATH_BYTES);
			struct NativeTrackRegistry *candidate = NativeTrackRegistry_Create();
			if (candidate == NULL || !NativeTrackLibrary_ReadDirectory(candidate, target, name))
			{
				publish->error = LNG_EXPANDED_PATCH_READ_IMPORTED_FAILED;
			}
			else
			{
				const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(candidate, NATIVE_TRACK_CUSTOM_ID_BASE);
				const char *selected = TrackPatch_MusicChoice(publish->selection, track->identity);
				if (selected != NULL)
				{
					int level;
					const struct NativeTrackMetadata *music = NativeTrackRegistry_Find(publish->prepared, selected, &level) ?
					    NativeTrackRegistry_Get(publish->prepared, level) : NULL;
					char sca[PATCH_PATH_BYTES];
					if (music == NULL || music->scaPath == NULL || !TrackPatch_Path(sca, target, "track.sca") ||
					    !SDL_CopyFile(music->scaPath, sca)) { publish->error = LNG_EXPANDED_PATCH_COPY_MUSIC_FAILED; }
				}
				if (publish->error == LNG_TRACK_RESULT_OK && (selected != NULL || (track->music == NULL && track->scaPath != NULL)))
				{
					if (!NativeTrackLibrary_SetMusic(track, -1, 1)) { publish->error = LNG_EXPANDED_PATCH_SAVE_MUSIC_FAILED; }
				}
			}
			NativeTrackRegistry_Destroy(candidate);
		}
	}
	return publish->error == LNG_TRACK_RESULT_OK ? SDL_ENUM_CONTINUE : SDL_ENUM_FAILURE;
}

static enum ExpandedLngString TrackPatch_InstallPrepared(const struct TrackPatchSelection *selection, SDL_AtomicInt *cancel,
    const char *prepared, const char *library)
{
	struct TrackPatchPublish publish = {.selection = selection, .cancel = cancel, .library = library, .prepared = NativeTrackLibrary_Scan(prepared, NULL)};
	if (publish.prepared == NULL) { return LNG_EXPANDED_PATCH_READ_PREPARED_FAILED; }
	enum ExpandedLngString error = LNG_TRACK_RESULT_OK;
	if (!SDL_EnumerateDirectory(prepared, TrackPatch_Publish, &publish))
	{
		error = publish.error != LNG_TRACK_RESULT_OK ? publish.error : LNG_EXPANDED_PATCH_READ_PREPARED_FAILED;
	}
	if (SDL_GetAtomicInt(cancel))
	{
		error = LNG_EXPANDED_PATCH_CANCELLED;
	}
	if (error == LNG_TRACK_RESULT_OK && publish.count == 0) { error = LNG_EXPANDED_PATCH_NONE_SELECTED; }
	if (error != LNG_TRACK_RESULT_OK)
	{
		for (int i = 0; i < publish.count; i++)
		{
			if (!NativeExternalFile_RemoveTree(publish.installed[i]))
			{
				error = LNG_EXPANDED_PATCH_ROLLBACK_FAILED;
			}
		}
	}
	NativeTrackRegistry_Destroy(publish.prepared);
	return error;
}

#endif
