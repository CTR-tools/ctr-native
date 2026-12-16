/* Extract the NTSC-U slots used by the import attempts. Appended entries and
   custom loader tables are read separately by index. */
#include <big_index.h>
#include <platform/text/native_language_disc.h>

static bool PatchRetail_Write(FILE *in, unsigned index, char *path, SDL_AtomicInt *cancel)
{
	size_t remaining;
	if (SDL_GetAtomicInt(cancel) || !PatchExtract_Seek(in, index, &remaining)) { return false; }
	if (!remaining) { return true; }
	char *separator = strrchr(path, '/');
	if (separator == NULL) { return false; }
	*separator = '\0';
	bool created = SDL_CreateDirectory(path);
	*separator = '/';
	if (!created) { return false; }

	FILE *out = fopen(path, "wb");
	if (!out) { return false; }
	unsigned char buffer[32768];
	while (remaining && !SDL_GetAtomicInt(cancel))
	{
		size_t bytes = SDL_min(remaining, sizeof(buffer));
		if (fread(buffer, 1, bytes, in) != bytes || fwrite(buffer, 1, bytes, out) != bytes) { break; }
		remaining -= bytes;
	}
	return fclose(out) == 0 && !remaining;
}

static bool PatchRetail_Levels(FILE *in, const char *root, SDL_AtomicInt *cancel)
{
	char levels[PATCH_PATH_BYTES], path[PATCH_PATH_BYTES];
	if (!ContentImport_Path(levels, root, "levels")) { return false; }
	for (int pair = 0; pair < PATCH_PAIR_COUNT; pair++)
	{
		int vrm = TrackSlots_VrmOfPair(pair);
		if (!TrackSlots_PairFile(path, levels, pair, "data.vrm") || !PatchRetail_Write(in, vrm, path, cancel) ||
		    !TrackSlots_PairFile(path, levels, pair, "data.lev") || !PatchRetail_Write(in, vrm + 1, path, cancel))
		{
			return false;
		}
	}
	return true;
}

static bool PatchRetail_Characters(FILE *in, const char *work, const char *side, NativeCharacterRetailLookup retail,
    SDL_AtomicInt *cancel)
{
	static const unsigned first[NATIVE_CHARACTER_MODEL_DETAILS] = {
	    BI_RACERMODELHI, BI_RACERMODELMED, BI_RACERMODELLOW,
	    BI_DANCEMODELWIN, BI_DANCEMODELWIN + 1, BI_DANCEMODELLOSE, BI_DANCEMODELLOSE + 1};
	struct NativeCharacterRetailSource source;
	for (int slot = 0; retail && retail(slot, &source); slot++)
	{
		for (int role = 0; role < NATIVE_CHARACTER_MODEL_DETAILS; role++)
		{
			char path[NATIVE_CHARACTER_PATH_BYTES];
			int stride = role < NATIVE_CHARACTER_RACER_DETAILS ? 1 : 2;
			if (!CharacterRetail_SourcePath(path, work, side, source.fileName, role) ||
			    !PatchRetail_Write(in, first[role] + slot * stride, path, cancel)) { return false; }
		}
	}
	return true;
}

static bool PatchRetail_Extract(const char *work, const char *side, NativeCharacterRetailLookup retail, SDL_AtomicInt *cancel)
{
	static const struct { unsigned index; const char *path; } shared[] = {
	    {BI_LANGUAGEFILE + NATIVE_LANGUAGE_ENGLISH, "lang/en.lng"},
	    {BI_SHAREDMPKVRM, "packs/shared.vrm"}, {BI_SHAREDMPKVRM + 1, "packs/shared.mpk"},
	    {BI_PODIUMVRMS, "models/cutscenes1.vrm"}, {BI_PODIUMVRMS + 1, "models/cutscenes2.vrm"}};
	char root[PATCH_PATH_BYTES], path[PATCH_PATH_BYTES];
	if (!ContentImport_Path(root, work, side) || SDL_snprintf(path, sizeof(path), "%s.big", root) >= (int)sizeof(path))
	{
		return false;
	}
	FILE *in = fopen(path, "rb");
	if (!in) { return false; }
	bool ok = PatchRetail_Levels(in, root, cancel) && PatchRetail_Characters(in, work, side, retail, cancel);
	for (size_t i = 0; ok && i < SDL_arraysize(shared); i++)
	{
		ok = ContentImport_Path(path, root, shared[i].path) && PatchRetail_Write(in, shared[i].index, path, cancel);
	}
	fclose(in);
	return ok;
}
