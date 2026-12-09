#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <platform/native_bytes.h>

#include "track_patch_music_map.c"

enum { PATCH_HWL_LIMIT = 32 * 1024 * 1024, PATCH_EXE_LIMIT = 2 * 1024 * 1024,
       PATCH_MENU_LIMIT = 2 * 1024 * 1024, PATCH_SCA_LIMIT = 1024 * 1024,
       PATCH_SCA_SECTOR = 2048, PATCH_SCA_SAMPLES = 1023 };

struct PatchHowl
{
	struct PatchMusicBytes bytes;
	uint32_t samples, banks, songs;
	size_t offsets;
};

struct PatchBank
{
	size_t offset, size;
	unsigned int count;
};

struct PatchMusic
{
	struct PatchMusicBytes originalExe, exe, menu, all, loaderTitles;
	struct PatchHowl original, patched;
	int available, skipped, generated;
};

static int PatchMusic_Range(size_t size, size_t offset, size_t length)
{
	return offset <= size && length <= size - offset;
}

#include "track_patch_advc_menu.c"

static int PatchMusic_Howl(struct PatchHowl *h)
{
	const unsigned char *p = h->bytes.data;
	size_t n = h->bytes.size;
	if (n < 40 || memcmp(p, "HOWL", 4) != 0) { return 0; }
	h->samples = NativeBytes_ReadLE32(p + 16);
	uint32_t fx = NativeBytes_ReadLE32(p + 20), engines = NativeBytes_ReadLE32(p + 24);
	h->banks = NativeBytes_ReadLE32(p + 28);
	h->songs = NativeBytes_ReadLE32(p + 32);
	if (h->samples == 0 || h->samples > 4096 || fx > 4096 || engines > 4096 ||
	    h->banks == 0 || h->banks > 4096 || h->songs == 0 || h->songs > 4096) { return 0; }
	h->offsets = 40 + (size_t)h->samples * 4 + ((size_t)fx + engines) * 8;
	return PatchMusic_Range(n, h->offsets, ((size_t)h->banks + h->songs) * 2);
}

static int PatchMusic_Bank(const struct PatchHowl *h, unsigned int id, struct PatchBank *bank)
{
	if (id >= h->banks) { return 0; }
	const unsigned char *p = h->bytes.data;
	size_t offset = (size_t)NativeBytes_ReadLE16(p + h->offsets + id * 2) * PATCH_SCA_SECTOR;
	if (!PatchMusic_Range(h->bytes.size, offset, PATCH_SCA_SECTOR)) { return 0; }
	unsigned int count = NativeBytes_ReadLE16(p + offset);
	if (count == 0 || count > PATCH_SCA_SAMPLES) { return 0; }
	size_t size = PATCH_SCA_SECTOR;
	for (unsigned int i = 0; i < count; i++)
	{
		unsigned int sample = NativeBytes_ReadLE16(p + offset + 2 + i * 2);
		if (sample >= h->samples) { return 0; }
		unsigned int units = NativeBytes_ReadLE16(p + 40 + sample * 4 + 2);
		if (units == 0 || (units & 1) != 0) { return 0; }
		for (unsigned int j = 0; j < i; j++)
		{
			if (NativeBytes_ReadLE16(p + offset + 2 + j * 2) == sample) { return 0; }
		}
		size += (size_t)units * 8;
	}
	if (!PatchMusic_Range(h->bytes.size, offset, size)) { return 0; }
	bank->offset = offset;
	bank->size = size;
	bank->count = count;
	return 1;
}

static int PatchMusic_InBank(const struct PatchHowl *h, const struct PatchBank *b, unsigned int sample)
{
	for (unsigned int i = 0; i < b->count; i++)
	{
		if (NativeBytes_ReadLE16(h->bytes.data + b->offset + 2 + i * 2) == sample) { return 1; }
	}
	return 0;
}

static const unsigned char *PatchMusic_Sample(const struct PatchHowl *h, const struct PatchBank *b,
                                              unsigned int sample, size_t *size)
{
	size_t offset = b->offset + PATCH_SCA_SECTOR;
	for (unsigned int i = 0; i < b->count; i++)
	{
		unsigned int id = NativeBytes_ReadLE16(h->bytes.data + b->offset + 2 + i * 2);
		size_t length = (size_t)NativeBytes_ReadLE16(h->bytes.data + 42 + id * 4) * 8;
		if (id == sample) { *size = length; return h->bytes.data + offset; }
		offset += length;
	}
	return NULL;
}

