#ifndef CTR_NATIVE_CHARACTER_ATTEMPT_APPENDED_ENTRIES_C
#define CTR_NATIVE_CHARACTER_ATTEMPT_APPENDED_ENTRIES_C
/* Attempt: characters added as new BIGFILE entries. Included by native_character_import.c. */

/* Racer models of appended BIGFILE entries: a model's draw header names its detail,
   as "crash_hi", "crash_med" and "crash_low" do in retail. Podium and other models
   have another suffix and are not racing roles. */
enum { APPENDED_MODEL_LIMIT = 100, APPENDED_MODEL_MAX_BYTES = 16 * 1024 * 1024 };

struct CharacterAppendedModel
{
	char path[NATIVE_CHARACTER_PATH_BYTES];
	char name[NATIVE_CHARACTER_MODEL_NAME_BYTES];
	int detail;
	unsigned int entry;
	bool grouped, head;
};

struct CharacterAppendedFiles
{
	char directory[NATIVE_CHARACTER_PATH_BYTES];
	struct CharacterAppendedModel models[APPENDED_MODEL_LIMIT];
	size_t count;
};

static int CharacterAppended_HeaderDetail(const char *header)
{
	const char *suffix = strrchr(header, '_');
	if (suffix == NULL) { return -1; }
	suffix++;
	if (SDL_strncasecmp(suffix, "hi", 2) == 0) { return NATIVE_CHARACTER_MODEL_HI; }
	if (SDL_strncasecmp(suffix, "me", 2) == 0 || SDL_strncasecmp(suffix, "mi", 2) == 0) { return NATIVE_CHARACTER_MODEL_MED; }
	if (SDL_strncasecmp(suffix, "lo", 2) == 0) { return NATIVE_CHARACTER_MODEL_LOW; }
	return -1;
}

static int CharacterAppended_ComparePaths(const void *a, const void *b)
{
	return strcmp(((const struct CharacterAppendedModel *)a)->path, ((const struct CharacterAppendedModel *)b)->path);
}

static SDL_EnumerationResult SDLCALL CharacterAppended_Visit(void *context, const char *directory, const char *file)
{
	struct CharacterAppendedFiles *files = context;
	const char *extension = strrchr(file, '.');
	if (extension == NULL || SDL_strcasecmp(extension, ".ctr") != 0) { return SDL_ENUM_CONTINUE; }
	/* Models past the limit are not read; the characters before them still import. */
	if (files->count == APPENDED_MODEL_LIMIT) { return SDL_ENUM_SUCCESS; }
	if (!CharacterImport_Path(files->models[files->count].path, directory, file)) { return SDL_ENUM_FAILURE; }
	files->models[files->count].grouped = false;
	files->models[files->count].entry = (unsigned int)SDL_strtoul(file, NULL, 10);
	files->count++;
	return SDL_ENUM_CONTINUE;
}

/* Keeps the files that are racing-detail models and not retail ones, in file name order,
   which is the BIGFILE order. */
static enum ExpandedLngString CharacterAppended_Scan(struct CharacterAppendedFiles *files, const char *work,
    const struct CharacterRetailModels *retail, SDL_AtomicInt *cancel)
{
	if (!CharacterImport_Path(files->directory, work, "appended-models")) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
	/* A patch that appends no entries leaves no directory. */
	SDL_PathInfo info;
	if (!SDL_GetPathInfo(files->directory, &info)) { return LNG_RESULT_OK; }
	if (!SDL_EnumerateDirectory(files->directory, CharacterAppended_Visit, files)) { return LNG_EXPANDED_IMPORT_READ_FOLDER_FAILED; }
	qsort(files->models, files->count, sizeof(files->models[0]), CharacterAppended_ComparePaths);
	size_t kept = 0;
	for (size_t i = 0; i < files->count; i++)
	{
		if (SDL_GetAtomicInt(cancel)) { return LNG_EXPANDED_PATCH_CANCELLED; }
		struct CharacterAppendedModel *model = &files->models[i];
		size_t size = 0;
		unsigned char *bytes = SDL_LoadFile(model->path, &size);
		char header[NATIVE_CHARACTER_MODEL_NAME_BYTES];
		bool racer = bytes != NULL && size <= APPENDED_MODEL_MAX_BYTES && NativeCharacterModel_RacerNames(bytes, size, model->name, header);
		SDL_free(bytes);
		/* A patch's podium model is named "<racer>_podium", the 16-byte field cutting the word
		   short, and joins its racer's group as a pose. */
		char *podium = racer ? SDL_strcasestr(model->name, "_podi") : NULL;
		if (podium != NULL) { *podium = '\0'; }
		model->detail = !racer ? -1 : podium != NULL ? NATIVE_CHARACTER_MODEL_PODIUM_WIN : CharacterAppended_HeaderDetail(header);
		if (model->detail < 0 || !CharacterImport_ValidModel(model->path)) { continue; }
		int isRetail = CharacterRetail_IsRetailModel(retail, model->path, cancel);
		if (isRetail < 0) { return SDL_GetAtomicInt(cancel) ? LNG_EXPANDED_PATCH_CANCELLED : LNG_EXPANDED_IMPORT_INVALID_FILES; }
		if (isRetail == 0) { files->models[kept++] = *model; }
	}
	files->count = kept;
	return LNG_RESULT_OK;
}

