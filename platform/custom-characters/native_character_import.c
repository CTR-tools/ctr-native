#include <platform/custom-characters/native_character_import.h>
#include <platform/custom-characters/native_character_model.h>
#include <platform/native_external_file.h>
#include <platform/native_ini.h>
#include <platform/text/native_language_disc.h>
#include <SDL3/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct CharacterImportItem
{
	struct NativeCharacterImportCandidate candidate;
	char target[NATIVE_CHARACTER_PATH_BYTES];
	bool published;
	/* Disc entry of the model of a character the patch appended to its BIGFILE. */
	bool appended;
	int entry;
	/* Position of its podium model among the patch's, which is its voice block; -1 without one. */
	int voiceSlot;
};

/* Source slots are retail IDs. A slot only groups changed variants; the user may
   choose a different retail fallback in review, validated by the game's base policy. */
struct NativeCharacterImport
{
	NativeCharacterRetailLookup retail;
	size_t slots, count;
	struct CharacterImportItem items[];
};

static const char CHARACTER_IMPORT_PODIUM_FILE[] = "podium.ctr";

/* 64-bit FNV-1a, for package identities and retail model fingerprints. */
static const uint64_t CHARACTER_IMPORT_HASH_SEED = UINT64_C(14695981039346656037);

static uint64_t CharacterImport_HashByte(uint64_t hash, unsigned int byte)
{
	return (hash ^ byte) * UINT64_C(1099511628211);
}

static int CharacterImport_Path(char *out, const char *directory, const char *name)
{
	int n = SDL_snprintf(out, NATIVE_CHARACTER_PATH_BYTES, "%s/%s", directory, name);
	return n >= 0 && n < NATIVE_CHARACTER_PATH_BYTES;
}

/* Writes an optional prefix and a body as one file, removing it on failure. */
static int CharacterImport_Write(const char *path, const void *prefix, size_t prefixSize, const void *bytes, size_t size)
{
	FILE *file = fopen(path, "wb");
	if (file == NULL) { return 0; }
	int ok = (prefixSize == 0 || fwrite(prefix, 1, prefixSize, file) == prefixSize) && fwrite(bytes, 1, size, file) == size;
	if (fclose(file) != 0) { ok = 0; }
	if (!ok) { SDL_RemovePath(path); }
	return ok;
}

/* English display names in CTR-tools' extraction; optional for detection. */
struct CharacterImportText
{
	unsigned char *original, *patched;
	size_t originalSize, patchedSize;
};

struct NativeCharacterImport *NativeCharacterImport_Create(NativeCharacterRetailLookup retail)
{
	size_t slots = 0;
	struct NativeCharacterRetailSource source;
	while (retail != NULL && retail((int)slots, &source)) { slots++; }
	struct NativeCharacterImport *batch = slots != 0 ? calloc(1, sizeof(*batch) + slots * sizeof(batch->items[0])) : NULL;
	if (batch != NULL)
	{
		batch->retail = retail;
		batch->slots = slots;
	}
	return batch;
}
void NativeCharacterImport_Destroy(struct NativeCharacterImport *batch) { free(batch); }
size_t NativeCharacterImport_Count(const struct NativeCharacterImport *batch) { return batch != NULL ? batch->count : 0; }
size_t NativeCharacterImport_IncludedCount(const struct NativeCharacterImport *batch)
{
	size_t included = 0;
	for (size_t i = 0; batch != NULL && i < batch->count; i++)
	{
		if (batch->items[i].candidate.included) { included++; }
	}
	return included;
}
const struct NativeCharacterImportCandidate *NativeCharacterImport_Get(const struct NativeCharacterImport *batch, size_t index)
{
	return batch != NULL && index < batch->count ? &batch->items[index].candidate : NULL;
}

