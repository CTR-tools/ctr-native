#include <platform/custom-characters/native_character_library.h>
#include <platform/custom-characters/native_character_model.h>
#include <platform/native_ini.h>
#include <SDL3/SDL.h>
#include <platform/native_assets.h>
#include <platform/native_external_file.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct NativeCharacterEntry
{
	struct NativeCharacterMetadata metadata;
	bool activationKnown;
	/* Resolved skin parent, prepared with the active roster. */
	int skinRetailID;
	const struct NativeCharacterMetadata *skinCustom;
};

struct NativeCharacterScan
{
	struct NativeCharacterEntry *items;
	const struct NativeCharacterMetadata **byIdentity;
	const struct NativeCharacterMetadata **byDirectory;
	const struct NativeCharacterMetadata **active;
	size_t activeCount;
	int (*resolveBase)(const char *);
	bool prepared;
	size_t count;
	int failed;
	char root[NATIVE_CHARACTER_PATH_BYTES];
};

static struct NativeCharacterScan s_nativeCharacterLibrary;
static unsigned s_characterLibraryGeneration;

unsigned NativeCharacterLibrary_Generation(void) { return s_characterLibraryGeneration; }

enum NativeCharacterSection
{
	NATIVE_CHARACTER_SECTION_UNKNOWN,
	NATIVE_CHARACTER_SECTION_CHARACTER,
	NATIVE_CHARACTER_SECTION_ASSETS,
	NATIVE_CHARACTER_SECTION_AUDIO,
	NATIVE_CHARACTER_SECTION_ANIMATIONS,
};

static int NativeCharacterLibrary_Copy(char *dst, size_t size, const char *value)
{
	size_t length = strlen(value);
	if (length >= size) { return 0; }
	memcpy(dst, value, length + 1);
	return 1;
}

static int NativeCharacterLibrary_Join(char *dst, size_t size, const char *directory, const char *name)
{
	size_t directoryLength = strlen(directory), nameLength = strlen(name);
	if (directoryLength >= size || size - directoryLength < 2 || nameLength >= size - directoryLength - 1) { return 0; }
	memcpy(dst, directory, directoryLength);
	dst[directoryLength] = '/';
	memcpy(dst + directoryLength + 1, name, nameLength + 1);
	return 1;
}

static int NativeCharacterLibrary_AssetPath(char *dst, size_t size, const char *directory, const char *name)
{
	/* Only relative paths with ordinary components belong to a character. */
	if (name[0] == '\0' || name[0] == '/' || strpbrk(name, "\\:") != NULL) { return 0; }
	const char *component = name;
	for (const char *p = name; ; p++)
	{
		if (*p == '/' || *p == '\0')
		{
			size_t length = (size_t)(p - component);
			if (length == 0 || (length == 1 && component[0] == '.') ||
			    (length == 2 && component[0] == '.' && component[1] == '.')) { return 0; }
			if (*p == '\0') { break; }
			component = p + 1;
		}
	}
	return NativeCharacterLibrary_Join(dst, size, directory, name);
}

static enum NativeCharacterSection NativeCharacterLibrary_Section(const struct NativeIniLine *line)
{
	if (line->section == NULL || line->trailingSectionText)
	{
		return NATIVE_CHARACTER_SECTION_UNKNOWN;
	}
	if (strcmp(line->section, "character") == 0)
	{
		return NATIVE_CHARACTER_SECTION_CHARACTER;
	}
	if (strcmp(line->section, "assets") == 0)
	{
		return NATIVE_CHARACTER_SECTION_ASSETS;
	}
	if (strcmp(line->section, "audio") == 0)
	{
		return NATIVE_CHARACTER_SECTION_AUDIO;
	}
	if (strcmp(line->section, "animations") == 0)
	{
		return NATIVE_CHARACTER_SECTION_ANIMATIONS;
	}
	return NATIVE_CHARACTER_SECTION_UNKNOWN;
}

static int NativeCharacterLibrary_MetadataValue(struct NativeCharacterMetadata *metadata, const char *key, const char *value)
{
	const struct
	{
		const char *key;
		char *destination;
	} fields[] = {
		{"id", metadata->identity},
		{"name", metadata->name},
		{"short_name", metadata->shortName},
		{"author", metadata->author},
		{"base", metadata->base},
		{"skin", metadata->skinOf},
		{"mask", metadata->mask},
		{"engine", metadata->engine},
		{"wheels", metadata->wheels},
		{"map_color", metadata->mapColor},
	};
	for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); i++)
	{
		if (strcmp(key, fields[i].key) == 0)
		{
			return NativeCharacterLibrary_Copy(fields[i].destination, NATIVE_CHARACTER_TEXT_BYTES, value);
		}
	}
	return 1;
}

static int NativeCharacterLibrary_SourceValue(const char *value)
{
	for (int source = 0; source < NATIVE_CHARACTER_SOURCES; source++)
	{
		if (strcmp(value, NativeCharacterLibrary_SourceKey(source)) == 0) { return source; }
	}
	return -1;
}

