#ifndef CTR_NATIVE_CHARACTER_ATTEMPT_FOLDER_C
#define CTR_NATIVE_CHARACTER_ATTEMPT_FOLDER_C
/* Attempt: a character package folder chosen by the user. Included by native_character_import.c. */

/* Package copies only hold ordinary files and directories, within these bounds. */
enum { FOLDER_IMPORT_MAX_DEPTH = 4, FOLDER_IMPORT_MAX_FILES = 256, FOLDER_IMPORT_MAX_BYTES = 64 * 1024 * 1024 };

struct CharacterFolderCopy
{
	const char *target;
	int depth, files;
	Sint64 bytes;
	SDL_AtomicInt *cancel;
	enum ExpandedLngString error;
};

static bool CharacterFolder_CopyTree(const char *source, const char *target, int depth, struct CharacterFolderCopy *copy);

static SDL_EnumerationResult SDLCALL CharacterFolder_CopyEntry(void *context, const char *directory, const char *name)
{
	struct CharacterFolderCopy *copy = context;
	char from[NATIVE_CHARACTER_PATH_BYTES], to[NATIVE_CHARACTER_PATH_BYTES];
	SDL_PathInfo info;
	if (SDL_GetAtomicInt(copy->cancel)) { copy->error = LNG_EXPANDED_PATCH_CANCELLED; return SDL_ENUM_FAILURE; }
	if (!CharacterImport_Path(from, directory, name) || !CharacterImport_Path(to, copy->target, name))
	{
		copy->error = LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
		return SDL_ENUM_FAILURE;
	}
	if (!SDL_GetPathInfo(from, &info)) { copy->error = LNG_EXPANDED_IMPORT_READ_FOLDER_FAILED; return SDL_ENUM_FAILURE; }
	if (info.type == SDL_PATHTYPE_DIRECTORY)
	{
		const char *parent = copy->target;
		int depth = copy->depth;
		bool ok = CharacterFolder_CopyTree(from, to, depth + 1, copy);
		copy->target = parent;
		copy->depth = depth;
		return ok ? SDL_ENUM_CONTINUE : SDL_ENUM_FAILURE;
	}
	if (info.type != SDL_PATHTYPE_FILE) { return SDL_ENUM_CONTINUE; }
	copy->bytes += (Sint64)info.size;
	if (++copy->files > FOLDER_IMPORT_MAX_FILES || copy->bytes > FOLDER_IMPORT_MAX_BYTES)
	{
		copy->error = LNG_EXPANDED_IMPORT_INVALID_SOURCE;
		return SDL_ENUM_FAILURE;
	}
	if (!SDL_CopyFile(from, to)) { copy->error = LNG_EXPANDED_IMPORT_COPY_FAILED; return SDL_ENUM_FAILURE; }
	return SDL_ENUM_CONTINUE;
}

static bool CharacterFolder_CopyTree(const char *source, const char *target, int depth, struct CharacterFolderCopy *copy)
{
	if (depth > FOLDER_IMPORT_MAX_DEPTH) { copy->error = LNG_EXPANDED_IMPORT_INVALID_SOURCE; return false; }
	if (!SDL_CreateDirectory(target)) { copy->error = LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED; return false; }
	copy->target = target;
	copy->depth = depth;
	if (SDL_EnumerateDirectory(source, CharacterFolder_CopyEntry, copy)) { return true; }
	if (copy->error == LNG_RESULT_OK) { copy->error = LNG_EXPANDED_IMPORT_READ_FOLDER_FAILED; }
	return false;
}

/* The package's models/ directory holds at least one valid model, and every model
   its manifest names is valid. */
static enum ExpandedLngString CharacterFolder_ValidatePackage(const struct NativeCharacterMetadata *metadata)
{
	static const char modelsDirectory[] = "models/";
	struct NativeCharacterModels *models = NativeCharacterLibrary_ScanModels(metadata);
	bool found = false;
	for (size_t i = 0; !found && i < NativeCharacterModels_Count(models); i++)
	{
		const char *relative = NativeCharacterModels_Get(models, i);
		char path[NATIVE_CHARACTER_PATH_BYTES];
		found = SDL_strncasecmp(relative, modelsDirectory, sizeof(modelsDirectory) - 1) == 0 &&
		        CharacterImport_Path(path, metadata->directory, relative) && CharacterImport_ValidModel(path);
	}
	NativeCharacterModels_Free(models);
	if (!found) { return LNG_EXPANDED_IMPORT_MISSING_FILES; }
	for (int detail = 0; detail < NATIVE_CHARACTER_MODEL_DETAILS; detail++)
	{
		const char *model = NativeCharacterLibrary_ModelPath(metadata, detail);
		if (model != NULL && !CharacterImport_ValidModel(model)) { return LNG_EXPANDED_IMPORT_INVALID_FILES; }
	}
	return LNG_RESULT_OK;
}

