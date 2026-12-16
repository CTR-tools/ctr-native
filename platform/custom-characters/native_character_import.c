#include <platform/custom-characters/native_character_import.h>
#include <platform/custom-characters/native_character_model.h>
#include <platform/custom-characters/native_character_textures.h>
#include <platform/native_external_file.h>
#include <platform/native_hash.h>
#include <platform/native_ini.h>
#include <platform/text/native_language_disc.h>
#include <SDL3/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Candidates a patch can add beyond the retail roster: one per appended racer model. */
enum { CHARACTER_IMPORT_APPENDED_CAPACITY = 64 };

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
	size_t slots, capacity, count;
	struct CharacterImportItem items[];
};

static const char CHARACTER_IMPORT_PODIUM_FILE[] = "podium.ctr";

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

/* An identity made from the model of each role and the textures, the same wherever the character comes from. */
static bool CharacterImport_ContentIdentity(const struct NativeCharacterMetadata *metadata, char identity[NATIVE_CHARACTER_TEXT_BYTES])
{
	uint64_t hashes[NATIVE_CHARACTER_MODEL_DETAILS + 1] = {0};
	for (int detail = 0; detail < NATIVE_CHARACTER_MODEL_DETAILS; detail++)
	{
		const char *model = NativeCharacterLibrary_ModelPath(metadata, detail);
		if (model != NULL && !NativeHash_File(model, &hashes[detail])) { return false; }
	}
	char textures[NATIVE_CHARACTER_PATH_BYTES];
	SDL_PathInfo info;
	if (!CharacterImport_Path(textures, metadata->directory, NATIVE_CHARACTER_TEXTURES_FILE) ||
	    (SDL_GetPathInfo(textures, &info) && !NativeHash_File(textures, &hashes[NATIVE_CHARACTER_MODEL_DETAILS]))) { return false; }
	SDL_snprintf(identity, NATIVE_CHARACTER_TEXT_BYTES, "character:%016llx",
	             (unsigned long long)NativeHash_Bytes(NATIVE_HASH_SEED, hashes, sizeof(hashes)));
	return true;
}

/* English display names in the retail extraction; optional for detection. */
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
	size_t capacity = slots + CHARACTER_IMPORT_APPENDED_CAPACITY;
	struct NativeCharacterImport *batch = slots != 0 ? calloc(1, sizeof(*batch) + capacity * sizeof(batch->items[0])) : NULL;
	if (batch != NULL)
	{
		batch->retail = retail;
		batch->slots = slots;
		batch->capacity = capacity;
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
		*hash = NativeHash_Bytes(*hash, right, nb);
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

#include "import/xdelta/character_attempt_retail_slots.c"

#include "import/folder/character_attempt_folder.c"


#include "import/xdelta/character_attempt_appended_entries.c"
#include "import/xdelta/character_complete_names.c"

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
struct CharacterImportInstalled { struct NativeCharacterImport *batch; bool failed; };
static SDL_EnumerationResult SDLCALL CharacterImport_MarkPackage(void *context, const char *directory, const char *name)
{
	struct CharacterImportInstalled *check = context;
	char package[NATIVE_CHARACTER_PATH_BYTES];
	SDL_PathInfo info;
	if (!CharacterImport_Path(package, directory, name))
	{
		check->failed = true; return SDL_ENUM_FAILURE;
	}
	if (!SDL_GetPathInfo(package, &info) || info.type != SDL_PATHTYPE_DIRECTORY) { return SDL_ENUM_CONTINUE; }
	struct NativeCharacterMetadata *entry = malloc(sizeof(*entry));
	if (entry == NULL) { check->failed = true; return SDL_ENUM_FAILURE; }
	const bool readable = NativeCharacterLibrary_ReadMetadata(package, entry) != 0;
	for (size_t i = 0; readable && i < check->batch->count; i++)
	{
		struct NativeCharacterImportCandidate *candidate = &check->batch->items[i].candidate;
		candidate->installed = candidate->installed || strcmp(entry->identity, candidate->metadata.identity) == 0;
	}
	free(entry);
	return SDL_ENUM_CONTINUE;
}

/* Marks which candidates are in the library now; false if it cannot be read. */
static bool CharacterImport_MarkInstalled(struct NativeCharacterImport *batch, const char *library)
{
	struct CharacterImportInstalled check = {.batch = batch};
	for (size_t i = 0; i < batch->count; i++) { batch->items[i].candidate.installed = false; }
	return SDL_EnumerateDirectory(library, CharacterImport_MarkPackage, &check) && !check.failed;
}

/* A patch can put one character in several slots, which the library holds once. */
static bool CharacterImport_Repeated(const struct NativeCharacterImport *batch, size_t index)
{
	for (size_t i = 0; i < index; i++)
	{
		const struct NativeCharacterImportCandidate *earlier = &batch->items[i].candidate;
		if (earlier->included && strcmp(earlier->metadata.identity, batch->items[index].candidate.metadata.identity) == 0) { return true; }
	}
	return false;
}

void NativeCharacterImport_ExcludeInstalled(struct NativeCharacterImport *batch, const char *assets)
{
	char library[NATIVE_CHARACTER_PATH_BYTES];
	if (batch == NULL || !CharacterImport_Path(library, assets, "characters")) { return; }
	/* A library that cannot be read is reported when installing. */
	CharacterImport_MarkInstalled(batch, library);
	for (size_t i = 0; i < batch->count; i++)
	{
		struct NativeCharacterImportCandidate *candidate = &batch->items[i].candidate;
		candidate->included = candidate->included && !candidate->installed && !CharacterImport_Repeated(batch, i);
	}
}

enum ExpandedLngString NativeCharacterImport_Preflight(struct NativeCharacterImport *batch, const char *assets)
{
	if (batch == NULL) { return LNG_RESULT_OK; }
	char library[NATIVE_CHARACTER_PATH_BYTES];
	if (!CharacterImport_Path(library, assets, "characters") || !SDL_CreateDirectory(library)) { return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED; }
	if (!CharacterImport_MarkInstalled(batch, library)) { return LNG_EXPANDED_CONTENT_CHARACTER_CONFLICT; }
	for (size_t i = 0; i < batch->count; i++)
	{
		struct CharacterImportItem *item = &batch->items[i];
		if (!item->candidate.included) { continue; }
		if (item->candidate.installed || CharacterImport_Repeated(batch, i)) { return LNG_EXPANDED_CONTENT_CHARACTER_CONFLICT; }
		const char *name = strrchr(item->candidate.metadata.directory, '/');
		if (name == NULL || !NativeExternalFile_FreePath(item->target, sizeof(item->target), library, name + 1)) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
		for (int detail = 0; detail < NATIVE_CHARACTER_MODEL_DETAILS; detail++)
		{
			const char *model = NativeCharacterLibrary_ModelPath(&item->candidate.metadata, detail);
			if (model != NULL && !CharacterImport_ValidModel(model)) { return LNG_EXPANDED_IMPORT_INVALID_FILES; }
		}
	}
	return LNG_RESULT_OK;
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
	return LNG_RESULT_OK;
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

#include "import/xdelta/character_collect_resources.c"
#include "import/xdelta/character_collect_textures.c"