static int NativeCharacterLibrary_AudioValue(struct NativeCharacterMetadata *metadata, const char *key, const char *value)
{
	// Unknown keys are ignored; an unknown choice is invalid.
	if (strcmp(key, "voices") == 0)
	{
		int source = NativeCharacterLibrary_SourceValue(value);
		metadata->voices = (unsigned char)source;
		return source >= 0;
	}
	if (strcmp(key, "missing_voices") == 0)
	{
		int source = NativeCharacterLibrary_SourceValue(value);
		metadata->muteMissingVoices = source == NATIVE_CHARACTER_SOURCE_OFF;
		return source == NATIVE_CHARACTER_SOURCE_FALLBACK || source == NATIVE_CHARACTER_SOURCE_OFF;
	}
	for (int i = 0; i < NATIVE_CHARACTER_SHORT_VOICES + NATIVE_CHARACTER_XA_VOICES; i++)
	{
		bool xa = i >= NATIVE_CHARACTER_SHORT_VOICES;
		int index = xa ? i - NATIVE_CHARACTER_SHORT_VOICES : i;
		if (strcmp(key, NativeCharacterLibrary_VoiceKey(index, xa)) == 0)
		{
			char *path = xa ? metadata->xaVoices[index] : metadata->shortVoices[index];
			return NativeCharacterLibrary_AssetPath(path, NATIVE_CHARACTER_PATH_BYTES, metadata->directory, value);
		}
	}
	return 1;
}

// Unknown animations are ignored; an unknown source is invalid.
static int NativeCharacterLibrary_AnimationValue(struct NativeCharacterMetadata *metadata, const char *key, const char *value)
{
	for (int animation = 0; animation < NATIVE_CHARACTER_ANIMATIONS; animation++)
	{
		if (strcmp(key, NativeCharacterLibrary_AnimationKey(animation)) != 0) { continue; }
		int source = NativeCharacterLibrary_SourceValue(value);
		metadata->animations[animation] = (unsigned char)source;
		return source >= 0;
	}
	return 1;
}

static int NativeCharacterLibrary_ModelRole(const char *key)
{
	for (int detail = 0; detail < NATIVE_CHARACTER_MODEL_DETAILS; detail++)
	{
		if (strcmp(key, NativeCharacterLibrary_ModelKey(detail)) == 0) { return detail; }
	}
	return -1;
}

static int NativeCharacterLibrary_Read(const char *directory, struct NativeCharacterMetadata *metadata, bool *activationKnown)
{
	char path[NATIVE_CHARACTER_PATH_BYTES];
	char selected[NATIVE_CHARACTER_MODEL_DETAILS][NATIVE_CHARACTER_PATH_BYTES] = {[NATIVE_CHARACTER_MODEL_HI] = "hi.ctr"};
	char icon[NATIVE_CHARACTER_TEXT_BYTES] = "icon-4bpp.bin";
	char clut[NATIVE_CHARACTER_TEXT_BYTES] = "icon-clut.bin";
	if (!NativeCharacterLibrary_Join(path, sizeof(path), directory, "character.ini")) { return 0; }
	FILE *file = fopen(path, "rb");
	if (file == NULL) { return 0; }
	char buffer[512];
	struct NativeIniLine line;
	enum NativeIniReadResult readResult;
	enum NativeCharacterSection section = NATIVE_CHARACTER_SECTION_UNKNOWN;
	int valid = 1;
	memset(metadata, 0, sizeof(*metadata));
	*activationKnown = false;
	if (!NativeCharacterLibrary_Copy(metadata->directory, sizeof(metadata->directory), directory))
	{
		fclose(file);
		return 0;
	}
	while ((readResult = NativeIni_Read(file, buffer, sizeof(buffer), true, &line)) == NATIVE_INI_READ_RECORD)
	{
		if (line.type == NATIVE_INI_SECTION)
		{
			section = NativeCharacterLibrary_Section(&line);
			continue;
		}
		if (line.type == NATIVE_INI_MALFORMED)
		{
			continue;
		}
		const char *key = line.key;
		const char *value = line.value;
		switch (section)
		{
		case NATIVE_CHARACTER_SECTION_CHARACTER:
			if (strcmp(key, "active") == 0)
			{
				*activationKnown = true;
				metadata->active = strcmp(value, "on") == 0;
			}
			else { valid = NativeCharacterLibrary_MetadataValue(metadata, key, value); }
			break;
		case NATIVE_CHARACTER_SECTION_ASSETS:
		{
			int role = NativeCharacterLibrary_ModelRole(key);
			if (role >= 0)
			{
				valid = NativeCharacterLibrary_Copy(selected[role], NATIVE_CHARACTER_PATH_BYTES, value);
			}
			else if (strcmp(key, "icon_pixels") == 0)
			{
				valid = NativeCharacterLibrary_Copy(icon, sizeof(icon), value);
			}
			else if (strcmp(key, "icon_clut") == 0)
			{
				valid = NativeCharacterLibrary_Copy(clut, sizeof(clut), value);
			}
			break;
		}
		case NATIVE_CHARACTER_SECTION_AUDIO:
			valid = NativeCharacterLibrary_AudioValue(metadata, key, value);
			break;
		case NATIVE_CHARACTER_SECTION_ANIMATIONS:
			valid = NativeCharacterLibrary_AnimationValue(metadata, key, value);
			break;
		case NATIVE_CHARACTER_SECTION_UNKNOWN:
			break;
		}
		if (!valid)
		{
			break;
		}
	}
	if (readResult != NATIVE_INI_READ_END && readResult != NATIVE_INI_READ_RECORD) { valid = 0; }
	if (fclose(file) != 0) { valid = 0; }
	if (!valid || !metadata->identity[0] || !metadata->name[0] || !metadata->base[0])
	{
		return 0;
	}
	for (int detail = 0; detail < NATIVE_CHARACTER_MODEL_DETAILS; detail++)
	{
		if (selected[detail][0] && strcmp(selected[detail], "fallback") != 0 &&
		    !NativeCharacterLibrary_AssetPath(metadata->models[detail], NATIVE_CHARACTER_PATH_BYTES, directory, selected[detail])) { return 0; }
	}
	if (icon[0] && clut[0])
	{
		if (!NativeCharacterLibrary_AssetPath(metadata->iconPixels, sizeof(metadata->iconPixels), directory, icon) ||
		    !NativeCharacterLibrary_AssetPath(metadata->iconClut, sizeof(metadata->iconClut), directory, clut)) { return 0; }
	}
	return 1;
}

