/* CTR Unlimited and the mods built on it add HOOKSC.BIN to the disc. It is not a
 * retail file, so every other patch has none and its arena candidates stay
 * untitled. Included by native_track_patch.c after the arena slots. */

struct TrackPatchUnlimited
{
	struct PatchMusicBytes hooks;
};

enum { PATCH_UNLIMITED_HOOKS_LIMIT = 2 * 1024 * 1024 };

static void TrackPatchUnlimited_Open(struct TrackPatchUnlimited *unlimited, const char *patched, SDL_AtomicInt *cancel)
{
	unlimited->hooks = PatchMusic_Load(patched, "HOOKSC.BIN;1", PATCH_UNLIMITED_HOOKS_LIMIT, cancel);
}

static void TrackPatchUnlimited_Close(struct TrackPatchUnlimited *unlimited)
{
	SDL_free(unlimited->hooks.data);
	unlimited->hooks = (struct PatchMusicBytes){0};
}

static bool TrackPatchUnlimited_TitleAt(const struct PatchMusicBytes *hooks, size_t at, uint32_t base)
{
	uint32_t address = NativeBytes_ReadLE32(hooks->data + at);
	return address >= base && (uint64_t)address - base < hooks->size && PatchMusic_TitleLength(hooks, address - base) != 0;
}

/* HOOKSC.BIN loads at 0x80700000 and names the custom circuits stored in the arena
 * slots through one table of title pointers, one per arena in level order. Any
 * other count of adjacent title pointers is a menu, not that table. Without the
 * file, or without exactly one such table, there is no title. */
static int TrackPatchUnlimited_Title(const struct TrackPatchUnlimited *unlimited, int arena, char *title, size_t capacity)
{
	const uint32_t base = UINT32_C(0x80700000);
	const struct PatchMusicBytes *hooks = unlimited != NULL ? &unlimited->hooks : NULL;
	if (hooks == NULL || hooks->data == NULL || arena < 0 || arena >= PATCH_ARENA_COUNT || capacity < 2) { return 0; }
	size_t table = SIZE_MAX;
	for (size_t at = 0; at + 4 <= hooks->size;)
	{
		size_t run = 0;
		while (at + (run + 1) * 4 <= hooks->size && TrackPatchUnlimited_TitleAt(hooks, at + run * 4, base)) { run++; }
		if (run == PATCH_ARENA_COUNT)
		{
			if (table != SIZE_MAX) { return 0; }
			table = at;
		}
		at += (run != 0 ? run : 1) * 4;
	}
	if (table == SIZE_MAX) { return 0; }
	size_t offset = NativeBytes_ReadLE32(hooks->data + table + (size_t)arena * 4) - base;
	size_t n = PatchMusic_TitleLength(hooks, offset);
	if (n + 1 > capacity) { return 0; }
	memcpy(title, hooks->data + offset, n);
	title[n] = '\0';
	return 1;
}