/* A missing/unreadable comparison is not evidence of a modified character. */
static int CharacterImport_Compare(const char *original, const char *patched, uint64_t *hash, SDL_AtomicInt *cancel)
{
	FILE *a = fopen(original, "rb"), *b = fopen(patched, "rb");
	int different = 0, ok = a != NULL && b != NULL;
	unsigned char left[8192], right[8192];
	while (ok)
	{
		if (SDL_GetAtomicInt(cancel)) { ok = 0; break; }
		size_t na = fread(left, 1, sizeof(left), a), nb = fread(right, 1, sizeof(right), b);
		if (ferror(a) || ferror(b)) { ok = 0; break; }
		if (na != nb || memcmp(left, right, na < nb ? na : nb) != 0) { different = 1; }
		for (size_t i = 0; i < nb; i++) { *hash = CharacterImport_HashByte(*hash, right[i]); }
		if (na < sizeof(left) && nb < sizeof(right)) { break; }
	}
	if (a != NULL) { fclose(a); }
	if (b != NULL) { fclose(b); }
	return ok ? different : -1;
}

static int CharacterImport_ValidModel(const char *path)
{
	enum { MODEL_IMPORT_MAX_BYTES = 16 * 1024 * 1024 };
	struct NativeExternalFile *file = NativeExternalFile_Open(path);
	size_t size = file != NULL ? NativeExternalFile_Size(file) : 0;
	size_t capacity = file != NULL ? NativeExternalFile_SectorBytes(file) : 0;
	void *bytes = size > 0 && size <= MODEL_IMPORT_MAX_BYTES ? malloc(capacity) : NULL;
	int ok = bytes != NULL && NativeCharacterModel_Read(file, bytes, capacity);
	free(bytes);
	NativeExternalFile_Close(file);
	return ok;
}

/* The patched display name, when it differs from retail and is valid manifest text. */
static const char *CharacterImport_CustomText(const struct CharacterImportText *text, int index)
{
	const char *original = NativeLanguageDisc_TextString(text->original, (u32)text->originalSize, index);
	const char *patched = NativeLanguageDisc_TextString(text->patched, (u32)text->patchedSize, index);
	return original != NULL && patched != NULL && strcmp(original, patched) != 0 &&
	       NativeIni_ValidText(patched, NATIVE_CHARACTER_TEXT_BYTES, false) ? patched : NULL;
}

/* Lowercase ASCII letters and digits; every other run becomes one '-'. */
static void CharacterImport_Key(char *out, size_t size, const char *text)
{
	size_t n = 0;
	bool separator = false;
	for (; *text != '\0' && n + 1 < size; text++)
	{
		unsigned char c = (unsigned char)*text;
		if (c >= 128 || !SDL_isalnum(c))
		{
			separator = true;
			continue;
		}
		if (separator && n > 0)
		{
			if (n + 2 >= size) { break; }
			out[n++] = '-';
		}
		separator = false;
		out[n++] = (char)SDL_tolower(c);
	}
	out[n] = '\0';
}