static int NativeCharacterLibrary_ReadExact(const char *path, unsigned char *bytes, size_t size)
{
	FILE *file = fopen(path, "rb");
	if (file == NULL) { return 0; }
	int ok = fread(bytes, 1, size, file) == size && fgetc(file) == EOF && !ferror(file);
	fclose(file);
	return ok;
}

int NativeCharacterLibrary_ReadMetadata(const char *directory, struct NativeCharacterMetadata *entry)
{
	bool activationKnown;
	return directory != NULL && entry != NULL && NativeCharacterLibrary_Read(directory, entry, &activationKnown);
}

int NativeCharacterLibrary_ReadIcon(const struct NativeCharacterMetadata *metadata, unsigned short *pixels)
{
	return metadata != NULL && NativeCharacterLibrary_ReadIconFiles(metadata->iconPixels, metadata->iconClut, pixels);
}

int NativeCharacterLibrary_ReadIconFiles(const char *pixelPath, const char *palettePath, unsigned short *pixels)
{
	unsigned char packed[NATIVE_CHARACTER_ICON_WIDTH * NATIVE_CHARACTER_ICON_HEIGHT / 2], clut[32];
	if (pixelPath == NULL || palettePath == NULL || pixels == NULL || !NativeCharacterLibrary_ReadExact(pixelPath, packed, sizeof(packed)) ||
	    !NativeCharacterLibrary_ReadExact(palettePath, clut, sizeof(clut))) { return 0; }
	for (size_t i = 0; i < NATIVE_CHARACTER_ICON_WIDTH * NATIVE_CHARACTER_ICON_HEIGHT; i++)
	{
		unsigned int index = (packed[i / 2] >> ((i % 2) * 4)) & 15;
		pixels[i] = (unsigned short)((unsigned int)clut[index * 2] | (unsigned int)clut[index * 2 + 1] << 8);
	}
	return 1;
}

static const struct NativeCharacterMetadata *NativeCharacterLibrary_Lookup(
	const struct NativeCharacterMetadata *const *table, const char *key, bool directory)
{
	size_t first = 0, end = s_nativeCharacterLibrary.count;
	while (key != NULL && first < end)
	{
		size_t middle = first + (end - first) / 2;
		const struct NativeCharacterMetadata *entry = table[middle];
		int order = strcmp(key, directory ? entry->directory : entry->identity);
		if (order == 0) { return entry; }
		if (order < 0) { end = middle; }
		else { first = middle + 1; }
	}
	return NULL;
}

const char *NativeCharacterLibrary_GetVoicePath(const char *directory, int index, int xa)
{
	if (directory == NULL || index < 0 || index >= (xa ? NATIVE_CHARACTER_XA_VOICES : NATIVE_CHARACTER_SHORT_VOICES)) { return NULL; }
	return NativeCharacterLibrary_VoicePath(NativeCharacterLibrary_Lookup(s_nativeCharacterLibrary.byDirectory, directory, true), index, xa);
}

const char *NativeCharacterLibrary_VoicePath(const struct NativeCharacterMetadata *entry, int index, bool xa)
{
	if (entry == NULL || index < 0 || index >= (xa ? NATIVE_CHARACTER_XA_VOICES : NATIVE_CHARACTER_SHORT_VOICES)) { return NULL; }
	const char *path = xa ? entry->xaVoices[index] : entry->shortVoices[index];
	return path[0] != '\0' ? path : NULL;
}

int NativeCharacterLibrary_ReadVoice(const char *directory, int index, struct NativeCharacterVoiceSample *sample)
{
	return NativeCharacterLibrary_ReadVoiceFile(NativeCharacterLibrary_GetVoicePath(directory, index, 0), sample);
}

int NativeCharacterLibrary_ReadVoiceFile(const char *path, struct NativeCharacterVoiceSample *sample)
{
	if (sample == NULL) { return 0; }
	memset(sample, 0, sizeof(*sample));
	if (path == NULL) { return 0; }
	SDL_PathInfo info;
	if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE || info.size <= 8 || info.size > 512 * 1024 || (info.size - 8) % 16 != 0) { return 0; }
	size_t size = 0;
	unsigned char *bytes = SDL_LoadFile(path, &size);
	if (bytes == NULL || size != info.size) { SDL_free(bytes); return 0; }
	sample->flags = bytes[0];
	sample->volume = bytes[1];
	sample->pitch = (unsigned short)((unsigned int)bytes[2] | (unsigned int)bytes[3] << 8);
	sample->duration = (unsigned short)((unsigned int)bytes[6] | (unsigned int)bytes[7] << 8);
	sample->size = size - 8;
	sample->data = malloc(sample->size);
	if (sample->data != NULL) { memcpy(sample->data, bytes + 8, sample->size); }
	SDL_free(bytes);
	return sample->data != NULL;
}

static SDL_EnumerationResult SDLCALL NativeCharacterLibrary_Visit(void *userdata, const char *directory, const char *name)
{
	struct NativeCharacterScan *scan = userdata;
	char path[NATIVE_CHARACTER_PATH_BYTES];
	SDL_PathInfo info;
	if (!NativeCharacterLibrary_Join(path, sizeof(path), directory, name) || !SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_DIRECTORY)
	{
		return SDL_ENUM_CONTINUE;
	}
	struct NativeCharacterEntry item;
	if (!NativeCharacterLibrary_Read(path, &item.metadata, &item.activationKnown)) { return SDL_ENUM_CONTINUE; }
	for (size_t i = 0; i < scan->count; i++)
	{
		if (strcmp(scan->items[i].metadata.identity, item.metadata.identity) == 0) { return SDL_ENUM_CONTINUE; }
	}
	if (scan->count >= SIZE_MAX / sizeof(*scan->items) - 1) { scan->failed = 1; return SDL_ENUM_FAILURE; }
	void *next = realloc(scan->items, (scan->count + 1) * sizeof(*scan->items));
	if (next == NULL) { scan->failed = 1; return SDL_ENUM_FAILURE; }
	scan->items = next;
	scan->items[scan->count++] = item;
	return SDL_ENUM_CONTINUE;
}

