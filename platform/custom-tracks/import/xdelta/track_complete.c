#ifndef CTR_NATIVE_TRACK_COMPLETE_C
#define CTR_NATIVE_TRACK_COMPLETE_C
/* Steps that complete the tracks the discovery attempts prepared: a title and a music
 * level for each, from the BIGFILE VRM files the track was found in. Each step tries its
 * sources in order and the first that answers wins, whichever attempt found the track.
 * Included by native_content_import.c after the attempts. */

/* What a track's VRM file is to the sources: a retail circuit or arena pair, and the
 * entry of a custom loader's menu that loads it. Either may be -1. */
struct TrackFile
{
	int pair, selection;
};

struct TrackSources
{
	struct PatchMusic *music;
	const struct TrackUnlimited *unlimited;
};

static struct TrackFile TrackFile_Describe(const struct PatchMusic *music, int vrm)
{
	return (struct TrackFile){TrackSlots_PairOfVrm(vrm), PatchLoader_Selection(&music->exe, vrm)};
}

static bool TrackFile_Circuit(const struct TrackFile *file) { return file->pair >= 0 && !TrackSlots_ArenaPair(file->pair); }
static bool TrackFile_Arena(const struct TrackFile *file) { return file->pair >= 0 && TrackSlots_ArenaPair(file->pair); }
static int TrackFile_ArenaIndex(const struct TrackFile *file) { return (file->pair - PATCH_TRACK_COUNT) / PATCH_ARENA_LODS; }

typedef bool (*TrackTitleSource)(const struct TrackSources *sources, const struct TrackFile *file, char *title, size_t capacity);
typedef int (*TrackLevelSource)(const struct TrackSources *sources, const struct TrackFile *file);

static bool TrackTitle_Unlimited(const struct TrackSources *sources, const struct TrackFile *file, char *title, size_t capacity)
{
	return TrackFile_Arena(file) && TrackUnlimited_Title(sources->unlimited, TrackFile_ArenaIndex(file), title, capacity);
}

static bool TrackTitle_AllBin(const struct TrackSources *sources, const struct TrackFile *file, char *title, size_t capacity)
{
	return TrackFile_Circuit(file) && PatchMusic_AllBinTrack(&sources->music->exe, &sources->music->all, file->pair, title, capacity) >= 0 &&
	       title[0] != '\0';
}

static bool TrackTitle_LoaderMenu(const struct TrackSources *sources, const struct TrackFile *file, char *title, size_t capacity)
{
	return file->selection >= 0 && PatchLoader_Title(&sources->music->exe, &sources->music->loaderTitles, file->selection, title, capacity);
}

static bool TrackTitle_AdvcMenu(const struct TrackSources *sources, const struct TrackFile *file, char *title, size_t capacity)
{
	return file->selection >= 0 && PatchAdvc_Title(&sources->music->loaderTitles, file->selection, title, capacity);
}

static int TrackLevel_Arena(const struct TrackSources *sources, const struct TrackFile *file)
{
	(void)sources;
	return TrackFile_Arena(file) ? PATCH_TRACK_COUNT + TrackFile_ArenaIndex(file) : -1;
}

static int TrackLevel_Selected(const struct TrackSources *sources, const struct TrackFile *file)
{
	return TrackFile_Circuit(file) ? PatchMusic_SelectLevel(sources->music, file->pair) : -1;
}

static int TrackLevel_AdvcMenu(const struct TrackSources *sources, const struct TrackFile *file)
{
	return file->selection >= 0 ? PatchAdvc_Level(&sources->music->loaderTitles, file->selection) : -1;
}

/* Most specific first: a menu that names the level it starts overrides the arena and slot assumptions. */
static const TrackTitleSource s_trackTitleSources[] = {TrackTitle_Unlimited, TrackTitle_AllBin, TrackTitle_LoaderMenu, TrackTitle_AdvcMenu};
static const TrackLevelSource s_trackLevelSources[] = {TrackLevel_AdvcMenu, TrackLevel_Arena, TrackLevel_Selected};

/* The first title any file of the track has, and its source. */
static bool TrackComplete_FindTitle(const struct TrackSources *sources, const struct TrackOrigin *origin, char *title, size_t capacity)
{
	for (int i = 0; i < origin->vrmCount; i++)
	{
		struct TrackFile file = TrackFile_Describe(sources->music, origin->vrm[i]);
		for (size_t source = 0; source < SDL_arraysize(s_trackTitleSources); source++)
		{
			if (s_trackTitleSources[source](sources, &file, title, capacity)) { return true; }
		}
	}
	return false;
}

static int TrackComplete_FindLevel(const struct TrackSources *sources, const struct TrackOrigin *origin)
{
	for (int i = 0; i < origin->vrmCount; i++)
	{
		struct TrackFile file = TrackFile_Describe(sources->music, origin->vrm[i]);
		for (size_t source = 0; source < SDL_arraysize(s_trackLevelSources); source++)
		{
			int level = s_trackLevelSources[source](sources, &file);
			if (level >= 0) { return level; }
		}
	}
	return -1;
}

/* Titles of the prepared tracks, and the menu credit when there is a single track: a
 * global credit cannot be attributed to one of several circuits. */
static enum ExpandedLngString TrackComplete_Titles(struct TrackOrigins *origins, const char *prepared, struct PatchMusic *music,
    const struct TrackUnlimited *unlimited, SDL_AtomicInt *cancel)
{
	struct TrackSources sources = {music, unlimited};
	for (int i = 0; i < origins->count; i++)
	{
		char title[256];
		if (SDL_GetAtomicInt(cancel)) { return LNG_EXPANDED_PATCH_CANCELLED; }
		if (!TrackComplete_FindTitle(&sources, &origins->items[i], title, sizeof(title))) { continue; }
		enum ExpandedLngString error = TrackPair_WriteTitle(prepared, origins->items[i].name, title);
		if (error != LNG_RESULT_OK) { return error; }
		origins->titled++;
	}
	return origins->count == 1 ? TrackPair_WriteAuthor(prepared, origins->items[0].name, music) : LNG_RESULT_OK;
}

static enum ExpandedLngString TrackComplete_Music(struct TrackOrigins *origins, const char *prepared, struct PatchMusic *music,
    SDL_AtomicInt *cancel)
{
	struct TrackSources sources = {music, NULL};
	for (int i = 0; i < origins->count; i++)
	{
		if (SDL_GetAtomicInt(cancel)) { return LNG_EXPANDED_PATCH_CANCELLED; }
		int level = TrackComplete_FindLevel(&sources, &origins->items[i]);
		enum ExpandedLngString error = TrackPair_WriteMusic(prepared, origins->items[i].name, level, music, origins);
		if (error != LNG_RESULT_OK) { return error; }
	}
	return LNG_RESULT_OK;
}

#endif