/* The retail racer whose name the model's contains, longest first ("robotpolar" is polar's),
   else the first racer. Review can change it. */
static int CharacterAppended_GuessBase(const struct NativeCharacterImport *batch, const char *name)
{
	int best = 0;
	size_t bestLength = 0;
	for (size_t slot = 0; slot < batch->slots; slot++)
	{
		struct NativeCharacterRetailSource source = {0};
		size_t length = batch->retail((int)slot, &source) ? strlen(source.fileName) : 0;
		if (length > bestLength && SDL_strcasestr(name, source.fileName) != NULL)
		{
			best = (int)slot;
			bestLength = length;
		}
	}
	return best;
}

/* A group is a character when it has a racing model left; a podium pose alone is not one. */
static bool CharacterAppended_GroupRaces(const struct CharacterAppendedFiles *files, size_t first)
{
	for (size_t i = first; i < files->count; i++)
	{
		if (!files->models[i].grouped && strcmp(files->models[i].name, files->models[first].name) == 0 &&
		    files->models[i].detail < NATIVE_CHARACTER_RACER_DETAILS) { return true; }
	}
	return false;
}

/* Disc entry of a group's first racing model; its podium pose may precede it. */
static int CharacterAppended_GroupEntry(const struct CharacterAppendedFiles *files, size_t first)
{
	for (size_t i = first; i < files->count; i++)
	{
		if (!files->models[i].grouped && strcmp(files->models[i].name, files->models[first].name) == 0 &&
		    files->models[i].detail < NATIVE_CHARACTER_RACER_DETAILS)
		{
			return (int)files->models[i].entry;
		}
	}
	return (int)files->models[first].entry;
}

/* 1 for the first variant of a model name, then 2, 3 ... as the later ones are staged. */
static int CharacterAppended_Variant(const struct CharacterAppendedFiles *files, size_t first)
{
	int variant = 1;
	for (size_t i = 0; i < first; i++)
	{
		variant += files->models[i].head && strcmp(files->models[i].name, files->models[first].name) == 0;
	}
	return variant;
}

/* Podium models follow the order of the patch's characters; -1 when the group has none
   left, as for the later variants of a name. Call before staging the group. */
static int CharacterAppended_PodiumSlot(const struct CharacterAppendedFiles *files, size_t first)
{
	int slot = -1;
	unsigned int entry = 0;
	for (size_t i = 0; i < files->count; i++)
	{
		if (!files->models[i].grouped && files->models[i].detail == NATIVE_CHARACTER_MODEL_PODIUM_WIN &&
		    strcmp(files->models[i].name, files->models[first].name) == 0) { entry = files->models[i].entry; slot = 0; }
	}
	for (size_t i = 0; slot >= 0 && i < files->count; i++)
	{
		slot += files->models[i].detail == NATIVE_CHARACTER_MODEL_PODIUM_WIN && files->models[i].entry < entry;
	}
	return slot;
}

/* A patch's podium model has no role the patch names, so it is staged as
   models/podium.ctr and assigned to every podium role by default. */
static bool CharacterAppended_StagePose(const char *source, const char *models)
{
	char target[NATIVE_CHARACTER_PATH_BYTES];
	size_t size = 0;
	unsigned char *bytes = SDL_LoadFile(source, &size);
	bool ok = bytes != NULL && NativeCharacterModel_MarkPodiumPose(bytes, size) && CharacterImport_Path(target, models, CHARACTER_IMPORT_PODIUM_FILE) &&
	          SDL_SaveFile(target, bytes, size);
	SDL_free(bytes);
	return ok;
}

/* Copies a group's first model of each detail into a package folder; false when it
   cannot be written. A model of a detail the group has already is the next variant's
   (several skins of one racer) and stays for it. */
static bool CharacterAppended_StageGroup(struct CharacterAppendedFiles *files, size_t first, const char *folder)
{
	char models[NATIVE_CHARACTER_PATH_BYTES];
	if (!CharacterImport_Path(models, folder, "models") || !SDL_CreateDirectory(models)) { return false; }
	bool staged[NATIVE_CHARACTER_MODEL_DETAILS] = {false};
	for (size_t i = first; i < files->count; i++)
	{
		struct CharacterAppendedModel *model = &files->models[i];
		if (model->grouped || strcmp(model->name, files->models[first].name) != 0 || staged[model->detail]) { continue; }
		model->grouped = true;
		staged[model->detail] = true;
		char file[32], target[NATIVE_CHARACTER_PATH_BYTES];
		SDL_snprintf(file, sizeof(file), "%s.ctr", NativeCharacterLibrary_ModelKey(model->detail));
		if (model->detail >= NATIVE_CHARACTER_RACER_DETAILS)
		{
			if (!CharacterAppended_StagePose(model->path, models)) { return false; }
		}
		else if (!CharacterImport_Path(target, models, file) || !SDL_CopyFile(model->path, target)) { return false; }
	}
	return true;
}

