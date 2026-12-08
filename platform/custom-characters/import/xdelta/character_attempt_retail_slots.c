#ifndef CTR_NATIVE_CHARACTER_ATTEMPT_RETAIL_SLOTS_C
#define CTR_NATIVE_CHARACTER_ATTEMPT_RETAIL_SLOTS_C
/* Attempt: characters of the retail slots a patch changed. Included by native_character_import.c. */

/* Whether the patch changed what a retail model draws, from character_collect_textures.c. */
struct TextureRetail;
static struct TextureRetail *TextureRetail_Open(const char *work);
static bool TextureRetail_Retextured(const struct TextureRetail *retail, const char *modelPath, uint64_t *hash);
static void TextureRetail_Close(struct TextureRetail *retail);

/* The patched display name, when it differs from retail and is valid manifest text. */
static const char *CharacterRetail_CustomText(const struct CharacterImportText *text, int index)
{
	const char *original = NativeLanguageDisc_TextString(text->original, (u32)text->originalSize, index);
	const char *patched = NativeLanguageDisc_TextString(text->patched, (u32)text->patchedSize, index);
	return original != NULL && patched != NULL && strcmp(original, patched) != 0 &&
	       NativeIni_ValidText(patched, NATIVE_CHARACTER_TEXT_BYTES, false) ? patched : NULL;
}

/* CTR-tools file of a model role for one side ("original" or "patched") of the patch. */
static bool CharacterRetail_SourcePath(char *out, const char *work, const char *side, const char *slot, int role)
{
	static const char *const podiumDirectories[] = {"trophy_win", "trophy_win", "trophy_lose", "trophy_lose"};
	static const char *const podiumSuffixes[] = {"dance", "dance2", "lose", "lose2"};
	char relative[160];
	if (role < NATIVE_CHARACTER_RACER_DETAILS)
	{
		SDL_snprintf(relative, sizeof(relative), "%s/models/racers/%s/%s.ctr", side, NativeCharacterLibrary_ModelKey(role), slot);
	}
	else
	{
		int pose = role - NATIVE_CHARACTER_RACER_DETAILS;
		SDL_snprintf(relative, sizeof(relative), "%s/models/%s/%s%s.ctr", side, podiumDirectories[pose], slot, podiumSuffixes[pose]);
	}
	return CharacterImport_Path(out, work, relative);
}

/* Podium poses draw from the cutscene VRAM pages; poses of a patch that retextures
   them are not imported. Unreadable pages count as changed. */
static bool CharacterRetail_PodiumTexturesChanged(const char *work, SDL_AtomicInt *cancel)
{
	static const char *const pages[] = {"models/cutscenes1.vrm", "models/cutscenes2.vrm"};
	for (size_t i = 0; i < SDL_arraysize(pages); i++)
	{
		char relative[64], original[NATIVE_CHARACTER_PATH_BYTES], patched[NATIVE_CHARACTER_PATH_BYTES];
		uint64_t unused = 0;
		SDL_snprintf(relative, sizeof(relative), "original/%s", pages[i]);
		if (!CharacterImport_Path(original, work, relative)) { return true; }
		SDL_snprintf(relative, sizeof(relative), "patched/%s", pages[i]);
		if (!CharacterImport_Path(patched, work, relative) || CharacterImport_Compare(original, patched, &unused, cancel) != 0)
		{
			return true;
		}
	}
	return false;
}

/* The file already imported for an earlier role with the same bytes, so identical
   variants share one copy. */
static const char *CharacterRetail_SharedModel(const struct NativeCharacterMetadata *metadata, const bool *changed,
    char (*sources)[NATIVE_CHARACTER_PATH_BYTES], int detail, SDL_AtomicInt *cancel)
{
	for (int earlier = 0; earlier < detail; earlier++)
	{
		uint64_t unused = 0;
		if (changed[earlier] && CharacterImport_Compare(sources[earlier], sources[detail], &unused, cancel) == 0)
		{
			return metadata->models[earlier];
		}
	}
	return NULL;
}

