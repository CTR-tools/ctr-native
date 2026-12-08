#ifndef CTR_NATIVE_CHARACTER_ATTEMPT_APPENDED_ENTRIES_C
#define CTR_NATIVE_CHARACTER_ATTEMPT_APPENDED_ENTRIES_C
/* Attempt: characters added as new BIGFILE entries. Included by native_character_import.c. */

/* Racer models of appended BIGFILE entries: a model's draw header names its detail,
   as "crash_hi", "crash_med" and "crash_low" do in retail. Podium and other models
   have another suffix and are not racing roles. */
enum { APPENDED_MODEL_LIMIT = 64, APPENDED_MODEL_MAX_BYTES = 16 * 1024 * 1024 };

struct CharacterImportAppendedModel
{
	char path[NATIVE_CHARACTER_PATH_BYTES];
	char name[NATIVE_CHARACTER_MODEL_NAME_BYTES];
	int detail;
	unsigned int entry;
	bool grouped;
};

struct CharacterImportAppendedFiles
{
	char directory[NATIVE_CHARACTER_PATH_BYTES];
	struct CharacterImportAppendedModel models[APPENDED_MODEL_LIMIT];
	size_t count;
};

static int CharacterImport_HeaderDetail(const char *header)
{
	const char *suffix = strrchr(header, '_');
	if (suffix == NULL) { return -1; }
	suffix++;
	if (SDL_strncasecmp(suffix, "hi", 2) == 0) { return NATIVE_CHARACTER_MODEL_HI; }
	if (SDL_strncasecmp(suffix, "me", 2) == 0 || SDL_strncasecmp(suffix, "mi", 2) == 0) { return NATIVE_CHARACTER_MODEL_MED; }
	if (SDL_strncasecmp(suffix, "lo", 2) == 0) { return NATIVE_CHARACTER_MODEL_LOW; }
	return -1;
}

static int CharacterImport_ComparePaths(const void *a, const void *b)
{
	return strcmp(((const struct CharacterImportAppendedModel *)a)->path, ((const struct CharacterImportAppendedModel *)b)->path);
}

static SDL_EnumerationResult SDLCALL CharacterImport_VisitAppended(void *context, const char *directory, const char *file)
{
	struct CharacterImportAppendedFiles *files = context;
	const char *extension = strrchr(file, '.');
	if (extension == NULL || SDL_strcasecmp(extension, ".ctr") != 0) { return SDL_ENUM_CONTINUE; }
	if (files->count == APPENDED_MODEL_LIMIT || !CharacterImport_Path(files->models[files->count].path, directory, file)) { return SDL_ENUM_FAILURE; }
	files->models[files->count].grouped = false;
	files->models[files->count].entry = (unsigned int)SDL_strtoul(file, NULL, 10);
	files->count++;
	return SDL_ENUM_CONTINUE;
}

/* Keeps the files that are racing-detail models and not retail ones, in file name order,
   which is the BIGFILE order. */
static enum ExpandedLngString CharacterImport_ScanAppended(struct CharacterImportAppendedFiles *files, const char *work,
    const struct CharacterImportRetailModels *retail, SDL_AtomicInt *cancel)
{
	if (!CharacterImport_Path(files->directory, work, "appended-models")) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
	if (!SDL_EnumerateDirectory(files->directory, CharacterImport_VisitAppended, files)) { return LNG_EXPANDED_IMPORT_READ_FOLDER_FAILED; }
	qsort(files->models, files->count, sizeof(files->models[0]), CharacterImport_ComparePaths);
	size_t kept = 0;
	for (size_t i = 0; i < files->count; i++)
	{
		if (SDL_GetAtomicInt(cancel)) { return LNG_EXPANDED_PATCH_CANCELLED; }
		struct CharacterImportAppendedModel *model = &files->models[i];
		size_t size = 0;
		unsigned char *bytes = SDL_LoadFile(model->path, &size);
		char header[NATIVE_CHARACTER_MODEL_NAME_BYTES];
		bool racer = bytes != NULL && size <= APPENDED_MODEL_MAX_BYTES && NativeCharacterModel_RacerNames(bytes, size, model->name, header);
		SDL_free(bytes);
		/* A patch's podium model is named "<racer>_podium", the 16-byte field cutting the word
		   short, and joins its racer's group as a pose. */
		char *podium = racer ? SDL_strcasestr(model->name, "_podi") : NULL;
		if (podium != NULL) { *podium = '\0'; }
		model->detail = !racer ? -1 : podium != NULL ? NATIVE_CHARACTER_MODEL_PODIUM_WIN : CharacterImport_HeaderDetail(header);
		if (model->detail < 0 || !CharacterImport_ValidModel(model->path)) { continue; }
		int isRetail = CharacterImport_IsRetailModel(retail, model->path, cancel);
		if (isRetail < 0) { return SDL_GetAtomicInt(cancel) ? LNG_EXPANDED_PATCH_CANCELLED : LNG_EXPANDED_IMPORT_INVALID_FILES; }
		if (isRetail == 0) { files->models[kept++] = *model; }
	}
	files->count = kept;
	return LNG_TRACK_RESULT_OK;
}

/* The retail racer whose name the model's contains, longest first ("robotpolar" is polar's),
   else the first racer. Review can change it. */
static int CharacterImport_GuessBase(const struct NativeCharacterImport *batch, const char *name)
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

/* A group is a character when it has a racing model; a podium pose alone is not one. */
static bool CharacterImport_GroupRaces(const struct CharacterImportAppendedFiles *files, size_t first)
{
	for (size_t i = first; i < files->count; i++)
	{
		if (strcmp(files->models[i].name, files->models[first].name) == 0 && files->models[i].detail < NATIVE_CHARACTER_RACER_DETAILS) { return true; }
	}
	return false;
}