static int NativeCharacterLibrary_Compare(const void *a, const void *b)
{
	const struct NativeCharacterMetadata *left = a, *right = b;
	int order = SDL_strcasecmp(left->name, right->name);
	return order != 0 ? order : strcmp(left->identity, right->identity);
}

static int NativeCharacterLibrary_CompareIdentity(const void *a, const void *b)
{
	return strcmp((*(const struct NativeCharacterMetadata *const *)a)->identity,
	              (*(const struct NativeCharacterMetadata *const *)b)->identity);
}

static int NativeCharacterLibrary_CompareDirectory(const void *a, const void *b)
{
	return strcmp((*(const struct NativeCharacterMetadata *const *)a)->directory,
	              (*(const struct NativeCharacterMetadata *const *)b)->directory);
}

int NativeCharacterLibrary_Refresh(const char *directory)
{
	struct NativeCharacterScan scan = {0};
	if (directory == NULL || !NativeCharacterLibrary_Copy(scan.root, sizeof(scan.root), directory) ||
	    !SDL_EnumerateDirectory(directory, NativeCharacterLibrary_Visit, &scan) || scan.failed)
	{
		free(scan.items);
		return 0;
	}
	// Name order is stable across filesystems and shared by menus and rosters.
	if (scan.count > 1) { qsort(scan.items, scan.count, sizeof(*scan.items), NativeCharacterLibrary_Compare); }
	if (scan.count > 0)
	{
		scan.byIdentity = malloc(scan.count * sizeof(*scan.byIdentity));
		scan.byDirectory = malloc(scan.count * sizeof(*scan.byDirectory));
		scan.active = malloc(scan.count * sizeof(*scan.active));
		if (scan.byIdentity == NULL || scan.byDirectory == NULL || scan.active == NULL)
		{
			free(scan.byIdentity);
			free(scan.byDirectory);
			free(scan.active);
			free(scan.items);
			return 0;
		}
		for (size_t i = 0; i < scan.count; i++)
		{
			scan.byIdentity[i] = scan.byDirectory[i] = &scan.items[i].metadata;
		}
		qsort(scan.byIdentity, scan.count, sizeof(*scan.byIdentity), NativeCharacterLibrary_CompareIdentity);
		qsort(scan.byDirectory, scan.count, sizeof(*scan.byDirectory), NativeCharacterLibrary_CompareDirectory);
	}
	NativeCharacterLibrary_Shutdown();
	s_nativeCharacterLibrary = scan;
	return 1;
}

int NativeCharacterLibrary_RefreshAssets(void)
{
	char directory[NATIVE_CHARACTER_PATH_BYTES];
	return NativeAssets_BuildPath("characters", directory, sizeof(directory)) && NativeCharacterLibrary_Refresh(directory);
}

size_t NativeCharacterLibrary_Count(void) { return s_nativeCharacterLibrary.count; }

const struct NativeCharacterMetadata *NativeCharacterLibrary_Get(size_t index)
{
	return index < s_nativeCharacterLibrary.count ? &s_nativeCharacterLibrary.items[index].metadata : NULL;
}

void NativeCharacterLibrary_Shutdown(void)
{
	s_characterLibraryGeneration++;
	free(s_nativeCharacterLibrary.items);
	free(s_nativeCharacterLibrary.byIdentity);
	free(s_nativeCharacterLibrary.byDirectory);
	free(s_nativeCharacterLibrary.active);
	memset(&s_nativeCharacterLibrary, 0, sizeof(s_nativeCharacterLibrary));
}

const struct NativeCharacterMetadata *NativeCharacterLibrary_Find(const char *identity)
{
	return NativeCharacterLibrary_Lookup(s_nativeCharacterLibrary.byIdentity, identity, false);
}

size_t NativeCharacterLibrary_IndexOf(const struct NativeCharacterMetadata *entry)
{
	return entry != NULL && NativeCharacterLibrary_Find(entry->identity) == entry
	           ? (size_t)((const struct NativeCharacterEntry *)entry - s_nativeCharacterLibrary.items) : SIZE_MAX;
}

const char *NativeCharacterLibrary_ModelKey(int detail)
{
	static const char *const keys[NATIVE_CHARACTER_MODEL_DETAILS] = {
	    "hi", "med", "low", "podium_win", "podium_win_2", "podium_lose", "podium_lose_2"};
	return detail >= 0 && detail < NATIVE_CHARACTER_MODEL_DETAILS ? keys[detail] : NULL;
}

const char *NativeCharacterLibrary_AnimationKey(int animation)
{
	static const char *const keys[NATIVE_CHARACTER_ANIMATIONS] = {"turn", "reverse", "bump", "jump"};
	return animation >= 0 && animation < NATIVE_CHARACTER_ANIMATIONS ? keys[animation] : NULL;
}

const char *NativeCharacterLibrary_SourceKey(int source)
{
	static const char *const keys[NATIVE_CHARACTER_SOURCES] = {"custom", "fallback", "off"};
	return source >= 0 && source < NATIVE_CHARACTER_SOURCES ? keys[source] : NULL;
}

