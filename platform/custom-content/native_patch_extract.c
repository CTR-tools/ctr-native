#ifndef CTR_NATIVE_PATCH_EXTRACT_C
#define CTR_NATIVE_PATCH_EXTRACT_C
/* Produces a patch's temporary images and both BIGFILE extractions under work:
 * source.bin, patched.bin, original.big, patched.big and bigtool's named trees in
 * original/ and patched/. Knows nothing about tracks or characters.
 * Included by native_content_patch.c, which defines PATCH_PATH_BYTES. */

static int TrackPatch_Path(char *out, const char *directory, const char *name)
{
	int length = SDL_snprintf(out, PATCH_PATH_BYTES, "%s/%s", directory, name);
	return length >= 0 && length < PATCH_PATH_BYTES;
}

/* SDL passes an argv vector directly, including paths containing spaces. Never
 * invoke a command shell for user-selected patch paths. */
static int TrackPatch_Process(SDL_AtomicInt *cancel, const char *const *args)
{
	SDL_PropertiesID props = SDL_CreateProperties();
	SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
	SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
	SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_NULL);
	SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_NULL);
	SDL_Process *process = SDL_CreateProcessWithProperties(props);
	SDL_DestroyProperties(props);
	if (process == NULL)
	{
		return 0;
	}
	int code = -1;
	while (!SDL_WaitProcess(process, false, &code))
	{
		if (SDL_GetAtomicInt(cancel))
		{
			SDL_KillProcess(process, true);
			SDL_WaitProcess(process, true, &code);
			break;
		}
		SDL_Delay(20);
	}
	SDL_DestroyProcess(process);
	return code == 0 && !SDL_GetAtomicInt(cancel);
}

static int TrackPatch_Copy(SDL_AtomicInt *cancel, const char *source, const char *target)
{
	FILE *in = fopen(source, "rb");
	if (in == NULL)
	{
		return 0;
	}
	FILE *out = fopen(target, "wb");
	unsigned char buffer[64 * 1024];
	int ok = out != NULL;
	while (ok)
	{
		size_t bytes = fread(buffer, 1, sizeof(buffer), in);
		if (SDL_GetAtomicInt(cancel) || ferror(in) || fwrite(buffer, 1, bytes, out) != bytes)
		{
			ok = 0;
			break;
		}
		if (bytes != sizeof(buffer))
		{
			break;
		}
	}
	if (out != NULL && fclose(out) != 0)
	{
		ok = 0;
	}
	fclose(in);
	return ok;
}

static enum ExpandedLngString TrackPatch_Error(SDL_AtomicInt *cancel, enum ExpandedLngString error)
{
	return SDL_GetAtomicInt(cancel) ? LNG_EXPANDED_PATCH_CANCELLED : error;
}

/* Return -1 for unreadable files rather than misidentifying them as changes. */
static int TrackPatch_Different(const char *a, const char *b)
{
	FILE *left = fopen(a, "rb"), *right = fopen(b, "rb");
	int result = -1;
	if (left != NULL && right != NULL)
	{
		unsigned char x[8192], y[8192];
		do
		{
			size_t nx = fread(x, 1, sizeof(x), left), ny = fread(y, 1, sizeof(y), right);
			if (ferror(left) || ferror(right))
			{
				break;
			}
			if (nx != ny || memcmp(x, y, nx) != 0)
			{
				result = 1;
				break;
			}
			if (nx < sizeof(x))
			{
				result = 0;
				break;
			}
		} while (1);
	}
	if (left != NULL) { fclose(left); }
	if (right != NULL) { fclose(right); }
	return result;
}


/* Ends the list line at line, returning the next one or NULL past the last. */
static char *ContentPatch_ListLine(char *line)
{
	char *end = strchr(line, '\n');
	if (end == NULL) { return NULL; }
	*end = '\0';
	if (end > line && end[-1] == '\r') { end[-1] = '\0'; }
	for (char *c = line; *c != '\0'; c++) { if (*c == '\\') { *c = '/'; } }
	return end + 1;
}

static int ContentPatch_MoveEntry(const char *root, const char *from, const char *to)
{
	char source[PATCH_PATH_BYTES], target[PATCH_PATH_BYTES];
	SDL_PathInfo info;
	if (!TrackPatch_Path(source, root, from) || !TrackPatch_Path(target, root, to)) { return 0; }
	/* bigtool lists empty entries without writing them. */
	if (!SDL_GetPathInfo(source, &info)) { return 1; }
	if (SDL_GetPathInfo(target, &info)) { return 0; }
	char *parent = strrchr(target, '/');
	*parent = '\0';
	int created = SDL_CreateDirectory(target);
	*parent = '/';
	return created && SDL_RenamePath(source, target);
}

/* bigtool names entries only when the count is retail. The game reads the BIGFILE
   by index, so a patch that appends entries keeps the retail name of each retail index. */
