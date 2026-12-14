#include <platform/custom-tracks/native_track_library.h>
#include <platform/native_hash.h>
#include <platform/native_ini.h>
#include <platform/native_external_file.h>

#include <SDL3/SDL.h>
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum
{
	NATIVE_TRACK_PATH_MAX = 1024,
	NATIVE_TRACK_LINE_MAX = 512,
	NATIVE_TRACK_FIELD_MAX = 256,
};

struct NativeTrackLibraryScan
{
	struct NativeTrackRegistry *registry;
	struct NativeTrackScanResult result;
};

static struct NativeTrackRegistry *s_nativeTrackLibrary;
static const struct NativeTrackRegistry *s_nativeTrackOverride;

enum
{
	TRACK_DETECT_MAX_BYTES = 64 * 1024 * 1024,
	TRACK_DETECT_HEADER_BYTES = 0x18c,
	TRACK_DETECT_INST_BYTES = 0x40,
	TRACK_DETECT_NAV_TABLE_OFFSET = 0x188,
	TRACK_DETECT_NAV_PATHS = 3,
	TRACK_DETECT_NAV_HEADER_BYTES = 0x4c,
	TRACK_DETECT_NAV_FRAME_BYTES = 0x14,
	TRACK_DETECT_NAV_MAGIC = 0xecfd,
	TRACK_DETECT_MODEL_ID_OFFSET = 0x10,
	TRACK_DETECT_TIME_1 = 0x5c,
	TRACK_DETECT_TIME_2 = 0x64,
	TRACK_DETECT_TIME_3 = 0x65,
	TRACK_DETECT_CRYSTAL = 0x60,
	TRACK_DETECT_C = 0x93,
	TRACK_DETECT_R = 0x95,
};

static const char *const s_trackMapChoices[NATIVE_TRACK_MAP_CHOICES] = {"original", "detailed", "simple"};

static uint32_t TrackDetect_Read32(const unsigned char *p)
{
	return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static int TrackDetect_BotPaths(const unsigned char *payload, uint32_t size)
{
	uint32_t table = TrackDetect_Read32(payload + TRACK_DETECT_NAV_TABLE_OFFSET);
	if (table == 0)
	{
		return 0;
	}
	if (table > size || size - table < TRACK_DETECT_NAV_PATHS * 4)
	{
		return -1;
	}
	int valid = 0;
	for (int i = 0; i < TRACK_DETECT_NAV_PATHS; i++)
	{
		uint32_t path = TrackDetect_Read32(payload + table + i * 4);
		if (path == 0) { continue; }
		if (path > size || size - path < TRACK_DETECT_NAV_HEADER_BYTES) { return -1; }
		unsigned int magic = payload[path] | (unsigned int)payload[path + 1] << 8;
		unsigned int points = payload[path + 2] | (unsigned int)payload[path + 3] << 8;
		if (magic != TRACK_DETECT_NAV_MAGIC || points < 2 || points > 0x7fff) { continue; }
		if (points + 1 > (size - path - TRACK_DETECT_NAV_HEADER_BYTES) / TRACK_DETECT_NAV_FRAME_BYTES) { return -1; }
		valid = 1;
	}
	return valid;
}

/* These are hints about placed objects, not a gameplay validation. LEV pointers
   are offsets from the payload, not from the beginning of the file. */
static int TrackDetect_Lev(const unsigned char *bytes, size_t size, unsigned int *modes)
{
	if (bytes == NULL || size < 4 + TRACK_DETECT_HEADER_BYTES)
	{
		return 0;
	}
	uint32_t payloadSize = TrackDetect_Read32(bytes);
	if (payloadSize > size - 4 || payloadSize < TRACK_DETECT_HEADER_BYTES)
	{
		return 0;
	}
	const unsigned char *payload = bytes + 4;
	int botPaths = TrackDetect_BotPaths(payload, payloadSize);
	if (botPaths < 0)
	{
		return 0;
	}
	uint32_t count = TrackDetect_Read32(payload + 0x0c);
	uint32_t instances = TrackDetect_Read32(payload + 0x10);
	if (instances > payloadSize || count > (payloadSize - instances) / TRACK_DETECT_INST_BYTES || (count != 0 && instances == 0))
	{
		return 0;
	}
	unsigned int found = NATIVE_TRACK_DETECTED_TIME_TRIAL | NATIVE_TRACK_DETECTED_VS;
	unsigned int letters = 0;
	for (uint32_t i = 0; i < count; i++)
	{
		const unsigned char *inst = payload + instances + i * TRACK_DETECT_INST_BYTES;
		uint32_t model = TrackDetect_Read32(inst + 0x10);
		if (model == 0 || model > payloadSize || payloadSize - model < TRACK_DETECT_MODEL_ID_OFFSET + 2)
		{
			return 0;
		}
		unsigned int id = payload[model + TRACK_DETECT_MODEL_ID_OFFSET] | (unsigned int)payload[model + TRACK_DETECT_MODEL_ID_OFFSET + 1] << 8;
		if (id == TRACK_DETECT_TIME_1 || id == TRACK_DETECT_TIME_2 || id == TRACK_DETECT_TIME_3) { found |= NATIVE_TRACK_DETECTED_RELIC; }
		if (id == TRACK_DETECT_CRYSTAL) { found |= NATIVE_TRACK_DETECTED_CRYSTAL; }
		if (id >= TRACK_DETECT_C && id <= TRACK_DETECT_R) { letters |= 1u << (id - TRACK_DETECT_C); }
	}
	if (botPaths)
	{
		found |= NATIVE_TRACK_DETECTED_ARCADE;
	}
	if (letters == 7) { found |= NATIVE_TRACK_DETECTED_CTR; }
	*modes = found;
	return 1;
}

static int TrackDetect_File(const char *path, unsigned int *modes)
{
	SDL_PathInfo info;
	if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE || info.size > TRACK_DETECT_MAX_BYTES)
	{
		return 0;
	}
	size_t size = 0;
	unsigned char *bytes = SDL_LoadFile(path, &size);
	int known = TrackDetect_Lev(bytes, size, modes);
	SDL_free(bytes);
	return known;
}