/* CTR-tools file of a model role for one side ("original" or "patched") of the patch. */
static bool CharacterImport_SourcePath(char *out, const char *work, const char *side, const char *slot, int role)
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
static bool CharacterImport_PodiumTexturesChanged(const char *work, SDL_AtomicInt *cancel)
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
static const char *CharacterImport_SharedModel(const struct NativeCharacterMetadata *metadata, const bool *changed,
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
struct CharacterImportRetailModel
{
	char path[NATIVE_CHARACTER_PATH_BYTES];
	uint64_t size, hash;
};

struct CharacterImportRetailModels
{
	struct CharacterImportRetailModel *models;
	size_t count;
};

/* Size and FNV-1a hash of a file; false when it cannot be read or the import is cancelled. */
static bool CharacterImport_Fingerprint(const char *path, uint64_t *size, uint64_t *hash, SDL_AtomicInt *cancel)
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

static void CharacterImport_FreeRetailModels(struct CharacterImportRetailModels *retail)
{
	free(retail->models);
	*retail = (struct CharacterImportRetailModels){0};
}

/* Roles the extraction lacks, such as podium poses, are skipped. */
static bool CharacterImport_PrepareRetailModels(struct CharacterImportRetailModels *retail, const struct NativeCharacterImport *batch,
    const char *work, SDL_AtomicInt *cancel)
{
	*retail = (struct CharacterImportRetailModels){0};
	retail->models = malloc(batch->slots * NATIVE_CHARACTER_MODEL_DETAILS * sizeof(*retail->models));
	if (retail->models == NULL) { return false; }
	for (size_t slot = 0; slot < batch->slots; slot++)
	{
		struct NativeCharacterRetailSource source = {0};
		if (!batch->retail((int)slot, &source)) { return false; }
		for (int role = 0; role < NATIVE_CHARACTER_MODEL_DETAILS; role++)
		{
			struct CharacterImportRetailModel *model = &retail->models[retail->count];
			if (!CharacterImport_SourcePath(model->path, work, "original", source.fileName, role)) { return false; }
			if (CharacterImport_Fingerprint(model->path, &model->size, &model->hash, cancel)) { retail->count++; }
			if (SDL_GetAtomicInt(cancel)) { return false; }
		}
	}
	return true;
}

/* 1 when the file equals a retail model, 0 when not, -1 when unreadable or cancelled. */
static int CharacterImport_IsRetailModel(const struct CharacterImportRetailModels *retail, const char *path, SDL_AtomicInt *cancel)
{
	uint64_t size, hash;
	if (!CharacterImport_Fingerprint(path, &size, &hash, cancel)) { return -1; }
	for (size_t i = 0; i < retail->count; i++)
	{
		const struct CharacterImportRetailModel *model = &retail->models[i];
		uint64_t unused = 0;
		if (model->size == size && model->hash == hash && CharacterImport_Compare(model->path, path, &unused, cancel) == 0)
		{
			return 1;
		}
	}
	return SDL_GetAtomicInt(cancel) ? -1 : 0;
}

static enum ExpandedLngString CharacterImport_DiscoverSlots(struct NativeCharacterImport *batch, const char *work, const char *name,
    const struct CharacterImportText *text, const struct CharacterImportRetailModels *retail, SDL_AtomicInt *cancel)
{
	char prepared[NATIVE_CHARACTER_PATH_BYTES];
	if (!CharacterImport_Path(prepared, work, "characters") || !SDL_CreateDirectory(prepared))
	{
		return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED;
	}
	int roles = CharacterImport_PodiumTexturesChanged(work, cancel) ? NATIVE_CHARACTER_RACER_DETAILS : NATIVE_CHARACTER_MODEL_DETAILS;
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
			if (!CharacterImport_SourcePath(original, work, "original", slotName, detail) ||
			    !CharacterImport_SourcePath(sources[detail], work, "patched", slotName, detail))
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
			int retailModel = different > 0 ? CharacterImport_IsRetailModel(retail, sources[detail], cancel) : 1;
			if (SDL_GetAtomicInt(cancel)) { return LNG_EXPANDED_PATCH_CANCELLED; }
			if (different < 0 || retailModel < 0) { return LNG_EXPANDED_IMPORT_INVALID_FILES; }
			// A changed model the game cannot load keeps its fallback rather than failing
			changed[detail] = retailModel == 0 && CharacterImport_ValidModel(sources[detail]);
			any = any || changed[detail];
		}
		/* A slot whose models all equal retail ones is not a custom character. */
		if (!any) { continue; }
		struct CharacterImportItem *item = &batch->items[batch->count];
		struct NativeCharacterMetadata *metadata = &item->candidate.metadata;
		const char *customName = CharacterImport_CustomText(text, source.longName);
		const char *customShort = CharacterImport_CustomText(text, source.shortName);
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
			const char *shared = CharacterImport_SharedModel(metadata, changed, sources, detail, cancel);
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
	return LNG_TRACK_RESULT_OK;
}

