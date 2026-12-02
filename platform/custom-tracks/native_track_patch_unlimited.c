/* CTR Unlimited and the mods built on it add HOOKSC.BIN to the disc. It is not a
 * retail file, so every other patch has none and its arena candidates stay
 * untitled. Included by native_track_patch.c after the arena slots. */

struct TrackPatchUnlimited
{
	struct PatchMusicBytes hooks;
	/* Offset of the arena title table in hooks, or SIZE_MAX without one. */
	size_t titles;
};

enum { PATCH_UNLIMITED_HOOKS_LIMIT = 2 * 1024 * 1024 };
static const uint32_t s_patchUnlimitedBase = UINT32_C(0x80700000);

static bool TrackPatchUnlimited_TitleAt(const struct PatchMusicBytes *hooks, size_t at)
{
	uint32_t address = NativeBytes_ReadLE32(hooks->data + at);
	return address >= s_patchUnlimitedBase && (uint64_t)address - s_patchUnlimitedBase < hooks->size &&
	       PatchMusic_TitleLength(hooks, address - s_patchUnlimitedBase) != 0;
}

/* HOOKSC.BIN loads at 0x80700000 and names the custom circuits stored in the arena
 * slots through one table of title pointers, one per arena in level order. Any
 * other count of adjacent title pointers is a menu, not that table. Without
 * exactly one such table there are no titles. */
static size_t TrackPatchUnlimited_FindTitles(const struct PatchMusicBytes *hooks)
{
	size_t table = SIZE_MAX;
	for (size_t at = 0; hooks->data != NULL && at + 4 <= hooks->size;)
	{
		size_t run = 0;
		while (at + (run + 1) * 4 <= hooks->size && TrackPatchUnlimited_TitleAt(hooks, at + run * 4)) { run++; }
		if (run == PATCH_ARENA_COUNT)
		{
			if (table != SIZE_MAX) { return SIZE_MAX; }
			table = at;
		}
		at += (run != 0 ? run : 1) * 4;
	}
	return table;
}

static void TrackPatchUnlimited_Init(struct TrackPatchUnlimited *unlimited, struct PatchMusicBytes hooks)
{
	unlimited->hooks = hooks;
	unlimited->titles = TrackPatchUnlimited_FindTitles(&unlimited->hooks);
}

static void TrackPatchUnlimited_Open(struct TrackPatchUnlimited *unlimited, const char *patched, SDL_AtomicInt *cancel)
{
	TrackPatchUnlimited_Init(unlimited, PatchMusic_Load(patched, "HOOKSC.BIN;1", PATCH_UNLIMITED_HOOKS_LIMIT, cancel));
}

static void TrackPatchUnlimited_Close(struct TrackPatchUnlimited *unlimited)
{
	SDL_free(unlimited->hooks.data);
	TrackPatchUnlimited_Init(unlimited, (struct PatchMusicBytes){0});
}

static int TrackPatchUnlimited_Title(const struct TrackPatchUnlimited *unlimited, int arena, char *title, size_t capacity)
{
	if (unlimited == NULL || unlimited->titles == SIZE_MAX || arena < 0 || arena >= PATCH_ARENA_COUNT) { return 0; }
	uint32_t address = NativeBytes_ReadLE32(unlimited->hooks.data + unlimited->titles + (size_t)arena * 4);
	return PatchMusic_CopyTitle(&unlimited->hooks, address - s_patchUnlimitedBase, title, capacity);
}
