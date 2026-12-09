/* Included by the character importer: resources use its private staged entries.
   The independent disc reader never changes the live game's CD/audio streams. */
#include "../../../custom-content/xdelta/patch_disc.c"
#include <platform/native_xa_table.h>

enum { CHARACTER_IMPORT_ICON_BYTES = NATIVE_CHARACTER_ICON_WIDTH * NATIVE_CHARACTER_ICON_HEIGHT / 2,
       CHARACTER_IMPORT_PALETTE_BYTES = 32, CHARACTER_IMPORT_XA_LIMIT = 32 * 1024 * 1024,
       CHARACTER_IMPORT_ROO_SOURCE = 10, CHARACTER_IMPORT_VOICE_CATEGORY = 2 };

/* Find the unique retail portrait descriptor, not a guessed location inferred
   from whichever bytes changed in shared.vrm. Descriptor fields are disk LE. */
static const unsigned char *CharacterResource_Icon(const unsigned char *mpk, size_t size, int source)
{
	static const unsigned char ids[] = {32, 33, 34, 35, 36, 37, 38, 39, 43, 41, 40, 42, 44, 53, 54, 55};
	const unsigned char *found = NULL;
	if (source < 0 || (size_t)source >= sizeof(ids)) { return NULL; }
	for (size_t at = 0; at + 32 <= size; at += 4)
	{
		const unsigned char *p = mpk + at;
		if (NativeBytes_ReadLE32(p + 16) != ids[source] || p[24] - p[20] != NATIVE_CHARACTER_ICON_WIDTH - 1 ||
		    p[29] - p[21] != NATIVE_CHARACTER_ICON_HEIGHT - 1 || p[28] != p[20] || p[31] != p[29] ||
		    p[30] != p[24] || p[25] != p[21] || (NativeBytes_ReadLE16(p + 26) & 0x180) != 0 ||
		    memchr(p, 0, 16) == NULL) { continue; }
		if (found != NULL) { return NULL; }
		found = p;
	}
	return found;
}

static int CharacterResource_VramWord(const unsigned char *vrm, size_t size, unsigned int x, unsigned int y, unsigned char *out)
{
	if (size < 4 || NativeBytes_ReadLE32(vrm) != 0x20) { return 0; }
	bool found = false;
	for (size_t at = 4; at + 4 <= size;)
	{
		uint32_t length = NativeBytes_ReadLE32(vrm + at) & ~UINT32_C(3);
		if (length == 0) { return found; }
		at += 4;
		if (length < 20 || length > size - at) { return 0; }
		unsigned int left = NativeBytes_ReadLE16(vrm + at + 12), top = NativeBytes_ReadLE16(vrm + at + 14);
		unsigned int width = NativeBytes_ReadLE16(vrm + at + 16), height = NativeBytes_ReadLE16(vrm + at + 18);
		if (width == 0 || height == 0 || width > 1024 || height > 512 ||
		    (size_t)width * height > (length - 20) / 2) { return 0; }
		if (x >= left && x - left < width && y >= top && y - top < height)
		{
			if (found) { return 0; }
			size_t offset = at + 20 + ((size_t)(y - top) * width + x - left) * 2;
			memcpy(out, vrm + offset, 2);
			found = true;
		}
		at += length;
	}
	return 0;
}

static int CharacterResource_ReadIcon(const unsigned char *mpk, size_t mpkSize, const unsigned char *vrm, size_t vrmSize,
    int source, unsigned char *pixels, unsigned char *palette)
{
	const unsigned char *icon = CharacterResource_Icon(mpk, mpkSize, source);
	if (icon == NULL) { return 0; }
	unsigned int page = NativeBytes_ReadLE16(icon + 26), clut = NativeBytes_ReadLE16(icon + 22);
	unsigned int x = (page & 15) * 64 + icon[20] / 4, y = (page & 16) * 16 + icon[21];
	if (icon[20] % 4 != 0) { return 0; }
	for (unsigned int row = 0; row < NATIVE_CHARACTER_ICON_HEIGHT; row++)
	{
		for (unsigned int word = 0; word < NATIVE_CHARACTER_ICON_WIDTH / 4; word++)
		{
			if (!CharacterResource_VramWord(vrm, vrmSize, x + word, y + row,
			    pixels + row * NATIVE_CHARACTER_ICON_WIDTH / 2 + word * 2)) { return 0; }
		}
	}
	for (unsigned int i = 0; i < CHARACTER_IMPORT_PALETTE_BYTES / 2; i++)
	{
		if (!CharacterResource_VramWord(vrm, vrmSize, (clut & 63) * 16 + i, clut >> 6, palette + i * 2)) { return 0; }
	}
	return 1;
}

