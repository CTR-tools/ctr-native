#ifndef CTR_NATIVE_CHARACTER_PATCH_ADVC_SKINS_C
#define CTR_NATIVE_CHARACTER_PATCH_ADVC_SKINS_C
/* The skin names of an ADVC.BIN overlay (see track_patch_advc_menu.c): a table of
 * pointers, six per retail racer, read as `table[racer * 6 + skin]`. A racer's skins
 * are its non-null pointers in order, and the patch appends their models to the
 * BIGFILE in that order. Portraits are records of twelve bytes (racer, first and last
 * skin, pixel and palette addresses); a racer's skins share the record whose range holds
 * them, and the 0xff range is the picture shown past its last skin. Included by native_content_import.c after the track code. */

enum
{
	ADVC_SKIN_RACERS = 16,
	ADVC_SKINS_PER_RACER = 6,
	ADVC_SKIN_ENTRIES = ADVC_SKIN_RACERS * ADVC_SKINS_PER_RACER,
	ADVC_SKIN_NAME_BYTES = 64,
	ADVC_MIPS_SLL_BY_ONE = 1 << 6,
	ADVC_SKIN_LOOKUP_WINDOW = 12,
	ADVC_PORTRAIT_RECORD_BYTES = 12,
	ADVC_PORTRAIT_MAX_RECORDS = 64,
	ADVC_PORTRAIT_PALETTE_BYTES = 32,
	ADVC_PORTRAIT_PIXEL_BYTES = NATIVE_CHARACTER_ICON_WIDTH * NATIVE_CHARACTER_ICON_HEIGHT / 2,
	ADVC_PORTRAIT_PAST_LAST_SKIN = 0xff,
};

struct AdvcSkins
{
	char names[ADVC_SKIN_ENTRIES][ADVC_SKIN_NAME_BYTES];
	unsigned char racer[ADVC_SKIN_ENTRIES], skin[ADVC_SKIN_ENTRIES];
	size_t count;
};

/* Whether the three words multiply a register by six: sll 1, addu with the original, sll 1. */
static bool PatchAdvc_TimesSix(const struct PatchMusicBytes *advc, size_t at)
{
	uint32_t first = PatchAdvc_Word(advc, at), add = PatchAdvc_Word(advc, at + 4), last = PatchAdvc_Word(advc, at + 8);
	unsigned source = PatchAdvc_Rt(first), doubled = PatchAdvc_Rd(first), tripled = PatchAdvc_Rd(add);
	return first == ((source << 16) | (doubled << 11) | ADVC_MIPS_SLL_BY_ONE) && PatchAdvc_Special(add, ADVC_MIPS_ADDU) &&
	       ((PatchAdvc_Rs(add) == doubled && PatchAdvc_Rt(add) == source) || (PatchAdvc_Rs(add) == source && PatchAdvc_Rt(add) == doubled)) &&
	       last == ((tripled << 16) | (PatchAdvc_Rd(last) << 11) | ADVC_MIPS_SLL_BY_ONE);
}

/* The table address built after a times-six index and used by a word load. */
static bool PatchAdvc_FindSkinTable(const struct PatchMusicBytes *advc, uint32_t *table)
{
	int matches = 0;
	for (size_t at = 0; advc->data != NULL && at + (3 + ADVC_SKIN_LOOKUP_WINDOW) * 4 <= advc->size; at += 4)
	{
		if (!PatchAdvc_TimesSix(advc, at)) { continue; }
		bool loaded = false;
		uint32_t address = 0;
		bool built = false;
		for (size_t next = at + 12; next < at + (3 + ADVC_SKIN_LOOKUP_WINDOW) * 4; next += 4)
		{
			uint32_t word = PatchAdvc_Word(advc, next);
			if (!built && PatchAdvc_Op(word) == ADVC_MIPS_ADDIU) { built = PatchAdvc_Split(advc, next, next, &address); }
			loaded = loaded || (PatchAdvc_Op(word) == ADVC_MIPS_LW && (word & 0xffff) == 0);
		}
		if (built && loaded && PatchAdvc_Contains(advc, address, ADVC_SKIN_ENTRIES * 4))
		{
			*table = address;
			matches++;
		}
	}
	return matches == 1;
}