enum ExpandedLngString NativeCharacterImport_Discover(struct NativeCharacterImport *batch,
    const char *work, const char *name, SDL_AtomicInt *cancel)
{
	if (batch == NULL || batch->count != 0) { return LNG_EXPANDED_PATCH_READ_PREPARED_FAILED; }
	struct CharacterImportText text = {0};
	char path[NATIVE_CHARACTER_PATH_BYTES];
	if (CharacterImport_Path(path, work, "original/lang/en.lng")) { text.original = SDL_LoadFile(path, &text.originalSize); }
	if (CharacterImport_Path(path, work, "patched/lang/en.lng")) { text.patched = SDL_LoadFile(path, &text.patchedSize); }
	struct CharacterImportRetailModels retail;
	enum ExpandedLngString result = LNG_EXPANDED_PATCH_READ_PREPARED_FAILED;
	if (CharacterImport_PrepareRetailModels(&retail, batch, work, cancel))
	{
		result = CharacterImport_DiscoverSlots(batch, work, name, &text, &retail, cancel);
	}
	else if (SDL_GetAtomicInt(cancel))
	{
		result = LNG_EXPANDED_PATCH_CANCELLED;
	}
	CharacterImport_FreeRetailModels(&retail);
	SDL_free(text.original);
	SDL_free(text.patched);
	return result;
}

/* Package copies only hold ordinary files and directories, within these bounds. */
enum { FOLDER_IMPORT_MAX_DEPTH = 4, FOLDER_IMPORT_MAX_FILES = 256, FOLDER_IMPORT_MAX_BYTES = 64 * 1024 * 1024 };

struct CharacterImportCopy
{
	const char *target;
	int depth, files;
	Sint64 bytes;
	SDL_AtomicInt *cancel;
	enum ExpandedLngString error;
};

static bool CharacterImport_CopyTree(const char *source, const char *target, int depth, struct CharacterImportCopy *copy);

static SDL_EnumerationResult SDLCALL CharacterImport_CopyEntry(void *context, const char *directory, const char *name)
{
	struct CharacterImportCopy *copy = context;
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
		bool ok = CharacterImport_CopyTree(from, to, depth + 1, copy);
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

static bool CharacterImport_CopyTree(const char *source, const char *target, int depth, struct CharacterImportCopy *copy)
{
	if (depth > FOLDER_IMPORT_MAX_DEPTH) { copy->error = LNG_EXPANDED_IMPORT_INVALID_SOURCE; return false; }
	if (!SDL_CreateDirectory(target)) { copy->error = LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED; return false; }
	copy->target = target;
	copy->depth = depth;
	if (SDL_EnumerateDirectory(source, CharacterImport_CopyEntry, copy)) { return true; }
	if (copy->error == LNG_TRACK_RESULT_OK) { copy->error = LNG_EXPANDED_IMPORT_READ_FOLDER_FAILED; }
	return false;
}

/* The package's models/ directory holds at least one valid model, and every model
   its manifest names is valid. */
static enum ExpandedLngString CharacterImport_ValidatePackage(const struct NativeCharacterMetadata *metadata)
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
	return LNG_TRACK_RESULT_OK;
}

/* Assigns models/<role>.ctr files to their roles; without any racer role, the first
   racer model is HI. Missing racer details reuse the best one, as Xdelta imports do. */
static void CharacterImport_DefaultModels(struct NativeCharacterMetadata *metadata)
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
static void CharacterImport_DefaultVoices(struct NativeCharacterMetadata *metadata)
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
static enum ExpandedLngString CharacterImport_DefaultPackage(const struct NativeCharacterImport *batch,
    struct NativeCharacterMetadata *metadata, const char *staged, const char *name, int baseSlot, SDL_AtomicInt *cancel)
{
	struct NativeCharacterRetailSource source = {0};
	memset(metadata, 0, sizeof(*metadata));
	if (!batch->retail(baseSlot, &source) || SDL_strlcpy(metadata->directory, staged, sizeof(metadata->directory)) >= sizeof(metadata->directory))
	{
		return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	}
	CharacterImport_DefaultModels(metadata);
	CharacterImport_DefaultVoices(metadata);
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
	return NativeCharacterLibrary_WriteImportManifest(metadata) ? LNG_TRACK_RESULT_OK : LNG_EXPANDED_PATCH_WRITE_METADATA_FAILED;
}