/* Stores a portrait in the candidate's package and its manifest. */
static int CharacterResource_WriteIcon(struct NativeCharacterMetadata *entry, const unsigned char *pixels, const unsigned char *palette)
{
	char directory[NATIVE_CHARACTER_PATH_BYTES];
	return CharacterImport_Path(directory, entry->directory, "icon") && SDL_CreateDirectory(directory) &&
	       CharacterImport_Path(entry->iconPixels, directory, "pixels.bin") && CharacterImport_Path(entry->iconClut, directory, "palette.bin") &&
	       CharacterImport_Write(entry->iconPixels, NULL, 0, pixels, CHARACTER_IMPORT_ICON_BYTES) &&
	       CharacterImport_Write(entry->iconClut, NULL, 0, palette, CHARACTER_IMPORT_PALETTE_BYTES) &&
	       NativeCharacterLibrary_WriteImportManifest(entry);
}

enum ExpandedLngString NativeCharacterImport_IconAppended(struct NativeCharacterImport *batch, const struct NativeCharacterImportIcon *icons,
    size_t count, size_t *iconed)
{
	*iconed = 0;
	size_t order[CHARACTER_IMPORT_APPENDED_CAPACITY];
	if (batch == NULL || icons == NULL || CharacterImport_AppendedOrder(batch, order) != count) { return LNG_RESULT_OK; }
	for (size_t i = 0; i < count; i++)
	{
		if (!icons[i].present) { continue; }
		if (!CharacterResource_WriteIcon(&batch->items[order[i]].candidate.metadata, icons[i].pixels, icons[i].palette)) { return LNG_EXPANDED_IMPORT_COPY_FAILED; }
		(*iconed)++;
	}
	return LNG_RESULT_OK;
}

static int CharacterResource_CollectIcons(struct NativeCharacterImport *batch, const char *work)
{
	const char *names[] = {"original/packs/shared.mpk", "original/packs/shared.vrm", "patched/packs/shared.mpk", "patched/packs/shared.vrm"};
	unsigned char *data[4] = {NULL};
	size_t sizes[4] = {0};
	bool available = true;
	for (size_t i = 0; i < 4; i++)
	{
		char path[NATIVE_CHARACTER_PATH_BYTES];
		SDL_PathInfo info;
		if (!CharacterImport_Path(path, work, names[i]) || !SDL_GetPathInfo(path, &info) || info.size > 2 * 1024 * 1024)
		{
			available = false; break;
		}
		data[i] = SDL_LoadFile(path, &sizes[i]);
		if (data[i] == NULL) { available = false; break; }
	}
	int ok = 1;
	for (size_t i = 0; available && ok && i < batch->count; i++)
	{
		struct NativeCharacterImportCandidate *candidate = &batch->items[i].candidate;
		unsigned char oldPixels[CHARACTER_IMPORT_ICON_BYTES], pixels[CHARACTER_IMPORT_ICON_BYTES];
		unsigned char oldPalette[CHARACTER_IMPORT_PALETTE_BYTES], palette[CHARACTER_IMPORT_PALETTE_BYTES];
		if (!CharacterResource_ReadIcon(data[0], sizes[0], data[1], sizes[1], candidate->sourceID, oldPixels, oldPalette) ||
		    !CharacterResource_ReadIcon(data[2], sizes[2], data[3], sizes[3], candidate->sourceID, pixels, palette)) { continue; }
		if (memcmp(oldPixels, pixels, sizeof(pixels)) == 0 && memcmp(oldPalette, palette, sizeof(palette)) == 0) { continue; }
		ok = CharacterResource_WriteIcon(&candidate->metadata, pixels, palette);
	}
	for (size_t i = 0; i < 4; i++) { SDL_free(data[i]); }
	return ok;
}