static int PatchMusic_Compatible(const struct PatchHowl *base, const struct PatchHowl *patched,
                                 const struct PatchBank *track, const unsigned char *song, size_t songSize)
{
	struct PatchBank common, patchedCommon;
	if (!PatchMusic_Bank(base, 0, &common) || !PatchMusic_Bank(patched, 0, &patchedCommon)) { return 0; }
	/* IDs from the common and later character banks may already be allocated
	 * using retail sample sizes. Reject incompatible replacements up front. */
	for (unsigned int b = 0; b < base->banks; b++)
	{
		if (b != 0 && b < 54) { continue; }
		struct PatchBank other;
		if (!PatchMusic_Bank(base, b, &other)) { return 0; }
		for (unsigned int i = 0; i < track->count; i++)
		{
			unsigned int sample = NativeBytes_ReadLE16(patched->bytes.data + track->offset + 2 + i * 2);
			if (sample >= base->samples) { return 0; }
			if (PatchMusic_InBank(base, &other, sample) &&
			    NativeBytes_ReadLE16(base->bytes.data + 42 + sample * 4) !=
			    NativeBytes_ReadLE16(patched->bytes.data + 42 + sample * 4)) { return 0; }
		}
	}
	if (songSize < 8) { return 0; }
	size_t longs = song[4], shorts = song[5], songs = NativeBytes_ReadLE16(song + 6);
	size_t tables = 8 + longs * 12 + shorts * 8 + songs * 2;
	if (songs == 0 || tables >= songSize) { return 0; }
	size_t songTable = 8 + longs * 12 + shorts * 8;
	size_t songData = (tables + 3) & ~(size_t)3;
	for (size_t i = 0; i < songs; i++)
	{
		int offset = (int16_t)NativeBytes_ReadLE16(song + songTable + i * 2);
		if (offset < 0 || !PatchMusic_Range(songSize, songData + (size_t)offset, 6)) { return 0; }
		size_t header = songData + (size_t)offset;
		unsigned int sequences = song[header + 1];
		size_t notes = (header + 6 + sequences * 2 + 3) & ~(size_t)3;
		if (!PatchMusic_Range(songSize, header + 6, sequences * 2) || notes > songSize) { return 0; }
		for (unsigned int j = 0; j < sequences; j++)
		{
			size_t note = notes + NativeBytes_ReadLE16(song + header + 6 + j * 2);
			if (!PatchMusic_Range(songSize, note, 2)) { return 0; }
		}
	}
	for (size_t i = 0; i < longs + shorts; i++)
	{
		size_t at = i < longs ? 8 + i * 12 + 6 : 8 + longs * 12 + (i - longs) * 8 + 4;
		unsigned int sample = NativeBytes_ReadLE16(song + at);
		if (sample >= base->samples || (!PatchMusic_InBank(patched, track, sample) &&
		    !PatchMusic_InBank(base, &common, sample))) { return 0; }
		if (PatchMusic_InBank(base, &common, sample))
		{
			size_t oldSize, newSize;
			const unsigned char *oldSample = PatchMusic_Sample(base, &common, sample, &oldSize);
			const unsigned char *newSample = PatchMusic_Sample(patched, &patchedCommon, sample, &newSize);
			if (newSample == NULL || oldSize != newSize || memcmp(oldSample, newSample, oldSize) != 0) { return 0; }
		}
	}
	return 1;
}

static void PatchMusic_Write32(unsigned char *p, size_t n)
{
	for (int i = 0; i < 4; i++) { p[i] = (unsigned char)(n >> (i * 8)); }
}