/* Stages the package at source as a candidate; a package without character.ini
   starts from the retail racer in baseSlot. */
static enum ExpandedLngString CharacterImport_AddPackage(struct NativeCharacterImport *batch,
    const char *work, const char *source, const char *name, int baseSlot, SDL_AtomicInt *cancel)
{
	if (batch == NULL || batch->count >= batch->slots) { return LNG_EXPANDED_PATCH_READ_PREPARED_FAILED; }
	char prepared[NATIVE_CHARACTER_PATH_BYTES], staged[NATIVE_CHARACTER_PATH_BYTES];
	if (!CharacterImport_Path(prepared, work, "characters") || !CharacterImport_Path(staged, prepared, name))
	{
		return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	}
	if (!SDL_CreateDirectory(prepared)) { return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED; }
	struct CharacterImportCopy copy = {.cancel = cancel, .error = LNG_TRACK_RESULT_OK};
	if (!CharacterImport_CopyTree(source, staged, 0, &copy)) { return copy.error; }
	struct CharacterImportItem *item = &batch->items[batch->count];
	char manifest[NATIVE_CHARACTER_PATH_BYTES];
	SDL_PathInfo info;
	if (!CharacterImport_Path(manifest, staged, "character.ini")) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
	enum ExpandedLngString error = LNG_TRACK_RESULT_OK;
	if (!SDL_GetPathInfo(manifest, &info))
	{
		error = CharacterImport_DefaultPackage(batch, &item->candidate.metadata, staged, name, baseSlot, cancel);
	}
	else if (!NativeCharacterLibrary_ReadMetadata(staged, &item->candidate.metadata))
	{
		error = LNG_EXPANDED_IMPORT_INVALID_METADATA_FILES;
	}
	if (error == LNG_TRACK_RESULT_OK) { error = CharacterImport_ValidatePackage(&item->candidate.metadata); }
	if (error != LNG_TRACK_RESULT_OK) { return error; }
	item->candidate.included = true;
	item->candidate.sourceID = NATIVE_CHARACTER_IMPORT_NO_SOURCE;
	batch->count++;
	return LNG_TRACK_RESULT_OK;
}

enum ExpandedLngString NativeCharacterImport_AddFolder(struct NativeCharacterImport *batch,
    const char *work, const char *source, const char *name, SDL_AtomicInt *cancel)
{
	return CharacterImport_AddPackage(batch, work, source, name, 0, cancel);
}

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

static struct NativeCharacterMetadata *CharacterImport_BeginEdit(const struct NativeCharacterImport *batch, size_t index)
{
	struct NativeCharacterMetadata *edited = batch != NULL && index < batch->count ? malloc(sizeof(*edited)) : NULL;
	if (edited != NULL) { *edited = batch->items[index].candidate.metadata; }
	return edited;
}

/* Keeps the edited snapshot only once its manifest is written; frees the copy. */
static int CharacterImport_FinishEdit(struct NativeCharacterImport *batch, size_t index, struct NativeCharacterMetadata *edited, bool valid)
{
	int ok = valid && NativeCharacterLibrary_WriteImportManifest(edited);
	if (ok) { batch->items[index].candidate.metadata = *edited; }
	free(edited);
	return ok;
}