/* Same semantic order as the retail voice sets, including Roo's repeated and
   out-of-order IDs. Each retail character owns a block of XA IDs whose last
   lines, the unused race placements, are not imported. The XNF lookup bounds
   the resulting ID. */
static int CharacterResource_VoiceID(int source, int role)
{
	enum { RETAIL_CHARACTER_XA_VOICES = 19 };
	static const int roo[NATIVE_CHARACTER_XA_VOICES] = {200, 201, 192, 193, 194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205};
	if (source < 0 || role < 0 || role >= NATIVE_CHARACTER_XA_VOICES) { return -1; }
	return source == CHARACTER_IMPORT_ROO_SOURCE ? roo[role] : source * RETAIL_CHARACTER_XA_VOICES + role;
}

/* Where a character's voice lines are: a retail character's block, or for a character a patch
   appended, its block among the tracks the patch added at the end of the voice category. */
struct CharacterResourceVoices { int source, first; };

static int CharacterResource_VoiceTrack(const struct CharacterResourceVoices *voices, int role)
{
	return voices->first >= 0 ? voices->first + role : CharacterResource_VoiceID(voices->source, role);
}

struct CharacterResourceXA { unsigned char *bytes; size_t size, capacity; };
struct CharacterResourceXACache { struct CharacterResourceXA clip; bool read; };

static struct CharacterResourceXA CharacterResource_ReadXA(const char *image, const unsigned char *xnf, size_t size,
    int voiceID, SDL_AtomicInt *cancel)
{
	struct CharacterResourceXA result = {0};
	const unsigned char *entry = NativeXA_TrackEntry(xnf, size, 2, voiceID);
	if (entry == NULL) { return result; }
	unsigned int limit = NativeBytes_ReadLE16(entry + 2);
	if (entry[0] > 31 || limit == 0 || limit > INT16_MAX) { return result; }
	char path[64];
	SDL_snprintf(path, sizeof(path), "XA/ENG/GAME/S%02u.XA;1", entry[1]);
	FILE *disc = fopen(image, "rb");
	uint32_t lba, bytes;
	if (disc == NULL) { return result; }
	if (!PatchDisc_Find(disc, path, &lba, &bytes)) { fclose(disc); return result; }
	uint32_t sectors = bytes % 2336 == 0 ? bytes / 2336 : (bytes + 2047) / 2048;
	if (limit > sectors || (size_t)limit * PATCH_DISC_RAW_BYTES > CHARACTER_IMPORT_XA_LIMIT) { fclose(disc); return result; }
	result.capacity = (size_t)limit * PATCH_DISC_RAW_BYTES;
	result.bytes = malloc(result.capacity);
	bool ok = result.bytes != NULL;
	bool audioFound = false;
	for (unsigned int i = 0; ok && i < limit; i++)
	{
		unsigned char sector[PATCH_DISC_RAW_BYTES];
		uint64_t offset = ((uint64_t)lba + i) * PATCH_DISC_RAW_BYTES;
		if (SDL_GetAtomicInt(cancel) || offset > INT32_MAX || !PatchDisc_RawSector(disc, lba + i, sector) ||
		    memcmp(sector + 16, sector + 20, 4) != 0)
		{
			ok = false; break;
		}
		if (sector[17] != entry[0]) { continue; }
		if (!audioFound && (sector[18] & 4) == 0) { continue; }
		if ((sector[18] & 4) != 0)
		{
			if (sector[16] != 1 || (sector[19] & 0x30) != 0) { ok = false; break; }
			audioFound = true;
		}
		/* Disc position is not audio content. Canonicalize the MSF timestamp. */
		memset(sector + 12, 0, 3);
		memcpy(result.bytes + result.size, sector, sizeof(sector));
		result.size += sizeof(sector);
	}
	fclose(disc);
	if (!ok || !audioFound || result.size == 0) { free(result.bytes); result = (struct CharacterResourceXA){0}; }
	return result;
}