/* Large shared atlas rectangles are a hint, not proof, that low LOD is unusable. */
static int TrackDetect_TrackRomLod(const unsigned char *bytes, size_t size)
{
	if (bytes == NULL || size < 8) { return 0; }
	uint32_t end = TrackDetect_Read32(bytes);
	if (end > size - 4 || end < 4) { return 0; }
	const unsigned char *p = bytes + 4;
	uint32_t mesh = TrackDetect_Read32(p);
	if (mesh > end || end - mesh < 16) { return 0; }
	uint32_t count = TrackDetect_Read32(p + mesh);
	uint32_t quads = TrackDetect_Read32(p + mesh + 12);
	if (count < 100 || quads > end || count > (end - quads) / 92) { return 0; }
	uint32_t matches = 0;
	for (uint32_t i = 0; i < count; i++)
	{
		uint32_t tex = TrackDetect_Read32(p + quads + i * 92 + 64);
		if (tex > end || end - tex < 12) { return 0; }
		const unsigned char *t = p + tex;
		unsigned int minU = 255, maxU = 0, minV = 255, maxV = 0;
		const int offsets[] = {0, 4, 8, 10};
		for (int j = 0; j < 4; j++)
		{
			unsigned int u = t[offsets[j]], v = t[offsets[j] + 1];
			if (u < minU) { minU = u; } if (u > maxU) { maxU = u; }
			if (v < minV) { minV = v; } if (v > maxV) { maxV = v; }
		}
		if (minU == 0 && maxU == 127 && minV == 0 && maxV == 127) { matches++; }
	}
	return matches >= count - count / 4;
}

static int NativeTrackLibrary_Join(char *output, size_t size, const char *directory, const char *name)
{
	int length = snprintf(output, size, "%s/%s", directory, name);
	return length >= 0 && (size_t)length < size;
}