static unsigned char *PatchMusic_BuildSca(const struct PatchMusic *m, int level, size_t *size)
{
	*size = 0;
	if (level < 0 || level >= NATIVE_TRACK_RETAIL_MUSIC_COUNT || m->exe.data == NULL || m->exe.size < PATCH_MUSIC_SONG_TABLE + NATIVE_TRACK_RETAIL_MUSIC_COUNT) { return NULL; }
	const struct PatchHowl *h = &m->patched;
	unsigned int bankID = m->exe.data[PATCH_MUSIC_BANK_TABLE + level];
	unsigned int songID = m->exe.data[PATCH_MUSIC_SONG_TABLE + level];
	struct PatchBank bank;
	if (!PatchMusic_Bank(h, bankID, &bank) || songID >= h->songs) { return NULL; }
	size_t songOffset = (size_t)NativeBytes_ReadLE16(h->bytes.data + h->offsets + (h->banks + songID) * 2) * PATCH_SCA_SECTOR;
	if (!PatchMusic_Range(h->bytes.size, songOffset, 8)) { return NULL; }
	size_t songSize = NativeBytes_ReadLE32(h->bytes.data + songOffset);
	if (songSize < 8 || songSize > 65536 || !PatchMusic_Range(h->bytes.size, songOffset, songSize) ||
	    !PatchMusic_Compatible(&m->original, h, &bank, h->bytes.data + songOffset, songSize)) { return NULL; }
	size_t bankEnd = (12 + bank.size + 3) & ~(size_t)3;
	size_t songEnd = (bankEnd + 8 + songSize + 3) & ~(size_t)3;
	size_t total = songEnd + 8 + bank.count * 2;
	if (total > PATCH_SCA_LIMIT) { return NULL; }
	unsigned char *out = calloc(1, total);
	if (out == NULL) { return NULL; }
	memcpy(out, "SCA\1BANK", 8);
	PatchMusic_Write32(out + 8, bank.size);
	memcpy(out + 12, h->bytes.data + bank.offset, bank.size);
	memcpy(out + bankEnd, "CSEQ", 4);
	PatchMusic_Write32(out + bankEnd + 4, songSize);
	memcpy(out + bankEnd + 8, h->bytes.data + songOffset, songSize);
	memcpy(out + songEnd, "SIZE", 4);
	PatchMusic_Write32(out + songEnd + 4, bank.count * 2);
	for (unsigned int i = 0; i < bank.count; i++)
	{
		unsigned int id = NativeBytes_ReadLE16(h->bytes.data + bank.offset + 2 + i * 2);
		memcpy(out + songEnd + 8 + i * 2, h->bytes.data + 42 + id * 4, 2);
	}
	*size = total;
	return out;
}

static int PatchMusic_WriteSca(const struct PatchMusic *m, int level, const char *path)
{
	size_t total;
	unsigned char *out = PatchMusic_BuildSca(m, level, &total);
	if (out == NULL) { return 0; }
	FILE *file = fopen(path, "wb");
	int ok = file != NULL && fwrite(out, 1, total, file) == total;
	if (file != NULL && fclose(file) != 0) { ok = 0; }
	free(out);
	if (!ok) { SDL_RemovePath(path); }
	return ok;
}

/* Bytes each CSEQ opcode occupies, as data.opcodeOffset; opcode 3 ends or restarts
 * its sequence. Events follow the two-byte SongNoteHeader (flags, unk). */
enum { PATCH_CSEQ_OPCODES = 11, PATCH_CSEQ_END = 3, PATCH_CSEQ_DELTA_MORE = 0x80, PATCH_CSEQ_NOTE_HEADER = 2 };
static const unsigned char s_patchCseqOpcodeBytes[PATCH_CSEQ_OPCODES] = {1, 2, 2, 1, 2, 3, 2, 2, 2, 2, 2};

/* Bytes of the sequence at start, its note header included, up to and including
 * its end opcode, or 0 when malformed. */
static size_t PatchMusic_SequenceLength(const unsigned char *song, size_t songSize, size_t start)
{
	if (start >= songSize || songSize - start <= PATCH_CSEQ_NOTE_HEADER) { return 0; }
	size_t at = start + PATCH_CSEQ_NOTE_HEADER;
	for (;;)
	{
		while (at < songSize && (song[at] & PATCH_CSEQ_DELTA_MORE) != 0) { at++; }
		at++;
		if (at >= songSize || song[at] >= PATCH_CSEQ_OPCODES) { return 0; }
		unsigned char opcode = song[at];
		at += s_patchCseqOpcodeBytes[opcode];
		if (at > songSize) { return 0; }
		if (opcode == PATCH_CSEQ_END) { return at - start; }
	}
}