/* Every retail model in the original extraction, of any character and role. Patches
   can write retail bytes into a role they did not replace, possibly another
   character's or detail's, so only models equal to none of these are imported. */
struct CharacterRetailModel
{
	char path[NATIVE_CHARACTER_PATH_BYTES];
	uint64_t size, hash;
};

struct CharacterRetailModels
{
	struct CharacterRetailModel *models;
	size_t count;
};

/* Size and FNV-1a hash of a file; false when it cannot be read or the import is cancelled. */
static bool CharacterRetail_Fingerprint(const char *path, uint64_t *size, uint64_t *hash, SDL_AtomicInt *cancel)
{
	FILE *file = fopen(path, "rb");
	if (file == NULL) { return false; }
	unsigned char bytes[8192];
	bool ok = true;
	*size = 0;
	*hash = CHARACTER_IMPORT_HASH_SEED;
	for (size_t n = sizeof(bytes); ok && n == sizeof(bytes);)
	{
		n = fread(bytes, 1, sizeof(bytes), file);
		ok = !ferror(file) && !SDL_GetAtomicInt(cancel);
		*size += n;
		for (size_t i = 0; i < n; i++) { *hash = CharacterImport_HashByte(*hash, bytes[i]); }
	}
	fclose(file);
	return ok;
}

static void CharacterRetail_FreeRetailModels(struct CharacterRetailModels *retail)
{
	free(retail->models);
	*retail = (struct CharacterRetailModels){0};
}

/* Roles the extraction lacks, such as podium poses, are skipped. */
static bool CharacterRetail_PrepareRetailModels(struct CharacterRetailModels *retail, const struct NativeCharacterImport *batch,
    const char *work, SDL_AtomicInt *cancel)
{
	*retail = (struct CharacterRetailModels){0};
	retail->models = malloc(batch->slots * NATIVE_CHARACTER_MODEL_DETAILS * sizeof(*retail->models));
	if (retail->models == NULL) { return false; }
	for (size_t slot = 0; slot < batch->slots; slot++)
	{
		struct NativeCharacterRetailSource source = {0};
		if (!batch->retail((int)slot, &source)) { return false; }
		for (int role = 0; role < NATIVE_CHARACTER_MODEL_DETAILS; role++)
		{
			struct CharacterRetailModel *model = &retail->models[retail->count];
			if (!CharacterRetail_SourcePath(model->path, work, "original", source.fileName, role)) { return false; }
			if (CharacterRetail_Fingerprint(model->path, &model->size, &model->hash, cancel)) { retail->count++; }
			if (SDL_GetAtomicInt(cancel)) { return false; }
		}
	}
	return true;
}

/* 1 when the file equals a retail model, 0 when not, -1 when unreadable or cancelled. */
static int CharacterRetail_IsRetailModel(const struct CharacterRetailModels *retail, const char *path, SDL_AtomicInt *cancel)
{
	uint64_t size, hash;
	if (!CharacterRetail_Fingerprint(path, &size, &hash, cancel)) { return -1; }
	for (size_t i = 0; i < retail->count; i++)
	{
		const struct CharacterRetailModel *model = &retail->models[i];
		uint64_t unused = 0;
		if (model->size == size && model->hash == hash && CharacterImport_Compare(model->path, path, &unused, cancel) == 0)
		{
			return 1;
		}
	}
	return SDL_GetAtomicInt(cancel) ? -1 : 0;
}