int NativeTrackLibrary_ReadDirectory(struct NativeTrackRegistry *registry, const char *directory, const char *name)
{
	char manifest[NATIVE_TRACK_PATH_MAX];
	if (!NativeTrackLibrary_Join(manifest, sizeof(manifest), directory, "track.ini"))
	{
		return 0;
	}
	FILE *file = fopen(manifest, "rb");
	if (file == NULL && errno != ENOENT)
	{
		return 0;
	}
	char fields[9][NATIVE_TRACK_FIELD_MAX + 7] = {{0}};
	const char *keys[] = {"id", "title", "author", "music", "relic_sapphire", "relic_gold", "relic_platinum", "trackrom_lod", "minimap"};
	unsigned int seen = 0;
	char buffer[NATIVE_TRACK_LINE_MAX];
	struct NativeIniLine line;
	enum NativeIniReadResult readResult = NATIVE_INI_READ_END;
	int valid = 1;
	while (file != NULL && (readResult = NativeIni_Read(file, buffer, sizeof(buffer), true, &line)) == NATIVE_INI_READ_RECORD)
	{
		if (line.type != NATIVE_INI_VALUE)
		{
			valid = 0;
			break;
		}
		const char *key = line.key;
		if (strcmp(key, "high_detail") == 0) { key = "trackrom_lod"; }
		const char *value = line.value;
		size_t index = 0;
		while (index < SDL_arraysize(keys) && strcmp(key, keys[index]) != 0)
		{
			index++;
		}
		unsigned int bit = 1u << index;
		if ((seen & bit) != 0 || (*value == '\0' && index != 3))
		{
			valid = 0;
			break;
		}
		seen |= bit;
		if (index < SDL_arraysize(keys))
		{
			if (strlen(value) >= (index == 3 ? sizeof(fields[index]) : NATIVE_TRACK_FIELD_MAX))
			{
				if (index == 3) { strcpy(fields[index], "invalid"); continue; }
				valid = 0;
				break;
			}
			strcpy(fields[index], value);
		}
		else
		{
			valid = 0;
			break;
		}
	}
	if (readResult != NATIVE_INI_READ_END && readResult != NATIVE_INI_READ_RECORD)
	{
		valid = 0;
	}
	if (file != NULL)
	{
		if (fclose(file) != 0) { valid = 0; }
	}

	char paths[3][NATIVE_TRACK_PATH_MAX] = {{0}};
	const char *fileNames[] = {"track.lev", "track.vrm", "track.sca"};
	for (size_t i = 0; valid && i < SDL_arraysize(paths); i++)
	{
		SDL_PathInfo info;
		if (!NativeTrackLibrary_Join(paths[i], sizeof(paths[i]), directory, fileNames[i]))
		{
			valid = 0;
			break;
		}
		if (!SDL_GetPathInfo(paths[i], &info))
		{
			if (i == 2)
			{
				paths[i][0] = '\0';
				continue;
			}
			valid = 0;
		}
		else if (info.type != SDL_PATHTYPE_FILE)
		{
			valid = 0;
		}
	}
	if (!valid)
	{
		return 0;
	}
	if ((seen & (1u << 3)) != 0 && fields[3][0] == '\0') { strcpy(fields[3], "invalid"); }
	char localID[NATIVE_TRACK_FIELD_MAX + sizeof("local:")];
	int length = snprintf(localID, sizeof(localID), "local:%s", name);
	if (length < 0 || (size_t)length >= sizeof(localID))
	{
		return 0;
	}
	struct NativeTrackMetadata metadata = {.identity = fields[0][0] ? fields[0] : localID, .identityDeclared = fields[0][0] != 0,
	    .title = fields[1][0] ? fields[1] : name,
	    .levPath = paths[0], .vrmPath = paths[1], .scaPath = paths[2][0] ? paths[2] : NULL,
	    .author = fields[2][0] ? fields[2] : NULL, .music = fields[3][0] ? fields[3] : NULL};
	for (int i = 0; i < NATIVE_TRACK_RELIC_COUNT; i++)
	{
		if ((seen & (1u << (i + 4))) != 0)
		{
			if (!NativeTrackLibrary_ParseRelicTime(fields[i + 4], &metadata.relicTimes[i])) { return 0; }
			metadata.relicTimesSet |= 1u << i;
		}
	}
	metadata.detectionKnown = TrackDetect_File(paths[0], &metadata.detectedModes);
	metadata.trackRomLodOverride = strcmp(fields[7], "on") == 0 ? NATIVE_TRACK_ROM_LOD_ON :
	                              strcmp(fields[7], "off") == 0 ? NATIVE_TRACK_ROM_LOD_OFF : NATIVE_TRACK_ROM_LOD_AUTO;
	/* Absent or unrecognised means the track's own map. */
	for (int choice = NATIVE_TRACK_MAP_ORIGINAL; choice < NATIVE_TRACK_MAP_CHOICES; choice++)
	{
		if (strcmp(fields[8], s_trackMapChoices[choice]) == 0) { metadata.minimap = (enum NativeTrackMapChoice)choice; }
	}
	SDL_PathInfo levInfo;
	if (SDL_GetPathInfo(paths[0], &levInfo) && levInfo.size <= TRACK_DETECT_MAX_BYTES)
	{
		size_t levSize = 0;
		unsigned char *lev = SDL_LoadFile(paths[0], &levSize);
		metadata.trackRomLodDetected = TrackDetect_TrackRomLod(lev, levSize);
		SDL_free(lev);
	}
	return NativeTrackRegistry_Add(registry, &metadata, NULL);
}