/* Disc entry of a group's first racing model; its podium pose may precede it. */
static int CharacterImport_GroupEntry(const struct CharacterImportAppendedFiles *files, size_t first)
{
	for (size_t i = first; i < files->count; i++)
	{
		if (strcmp(files->models[i].name, files->models[first].name) == 0 && files->models[i].detail < NATIVE_CHARACTER_RACER_DETAILS)
		{
			return (int)files->models[i].entry;
		}
	}
	return (int)files->models[first].entry;
}

/* Podium models follow the order of the patch's characters; -1 when the group has none. */
static int CharacterImport_PodiumSlot(const struct CharacterImportAppendedFiles *files, size_t first)
{
	int slot = -1;
	unsigned int entry = 0;
	for (size_t i = 0; i < files->count; i++)
	{
		if (files->models[i].detail == NATIVE_CHARACTER_MODEL_PODIUM_WIN && strcmp(files->models[i].name, files->models[first].name) == 0) { entry = files->models[i].entry; slot = 0; }
	}
	for (size_t i = 0; slot >= 0 && i < files->count; i++)
	{
		slot += files->models[i].detail == NATIVE_CHARACTER_MODEL_PODIUM_WIN && files->models[i].entry < entry;
	}
	return slot;
}

/* A patch's podium model has no role the patch names, so it is staged as
   models/podium.ctr and assigned to every podium role by default. */
static bool CharacterImport_StagePose(const char *source, const char *models)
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
   cannot be written. */
static bool CharacterImport_StageGroup(struct CharacterImportAppendedFiles *files, size_t first, const char *folder)
{
	char models[NATIVE_CHARACTER_PATH_BYTES];
	if (!CharacterImport_Path(models, folder, "models") || !SDL_CreateDirectory(models)) { return false; }
	bool staged[NATIVE_CHARACTER_MODEL_DETAILS] = {false};
	for (size_t i = first; i < files->count; i++)
	{
		struct CharacterImportAppendedModel *model = &files->models[i];
		if (model->grouped || strcmp(model->name, files->models[first].name) != 0) { continue; }
		model->grouped = true;
		char file[32], target[NATIVE_CHARACTER_PATH_BYTES];
		SDL_snprintf(file, sizeof(file), "%s.ctr", NativeCharacterLibrary_ModelKey(model->detail));
		if (staged[model->detail]) { continue; }
		staged[model->detail] = true;
		if (model->detail >= NATIVE_CHARACTER_RACER_DETAILS)
		{
			if (!CharacterImport_StagePose(model->path, models)) { return false; }
		}
		else if (!CharacterImport_Path(target, models, file) || !SDL_CopyFile(model->path, target)) { return false; }
	}
	return true;
}

enum ExpandedLngString NativeCharacterImport_DiscoverAppended(struct NativeCharacterImport *batch,
    const char *work, SDL_AtomicInt *cancel)
{
	if (batch == NULL) { return LNG_EXPANDED_PATCH_READ_PREPARED_FAILED; }
	struct CharacterImportAppendedFiles *files = calloc(1, sizeof(*files));
	struct CharacterImportRetailModels retail;
	enum ExpandedLngString error = LNG_EXPANDED_PATCH_READ_PREPARED_FAILED;
	if (files != NULL && CharacterImport_PrepareRetailModels(&retail, batch, work, cancel))
	{
		error = CharacterImport_ScanAppended(files, work, &retail, cancel);
		CharacterImport_FreeRetailModels(&retail);
	}
	else if (SDL_GetAtomicInt(cancel)) { error = LNG_EXPANDED_PATCH_CANCELLED; }
	char groups[NATIVE_CHARACTER_PATH_BYTES];
	if (error == LNG_TRACK_RESULT_OK && (!CharacterImport_Path(groups, work, "appended-characters") || !SDL_CreateDirectory(groups)))
	{
		error = LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED;
	}
	for (size_t i = 0; error == LNG_TRACK_RESULT_OK && i < files->count && batch->count < batch->slots; i++)
	{
		struct CharacterImportAppendedModel *model = &files->models[i];
		char key[NATIVE_CHARACTER_TEXT_BYTES - 32], folder[NATIVE_CHARACTER_PATH_BYTES];
		if (model->grouped || !CharacterImport_GroupRaces(files, i)) { continue; }
		CharacterImport_Key(key, sizeof(key), model->name);
		if (SDL_GetAtomicInt(cancel)) { error = LNG_EXPANDED_PATCH_CANCELLED; }
		else if (key[0] == '\0' || !CharacterImport_Path(folder, groups, key) || !CharacterImport_StageGroup(files, i, folder))
		{
			error = LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED;
		}
		else
		{
			size_t added = batch->count;
			error = CharacterImport_AddPackage(batch, work, folder, model->name, CharacterImport_GuessBase(batch, model->name), cancel);
			if (batch->count > added)
			{
				batch->items[added].appended = true;
				batch->items[added].entry = CharacterImport_GroupEntry(files, i);
				batch->items[added].voiceSlot = CharacterImport_PodiumSlot(files, i);
			}
			/* A group that is not a loadable package is not a character. */
			if (error == LNG_EXPANDED_IMPORT_MISSING_FILES || error == LNG_EXPANDED_IMPORT_INVALID_FILES ||
			    error == LNG_EXPANDED_IMPORT_INVALID_METADATA_FILES) { error = LNG_TRACK_RESULT_OK; }
		}
	}
	free(files);
	return error;
}

#endif