/* Padding and channel/file placement are not voice content. Compare only audio
   sectors and the coding/termination information consumed by playback. */
static int CharacterResource_XAEqual(const struct CharacterResourceXA *a, const struct CharacterResourceXA *b)
{
	enum { XA_SOUND_BYTES = 18 * 128 };
	size_t left = 0, right = 0;
	for (;;)
	{
		while (left < a->size && (a->bytes[left + 18] & 4) == 0) { left += PATCH_DISC_RAW_BYTES; }
		while (right < b->size && (b->bytes[right + 18] & 4) == 0) { right += PATCH_DISC_RAW_BYTES; }
		if (left == a->size || right == b->size) { return left == a->size && right == b->size; }
		if ((a->bytes[left + 18] & 0x84) != (b->bytes[right + 18] & 0x84) || a->bytes[left + 19] != b->bytes[right + 19] ||
		    memcmp(a->bytes + left + 24, b->bytes + right + 24, XA_SOUND_BYTES) != 0) { return 0; }
		left += PATCH_DISC_RAW_BYTES; right += PATCH_DISC_RAW_BYTES;
	}
}

static int CharacterResource_VoicesChanged(const char *original, const char *patched,
    const unsigned char *oldXnf, size_t oldSize, const unsigned char *newXnf, size_t newSize, const struct CharacterResourceVoices *voices, SDL_AtomicInt *cancel,
    struct CharacterResourceXACache *cache)
{
	size_t cached = 0;
	for (int role = 0; role < NATIVE_CHARACTER_XA_VOICES; role++)
	{
		int id = CharacterResource_VoiceTrack(voices, role);
		struct CharacterResourceXA old = CharacterResource_ReadXA(original, oldXnf, oldSize, id, cancel);
		struct CharacterResourceXA next = CharacterResource_ReadXA(patched, newXnf, newSize, id, cancel);
		bool changed = next.bytes != NULL && (voices->first >= 0 || (old.bytes != NULL && !CharacterResource_XAEqual(&old, &next)));
		free(old.bytes);
		if (next.capacity <= CHARACTER_IMPORT_XA_LIMIT - cached)
		{
			cache[role].clip = next;
			cache[role].read = true;
			cached += next.capacity;
		}
		else { free(next.bytes); }
		if (SDL_GetAtomicInt(cancel)) { return -1; }
		if (changed) { return 1; }
	}
	return 0;
}

static void CharacterResource_FreeXACache(struct CharacterResourceXACache *cache)
{
	for (int role = 0; role < NATIVE_CHARACTER_XA_VOICES; role++) { free(cache[role].clip.bytes); }
}

static uint32_t CharacterResource_VoiceTracks(const unsigned char *xnf, size_t size)
{
	uint32_t first, count;
	struct NativeXATable table;
	return NativeXA_Parse(xnf, size, &table) == NATIVE_XA_OK && NativeXA_Category(&table, CHARACTER_IMPORT_VOICE_CATEGORY, &first, &count) == NATIVE_XA_OK ? count : 0;
}

/* A patch adds the lines of its characters after the retail voices, sixteen per character in
   the order of their podium models. */
static struct CharacterResourceVoices CharacterResource_ItemVoices(const struct NativeCharacterImport *batch, size_t index,
    const unsigned char *oldXnf, size_t oldSize, const unsigned char *newXnf, size_t newSize)
{
	const struct CharacterImportItem *item = &batch->items[index];
	struct CharacterResourceVoices voices = {item->candidate.sourceID, -1};
	if (!item->appended || item->voiceSlot < 0) { return voices; }
	int64_t first = (int64_t)CharacterResource_VoiceTracks(oldXnf, oldSize) + (int64_t)item->voiceSlot * NATIVE_CHARACTER_XA_VOICES;
	if (first + NATIVE_CHARACTER_XA_VOICES <= (int64_t)CharacterResource_VoiceTracks(newXnf, newSize)) { voices.first = (int)first; }
	return voices;
}