static SDL_EnumerationResult SDLCALL NativeTrackLibrary_Visit(void *userdata, const char *directory, const char *name)
{
	struct NativeTrackLibraryScan *scan = userdata;
	if (strncmp(name, ".import-", 8) == 0)
	{
		return SDL_ENUM_CONTINUE;
	}
	char path[NATIVE_TRACK_PATH_MAX];
	SDL_PathInfo info;
	if (!NativeTrackLibrary_Join(path, sizeof(path), directory, name))
	{
		scan->result.rejected++;
		return SDL_ENUM_CONTINUE;
	}
	if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_DIRECTORY)
	{
		return SDL_ENUM_CONTINUE;
	}
	if (NativeTrackLibrary_ReadDirectory(scan->registry, path, name))
	{
		scan->result.installed++;
	}
	else
	{
		scan->result.rejected++;
	}
	return SDL_ENUM_CONTINUE;
}

struct NativeTrackRegistry *NativeTrackLibrary_Scan(const char *directory, struct NativeTrackScanResult *result)
{
	if (result != NULL)
	{
		memset(result, 0, sizeof(*result));
	}
	if (directory == NULL || directory[0] == '\0')
	{
		return NULL;
	}
	struct NativeTrackLibraryScan scan = {0};
	scan.registry = NativeTrackRegistry_Create();
	if (scan.registry == NULL)
	{
		return NULL;
	}
	if (!SDL_EnumerateDirectory(directory, NativeTrackLibrary_Visit, &scan))
	{
		NativeTrackRegistry_Destroy(scan.registry);
		return NULL;
	}
	if (result != NULL)
	{
		*result = scan.result;
	}
	return scan.registry;
}

int NativeTrackLibrary_Refresh(const char *directory, struct NativeTrackScanResult *result)
{
	struct NativeTrackRegistry *replacement = NativeTrackLibrary_Scan(directory, result);
	if (replacement == NULL)
	{
		return 0;
	}
	NativeTrackLibrary_Replace(replacement);
	return 1;
}

void NativeTrackLibrary_Replace(struct NativeTrackRegistry *replacement)
{
	if (replacement != NULL)
	{
		struct NativeTrackRegistry *normalized = NativeTrackRegistry_Create();
		int valid = normalized != NULL;
		char fallback[32];
		snprintf(fallback, sizeof(fallback), "retail:%d", NATIVE_TRACK_DEFAULT_RETAIL_MUSIC);
		for (size_t i = 0; valid && i < NativeTrackRegistry_Count(replacement); i++)
		{
			const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(replacement, NATIVE_TRACK_CUSTOM_ID_BASE + (int)i);
			struct NativeTrackMetadata copy = *track;
			if (track->music != NULL && NativeTrackLibrary_Music(track) < 0 &&
			    (strcmp(track->music, "custom") != 0 || track->scaPath == NULL))
			{
				copy.music = track->scaPath != NULL ? "custom" : fallback;
			}
			valid = NativeTrackRegistry_Add(normalized, &copy, NULL);
		}
		if (valid)
		{
			for (size_t i = 0; i < NativeTrackRegistry_Count(replacement); i++)
			{
				const struct NativeTrackMetadata *old = NativeTrackRegistry_Get(replacement, NATIVE_TRACK_CUSTOM_ID_BASE + (int)i);
				const struct NativeTrackMetadata *fixed = NativeTrackRegistry_Get(normalized, NATIVE_TRACK_CUSTOM_ID_BASE + (int)i);
				if (old->music != NULL && fixed->music != NULL && strcmp(old->music, fixed->music) != 0)
				{
					if (!NativeTrackLibrary_SetMusic(old, old->scaPath != NULL ? -1 : NATIVE_TRACK_DEFAULT_RETAIL_MUSIC, old->scaPath != NULL))
					{
						SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot persist music fallback for track %s", old->identity);
					}
				}
			}
			NativeTrackRegistry_Destroy(replacement);
			replacement = normalized;
		}
		else { NativeTrackRegistry_Destroy(normalized); }
		NativeTrackRegistry_Destroy(s_nativeTrackLibrary);
		s_nativeTrackLibrary = replacement;
	}
}