/* Whether two CSEQ songs play the same: equal tables, song headers and sequence
 * events. Alignment padding and bytes after an end opcode are never read, and
 * patchers such as CTR Unlimited's leave them nonzero. */
static int PatchMusic_SamePlayback(const unsigned char *a, size_t aSize, const unsigned char *b, size_t bSize)
{
	if (aSize < 8 || bSize < 8) { return 0; }
	size_t longs = a[4], shorts = a[5], songs = NativeBytes_ReadLE16(a + 6);
	size_t songTable = 8 + longs * 12 + shorts * 8, tables = songTable + songs * 2;
	if (tables > aSize || tables > bSize || memcmp(a + 4, b + 4, tables - 4) != 0) { return 0; }
	size_t songData = (tables + 3) & ~(size_t)3;
	for (size_t i = 0; i < songs; i++)
	{
		int offset = (int16_t)NativeBytes_ReadLE16(a + songTable + i * 2);
		if (offset < 0) { return 0; }
		size_t header = songData + (size_t)offset;
		if (!PatchMusic_Range(aSize, header, 6)) { return 0; }
		size_t sequences = a[header + 1], headerSize = 6 + sequences * 2;
		if (!PatchMusic_Range(aSize, header, headerSize) || !PatchMusic_Range(bSize, header, headerSize) ||
		    memcmp(a + header, b + header, headerSize) != 0) { return 0; }
		size_t notes = (header + headerSize + 3) & ~(size_t)3;
		for (size_t j = 0; j < sequences; j++)
		{
			size_t start = notes + NativeBytes_ReadLE16(a + header + 6 + j * 2);
			size_t length = PatchMusic_SequenceLength(a, aSize, start);
			if (length == 0 || length != PatchMusic_SequenceLength(b, bSize, start) ||
			    memcmp(a + start, b + start, length) != 0) { return 0; }
		}
	}
	return 1;
}

/* Whether two SCAs built by PatchMusic_BuildSca play the same music. */
static int PatchMusic_SameSca(const unsigned char *a, size_t aSize, const unsigned char *b, size_t bSize)
{
	size_t bankEnd = (12 + NativeBytes_ReadLE32(a + 8) + 3) & ~(size_t)3;
	if (bSize < bankEnd + 8 || memcmp(a, b, bankEnd) != 0) { return 0; }
	size_t aSong = NativeBytes_ReadLE32(a + bankEnd + 4), bSong = NativeBytes_ReadLE32(b + bankEnd + 4);
	size_t aEnd = (bankEnd + 8 + aSong + 3) & ~(size_t)3, bEnd = (bankEnd + 8 + bSong + 3) & ~(size_t)3;
	return aSize - aEnd == bSize - bEnd && memcmp(a + aEnd, b + bEnd, aSize - aEnd) == 0 &&
	       PatchMusic_SamePlayback(a + bankEnd + 8, aSong, b + bankEnd + 8, bSong);
}

/* Compare the playable SCA, not the whole HWL: unrelated banks may change while
 * this track still uses unmodified retail music. */
static int PatchMusic_RetailMatch(const struct PatchMusic *m, int level)
{
	size_t size;
	unsigned char *candidate = PatchMusic_BuildSca(m, level, &size);
	if (candidate == NULL) { return -1; }
	struct PatchMusic retail = {.original = m->original, .patched = m->original, .exe = m->originalExe};
	int match = -1;
	for (int i = -1; i < NATIVE_TRACK_RETAIL_MUSIC_COUNT; i++)
	{
		int current = i < 0 ? level : i;
		if (i == level) { continue; }
		size_t retailSize;
		unsigned char *reference = PatchMusic_BuildSca(&retail, current, &retailSize);
		int equal = reference != NULL && PatchMusic_SameSca(candidate, size, reference, retailSize);
		free(reference);
		if (equal) { match = current; break; }
	}
	free(candidate);
	return match;
}

static struct PatchMusicBytes PatchMusic_Load(const char *disc, const char *path, size_t limit, SDL_AtomicInt *cancel)
{
	struct PatchMusicBytes result = {0};
	result.data = PatchDisc_Load(disc, path, limit, &result.size, cancel);
	return result;
}