/* Assigns models/<role>.ctr files to their roles; without any racer role, the first
   racer model is HI. Missing racer details reuse the best one, as Xdelta imports do. */
static void CharacterFolder_DefaultModels(struct NativeCharacterMetadata *metadata)
{
	static const char modelsDirectory[] = "models/";
	struct NativeCharacterModels *models = NativeCharacterLibrary_ScanModels(metadata);
	const char *first = NULL;
	for (size_t i = 0; i < NativeCharacterModels_Count(models); i++)
	{
		const char *relative = NativeCharacterModels_Get(models, i);
		char path[NATIVE_CHARACTER_PATH_BYTES];
		if (SDL_strncasecmp(relative, modelsDirectory, sizeof(modelsDirectory) - 1) != 0 ||
		    !CharacterImport_Path(path, metadata->directory, relative) || !CharacterImport_ValidModel(path)) { continue; }
		const char *file = relative + sizeof(modelsDirectory) - 1;
		if (first == NULL && !NativeCharacterModels_IsPodium(models, i)) { first = relative; }
		for (int detail = 0; detail < NATIVE_CHARACTER_MODEL_DETAILS; detail++)
		{
			char expected[32];
			SDL_snprintf(expected, sizeof(expected), "%s.ctr", NativeCharacterLibrary_ModelKey(detail));
			/* Assignment refuses a podium pose for a racer role and vice versa. */
			if (SDL_strcasecmp(file, expected) == 0) { NativeCharacterLibrary_AssignModel(metadata, detail, relative); }
		}
		if (SDL_strcasecmp(file, CHARACTER_IMPORT_PODIUM_FILE) == 0)
		{
			for (int detail = NATIVE_CHARACTER_RACER_DETAILS; detail < NATIVE_CHARACTER_MODEL_DETAILS; detail++)
			{
				NativeCharacterLibrary_AssignModel(metadata, detail, relative);
			}
		}
	}
	const char *best = NULL;
	for (int detail = 0; best == NULL && detail < NATIVE_CHARACTER_RACER_DETAILS; detail++)
	{
		best = NativeCharacterLibrary_ModelPath(metadata, detail);
	}
	if (best == NULL && first != NULL && NativeCharacterLibrary_AssignModel(metadata, NATIVE_CHARACTER_MODEL_HI, first))
	{
		best = NativeCharacterLibrary_ModelPath(metadata, NATIVE_CHARACTER_MODEL_HI);
	}
	for (int detail = 0; best != NULL && detail < NATIVE_CHARACTER_RACER_DETAILS; detail++)
	{
		if (NativeCharacterLibrary_ModelPath(metadata, detail) == NULL) { SDL_strlcpy(metadata->models[detail], best, NATIVE_CHARACTER_PATH_BYTES); }
	}
	NativeCharacterModels_Free(models);
}

/* Voices at the paths imports write: audio/<key>.sfx for short ones, audio/<key>.xa for lines. */
static void CharacterFolder_DefaultVoices(struct NativeCharacterMetadata *metadata)
{
	for (int i = 0; i < NATIVE_CHARACTER_SHORT_VOICES + NATIVE_CHARACTER_XA_VOICES; i++)
	{
		bool xa = i >= NATIVE_CHARACTER_SHORT_VOICES;
		int index = xa ? i - NATIVE_CHARACTER_SHORT_VOICES : i;
		char *target = xa ? metadata->xaVoices[index] : metadata->shortVoices[index];
		char relative[64], path[NATIVE_CHARACTER_PATH_BYTES];
		SDL_PathInfo info;
		SDL_snprintf(relative, sizeof(relative), "audio/%s.%s", NativeCharacterLibrary_VoiceKey(index, xa), xa ? "xa" : "sfx");
		if (CharacterImport_Path(path, metadata->directory, relative) && SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE)
		{
			SDL_strlcpy(target, path, NATIVE_CHARACTER_PATH_BYTES);
		}
	}
}

/* Metadata for a package without character.ini, edited in review like an Xdelta
   candidate: the folder name, the first retail base, and an identity from the
   folder name and the HI model's bytes. */