const struct NativeTrackRegistry *NativeTrackLibrary_Current(void)
{
	return s_nativeTrackOverride != NULL ? s_nativeTrackOverride : s_nativeTrackLibrary;
}

void NativeTrackLibrary_Override(const struct NativeTrackRegistry *registry)
{
	s_nativeTrackOverride = registry;
}

static int NativeTrackLibrary_DisabledPath(const struct NativeTrackMetadata *track, char *path, size_t size)
{
	if (track == NULL || track->levPath == NULL)
	{
		return 0;
	}
	const char *separator = strrchr(track->levPath, '/');
	const char *backslash = strrchr(track->levPath, '\\');
	if (backslash != NULL && (separator == NULL || backslash > separator))
	{
		separator = backslash;
	}
	if (separator == NULL || (size_t)(separator - track->levPath) + sizeof("/.ctr-disabled") > size)
	{
		return 0;
	}
	size_t prefix = (size_t)(separator - track->levPath);
	memcpy(path, track->levPath, prefix);
	memcpy(path + prefix, "/.ctr-disabled", sizeof("/.ctr-disabled"));
	return 1;
}

const char *NativeTrackLibrary_FolderName(char *path)
{
	size_t length = strlen(path);
	while (length > 0 && (path[length - 1] == '/' || path[length - 1] == '\\')) { path[--length] = '\0'; }
	const char *name = path + length;
	while (name > path && name[-1] != '/' && name[-1] != '\\') { name--; }
	return name;
}

int NativeTrackLibrary_TrackPath(const struct NativeTrackMetadata *track, const char *name, char *path, size_t size)
{
	if (track == NULL || track->levPath == NULL) { return 0; }
	const char *slash = strrchr(track->levPath, '/');
	const char *backslash = strrchr(track->levPath, '\\');
	if (backslash != NULL && (slash == NULL || backslash > slash)) { slash = backslash; }
	if (slash == NULL || (size_t)(slash - track->levPath) + 1 + strlen(name) + 1 > size) { return 0; }
	size_t length = (size_t)(slash - track->levPath);
	memcpy(path, track->levPath, length);
	path[length++] = '/';
	strcpy(path + length, name);
	return 1;
}

int NativeTrackLibrary_Reload(struct NativeTrackRegistry *registry, const struct NativeTrackMetadata *track)
{
	char directory[NATIVE_TRACK_PATH_MAX];
	if (!NativeTrackLibrary_TrackPath(track, "", directory, sizeof(directory)))
	{
		return 0;
	}
	const char *name = NativeTrackLibrary_FolderName(directory);
	struct NativeTrackRegistry *read = NativeTrackRegistry_Create();
	const int ok = NativeTrackLibrary_ReadDirectory(read, directory, name) &&
	               NativeTrackRegistry_Update(registry != NULL ? registry : s_nativeTrackLibrary, NativeTrackRegistry_Get(read, NATIVE_TRACK_CUSTOM_ID_BASE));
	NativeTrackRegistry_Destroy(read);
	return ok;
}

int NativeTrackLibrary_Music(const struct NativeTrackMetadata *track)
{
	if (track == NULL || track->music == NULL) { return -1; }
	const char *line = track->music;
	if (strncmp(line, "retail:", 7) == 0)
	{
		char *end;
		long level = strtol(line + 7, &end, 10);
		if (end != line + 7 && *end == '\0' && level >= 0 && level < NATIVE_TRACK_RETAIL_MUSIC_COUNT) { return (int)level; }
	}
	return -1;
}