static enum ExpandedLngString CharacterRetail_DiscoverSlots(struct NativeCharacterImport *batch, const char *work, const char *name,
    const struct CharacterImportText *text, const struct CharacterRetailModels *retail, const struct TextureRetail *textures,
    SDL_AtomicInt *cancel)
{
	char prepared[NATIVE_CHARACTER_PATH_BYTES];
	if (!CharacterImport_Path(prepared, work, "characters") || !SDL_CreateDirectory(prepared))
	{
		return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED;
	}
	int roles = CharacterRetail_PodiumTexturesChanged(work, cancel) ? NATIVE_CHARACTER_RACER_DETAILS : NATIVE_CHARACTER_MODEL_DETAILS;
	if (SDL_GetAtomicInt(cancel)) { return LNG_EXPANDED_PATCH_CANCELLED; }
	for (size_t slot = 0; slot < batch->slots; slot++)
	{
		struct NativeCharacterRetailSource source = {0};
		if (!batch->retail((int)slot, &source)) { return LNG_EXPANDED_PATCH_READ_PREPARED_FAILED; }
		const char *slotName = source.fileName;
		bool changed[NATIVE_CHARACTER_MODEL_DETAILS] = {false};
		char sources[NATIVE_CHARACTER_MODEL_DETAILS][NATIVE_CHARACTER_PATH_BYTES];
		/* The slot keeps identities distinct when custom short names collide. */
		uint64_t hash = CharacterImport_HashByte(CHARACTER_IMPORT_HASH_SEED, (unsigned int)slot);
		bool any = false;
		for (int detail = 0; detail < roles; detail++)
		{
			if (SDL_GetAtomicInt(cancel)) { return LNG_EXPANDED_PATCH_CANCELLED; }
			char original[NATIVE_CHARACTER_PATH_BYTES];
			if (!CharacterRetail_SourcePath(original, work, "original", slotName, detail) ||
			    !CharacterRetail_SourcePath(sources[detail], work, "patched", slotName, detail))
			{
				return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
			}
			/* Podium poses are optional extraction results; racing models are required. */
			SDL_PathInfo info;
			if (detail >= NATIVE_CHARACTER_RACER_DETAILS && (!SDL_GetPathInfo(original, &info) || !SDL_GetPathInfo(sources[detail], &info)))
			{
				continue;
			}
			/* Include the role even when two variants have identical bytes. */
			hash = CharacterImport_HashByte(hash, (unsigned int)detail);
			int different = CharacterImport_Compare(original, sources[detail], &hash, cancel);
			int retailModel = different > 0 ? CharacterRetail_IsRetailModel(retail, sources[detail], cancel) : 1;
			if (SDL_GetAtomicInt(cancel)) { return LNG_EXPANDED_PATCH_CANCELLED; }
			if (different < 0 || retailModel < 0) { return LNG_EXPANDED_IMPORT_INVALID_FILES; }
			/* A racing model equal to the retail one still counts when it is drawn with other texels. */
			bool retextured = different == 0 && detail < NATIVE_CHARACTER_RACER_DETAILS && TextureRetail_Retextured(textures, sources[detail], &hash);
			// A changed model the game cannot load keeps its fallback rather than failing
			changed[detail] = (retailModel == 0 || retextured) && CharacterImport_ValidModel(sources[detail]);
			any = any || changed[detail];
		}
		/* A slot whose models all equal retail ones is not a custom character. */
		if (!any) { continue; }
		struct CharacterImportItem *item = &batch->items[batch->count];
		struct NativeCharacterMetadata *metadata = &item->candidate.metadata;
		const char *customName = CharacterRetail_CustomText(text, source.longName);
		const char *customShort = CharacterRetail_CustomText(text, source.shortName);
		/* Leaves room for the "xdelta:" prefix and the ":<hash>" suffix in the identity. */
		char key[NATIVE_CHARACTER_TEXT_BYTES - 32] = "";
		if (customShort != NULL) { CharacterImport_Key(key, sizeof(key), customShort); }
		if (key[0] == '\0') { SDL_strlcpy(key, slotName, sizeof(key)); }
		char directoryName[NATIVE_CHARACTER_TEXT_BYTES];
		SDL_snprintf(directoryName, sizeof(directoryName), "%s-%016llx", key, (unsigned long long)hash);
		if (!CharacterImport_Path(metadata->directory, prepared, directoryName) || !SDL_CreateDirectory(metadata->directory))
		{
			return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED;
		}
		SDL_snprintf(metadata->identity, sizeof(metadata->identity), "xdelta:%s:%016llx", key, (unsigned long long)hash);
		if (customName != NULL) { SDL_strlcpy(metadata->name, customName, sizeof(metadata->name)); }
		else { SDL_snprintf(metadata->name, sizeof(metadata->name), "%s %s", name, slotName); }
		if (customShort != NULL) { SDL_strlcpy(metadata->shortName, customShort, sizeof(metadata->shortName)); }
		SDL_strlcpy(metadata->base, slotName, sizeof(metadata->base));
		if (source.mask != NULL) { SDL_strlcpy(metadata->mask, source.mask, sizeof(metadata->mask)); }
		if (source.engine != NULL) { SDL_strlcpy(metadata->engine, source.engine, sizeof(metadata->engine)); }
		char modelsDirectory[NATIVE_CHARACTER_PATH_BYTES];
		if (!CharacterImport_Path(modelsDirectory, metadata->directory, "models") || !SDL_CreateDirectory(modelsDirectory))
		{
			return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED;
		}
		const char *best = NULL;
		for (int detail = 0; detail < NATIVE_CHARACTER_MODEL_DETAILS; detail++)
		{
			if (!changed[detail]) { continue; }
			const char *shared = CharacterRetail_SharedModel(metadata, changed, sources, detail, cancel);
			if (SDL_GetAtomicInt(cancel)) { return LNG_EXPANDED_PATCH_CANCELLED; }
			if (shared != NULL)
			{
				SDL_strlcpy(metadata->models[detail], shared, NATIVE_CHARACTER_PATH_BYTES);
			}
			else
			{
				char file[32];
				SDL_snprintf(file, sizeof(file), "%s.ctr", NativeCharacterLibrary_ModelKey(detail));
				if (!CharacterImport_Path(metadata->models[detail], modelsDirectory, file) ||
				    !SDL_CopyFile(sources[detail], metadata->models[detail]))
				{
					return LNG_EXPANDED_IMPORT_INVALID_FILES;
				}
			}
			if (best == NULL && detail < NATIVE_CHARACTER_RACER_DETAILS) { best = metadata->models[detail]; }
		}
		/* Racing details run from highest quality; unchanged ones reuse the best imported model,
		   never the retail fallback. Unchanged podium poses stay empty and show the HI model. */
		for (int detail = 0; best != NULL && detail < NATIVE_CHARACTER_RACER_DETAILS; detail++)
		{
			if (!changed[detail]) { SDL_strlcpy(metadata->models[detail], best, NATIVE_CHARACTER_PATH_BYTES); }
		}
		if (!NativeCharacterLibrary_WriteImportManifest(metadata)) { return LNG_EXPANDED_PATCH_WRITE_METADATA_FAILED; }
		item->candidate.included = true;
		item->candidate.sourceID = (int)slot;
		batch->count++;
	}
	return LNG_RESULT_OK;
}