int NativeCharacterImport_Update(struct NativeCharacterImport *batch, size_t index,
    const struct NativeCharacterImportFields *fields, bool included)
{
	if (fields == NULL) { return 0; }
	const char *values[] = {fields->name, fields->shortName, fields->author, fields->base, fields->mask, fields->engine, fields->wheels, fields->mapColor, fields->skinOf};
	for (size_t i = 0; i < SDL_arraysize(values); i++)
	{
		if (values[i] == NULL) { return 0; }
	}
	struct NativeCharacterMetadata *edited = CharacterImport_BeginEdit(batch, index);
	if (edited == NULL) { return 0; }
	char *targets[] = {edited->name, edited->shortName, edited->author, edited->base, edited->mask, edited->engine, edited->wheels, edited->mapColor, edited->skinOf};
	/* Reject truncation here; the manifest writer validates the text itself. */
	bool valid = true;
	for (size_t i = 0; valid && i < SDL_arraysize(values); i++)
	{
		valid = SDL_strlcpy(targets[i], values[i], NATIVE_CHARACTER_TEXT_BYTES) < NATIVE_CHARACTER_TEXT_BYTES;
	}
	int ok = CharacterImport_FinishEdit(batch, index, edited, valid);
	if (ok) { batch->items[index].candidate.included = included; }
	return ok;
}

int NativeCharacterImport_SetModel(struct NativeCharacterImport *batch, size_t index, int detail, const char *relativePath)
{
	struct NativeCharacterMetadata *edited = CharacterImport_BeginEdit(batch, index);
	if (edited == NULL) { return 0; }
	bool valid = NativeCharacterLibrary_AssignModel(edited, detail, relativePath);
	const char *path = valid ? NativeCharacterLibrary_ModelPath(edited, detail) : NULL;
	return CharacterImport_FinishEdit(batch, index, edited, valid && (path == NULL || CharacterImport_ValidModel(path)));
}

int NativeCharacterImport_SetAnimation(struct NativeCharacterImport *batch, size_t index, int animation, int source)
{
	struct NativeCharacterMetadata *edited = CharacterImport_BeginEdit(batch, index);
	if (edited == NULL) { return 0; }
	bool valid = animation >= 0 && animation < NATIVE_CHARACTER_ANIMATIONS && source >= 0 && source < NATIVE_CHARACTER_SOURCES;
	if (valid) { edited->animations[animation] = (unsigned char)source; }
	return CharacterImport_FinishEdit(batch, index, edited, valid);
}

int NativeCharacterImport_SetVoices(struct NativeCharacterImport *batch, size_t index, int source, bool muteMissing)
{
	struct NativeCharacterMetadata *edited = CharacterImport_BeginEdit(batch, index);
	if (edited == NULL) { return 0; }
	bool valid = source >= 0 && source < NATIVE_CHARACTER_SOURCES;
	if (valid)
	{
		edited->voices = (unsigned char)source;
		edited->muteMissingVoices = muteMissing;
	}
	return CharacterImport_FinishEdit(batch, index, edited, valid);
}

int NativeCharacterImport_SetShortVoice(struct NativeCharacterImport *batch, size_t index, int voice,
    const void *header, const void *sample, size_t size)
{
	enum { SHORT_VOICE_HEADER_BYTES = 8, SHORT_VOICE_MAX_BYTES = 1024 * 1024 };
	if (batch == NULL || index >= batch->count || voice < 0 || voice >= NATIVE_CHARACTER_SHORT_VOICES ||
	    header == NULL || sample == NULL || size == 0 || size > SHORT_VOICE_MAX_BYTES) { return 0; }
	struct NativeCharacterMetadata *entry = &batch->items[index].candidate.metadata;
	char audio[NATIVE_CHARACTER_PATH_BYTES], path[NATIVE_CHARACTER_PATH_BYTES], name[32];
	SDL_snprintf(name, sizeof(name), "%s.sfx", NativeCharacterLibrary_VoiceKey(voice, false));
	if (!CharacterImport_Path(audio, entry->directory, "audio") || !SDL_CreateDirectory(audio) ||
	    !CharacterImport_Path(path, audio, name) || !CharacterImport_Write(path, header, SHORT_VOICE_HEADER_BYTES, sample, size))
	{
		return 0;
	}
	SDL_strlcpy(entry->shortVoices[voice], path, sizeof(entry->shortVoices[voice]));
	return NativeCharacterLibrary_WriteImportManifest(entry);
}

/* Check manifests on disk without replacing the installed library or retaining
   pointers into it. Directory names alone are not sufficient identity checks. */