int NativeTrackLibrary_ValidText(const char *text, int allowEmpty)
{
	return NativeIni_ValidText(text, NATIVE_TRACK_FIELD_MAX, allowEmpty != 0);
}

struct NativeTrackIniWrite
{
	const struct NativeTrackMetadata *track;
	const char *title;
	const char *author;
	const char *music;
};

static bool NativeTrackLibrary_WriteIni(FILE *file, const void *context)
{
	const struct NativeTrackIniWrite *fields = context;
	const struct NativeTrackMetadata *track = fields->track;
	bool ok = NativeIni_WriteValue(file, "id", track->identity) && NativeIni_WriteValue(file, "title", fields->title);
	if (ok && fields->author[0] != '\0') { ok = NativeIni_WriteValue(file, "author", fields->author); }
	if (ok && fields->music != NULL && fields->music[0] != '\0') { ok = NativeIni_WriteValue(file, "music", fields->music); }
	static const char *const relicKeys[] = {"relic_sapphire", "relic_gold", "relic_platinum"};
	for (int i = 0; ok && i < NATIVE_TRACK_RELIC_COUNT; i++)
	{
		if ((track->relicTimesSet & (1u << i)) != 0)
		{
			char time[NATIVE_TRACK_RELIC_TEXT_BYTES];
			NativeTrackLibrary_FormatRelicTime(track->relicTimes[i], time, sizeof(time));
			ok = NativeIni_WriteValue(file, relicKeys[i], time);
		}
	}
	if (ok && track->trackRomLodOverride != NATIVE_TRACK_ROM_LOD_AUTO)
	{
		ok = NativeIni_WriteValue(file, "trackrom_lod", track->trackRomLodOverride == NATIVE_TRACK_ROM_LOD_ON ? "on" : "off");
	}
	if (ok && track->minimap != NATIVE_TRACK_MAP_ORIGINAL) { ok = NativeIni_WriteValue(file, "minimap", s_trackMapChoices[track->minimap]); }
	return ok;
}

static int NativeTrackLibrary_WriteFields(const struct NativeTrackMetadata *track, const char *title, const char *author, const char *music)
{
	char path[NATIVE_TRACK_PATH_MAX];
	if (!NativeTrackLibrary_TrackPath(track, "track.ini", path, sizeof(path)) ||
	    !NativeTrackLibrary_ValidText(title, 0) || !NativeTrackLibrary_ValidText(author, 1))
	{
		return 0;
	}
	const struct NativeTrackIniWrite fields = {.track = track, .title = title, .author = author, .music = music};
	return NativeIni_Save(path, NativeTrackLibrary_WriteIni, &fields);
}

int NativeTrackLibrary_SetContentIdentity(const struct NativeTrackMetadata *track, char identity[NATIVE_TRACK_CONTENT_IDENTITY_BYTES])
{
	uint64_t lev, vrm;
	if (track == NULL || !NativeHash_File(track->levPath, &lev) || !NativeHash_File(track->vrmPath, &vrm)) { return 0; }
	snprintf(identity, NATIVE_TRACK_CONTENT_IDENTITY_BYTES, "track:%016llx-%016llx", (unsigned long long)lev, (unsigned long long)vrm);
	struct NativeTrackMetadata copy = *track;
	copy.identity = identity;
	return NativeTrackLibrary_WriteFields(&copy, track->title, track->author != NULL ? track->author : "", track->music);
}

int NativeTrackLibrary_TrackRomLod(const struct NativeTrackMetadata *track)
{
	return track != NULL && (track->trackRomLodOverride == NATIVE_TRACK_ROM_LOD_ON ||
	                         (track->trackRomLodOverride == NATIVE_TRACK_ROM_LOD_AUTO && track->trackRomLodDetected));
}

int NativeTrackLibrary_SetTrackRomLod(const struct NativeTrackMetadata *track, int mode)
{
	if (track == NULL || mode < NATIVE_TRACK_ROM_LOD_AUTO || mode >= NATIVE_TRACK_ROM_LOD_COUNT) { return 0; }
	struct NativeTrackMetadata copy = *track;
	copy.trackRomLodOverride = mode;
	return NativeTrackLibrary_WriteFields(&copy, track->title, track->author != NULL ? track->author : "", track->music);
}

