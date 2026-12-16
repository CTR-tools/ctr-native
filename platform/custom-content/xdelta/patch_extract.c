#ifndef CTR_NATIVE_PATCH_EXTRACT_C
#define CTR_NATIVE_PATCH_EXTRACT_C
/* Produces a patch's temporary images and both BIGFILE extractions under work:
 * source.bin, patched.bin, original.big, patched.big and selected retail files in
 * original/ and patched/. Knows nothing about tracks or characters.
 * Included by native_content_import.c, which defines PATCH_PATH_BYTES. */

/* SDL passes an argv vector directly, including paths containing spaces. Never
 * invoke a command shell for user-selected patch paths. */
static int PatchExtract_Process(SDL_AtomicInt *cancel, const char *const *args)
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

static int PatchExtract_Copy(SDL_AtomicInt *cancel, const char *source, const char *target)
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

/* Return -1 for unreadable files rather than misidentifying them as changes. */
static int PatchExtract_Different(const char *a, const char *b)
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


enum { PATCH_BIG_HEADER_BYTES = 8, PATCH_BIG_ENTRY_BYTES = 8, PATCH_BIG_INDEX_LIMIT = 4096, PATCH_BIG_ENTRY_LIMIT = 64 * 1024 * 1024 };

/* Number of entries in a BIGFILE, or 0 when it is unreadable. */
static unsigned int PatchExtract_BigCount(const char *big)
{
	FILE *in = fopen(big, "rb");
	unsigned char header[PATCH_BIG_HEADER_BYTES];
	unsigned int count = 0;
	if (in != NULL && fread(header, 1, sizeof(header), in) == sizeof(header))
	{
		count = NativeBytes_ReadLE32(header + 4);
	}
	if (in != NULL) { fclose(in); }
	return count <= PATCH_BIG_INDEX_LIMIT ? count : 0;
}

/* A zero-length entry is valid but has no file. Invalid extents are never read. */
static bool PatchExtract_Seek(FILE *in, unsigned index, size_t *size)
{
	unsigned char header[PATCH_BIG_HEADER_BYTES], entry[PATCH_BIG_ENTRY_BYTES];
	if (fseek(in, 0, SEEK_SET) != 0 || fread(header, 1, sizeof(header), in) != sizeof(header)) { return false; }
	unsigned count = NativeBytes_ReadLE32(header + 4);
	if (count > PATCH_BIG_INDEX_LIMIT || index >= count ||
	    fseek(in, PATCH_BIG_HEADER_BYTES + (long)index * PATCH_BIG_ENTRY_BYTES, SEEK_SET) != 0 ||
	    fread(entry, 1, sizeof(entry), in) != sizeof(entry)) { return false; }

	*size = NativeBytes_ReadLE32(entry + 4);
	if (*size == 0) { return true; }
	uint64_t start = (uint64_t)NativeBytes_ReadLE32(entry) * PATCH_DISC_DATA_BYTES;
	if (*size > PATCH_BIG_ENTRY_LIMIT || start > INT32_MAX || fseek(in, 0, SEEK_END) != 0) { return false; }
	long total = ftell(in);
	return total >= 0 && start + *size <= (uint64_t)total && fseek(in, (long)start, SEEK_SET) == 0;
}

static unsigned char *PatchExtract_BigLoad(const char *big, unsigned int index, size_t *size)
{
	FILE *in = fopen(big, "rb");
	*size = 0;
	if (in == NULL) { return NULL; }
	unsigned char *bytes = PatchExtract_Seek(in, index, size) && *size ? SDL_malloc(*size) : NULL;
	if (bytes != NULL && fread(bytes, 1, *size, in) != *size)
	{
		SDL_free(bytes);
		bytes = NULL;
	}
	fclose(in);
	if (bytes == NULL) { *size = 0; }
	return bytes;
}

static int PatchExtract_BigEntry(const char *big, unsigned int index, const char *output)
{
	size_t size;
	unsigned char *bytes = PatchExtract_BigLoad(big, index, &size);
	if (bytes == NULL) { return 0; }
	FILE *out = fopen(output, "wb");
	int ok = out != NULL && fwrite(bytes, 1, size, out) == size;
	if (out != NULL && fclose(out) != 0) { ok = 0; }
	SDL_free(bytes);
	return ok;
}

#if defined(_WIN32)
static const char s_patchXdelta[] = "tools/xdelta3.exe";
#else
static const char s_patchXdelta[] = "tools/xdelta3";
#endif

/* Works only on temporary images: copies the retail ROM, applies the patch and
 * extracts both BIGFILEs. */
static enum ExpandedLngString PatchExtract_Images(const char *assets, const char *patch, const char *work,
    SDL_AtomicInt *cancel, struct ContentImportProgress *progress)
{
	char base[PATCH_PATH_BYTES], copy[PATCH_PATH_BYTES], patched[PATCH_PATH_BYTES];
	char originalBig[PATCH_PATH_BYTES], patchedBig[PATCH_PATH_BYTES], tool[PATCH_PATH_BYTES];
	if (!ContentImport_Path(tool, assets, s_patchXdelta) || !ContentImport_Path(base, assets, "ctr-u.bin") || !ContentImport_Path(copy, work, "source.bin") ||
	    !ContentImport_Path(patched, work, "patched.bin") || !ContentImport_Path(originalBig, work, "original.big") ||
	    !ContentImport_Path(patchedBig, work, "patched.big"))
	{
		return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	}
	SDL_PathInfo info;
	if (!SDL_GetPathInfo(tool, &info) || info.type != SDL_PATHTYPE_FILE) { return LNG_EXPANDED_PATCH_MISSING_XDELTA; }
	ContentImportProgress_Stage(progress, NATIVE_CONTENT_IMPORT_COPY);
	if (!PatchExtract_Copy(cancel, base, copy)) { return ContentImport_Error(cancel, LNG_EXPANDED_PATCH_COPY_ROM_FAILED); }
	ContentImportProgress_Stage(progress, NATIVE_CONTENT_IMPORT_APPLY);
	const char *decode[] = {tool, "-d", "-s", copy, patch, patched, NULL};
	if (!PatchExtract_Process(cancel, decode)) { return ContentImport_Error(cancel, LNG_EXPANDED_PATCH_APPLY_FAILED); }
	ContentImportProgress_Stage(progress, NATIVE_CONTENT_IMPORT_EXTRACT);
	if (!PatchDisc_ExtractBig(copy, originalBig, cancel) || !PatchDisc_ExtractBig(patched, patchedBig, cancel))
	{
		return ContentImport_Error(cancel, LNG_EXPANDED_PATCH_EXTRACT_BIGFILE_FAILED);
	}
	return LNG_RESULT_OK;
}

#endif