enum ExpandedLngString NativeCharacterImport_DiscoverRetailSlots(struct NativeCharacterImport *batch,
    const char *work, const char *name, SDL_AtomicInt *cancel)
{
	if (batch == NULL || batch->count != 0) { return LNG_EXPANDED_PATCH_READ_PREPARED_FAILED; }
	struct CharacterImportText text = {0};
	char path[NATIVE_CHARACTER_PATH_BYTES];
	if (CharacterImport_Path(path, work, "original/lang/en.lng")) { text.original = SDL_LoadFile(path, &text.originalSize); }
	if (CharacterImport_Path(path, work, "patched/lang/en.lng")) { text.patched = SDL_LoadFile(path, &text.patchedSize); }
	struct CharacterRetailModels retail;
	enum ExpandedLngString result = LNG_EXPANDED_PATCH_READ_PREPARED_FAILED;
	if (CharacterRetail_PrepareRetailModels(&retail, batch, work, cancel))
	{
		struct TextureRetail *textures = TextureRetail_Open(work);
		result = CharacterRetail_DiscoverSlots(batch, work, name, &text, &retail, textures, cancel);
		TextureRetail_Close(textures);
	}
	else if (SDL_GetAtomicInt(cancel))
	{
		result = LNG_EXPANDED_PATCH_CANCELLED;
	}
	CharacterRetail_FreeRetailModels(&retail);
	SDL_free(text.original);
	SDL_free(text.patched);
	return result;
}

#endif