/* The staging and library folder of a group: its key and the hash of its staged models, so
   characters of another patch that share a model name do not collide. */
static bool CharacterAppended_Directory(char *out, size_t capacity, const char *key, const char *folder, SDL_AtomicInt *cancel)
{
	uint64_t hash = CHARACTER_IMPORT_HASH_SEED;
	char models[NATIVE_CHARACTER_PATH_BYTES], path[NATIVE_CHARACTER_PATH_BYTES];
	if (!CharacterImport_Path(models, folder, "models")) { return false; }
	for (int detail = 0; detail <= NATIVE_CHARACTER_RACER_DETAILS; detail++)
	{
		char file[32];
		SDL_PathInfo info;
		SDL_snprintf(file, sizeof(file), "%s", detail < NATIVE_CHARACTER_RACER_DETAILS ? NativeCharacterLibrary_ModelKey(detail) : CHARACTER_IMPORT_PODIUM_FILE);
		if (detail < NATIVE_CHARACTER_RACER_DETAILS) { SDL_strlcat(file, ".ctr", sizeof(file)); }
		if (!CharacterImport_Path(path, models, file) || !SDL_GetPathInfo(path, &info)) { continue; }
		/* Comparing a model with itself hashes its bytes. */
		if (CharacterImport_Compare(path, path, &hash, cancel) < 0) { return false; }
	}
	return SDL_snprintf(out, capacity, "%s-%016llx", key, (unsigned long long)hash) < (int)capacity;
}

enum ExpandedLngString NativeCharacterImport_DiscoverAppendedEntries(struct NativeCharacterImport *batch,
    const char *work, SDL_AtomicInt *cancel)
{
	if (batch == NULL) { return LNG_EXPANDED_PATCH_READ_PREPARED_FAILED; }
	struct CharacterAppendedFiles *files = calloc(1, sizeof(*files));
	struct CharacterRetailModels retail;
	enum ExpandedLngString error = LNG_EXPANDED_PATCH_READ_PREPARED_FAILED;
	if (files != NULL && CharacterRetail_PrepareRetailModels(&retail, batch, work, cancel))
	{
		error = CharacterAppended_Scan(files, work, &retail, cancel);
		CharacterRetail_FreeRetailModels(&retail);
	}
	else if (SDL_GetAtomicInt(cancel)) { error = LNG_EXPANDED_PATCH_CANCELLED; }
	char groups[NATIVE_CHARACTER_PATH_BYTES];
	if (error == LNG_RESULT_OK && (!CharacterImport_Path(groups, work, "appended-characters") || !SDL_CreateDirectory(groups)))
	{
		error = LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED;
	}
	for (size_t i = 0; error == LNG_RESULT_OK && i < files->count && batch->count < batch->capacity; i++)
	{
		struct CharacterAppendedModel *model = &files->models[i];
		if (model->grouped || !CharacterAppended_GroupRaces(files, i)) { continue; }
		/* Several variants of a name are told apart by their order. */
		int variant = CharacterAppended_Variant(files, i);
		char label[NATIVE_CHARACTER_MODEL_NAME_BYTES + 16], key[NATIVE_CHARACTER_TEXT_BYTES - 32], folder[NATIVE_CHARACTER_PATH_BYTES];
		char directory[NATIVE_CHARACTER_TEXT_BYTES];
		SDL_snprintf(label, sizeof(label), variant > 1 ? "%s %d" : "%s", model->name, variant);
		CharacterImport_Key(key, sizeof(key), label);
		int entry = CharacterAppended_GroupEntry(files, i), voiceSlot = CharacterAppended_PodiumSlot(files, i);
		if (SDL_GetAtomicInt(cancel)) { error = LNG_EXPANDED_PATCH_CANCELLED; }
		else if (key[0] == '\0' || !CharacterImport_Path(folder, groups, key) || !CharacterAppended_StageGroup(files, i, folder))
		{
			error = LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED;
		}
		else
		{
			size_t added = batch->count;
			error = CharacterAppended_Directory(directory, sizeof(directory), key, folder, cancel) ?
			        CharacterFolder_AddPackage(batch, work, folder, label, directory, CharacterAppended_GuessBase(batch, model->name), cancel) :
			        LNG_EXPANDED_IMPORT_INVALID_FILES;
			if (batch->count > added)
			{
				batch->items[added].appended = true;
				batch->items[added].entry = entry;
				batch->items[added].voiceSlot = voiceSlot;
			}
			/* A group that is not a loadable package is not a character. */
			if (error == LNG_EXPANDED_IMPORT_MISSING_FILES || error == LNG_EXPANDED_IMPORT_INVALID_FILES ||
			    error == LNG_EXPANDED_IMPORT_INVALID_METADATA_FILES) { error = LNG_RESULT_OK; }
		}
		model->head = true;
	}
	free(files);
	return error;
}

#endif