/* Short voices follow the retail OtherFX pair; lines follow the retail voice sets. */
const char *NativeCharacterLibrary_VoiceKey(int index, bool xa)
{
	static const char *const shortKeys[NATIVE_CHARACTER_SHORT_VOICES] = {"boost_short", "hurt_short"};
	static const char *const lineKeys[NATIVE_CHARACTER_XA_VOICES] = {
	    "boost_1", "boost_2", "hurt_1", "hurt_2", "spin_1", "spin_2", "jump_1", "jump_2", "taunt_1", "taunt_2",
	    "protected_1", "protected_2", "overtake_1", "overtake_2", "attack_1", "attack_2"};
	int count = xa ? NATIVE_CHARACTER_XA_VOICES : NATIVE_CHARACTER_SHORT_VOICES;
	if (index < 0 || index >= count) { return NULL; }
	return xa ? lineKeys[index] : shortKeys[index];
}

const char *NativeCharacterLibrary_ModelPath(const struct NativeCharacterMetadata *entry, int detail)
{
	bool valid = entry != NULL && detail >= 0 && detail < NATIVE_CHARACTER_MODEL_DETAILS;
	return valid && entry->models[detail][0] != '\0' ? entry->models[detail] : NULL;
}

// Package-relative form of a path produced by NativeCharacterLibrary_AssetPath.
static const char *NativeCharacterLibrary_Relative(const struct NativeCharacterMetadata *entry, const char *path)
{
	size_t length = strlen(entry->directory);
	return strncmp(path, entry->directory, length) == 0 && path[length] == '/' ? path + length + 1 : NULL;
}

// Manifest value for a model detail: package-relative, "fallback", or NULL when outside the package.
static const char *NativeCharacterLibrary_ModelValue(const struct NativeCharacterMetadata *entry, int detail)
{
	const char *model = NativeCharacterLibrary_ModelPath(entry, detail);
	return model != NULL ? NativeCharacterLibrary_Relative(entry, model) : "fallback";
}

static const char *NativeCharacterLibrary_MissingVoicesValue(const struct NativeCharacterMetadata *entry)
{
	return NativeCharacterLibrary_SourceKey(entry->muteMissingVoices ? NATIVE_CHARACTER_SOURCE_OFF : NATIVE_CHARACTER_SOURCE_FALLBACK);
}

static bool NativeCharacterLibrary_ValidText(const struct NativeCharacterMetadata *entry)
{
	return NativeIni_ValidText(entry->name, sizeof(entry->name), false) &&
	       NativeIni_ValidText(entry->shortName, sizeof(entry->shortName), true) &&
	       NativeIni_ValidText(entry->author, sizeof(entry->author), true) &&
	       NativeIni_ValidText(entry->base, sizeof(entry->base), false) &&
	       NativeIni_ValidText(entry->skinOf, sizeof(entry->skinOf), true) &&
	       NativeIni_ValidText(entry->mask, sizeof(entry->mask), true) &&
	       NativeIni_ValidText(entry->engine, sizeof(entry->engine), true) &&
	       NativeIni_ValidText(entry->wheels, sizeof(entry->wheels), true) &&
	       NativeIni_ValidText(entry->mapColor, sizeof(entry->mapColor), true);
}

static bool NativeCharacterLibrary_ImportWriter(FILE *file, const void *context)
{
	const struct NativeCharacterMetadata *entry = context;
	bool ok = NativeIni_WriteSection(file, "character") &&
	          NativeIni_WriteValue(file, "id", entry->identity) &&
	          NativeIni_WriteValue(file, "name", entry->name) &&
	          NativeIni_WriteValue(file, "short_name", entry->shortName) &&
	          NativeIni_WriteValue(file, "author", entry->author) &&
	          NativeIni_WriteValue(file, "base", entry->base) &&
	          (entry->skinOf[0] == '\0' || NativeIni_WriteValue(file, "skin", entry->skinOf)) &&
	          NativeIni_WriteValue(file, "mask", entry->mask) &&
	          NativeIni_WriteValue(file, "engine", entry->engine) &&
	          (entry->wheels[0] == '\0' || NativeIni_WriteValue(file, "wheels", entry->wheels)) &&
	          (entry->mapColor[0] == '\0' || NativeIni_WriteValue(file, "map_color", entry->mapColor)) &&
	          NativeIni_WriteSection(file, "assets");
	for (int detail = 0; ok && detail < NATIVE_CHARACTER_MODEL_DETAILS; detail++)
	{
		const char *relative = NativeCharacterLibrary_ModelValue(entry, detail);
		ok = relative != NULL && NativeIni_WriteValue(file, NativeCharacterLibrary_ModelKey(detail), relative);
	}
	const char *icons[] = {entry->iconPixels, entry->iconClut};
	const char *iconKeys[] = {"icon_pixels", "icon_clut"};
	for (size_t i = 0; ok && i < sizeof(icons) / sizeof(icons[0]); i++)
	{
		if (icons[i][0] == '\0') { continue; }
		const char *relative = NativeCharacterLibrary_Relative(entry, icons[i]);
		ok = relative != NULL && NativeIni_WriteValue(file, iconKeys[i], relative);
	}
	ok = ok && NativeIni_WriteSection(file, "animations");
	for (int animation = 0; ok && animation < NATIVE_CHARACTER_ANIMATIONS; animation++)
	{
		const char *source = NativeCharacterLibrary_SourceKey(entry->animations[animation]);
		ok = source != NULL && NativeIni_WriteValue(file, NativeCharacterLibrary_AnimationKey(animation), source);
	}
	const char *voices = NativeCharacterLibrary_SourceKey(entry->voices);
	ok = ok && voices != NULL && NativeIni_WriteSection(file, "audio") && NativeIni_WriteValue(file, "voices", voices) &&
	     NativeIni_WriteValue(file, "missing_voices", NativeCharacterLibrary_MissingVoicesValue(entry));
	for (int i = 0; ok && i < NATIVE_CHARACTER_SHORT_VOICES + NATIVE_CHARACTER_XA_VOICES; i++)
	{
		bool xa = i >= NATIVE_CHARACTER_SHORT_VOICES;
		int index = xa ? i - NATIVE_CHARACTER_SHORT_VOICES : i;
		const char *path = xa ? entry->xaVoices[index] : entry->shortVoices[index];
		if (path[0] == '\0') { continue; }
		const char *relative = NativeCharacterLibrary_Relative(entry, path);
		ok = relative != NULL && NativeIni_WriteValue(file, NativeCharacterLibrary_VoiceKey(index, xa), relative);
	}
	return ok;
}

