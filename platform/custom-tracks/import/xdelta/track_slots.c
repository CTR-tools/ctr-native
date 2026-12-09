#ifndef CTR_NATIVE_TRACK_SLOTS_C
#define CTR_NATIVE_TRACK_SLOTS_C
/* Retail track and arena slots and the folders a patch stores candidate pairs in. Included by native_content_import.c. */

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

#include "track_ctr_unlimited_arenas.c"

static bool TrackSlots_ArenaPair(int pair) { return pair >= PATCH_TRACK_COUNT; }

/* The VRM file of a candidate pair: the 1P file of a circuit, or the arena's file
 * for its LOD. Arena LODs are the even files after the arena's first. */
static int TrackSlots_VrmOfPair(int pair)
{
	if (!TrackSlots_ArenaPair(pair)) { return pair * PATCH_FILES_PER_GROUP; }
	int arena = (pair - PATCH_TRACK_COUNT) / PATCH_ARENA_LODS, lod = (pair - PATCH_TRACK_COUNT) % PATCH_ARENA_LODS;
	return (PATCH_TRACK_COUNT + arena) * PATCH_FILES_PER_GROUP + lod * 2;
}

/* The candidate pair a retail VRM file is, or -1 for any other file. */
static int TrackSlots_PairOfVrm(int vrm)
{
	for (int pair = 0; pair < PATCH_PAIR_COUNT; pair++)
	{
		if (TrackSlots_VrmOfPair(pair) == vrm) { return pair; }
	}
	return -1;
}

/* The BIGFILE VRM files each prepared track was found in, kept for the steps that
 * give it a title and music. A track a later attempt found again gains its file. */
enum { TRACK_ORIGIN_FILES = 4 };
struct TrackOrigin
{
	char name[PATCH_NAME_BYTES];
	int vrm[TRACK_ORIGIN_FILES], vrmCount;
};

struct TrackOrigins
{
	struct TrackOrigin items[PATCH_TRACK_LIMIT];
	int count;
	/* What the completing steps have found. */
	int titled, scored;
};

static void TrackOrigins_Add(struct TrackOrigins *origins, const char *name, int vrm)
{
	if (origins == NULL) { return; }
	struct TrackOrigin *origin = NULL;
	for (int i = 0; i < origins->count; i++)
	{
		if (strcmp(origins->items[i].name, name) == 0) { origin = &origins->items[i]; }
	}
	if (origin == NULL)
	{
		if (origins->count == PATCH_TRACK_LIMIT) { return; }
		origin = &origins->items[origins->count++];
		SDL_strlcpy(origin->name, name, sizeof(origin->name));
		origin->vrmCount = 0;
	}
	for (int i = 0; i < origin->vrmCount; i++)
	{
		if (origin->vrm[i] == vrm) { return; }
	}
	if (origin->vrmCount < TRACK_ORIGIN_FILES) { origin->vrm[origin->vrmCount++] = vrm; }
}

/* A candidate pair's folder under levels/ and its name in the patch: the 1P
 * circuits first, then every arena LOD. */
static void TrackSlots_PairNames(int pair, char *directory, size_t directorySize, char *name, size_t nameSize)
{
	if (!TrackSlots_ArenaPair(pair))
	{
		SDL_snprintf(directory, directorySize, "tracks/%s/1P", s_patchTrackSlots[pair]);
		SDL_strlcpy(name, s_patchTrackSlots[pair], nameSize);
		return;
	}
	int arena = (pair - PATCH_TRACK_COUNT) / PATCH_ARENA_LODS, lod = (pair - PATCH_TRACK_COUNT) % PATCH_ARENA_LODS + 1;
	SDL_snprintf(directory, directorySize, "battle/%s/%d", s_patchArenaSlots[arena], lod);
	SDL_snprintf(name, nameSize, "%s-lod%d", s_patchArenaSlots[arena], lod);
}

static bool TrackSlots_PairFile(char out[PATCH_PATH_BYTES], const char *levels, int pair, const char *file)
{
	char directory[96], name[64], relative[128];
	TrackSlots_PairNames(pair, directory, sizeof(directory), name, sizeof(name));
	SDL_snprintf(relative, sizeof(relative), "%s/%s", directory, file);
	return ContentImport_Path(out, levels, relative);
}

/* Only merge exact LEV/VRM pairs within this patch; an existing library entry
 * may have its own metadata, music, records or intended identity. */
static int TrackSlots_DuplicatePair(const char *patched, int pair, const int *accepted, int acceptedCount)
{
	char currentLev[PATCH_PATH_BYTES], currentVrm[PATCH_PATH_BYTES];
	if (!TrackSlots_PairFile(currentLev, patched, pair, "data.lev") || !TrackSlots_PairFile(currentVrm, patched, pair, "data.vrm")) { return -1; }
	for (int i = 0; i < acceptedCount; i++)
	{
		char otherLev[PATCH_PATH_BYTES], otherVrm[PATCH_PATH_BYTES];
		if (!TrackSlots_PairFile(otherLev, patched, accepted[i], "data.lev") ||
		    !TrackSlots_PairFile(otherVrm, patched, accepted[i], "data.vrm")) { return -1; }
		int lev = PatchExtract_Different(currentLev, otherLev);
		int vrm = PatchExtract_Different(currentVrm, otherVrm);
		if (lev < 0 || vrm < 0) { return -1; }
		if (lev == 0 && vrm == 0) { return 1; }
	}
	return 0;
}

#endif