static struct PatchMusicBytes PatchMusic_Menu(const char *disc, SDL_AtomicInt *cancel)
{
	struct PatchMusicBytes result = {0};
	FILE *file = fopen(disc, "rb");
	uint32_t lba, bytes;
	unsigned char sector[PATCH_DISC_DATA_BYTES];
	if (file != NULL && PatchDisc_FindBig(file, &lba, &bytes) && PatchDisc_Sector(file, lba, sector) &&
	    NativeBytes_ReadLE32(sector + 4) > 230)
	{
		uint32_t offset = NativeBytes_ReadLE32(sector + 8 + 230 * 8);
		uint32_t size = NativeBytes_ReadLE32(sector + 12 + 230 * 8);
		if (size != 0 && size <= PATCH_MENU_LIMIT && (uint64_t)offset * PATCH_DISC_DATA_BYTES + size <= bytes)
		{
			result.data = SDL_malloc(size);
			for (uint32_t at = 0; result.data != NULL && at < size; at += PATCH_DISC_DATA_BYTES)
			{
				size_t n = size - at < sizeof(sector) ? size - at : sizeof(sector);
				if (SDL_GetAtomicInt(cancel) || !PatchDisc_Sector(file, lba + offset + at / PATCH_DISC_DATA_BYTES, sector))
				{
					SDL_free(result.data); result.data = NULL; break;
				}
				memcpy(result.data + at, sector, n);
			}
			if (result.data != NULL) { result.size = size; }
		}
	}
	if (file != NULL) { fclose(file); }
	return result;
}

static void PatchMusic_Close(struct PatchMusic *m)
{
	SDL_free(m->originalExe.data); SDL_free(m->exe.data); SDL_free(m->menu.data); SDL_free(m->all.data);
	SDL_free(m->loaderTitles.data);
	SDL_free(m->original.bytes.data); SDL_free(m->patched.bytes.data);
}

static void PatchMusic_Open(struct PatchMusic *m, const char *original, const char *patched, SDL_AtomicInt *cancel)
{
	memset(m, 0, sizeof(*m));
	m->originalExe = PatchMusic_Load(original, "SCUS_944.26;1", PATCH_EXE_LIMIT, cancel);
	m->exe = PatchMusic_Load(patched, "SCUS_944.26;1", PATCH_EXE_LIMIT, cancel);
	m->menu = PatchMusic_Menu(patched, cancel);
	m->all = PatchMusic_Load(patched, "ALL.BIN;1", PATCH_EXE_LIMIT, cancel);
	m->loaderTitles = PatchMusic_Load(patched, "ADVC.BIN;1", PATCH_EXE_LIMIT, cancel);
	m->original.bytes = PatchMusic_Load(original, "SOUNDS/KART.HWL;1", PATCH_HWL_LIMIT, cancel);
	m->patched.bytes = PatchMusic_Load(patched, "SOUNDS/KART.HWL;1", PATCH_HWL_LIMIT, cancel);
	m->available = m->originalExe.data != NULL && m->exe.data != NULL && m->original.bytes.data != NULL &&
	               m->patched.bytes.data != NULL && PatchMusic_Howl(&m->original) && PatchMusic_Howl(&m->patched);
}

static int PatchMusic_SelectLevel(const struct PatchMusic *m, int slot)
{
	if (!m->available || slot < 0 || slot >= 18) { return -1; }
	unsigned char vrm[27], lev[27];
	/* A physical slot can hold unrelated tracks at different LODs. The original
	 * runtime level is not established by the loader file-index arrays. */
	if (PatchLoader_Files(&m->exe, vrm, lev)) { return -1; }
	/* Prefer an explicit multi-track mapping, then retail/TrackROM recognition,
	 * then the older ALL.BIN lookup signature. These return a logical level,
	 * which WriteSca resolves through the patched bank and song tables. */
	int level = PatchMusic_AllBinTrack(&m->exe, &m->all, slot, NULL, 0);
	if (level < 0) { level = PatchMusic_Level(&m->originalExe, &m->exe, &m->menu, slot); }
	if (level < 0) { level = PatchMusic_AllBinLevel(&m->exe, &m->all, slot); }
	/* Unknown loaders still get the audio of their physical slot. */
	return level < 0 ? slot : level;
}