int NativeCharacterLibrary_WriteImportManifest(const struct NativeCharacterMetadata *entry)
{
	char path[NATIVE_CHARACTER_PATH_BYTES];
	return entry != NULL && NativeIni_ValidText(entry->identity, sizeof(entry->identity), false) &&
	       NativeCharacterLibrary_ValidText(entry) &&
	       NativeCharacterLibrary_Join(path, sizeof(path), entry->directory, "character.ini") &&
	       NativeIni_Save(path, NativeCharacterLibrary_ImportWriter, entry);
}

int NativeCharacterLibrary_Save(const struct NativeCharacterMetadata *edited)
{
	struct NativeCharacterMetadata *live = (struct NativeCharacterMetadata *)NativeCharacterLibrary_Find(edited != NULL ? edited->identity : NULL);
	char path[NATIVE_CHARACTER_PATH_BYTES];
	if (live == NULL || strcmp(live->directory, edited->directory) != 0 ||
	    !NativeCharacterLibrary_ValidText(edited) || edited->active != live->active ||
	    !NativeCharacterLibrary_Join(path, sizeof(path), live->directory, "character.ini"))
	{
		return 0;
	}
	enum { CHARACTER_FIELDS = 10, VOICE_FIELDS = 2 };
	const char *voices = NativeCharacterLibrary_SourceKey(edited->voices);
	if (voices == NULL) { return 0; }
	struct NativeIniUpdate updates[CHARACTER_FIELDS + NATIVE_CHARACTER_MODEL_DETAILS + NATIVE_CHARACTER_ANIMATIONS + VOICE_FIELDS] = {
		{"character", "name", edited->name},
		{"character", "short_name", edited->shortName[0] != '\0' ? edited->shortName : NULL},
		{"character", "author", edited->author[0] != '\0' ? edited->author : NULL},
		{"character", "base", edited->base},
		{"character", "skin", edited->skinOf[0] != '\0' ? edited->skinOf : NULL},
		{"character", "mask", edited->mask[0] != '\0' ? edited->mask : NULL},
		{"character", "engine", edited->engine[0] != '\0' ? edited->engine : NULL},
		{"character", "wheels", edited->wheels[0] != '\0' ? edited->wheels : NULL},
		{"character", "map_color", edited->mapColor[0] != '\0' ? edited->mapColor : NULL},
		{"character", "active", edited->active ? "on" : "off"},
	};
	for (int detail = 0; detail < NATIVE_CHARACTER_MODEL_DETAILS; detail++)
	{
		const char *relative = NativeCharacterLibrary_ModelValue(edited, detail);
		if (relative == NULL) { return 0; }
		updates[CHARACTER_FIELDS + detail] = (struct NativeIniUpdate){"assets", NativeCharacterLibrary_ModelKey(detail), relative};
	}
	for (int animation = 0; animation < NATIVE_CHARACTER_ANIMATIONS; animation++)
	{
		const char *source = NativeCharacterLibrary_SourceKey(edited->animations[animation]);
		if (source == NULL) { return 0; }
		updates[CHARACTER_FIELDS + NATIVE_CHARACTER_MODEL_DETAILS + animation] =
		    (struct NativeIniUpdate){"animations", NativeCharacterLibrary_AnimationKey(animation), source};
	}
	struct NativeIniUpdate *voiceUpdates = &updates[CHARACTER_FIELDS + NATIVE_CHARACTER_MODEL_DETAILS + NATIVE_CHARACTER_ANIMATIONS];
	voiceUpdates[0] = (struct NativeIniUpdate){"audio", "voices", voices};
	voiceUpdates[1] = (struct NativeIniUpdate){"audio", "missing_voices", NativeCharacterLibrary_MissingVoicesValue(edited)};
	if (!NativeIni_Update(path, updates, sizeof(updates) / sizeof(updates[0]))) { return 0; }
	// Publish in place: addresses borrowed by menus and rosters stay valid.
	memcpy(live, edited, sizeof(*live));
	s_nativeCharacterLibrary.items[NativeCharacterLibrary_IndexOf(live)].activationKnown = true;
	s_nativeCharacterLibrary.prepared = false;
	if (s_nativeCharacterLibrary.resolveBase != NULL)
	{
		NativeCharacterLibrary_PrepareActive(s_nativeCharacterLibrary.resolveBase);
	}
	return 1;
}