struct CharacterImportConflict { const char *identity; bool conflict, failed; };
static SDL_EnumerationResult SDLCALL CharacterImport_CheckIdentity(void *context, const char *directory, const char *name)
{
	struct CharacterImportConflict *check = context;
	char package[NATIVE_CHARACTER_PATH_BYTES];
	SDL_PathInfo info;
	if (!CharacterImport_Path(package, directory, name))
	{
		check->failed = true; return SDL_ENUM_FAILURE;
	}
	if (!SDL_GetPathInfo(package, &info) || info.type != SDL_PATHTYPE_DIRECTORY) { return SDL_ENUM_CONTINUE; }
	struct NativeCharacterMetadata *entry = malloc(sizeof(*entry));
	if (entry == NULL) { check->failed = true; return SDL_ENUM_FAILURE; }
	if (NativeCharacterLibrary_ReadMetadata(package, entry) && strcmp(entry->identity, check->identity) == 0) { check->conflict = true; }
	free(entry);
	return check->failed ? SDL_ENUM_FAILURE : SDL_ENUM_CONTINUE;
}

enum ExpandedLngString NativeCharacterImport_Preflight(struct NativeCharacterImport *batch, const char *assets)
{
	if (batch == NULL) { return LNG_TRACK_RESULT_OK; }
	char library[NATIVE_CHARACTER_PATH_BYTES];
	if (!CharacterImport_Path(library, assets, "characters") || !SDL_CreateDirectory(library)) { return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED; }
	for (size_t i = 0; i < batch->count; i++)
	{
		struct CharacterImportItem *item = &batch->items[i];
		if (!item->candidate.included) { continue; }
		const char *name = strrchr(item->candidate.metadata.directory, '/');
		SDL_PathInfo info;
		if (name == NULL || !CharacterImport_Path(item->target, library, name + 1)) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
		if (SDL_GetPathInfo(item->target, &info)) { return LNG_EXPANDED_CONTENT_CHARACTER_CONFLICT; }
		for (int detail = 0; detail < NATIVE_CHARACTER_MODEL_DETAILS; detail++)
		{
			const char *model = NativeCharacterLibrary_ModelPath(&item->candidate.metadata, detail);
			if (model != NULL && !CharacterImport_ValidModel(model)) { return LNG_EXPANDED_IMPORT_INVALID_FILES; }
		}
		struct CharacterImportConflict check = {.identity = item->candidate.metadata.identity};
		if (!SDL_EnumerateDirectory(library, CharacterImport_CheckIdentity, &check) || check.failed || check.conflict)
		{
			return LNG_EXPANDED_CONTENT_CHARACTER_CONFLICT;
		}
	}
	return LNG_TRACK_RESULT_OK;
}

enum ExpandedLngString NativeCharacterImport_Publish(struct NativeCharacterImport *batch, SDL_AtomicInt *cancel)
{
	for (size_t i = 0; batch != NULL && i < batch->count; i++)
	{
		struct CharacterImportItem *item = &batch->items[i];
		if (!item->candidate.included) { continue; }
		if (SDL_GetAtomicInt(cancel)) { return LNG_EXPANDED_PATCH_CANCELLED; }
		SDL_PathInfo info;
		if (item->target[0] == '\0' || SDL_GetPathInfo(item->target, &info) ||
		    !SDL_RenamePath(item->candidate.metadata.directory, item->target)) { return LNG_EXPANDED_IMPORT_INVALID_SOURCE; }
		item->published = true;
	}
	return LNG_TRACK_RESULT_OK;
}

int NativeCharacterImport_Rollback(struct NativeCharacterImport *batch)
{
	int ok = 1;
	for (size_t i = 0; batch != NULL && i < batch->count; i++)
	{
		struct CharacterImportItem *item = &batch->items[i];
		if (item->published)
		{
			if (SDL_RenamePath(item->target, item->candidate.metadata.directory)) { item->published = false; }
			else { ok = 0; }
		}
	}
	return ok;
}

#include "native_character_import_resources.c"
#include "native_character_import_textures.c"