enum ExpandedLngString NativeCharacterImport_CollectResources(struct NativeCharacterImport *batch,
    const char *work, SDL_AtomicInt *cancel)
{
	if (batch == NULL || batch->count == 0) { return LNG_RESULT_OK; }
	if (!CharacterResource_CollectIcons(batch, work)) { return LNG_EXPANDED_IMPORT_COPY_FAILED; }
	char original[NATIVE_CHARACTER_PATH_BYTES], patched[NATIVE_CHARACTER_PATH_BYTES];
	if (!CharacterImport_Path(original, work, "source.bin") || !CharacterImport_Path(patched, work, "patched.bin")) { return LNG_EXPANDED_IMPORT_PATH_TOO_LONG; }
	size_t oldSize, newSize;
	unsigned char *oldXnf = PatchDisc_Load(original, "XA/ENG.XNF;1", 1024 * 1024, &oldSize, cancel);
	unsigned char *newXnf = PatchDisc_Load(patched, "XA/ENG.XNF;1", 1024 * 1024, &newSize, cancel);
	enum ExpandedLngString error = LNG_RESULT_OK;
	for (size_t i = 0; error == LNG_RESULT_OK && oldXnf != NULL && newXnf != NULL && i < batch->count; i++)
	{
		struct NativeCharacterMetadata *entry = &batch->items[i].candidate.metadata;
		struct CharacterResourceXACache cache[NATIVE_CHARACTER_XA_VOICES] = {0};
		struct CharacterResourceVoices voices = CharacterResource_ItemVoices(batch, i, oldXnf, oldSize, newXnf, newSize);
		int changed = CharacterResource_VoicesChanged(original, patched, oldXnf, oldSize, newXnf, newSize, &voices, cancel, cache);
		if (changed <= 0)
		{
			CharacterResource_FreeXACache(cache);
			if (changed < 0) { error = LNG_EXPANDED_PATCH_CANCELLED; }
			continue;
		}
		/* A changed voice set is imported in semantic-role order as a whole, so
		   selecting another physics/fallback base cannot replace its unchanged
		   lines with another character's speech. Invalid individual clips fall back. */
		for (int role = 0; role < NATIVE_CHARACTER_XA_VOICES; role++)
		{
			int id = CharacterResource_VoiceTrack(&voices, role);
			struct CharacterResourceXA next = cache[role].read ? cache[role].clip : CharacterResource_ReadXA(patched, newXnf, newSize, id, cancel);
			cache[role].clip = (struct CharacterResourceXA){0};
			if (SDL_GetAtomicInt(cancel)) { error = LNG_EXPANDED_PATCH_CANCELLED; }
			else if (next.bytes != NULL)
			{
				char directory[NATIVE_CHARACTER_PATH_BYTES], name[32];
				SDL_snprintf(name, sizeof(name), "%s.xa", NativeCharacterLibrary_VoiceKey(role, true));
				if (!CharacterImport_Path(directory, entry->directory, "audio") || !SDL_CreateDirectory(directory) ||
				    !CharacterImport_Path(entry->xaVoices[role], directory, name) || !CharacterImport_Write(entry->xaVoices[role], NULL, 0, next.bytes, next.size))
				{
					error = LNG_EXPANDED_IMPORT_COPY_FAILED;
				}
			}
			free(next.bytes);
			if (error != LNG_RESULT_OK) { break; }
		}
		CharacterResource_FreeXACache(cache);
		if (error == LNG_RESULT_OK && !NativeCharacterLibrary_WriteImportManifest(entry)) { error = LNG_EXPANDED_PATCH_WRITE_METADATA_FAILED; }
	}
	SDL_free(oldXnf); SDL_free(newXnf);
	return SDL_GetAtomicInt(cancel) ? LNG_EXPANDED_PATCH_CANCELLED : error;
}