static enum ExpandedLngString CharacterFolder_DefaultPackage(const struct NativeCharacterImport *batch,
    struct NativeCharacterMetadata *metadata, const char *staged, const char *name, int baseSlot, SDL_AtomicInt *cancel)
{
	struct NativeCharacterRetailSource source = {0};
	memset(metadata, 0, sizeof(*metadata));
	if (!batch->retail(baseSlot, &source) || SDL_strlcpy(metadata->directory, staged, sizeof(metadata->directory)) >= sizeof(metadata->directory))
	{
		return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	}
	CharacterFolder_DefaultModels(metadata);
	CharacterFolder_DefaultVoices(metadata);
	const char *hi = NativeCharacterLibrary_ModelPath(metadata, NATIVE_CHARACTER_MODEL_HI);
	if (hi == NULL) { return LNG_EXPANDED_IMPORT_MISSING_FILES; }
	bool validName = NativeIni_ValidText(name, NATIVE_CHARACTER_TEXT_BYTES, false);
	SDL_strlcpy(metadata->name, validName ? name : source.fileName, sizeof(metadata->name));
	SDL_strlcpy(metadata->base, source.fileName, sizeof(metadata->base));
	if (source.mask != NULL) { SDL_strlcpy(metadata->mask, source.mask, sizeof(metadata->mask)); }
	if (source.engine != NULL) { SDL_strlcpy(metadata->engine, source.engine, sizeof(metadata->engine)); }
	char key[NATIVE_CHARACTER_TEXT_BYTES - 32];
	CharacterImport_Key(key, sizeof(key), metadata->name);
	if (key[0] == '\0') { SDL_strlcpy(key, source.fileName, sizeof(key)); }
	uint64_t hash = CHARACTER_IMPORT_HASH_SEED;
	for (const char *c = key; *c != '\0'; c++) { hash = CharacterImport_HashByte(hash, (unsigned char)*c); }
	/* Comparing the model with itself hashes its bytes. */
	if (CharacterImport_Compare(hi, hi, &hash, cancel) < 0) { return LNG_EXPANDED_IMPORT_INVALID_FILES; }
	SDL_snprintf(metadata->identity, sizeof(metadata->identity), "folder:%s:%016llx", key, (unsigned long long)hash);
	char pixels[NATIVE_CHARACTER_PATH_BYTES], palette[NATIVE_CHARACTER_PATH_BYTES];
	SDL_PathInfo info;
	if (CharacterImport_Path(pixels, staged, "icon/pixels.bin") && CharacterImport_Path(palette, staged, "icon/palette.bin") &&
	    SDL_GetPathInfo(pixels, &info) && SDL_GetPathInfo(palette, &info))
	{
		SDL_strlcpy(metadata->iconPixels, pixels, sizeof(metadata->iconPixels));
		SDL_strlcpy(metadata->iconClut, palette, sizeof(metadata->iconClut));
	}
	return NativeCharacterLibrary_WriteImportManifest(metadata) ? LNG_RESULT_OK : LNG_EXPANDED_PATCH_WRITE_METADATA_FAILED;
}

/* Stages the package at source as a candidate in the staging folder `directory`, which
   becomes its library folder; a package without character.ini starts from the retail
   racer in baseSlot. */
static enum ExpandedLngString CharacterFolder_AddPackage(struct NativeCharacterImport *batch,
    const char *work, const char *source, const char *name, const char *directory, int baseSlot, SDL_AtomicInt *cancel)
{
	if (batch == NULL || batch->count >= batch->capacity) { return LNG_EXPANDED_PATCH_READ_PREPARED_FAILED; }
	char prepared[NATIVE_CHARACTER_PATH_BYTES], staged[NATIVE_CHARACTER_PATH_BYTES];
	if (!CharacterImport_Path(prepared, work, "characters") || !CharacterImport_Path(staged, prepared, directory))
	{
		return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	}
	if (!SDL_CreateDirectory(prepared)) { return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED; }
	struct CharacterFolderCopy copy = {.cancel = cancel, .error = LNG_RESULT_OK};
	if (!CharacterFolder_CopyTree(source, staged, 0, &copy)) { return copy.error; }
	struct CharacterImportItem *item = &batch->items[batch->count];
	char manifest[NATIVE_CHARACTER_PATH_BYTES];
	SDL_PathInfo info;
	if (!CharacterImport_Path(manifest, staged, "character.ini")) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
	enum ExpandedLngString error = LNG_RESULT_OK;
	if (!SDL_GetPathInfo(manifest, &info))
	{
		error = CharacterFolder_DefaultPackage(batch, &item->candidate.metadata, staged, name, baseSlot, cancel);
	}
	else if (!NativeCharacterLibrary_ReadMetadata(staged, &item->candidate.metadata))
	{
		error = LNG_EXPANDED_IMPORT_INVALID_METADATA_FILES;
	}
	if (error == LNG_RESULT_OK) { error = CharacterFolder_ValidatePackage(&item->candidate.metadata); }
	if (error != LNG_RESULT_OK) { return error; }
	item->candidate.included = true;
	item->candidate.sourceID = NATIVE_CHARACTER_IMPORT_NO_SOURCE;
	batch->count++;
	return LNG_RESULT_OK;
}

enum ExpandedLngString NativeCharacterImport_AddFolder(struct NativeCharacterImport *batch,
    const char *work, const char *source, const char *name, SDL_AtomicInt *cancel)
{
	return CharacterFolder_AddPackage(batch, work, source, name, name, 0, cancel);
}

#endif