int NativeTrackLibrary_SetMinimap(const struct NativeTrackMetadata *track, int choice)
{
	if (track == NULL || choice < NATIVE_TRACK_MAP_ORIGINAL || choice >= NATIVE_TRACK_MAP_CHOICES) { return 0; }
	struct NativeTrackMetadata copy = *track;
	copy.minimap = (enum NativeTrackMapChoice)choice;
	return NativeTrackLibrary_WriteFields(&copy, track->title, track->author != NULL ? track->author : "", track->music);
}

int NativeTrackLibrary_SetDetails(const struct NativeTrackMetadata *track, const char *title, const char *author)
{
	return track != NULL && NativeTrackLibrary_WriteFields(track, title, author, track->music);
}

int NativeTrackLibrary_WriteMetadata(const struct NativeTrackMetadata *track, const char *title, const char *author,
	                                     int retail, int custom)
{
	if (track == NULL || retail >= NATIVE_TRACK_RETAIL_MUSIC_COUNT) { return 0; }
	char music[32];
	if (retail >= 0) { snprintf(music, sizeof(music), "retail:%d", retail); }
	else { snprintf(music, sizeof(music), "%s", custom ? "custom" : ""); }
	return NativeTrackLibrary_WriteFields(track, title, author, music);
}

int NativeTrackLibrary_SetMusic(const struct NativeTrackMetadata *track, int retail, int custom)
{
	if (track == NULL || (retail < 0 && !custom)) { return 0; }
	return NativeTrackLibrary_WriteMetadata(track, track->title, track->author != NULL ? track->author : "", retail, custom);
}

int NativeTrackLibrary_ParseRelicTime(const char *text, unsigned int *hundredths)
{
	if (text == NULL || !isdigit((unsigned char)text[0])) { return 0; }
	unsigned int minutes = (unsigned int)(*text++ - '0');
	if (isdigit((unsigned char)*text)) { minutes = minutes * 10 + (unsigned int)(*text++ - '0'); }
	if (strlen(text) != 6 || text[0] != ':' || text[3] != ':' ||
	    !isdigit((unsigned char)text[1]) || !isdigit((unsigned char)text[2]) ||
	    !isdigit((unsigned char)text[4]) || !isdigit((unsigned char)text[5])) { return 0; }
	unsigned int seconds = (unsigned int)(text[1] - '0') * 10 + (unsigned int)(text[2] - '0');
	if (seconds >= 60) { return 0; }
	if (hundredths != NULL) { *hundredths = (minutes * 60 + seconds) * 100 + (unsigned int)(text[4] - '0') * 10 + (unsigned int)(text[5] - '0'); }
	return 1;
}

void NativeTrackLibrary_FormatRelicTime(unsigned int hundredths, char *text, size_t size)
{
	snprintf(text, size, "%u:%02u:%02u", hundredths / 6000 % 100, hundredths / 100 % 60, hundredths % 100);
}

unsigned int NativeTrackLibrary_RelicTime(const struct NativeTrackMetadata *track, int tier)
{
	static const unsigned int defaults[] = {18000, 15000, 12000};
	if (tier < 0 || tier >= NATIVE_TRACK_RELIC_COUNT) { return 0; }
	return track != NULL && (track->relicTimesSet & (1u << tier)) ? track->relicTimes[tier] : defaults[tier];
}

int NativeTrackLibrary_RelicTargetTime(const struct NativeTrackMetadata *track, int tier)
{
	enum { CTR_TIME_UNITS_PER_SECOND = 960, HUNDREDTHS_PER_SECOND = 100 };
	/* Round up so the game's truncating clock display retains the entered hundredth. */
	return (int)((NativeTrackLibrary_RelicTime(track, tier) * CTR_TIME_UNITS_PER_SECOND + HUNDREDTHS_PER_SECOND - 1) / HUNDREDTHS_PER_SECOND);
}