// A parent must be active and standalone by its own manifest, so skins never chain;
// a custom identity takes precedence over a retail name.
static void NativeCharacterLibrary_ResolveSkin(struct NativeCharacterScan *scan, struct NativeCharacterEntry *item)
{
	const char *parent = item->metadata.skinOf;
	item->skinRetailID = -1;
	item->skinCustom = NULL;
	if (!item->metadata.active || parent[0] == '\0') { return; }
	const struct NativeCharacterMetadata *custom = NativeCharacterLibrary_Find(parent);
	if (custom != NULL)
	{
		if (custom != &item->metadata && custom->active && custom->skinOf[0] == '\0') { item->skinCustom = custom; }
		return;
	}
	item->skinRetailID = scan->resolveBase(parent);
}

// Rebuilt only after a scan or edit, never for each menu row or opponent query.
void NativeCharacterLibrary_PrepareActive(int (*resolveBase)(const char *))
{
	struct NativeCharacterScan *scan = &s_nativeCharacterLibrary;
	if (resolveBase == NULL || (scan->prepared && scan->resolveBase == resolveBase)) { return; }
	scan->resolveBase = resolveBase;
	size_t admitted = 0;
	for (size_t i = 0; i < scan->count; i++)
	{
		struct NativeCharacterEntry *item = &scan->items[i];
		// Newly installed characters start active; invalid bases are never active.
		bool valid = resolveBase(item->metadata.base) >= 0;
		bool active = valid && (!item->activationKnown || item->metadata.active);
		if (!item->activationKnown || item->metadata.active != active)
		{
			char path[NATIVE_CHARACTER_PATH_BYTES];
			const struct NativeIniUpdate update = {"character", "active", active ? "on" : "off"};
			// Only persist the preference, keeping model/audio metadata untouched.
			if (NativeCharacterLibrary_Join(path, sizeof(path), item->metadata.directory, "character.ini"))
			{
				if (!NativeIni_Update(path, &update, 1))
				{
					SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot save character activation: %s", path);
				}
			}
			item->activationKnown = true;
			item->metadata.active = active;
		}
		if (active) { scan->active[admitted++] = &item->metadata; }
	}
	for (size_t i = 0; i < scan->count; i++)
	{
		NativeCharacterLibrary_ResolveSkin(scan, &scan->items[i]);
	}
	scan->activeCount = admitted;
	scan->prepared = true;
}

size_t NativeCharacterLibrary_ActiveCount(void) { return s_nativeCharacterLibrary.activeCount; }

const struct NativeCharacterMetadata *NativeCharacterLibrary_GetActive(size_t index)
{
	return index < s_nativeCharacterLibrary.activeCount ? s_nativeCharacterLibrary.active[index] : NULL;
}

int NativeCharacterLibrary_SetActive(const struct NativeCharacterMetadata *entry, bool active)
{
	struct NativeCharacterScan *scan = &s_nativeCharacterLibrary;
	if (entry == NULL || NativeCharacterLibrary_Find(entry->identity) != entry || scan->resolveBase == NULL) { return 0; }
	NativeCharacterLibrary_PrepareActive(scan->resolveBase);
	if (active && scan->resolveBase(entry->base) < 0) { return 0; }
	char path[NATIVE_CHARACTER_PATH_BYTES];
	const struct NativeIniUpdate update = {"character", "active", active ? "on" : "off"};
	if (!NativeCharacterLibrary_Join(path, sizeof(path), entry->directory, "character.ini") || !NativeIni_Update(path, &update, 1)) { return 0; }
	((struct NativeCharacterMetadata *)entry)->active = active;
	scan->items[NativeCharacterLibrary_IndexOf(entry)].activationKnown = true;
	scan->prepared = false;
	NativeCharacterLibrary_PrepareActive(scan->resolveBase);
	return 1;
}

int NativeCharacterLibrary_AssignModel(struct NativeCharacterMetadata *entry, int detail, const char *relativePath)
{
	if (entry == NULL || detail < 0 || detail >= NATIVE_CHARACTER_MODEL_DETAILS) { return 0; }
	char path[NATIVE_CHARACTER_PATH_BYTES] = {0};
	if (relativePath != NULL && !NativeCharacterLibrary_AssetPath(path, sizeof(path), entry->directory, relativePath))
	{
		return 0;
	}
	if (relativePath != NULL && NativeCharacterModel_IsPodiumPose(path) != (detail >= NATIVE_CHARACTER_RACER_DETAILS)) { return 0; }
	memcpy(entry->models[detail], path, sizeof(path));
	return 1;
}

int NativeCharacterLibrary_SetModel(const struct NativeCharacterMetadata *entry, int detail, const char *relativePath)
{
	if (entry == NULL) { return 0; }
	struct NativeCharacterMetadata edited = *entry;
	return NativeCharacterLibrary_AssignModel(&edited, detail, relativePath) && NativeCharacterLibrary_Save(&edited);
}

int NativeCharacterLibrary_SetAnimation(const struct NativeCharacterMetadata *entry, int animation, int source)
{
	if (entry == NULL || animation < 0 || animation >= NATIVE_CHARACTER_ANIMATIONS ||
	    source < 0 || source >= NATIVE_CHARACTER_SOURCES) { return 0; }
	struct NativeCharacterMetadata edited = *entry;
	edited.animations[animation] = (unsigned char)source;
	return NativeCharacterLibrary_Save(&edited);
}

int NativeCharacterLibrary_SetSkin(const struct NativeCharacterMetadata *entry, const char *skinOf)
{
	if (entry == NULL || skinOf == NULL) { return 0; }
	struct NativeCharacterMetadata edited = *entry;
	return NativeCharacterLibrary_Copy(edited.skinOf, sizeof(edited.skinOf), skinOf) && NativeCharacterLibrary_Save(&edited);
}