/* Reads every skin name in racer order. False unless each pointer is null or a name. */
static bool PatchAdvc_Skins(const struct PatchMusicBytes *advc, struct AdvcSkins *skins)
{
	uint32_t table;
	skins->count = 0;
	if (!PatchAdvc_FindSkinTable(advc, &table)) { return false; }
	for (int entry = 0; entry < ADVC_SKIN_ENTRIES; entry++)
	{
		uint32_t address = NativeBytes_ReadLE32(advc->data + table - s_patchAdvcBase + (size_t)entry * 4);
		if (address == 0) { continue; }
		if (!PatchAdvc_Contains(advc, address, 1) ||
		    !PatchMusic_CopyTitle(advc, address - s_patchAdvcBase, skins->names[skins->count], ADVC_SKIN_NAME_BYTES))
		{
			skins->count = 0;
			return false;
		}
		skins->racer[skins->count] = (unsigned char)(entry / ADVC_SKINS_PER_RACER);
		skins->skin[skins->count] = (unsigned char)(entry % ADVC_SKINS_PER_RACER);
		skins->count++;
	}
	return skins->count != 0;
}

struct AdvcPortraitRecord
{
	unsigned racer, first, last;
	uint32_t pixels, palette;
};

static struct AdvcPortraitRecord PatchAdvc_PortraitRecord(const struct PatchMusicBytes *advc, uint32_t table, size_t index)
{
	const unsigned char *bytes = advc->data + table - s_patchAdvcBase + index * ADVC_PORTRAIT_RECORD_BYTES;
	return (struct AdvcPortraitRecord){bytes[0], bytes[1], bytes[2], NativeBytes_ReadLE32(bytes + 4), NativeBytes_ReadLE32(bytes + 8)};
}

static bool PatchAdvc_PortraitValid(const struct PatchMusicBytes *advc, const struct AdvcPortraitRecord *record)
{
	return record->racer < ADVC_SKIN_RACERS && record->first <= record->last && record->palette + ADVC_PORTRAIT_PALETTE_BYTES == record->pixels &&
	       PatchAdvc_Contains(advc, record->palette, ADVC_PORTRAIT_PALETTE_BYTES + ADVC_PORTRAIT_PIXEL_BYTES);
}

/* The record table a loop walks: its address is built by a lui and addiu, and the next
   addiu adds the byte length that ends the loop. */
static bool PatchAdvc_FindPortraitTable(const struct PatchMusicBytes *advc, uint32_t *table, size_t *count)
{
	int matches = 0;
	for (size_t at = 0; advc->data != NULL && at + 8 <= advc->size; at += 4)
	{
		uint32_t build = PatchAdvc_Word(advc, at), end = PatchAdvc_Word(advc, at + 4);
		if (PatchAdvc_Op(build) != ADVC_MIPS_ADDIU || PatchAdvc_Op(end) != ADVC_MIPS_ADDIU || PatchAdvc_Rs(end) != PatchAdvc_Rt(build)) { continue; }
		int16_t length = (int16_t)end;
		uint32_t address = 0;
		bool built = false;
		for (size_t back = 1; !built && back <= ADVC_WINDOW && back * 4 <= at; back++)
		{
			uint32_t upper = PatchAdvc_Word(advc, at - back * 4);
			if (PatchAdvc_Op(upper) == ADVC_MIPS_LUI && PatchAdvc_Rt(upper) == PatchAdvc_Rs(build))
			{
				address = (upper & 0xffff) << 16;
				address += (uint32_t)(int32_t)(int16_t)build;
				built = true;
			}
		}
		size_t records = length > 0 ? (size_t)length / ADVC_PORTRAIT_RECORD_BYTES : 0;
		bool valid = built && records != 0 && records <= ADVC_PORTRAIT_MAX_RECORDS && (size_t)length % ADVC_PORTRAIT_RECORD_BYTES == 0 &&
		             PatchAdvc_Contains(advc, address, (size_t)length);
		for (size_t i = 0; valid && i < records; i++)
		{
			struct AdvcPortraitRecord record = PatchAdvc_PortraitRecord(advc, address, i);
			valid = PatchAdvc_PortraitValid(advc, &record);
		}
		if (!valid) { continue; }
		*table = address;
		*count = records;
		matches++;
	}
	return matches == 1;
}

/* The portrait of a racer's skin: the first record whose range holds it. */
static bool PatchAdvc_Portrait(const struct PatchMusicBytes *advc, unsigned racer, unsigned skin, struct NativeCharacterImportIcon *icon)
{
	uint32_t table;
	size_t count;
	if (!PatchAdvc_FindPortraitTable(advc, &table, &count)) { return false; }
	for (size_t i = 0; i < count; i++)
	{
		struct AdvcPortraitRecord record = PatchAdvc_PortraitRecord(advc, table, i);
		if (record.racer != racer || record.first == ADVC_PORTRAIT_PAST_LAST_SKIN || skin < record.first || skin > record.last) { continue; }
		memcpy(icon->palette, advc->data + record.palette - s_patchAdvcBase, ADVC_PORTRAIT_PALETTE_BYTES);
		memcpy(icon->pixels, advc->data + record.pixels - s_patchAdvcBase, ADVC_PORTRAIT_PIXEL_BYTES);
		icon->present = true;
		return true;
	}
	return false;
}

#endif