int NativeTrackLibrary_SetRelicTime(const struct NativeTrackMetadata *track, int tier, const char *text)
{
	unsigned int time;
	if (track == NULL || tier < 0 || tier >= NATIVE_TRACK_RELIC_COUNT || !NativeTrackLibrary_ParseRelicTime(text, &time)) { return 0; }
	struct NativeTrackMetadata updated = *track;
	updated.relicTimes[tier] = time;
	updated.relicTimesSet |= 1u << tier;
	return NativeTrackLibrary_WriteFields(&updated, track->title, track->author != NULL ? track->author : "", track->music);
}

int NativeTrackLibrary_IsEnabled(const struct NativeTrackMetadata *track)
{
	char path[NATIVE_TRACK_PATH_MAX];
	SDL_PathInfo info;
	return NativeTrackLibrary_DisabledPath(track, path, sizeof(path)) && !SDL_GetPathInfo(path, &info);
}

int NativeTrackLibrary_AllowsDetectedMode(const struct NativeTrackMetadata *track, unsigned int mode)
{
	if (track == NULL)
	{
		return false;
	}
	if (mode == NATIVE_TRACK_DETECTED_VS || mode == NATIVE_TRACK_DETECTED_TIME_TRIAL)
	{
		return true;
	}
	if (!track->detectionKnown)
	{
		return false;
	}
	if (mode == NATIVE_TRACK_DETECTED_CTR)
	{
		unsigned int required = NATIVE_TRACK_DETECTED_CTR | NATIVE_TRACK_DETECTED_ARCADE;
		return (track->detectedModes & required) == required;
	}
	if (mode == NATIVE_TRACK_DETECTED_ARCADE || mode == NATIVE_TRACK_DETECTED_RELIC || mode == NATIVE_TRACK_DETECTED_CRYSTAL)
	{
		return (track->detectedModes & mode) != 0;
	}
	return false;
}

int NativeTrackLibrary_SetEnabled(const struct NativeTrackMetadata *track, int enabled)
{
	char path[NATIVE_TRACK_PATH_MAX];
	SDL_PathInfo info;
	if (!NativeTrackLibrary_DisabledPath(track, path, sizeof(path)))
	{
		return 0;
	}
	if (enabled)
	{
		return !SDL_GetPathInfo(path, &info) || (info.type == SDL_PATHTYPE_FILE && SDL_RemovePath(path));
	}
	if (SDL_GetPathInfo(path, &info))
	{
		return info.type == SDL_PATHTYPE_FILE;
	}
	FILE *file = fopen(path, "wb");
	return file != NULL && fclose(file) == 0;
}

static SDL_EnumerationResult SDLCALL NativeTrackLibrary_DeleteEntry(void *userdata, const char *directory, const char *name)
{
	char path[NATIVE_TRACK_PATH_MAX];
	SDL_PathInfo info;
	/* Installed tracks contain files only. Refuse subdirectories rather than
	   traversing an unexpected directory or link. */
	if (!NativeTrackLibrary_Join(path, sizeof(path), directory, name) ||
	    !SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE ||
	    (userdata != NULL && !SDL_RemovePath(path)))
	{
		return SDL_ENUM_FAILURE;
	}
	return SDL_ENUM_CONTINUE;
}

int NativeTrackLibrary_Delete(const struct NativeTrackMetadata *track, const char *directory)
{
	char path[NATIVE_TRACK_PATH_MAX];
	if (track == NULL || directory == NULL || !NativeTrackLibrary_TrackPath(track, "", path, sizeof(path))) { return 0; }
	/* SDL enumeration supplies a trailing separator, sometimes with a different
	   slash on Windows. Only remove an immediate child of the library directory. */
	if (!NativeExternalFile_IsImmediateChild(directory, path)) { return 0; }
	size_t length = strlen(path);
	while (length > 0 && (path[length - 1] == '/' || path[length - 1] == '\\')) { path[--length] = '\0'; }
	int removed = SDL_EnumerateDirectory(path, NativeTrackLibrary_DeleteEntry, NULL) &&
	              SDL_EnumerateDirectory(path, NativeTrackLibrary_DeleteEntry, path) && SDL_RemovePath(path);
	int refreshed = NativeTrackLibrary_Refresh(directory, NULL);
	return removed && refreshed;
}

void NativeTrackLibrary_Shutdown(void)
{
	NativeTrackRegistry_Destroy(s_nativeTrackLibrary);
	s_nativeTrackLibrary = NULL;
}