bool NativeCharacterLibrary_SkinParent(const struct NativeCharacterMetadata *entry, int *retailID,
                                       const struct NativeCharacterMetadata **custom)
{
	const struct NativeCharacterScan *scan = &s_nativeCharacterLibrary;
	*retailID = -1;
	*custom = NULL;
	if (entry == NULL || !scan->prepared || NativeCharacterLibrary_Find(entry->identity) != entry) { return false; }
	const struct NativeCharacterEntry *item = &scan->items[NativeCharacterLibrary_IndexOf(entry)];
	*retailID = item->skinRetailID;
	*custom = item->skinCustom;
	return *retailID >= 0 || *custom != NULL;
}

int NativeCharacterLibrary_SetVoices(const struct NativeCharacterMetadata *entry, int source, bool muteMissing)
{
	if (entry == NULL || source < 0 || source >= NATIVE_CHARACTER_SOURCES) { return 0; }
	struct NativeCharacterMetadata edited = *entry;
	edited.voices = (unsigned char)source;
	edited.muteMissingVoices = muteMissing;
	return NativeCharacterLibrary_Save(&edited);
}

struct NativeCharacterModelCandidate
{
	char path[NATIVE_CHARACTER_PATH_BYTES];
	bool podium;
};

struct NativeCharacterModels
{
	struct NativeCharacterModelCandidate *items;
	size_t count;
	size_t prefix;
	int depth;
	int failed;
};

enum { NATIVE_CHARACTER_MODEL_SCAN_DEPTH = 4 };

static int NativeCharacterLibrary_IsModelFile(const char *name)
{
	size_t length = strlen(name);
	return length > 4 && SDL_strcasecmp(name + length - 4, ".ctr") == 0;
}

static SDL_EnumerationResult SDLCALL NativeCharacterLibrary_VisitModel(void *userdata, const char *directory, const char *name)
{
	struct NativeCharacterModels *models = userdata;
	char path[NATIVE_CHARACTER_PATH_BYTES];
	SDL_PathInfo info;
	if (!NativeCharacterLibrary_Join(path, sizeof(path), directory, name) || !SDL_GetPathInfo(path, &info)) { return SDL_ENUM_CONTINUE; }
	if (info.type == SDL_PATHTYPE_DIRECTORY)
	{
		if (models->depth + 1 < NATIVE_CHARACTER_MODEL_SCAN_DEPTH)
		{
			models->depth++;
			int ok = SDL_EnumerateDirectory(path, NativeCharacterLibrary_VisitModel, models);
			models->depth--;
			if (!ok || models->failed) { return SDL_ENUM_FAILURE; }
		}
		return SDL_ENUM_CONTINUE;
	}
	if (info.type != SDL_PATHTYPE_FILE || !NativeCharacterLibrary_IsModelFile(name) || strlen(path) <= models->prefix)
	{
		return SDL_ENUM_CONTINUE;
	}
	void *next = realloc(models->items, (models->count + 1) * sizeof(*models->items));
	if (next == NULL) { models->failed = 1; return SDL_ENUM_FAILURE; }
	models->items = next;
	struct NativeCharacterModelCandidate *candidate = &models->items[models->count++];
	candidate->podium = NativeCharacterModel_IsPodiumPose(path);
	// Store with forward slashes and without duplicated separators, as written to character.ini.
	char *out = candidate->path;
	size_t written = 0;
	for (const char *p = path + models->prefix; *p != '\0'; p++)
	{
		char c = *p == '\\' ? '/' : *p;
		if (c == '/' && (written == 0 || out[written - 1] == '/')) { continue; }
		out[written++] = c;
	}
	out[written] = '\0';
	return SDL_ENUM_CONTINUE;
}

static int NativeCharacterLibrary_ComparePaths(const void *a, const void *b)
{
	return SDL_strcasecmp(((const struct NativeCharacterModelCandidate *)a)->path, ((const struct NativeCharacterModelCandidate *)b)->path);
}

struct NativeCharacterModels *NativeCharacterLibrary_ScanModels(const struct NativeCharacterMetadata *entry)
{
	struct NativeCharacterModels *models = entry != NULL ? calloc(1, sizeof(*models)) : NULL;
	if (models == NULL) { return NULL; }
	models->prefix = strlen(entry->directory);
	if (!SDL_EnumerateDirectory(entry->directory, NativeCharacterLibrary_VisitModel, models) || models->failed)
	{
		NativeCharacterModels_Free(models);
		return NULL;
	}
	if (models->count > 1) { qsort(models->items, models->count, sizeof(*models->items), NativeCharacterLibrary_ComparePaths); }
	return models;
}

size_t NativeCharacterModels_Count(const struct NativeCharacterModels *models) { return models != NULL ? models->count : 0; }

const char *NativeCharacterModels_Get(const struct NativeCharacterModels *models, size_t index)
{
	return models != NULL && index < models->count ? models->items[index].path : NULL;
}

bool NativeCharacterModels_IsPodium(const struct NativeCharacterModels *models, size_t index)
{
	return models != NULL && index < models->count && models->items[index].podium;
}

void NativeCharacterModels_Free(struct NativeCharacterModels *models)
{
	if (models != NULL) { free(models->items); }
	free(models);
}

int NativeCharacterLibrary_Delete(const struct NativeCharacterMetadata *entry)
{
	char root[NATIVE_CHARACTER_PATH_BYTES];
	if (entry == NULL || NativeCharacterLibrary_Find(entry->identity) != entry ||
	    !NativeExternalFile_IsImmediateChild(s_nativeCharacterLibrary.root, entry->directory))
	{
		return 0;
	}
	memcpy(root, s_nativeCharacterLibrary.root, sizeof(root));
	int removed = NativeExternalFile_RemoveTree(entry->directory);
	// Even a partial removal changes what is installed: always publish a new scan.
	return NativeCharacterLibrary_Refresh(root) && removed;
}