static int ContentPatch_NameRetailEntries(const char *work)
{
	char originalList[PATCH_PATH_BYTES], patchedList[PATCH_PATH_BYTES], root[PATCH_PATH_BYTES];
	if (!TrackPatch_Path(originalList, work, "original.txt") || !TrackPatch_Path(patchedList, work, "patched.txt") ||
	    !TrackPatch_Path(root, work, "patched")) { return 0; }
	char *original = SDL_LoadFile(originalList, NULL), *patched = SDL_LoadFile(patchedList, NULL);
	int ok = original != NULL && patched != NULL;
	for (char *a = original, *b = patched; ok && a != NULL && b != NULL;)
	{
		char *nextA = ContentPatch_ListLine(a), *nextB = ContentPatch_ListLine(b);
		if (nextA == NULL || nextB == NULL) { break; }
		if (strcmp(a, b) != 0) { ok = ContentPatch_MoveEntry(root, b, a); }
		a = nextA;
		b = nextB;
	}
	SDL_free(original);
	SDL_free(patched);
	return ok;
}


/* A tool under assets/tools; error when it is missing. */
static enum ExpandedLngString PatchExtract_Tool(const char *assets, const char *name, char out[PATCH_PATH_BYTES], enum ExpandedLngString missing)
{
	SDL_PathInfo info;
	if (!TrackPatch_Path(out, assets, name)) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
	return SDL_GetPathInfo(out, &info) && info.type == SDL_PATHTYPE_FILE ? LNG_TRACK_RESULT_OK : missing;
}

#if defined(_WIN32)
static const char s_patchXdelta[] = "tools/xdelta3.exe", s_patchBigtool[] = "tools/bigtool.exe";
#else
static const char s_patchXdelta[] = "tools/xdelta3", s_patchBigtool[] = "tools/bigtool";
#endif

/* Works only on temporary images: copies the retail ROM, applies the patch and
 * extracts both BIGFILEs. */
static enum ExpandedLngString PatchExtract_Images(const char *assets, const char *patch, const char *work,
    SDL_AtomicInt *cancel, SDL_AtomicInt *stage)
{
	char base[PATCH_PATH_BYTES], copy[PATCH_PATH_BYTES], patched[PATCH_PATH_BYTES];
	char originalBig[PATCH_PATH_BYTES], patchedBig[PATCH_PATH_BYTES], tool[PATCH_PATH_BYTES];
	if (!TrackPatch_Path(base, assets, "ctr-u.bin") || !TrackPatch_Path(copy, work, "source.bin") ||
	    !TrackPatch_Path(patched, work, "patched.bin") || !TrackPatch_Path(originalBig, work, "original.big") ||
	    !TrackPatch_Path(patchedBig, work, "patched.big"))
	{
		return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	}
	enum ExpandedLngString error = PatchExtract_Tool(assets, s_patchBigtool, tool, LNG_EXPANDED_PATCH_MISSING_BIGTOOL);
	if (error == LNG_TRACK_RESULT_OK) { error = PatchExtract_Tool(assets, s_patchXdelta, tool, LNG_EXPANDED_PATCH_MISSING_XDELTA); }
	if (error != LNG_TRACK_RESULT_OK) { return error; }
	SDL_SetAtomicInt(stage, NATIVE_CONTENT_PATCH_COPY);
	if (!TrackPatch_Copy(cancel, base, copy)) { return TrackPatch_Error(cancel, LNG_EXPANDED_PATCH_COPY_ROM_FAILED); }
	SDL_SetAtomicInt(stage, NATIVE_CONTENT_PATCH_APPLY);
	const char *decode[] = {tool, "-d", "-s", copy, patch, patched, NULL};
	if (!TrackPatch_Process(cancel, decode)) { return TrackPatch_Error(cancel, LNG_EXPANDED_PATCH_APPLY_FAILED); }
	SDL_SetAtomicInt(stage, NATIVE_CONTENT_PATCH_EXTRACT);
	if (!PatchDisc_ExtractBig(copy, originalBig, cancel) || !PatchDisc_ExtractBig(patched, patchedBig, cancel))
	{
		return TrackPatch_Error(cancel, LNG_EXPANDED_PATCH_EXTRACT_BIGFILE_FAILED);
	}
	return LNG_TRACK_RESULT_OK;
}

/* Runs bigtool on both BIGFILEs; false when either has no named tree. */
static int PatchExtract_Named(const char *assets, const char *work, SDL_AtomicInt *cancel)
{
	char tool[PATCH_PATH_BYTES], originalBig[PATCH_PATH_BYTES], patchedBig[PATCH_PATH_BYTES];
	if (PatchExtract_Tool(assets, s_patchBigtool, tool, LNG_EXPANDED_PATCH_MISSING_BIGTOOL) != LNG_TRACK_RESULT_OK ||
	    !TrackPatch_Path(originalBig, work, "original.big") || !TrackPatch_Path(patchedBig, work, "patched.big"))
	{
		return 0;
	}
	const char *extractOriginal[] = {tool, originalBig, NULL};
	const char *extractPatched[] = {tool, patchedBig, NULL};
	return TrackPatch_Process(cancel, extractOriginal) && TrackPatch_Process(cancel, extractPatched) &&
	       ContentPatch_NameRetailEntries(work);
}

#endif
