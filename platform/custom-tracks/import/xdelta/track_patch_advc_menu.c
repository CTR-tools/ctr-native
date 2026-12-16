/* The track menu of an ADVC.BIN overlay that picks a track by selection index and
 * keeps its names and levels in tables of its own. The overlay loads at 0x807f1000;
 * selection i is the i-th entry of the loader's BIGFILE index arrays. Recognized by
 * the lookup instructions, not by table positions. Included by track_patch_music.c. */

enum
{
	ADVC_SELECTIONS = 27,
	ADVC_FIRST_BOSS_LEVEL = 21,
	ADVC_WINDOW = 8,
	ADVC_HANDLER_STEPS = 64,
	ADVC_MIPS_SPECIAL = 0,
	ADVC_MIPS_BEQ = 4,
	ADVC_MIPS_ADDIU = 9,
	ADVC_MIPS_SLTIU = 11,
	ADVC_MIPS_ORI = 13,
	ADVC_MIPS_LUI = 15,
	ADVC_MIPS_LW = 35,
	ADVC_MIPS_LBU = 36,
	ADVC_MIPS_SB = 40,
	ADVC_MIPS_ADDU = 33,
	ADVC_MIPS_JR = 8,
	ADVC_MIPS_SLL_BY_TWO = 2 << 6,
};
static const uint32_t s_patchAdvcBase = UINT32_C(0x807f1000);

static uint32_t PatchAdvc_Word(const struct PatchMusicBytes *advc, size_t at) { return NativeBytes_ReadLE32(advc->data + at); }
static unsigned PatchAdvc_Op(uint32_t word) { return word >> 26; }
static unsigned PatchAdvc_Rs(uint32_t word) { return word >> 21 & 31; }
static unsigned PatchAdvc_Rt(uint32_t word) { return word >> 16 & 31; }
static unsigned PatchAdvc_Rd(uint32_t word) { return word >> 11 & 31; }
static bool PatchAdvc_Special(uint32_t word, unsigned function) { return PatchAdvc_Op(word) == ADVC_MIPS_SPECIAL && (word & 63) == function; }

/* Whether length bytes at a loaded address lie inside the overlay. */
static bool PatchAdvc_Contains(const struct PatchMusicBytes *advc, uint32_t address, size_t length)
{
	return address >= s_patchAdvcBase && PatchMusic_Range(advc->size, address - s_patchAdvcBase, length);
}

/* The address a lui and an addiu build. */
static uint32_t PatchAdvc_Join(uint32_t upper, uint32_t lower)
{
	return ((upper & 0xffff) << 16) + (uint32_t)(int32_t)(int16_t)lower;
}

/* The address a lui at `at` and the addiu after it build in one register. */
static bool PatchAdvc_Address(const struct PatchMusicBytes *advc, size_t at, uint32_t *address)
{
	uint32_t upper = PatchAdvc_Word(advc, at), lower = PatchAdvc_Word(advc, at + 4);
	if (PatchAdvc_Op(upper) != ADVC_MIPS_LUI || PatchAdvc_Op(lower) != ADVC_MIPS_ADDIU || PatchAdvc_Rs(lower) != PatchAdvc_Rt(upper) ||
	    PatchAdvc_Rt(lower) != PatchAdvc_Rt(upper)) { return false; }
	*address = PatchAdvc_Join(upper, lower);
	return true;
}

/* Reads the register a later addiu completes: the lui that sets it lies before `at`. */
static bool PatchAdvc_Split(const struct PatchMusicBytes *advc, size_t at, size_t lower, uint32_t *address)
{
	uint32_t addiu = PatchAdvc_Word(advc, lower);
	if (PatchAdvc_Op(addiu) != ADVC_MIPS_ADDIU || PatchAdvc_Rs(addiu) != PatchAdvc_Rt(addiu)) { return false; }
	for (size_t back = 1; back <= ADVC_WINDOW && back * 4 <= at; back++)
	{
		uint32_t upper = PatchAdvc_Word(advc, at - back * 4);
		if (PatchAdvc_Op(upper) == ADVC_MIPS_LUI && PatchAdvc_Rt(upper) == PatchAdvc_Rt(addiu))
		{
			*address = PatchAdvc_Join(upper, addiu);
			return true;
		}
	}
	return false;
}

static bool PatchAdvc_IsPermutation(const unsigned char *bytes)
{
	bool seen[ADVC_SELECTIONS] = {false};
	for (int i = 0; i < ADVC_SELECTIONS; i++)
	{
		if (bytes[i] >= ADVC_SELECTIONS || seen[bytes[i]]) { return false; }
		seen[bytes[i]] = true;
	}
	return true;
}

/* The lookup `names[order[selection]]`: lui/addiu of the order bytes, addu of the
 * selection, lbu, then the names address, a shift by two and the word load. */
static bool PatchAdvc_FindTitleTables(const struct PatchMusicBytes *advc, uint32_t *order, uint32_t *names)
{
	int matches = 0;
	for (size_t at = 0; advc->data != NULL && at + 8 * 4 <= advc->size; at += 4)
	{
		uint32_t add = PatchAdvc_Word(advc, at + 8), load = PatchAdvc_Word(advc, at + 12), orderAddress;
		if (!PatchAdvc_Address(advc, at, &orderAddress) || !PatchAdvc_Special(add, ADVC_MIPS_ADDU)) { continue; }
		unsigned reg = PatchAdvc_Rd(add);
		if (PatchAdvc_Rt(add) != reg || PatchAdvc_Op(load) != ADVC_MIPS_LBU || PatchAdvc_Rs(load) != reg || PatchAdvc_Rt(load) != reg ||
		    (load & 0xffff) != 0) { continue; }
		uint32_t shift = (reg << 16) | (reg << 11) | ADVC_MIPS_SLL_BY_TWO;
		uint32_t namesAddress = 0;
		bool shifted = false, named = false;
		for (size_t next = at + 16; next <= at + 28 && next + 4 <= advc->size; next += 4)
		{
			shifted = shifted || PatchAdvc_Word(advc, next) == shift;
			uint32_t word = PatchAdvc_Word(advc, next);
			if (!named && PatchAdvc_Op(word) == ADVC_MIPS_ADDIU && PatchAdvc_Rt(word) != reg) { named = PatchAdvc_Split(advc, at, next, &namesAddress); }
		}
		if (!shifted || !named || !PatchAdvc_Contains(advc, orderAddress, ADVC_SELECTIONS) ||
		    !PatchAdvc_Contains(advc, namesAddress, ADVC_SELECTIONS * 4) ||
		    !PatchAdvc_IsPermutation(advc->data + (orderAddress - s_patchAdvcBase))) { continue; }
		*order = orderAddress;
		*names = namesAddress;
		matches++;
	}
	return matches == 1;
}

/* Title of a selection: its entry in the names table. The order table is the menu's
 * drawing order of those entries; the boss races at the end are named after their
 * characters, which is not a track name. */
static int PatchAdvc_Title(const struct PatchMusicBytes *advc, int selection, char *title, size_t capacity)
{
	uint32_t order, names;
	if (selection < 0 || selection >= ADVC_FIRST_BOSS_LEVEL || !PatchAdvc_FindTitleTables(advc, &order, &names)) { return 0; }
	uint32_t address = NativeBytes_ReadLE32(advc->data + names - s_patchAdvcBase + (size_t)selection * 4);
	return PatchAdvc_Contains(advc, address, 1) && PatchMusic_CopyTitle(advc, address - s_patchAdvcBase, title, capacity);
}

/* The jump table that dispatches on the selection: sltiu count, beqz, sll by two, lui,
 * addiu, addu, lw, then the jr of the loaded register. */
static bool PatchAdvc_FindJumpTable(const struct PatchMusicBytes *advc, uint32_t *table, unsigned *reg)
{
	int matches = 0;
	for (size_t at = 0; advc->data != NULL && at + 7 * 4 <= advc->size; at += 4)
	{
		uint32_t compare = PatchAdvc_Word(advc, at), branch = PatchAdvc_Word(advc, at + 4), shift = PatchAdvc_Word(advc, at + 8);
		uint32_t add = PatchAdvc_Word(advc, at + 20), load = PatchAdvc_Word(advc, at + 24), address;
		if (PatchAdvc_Op(compare) != ADVC_MIPS_SLTIU || (compare & 0xffff) < ADVC_SELECTIONS || PatchAdvc_Op(branch) != ADVC_MIPS_BEQ ||
		    PatchAdvc_Rt(branch) != 0 || PatchAdvc_Rs(branch) != PatchAdvc_Rt(compare) ||
		    !PatchAdvc_Special(shift, 0) || (shift >> 6 & 31) != 2 || PatchAdvc_Rt(shift) != PatchAdvc_Rs(compare) ||
		    !PatchAdvc_Address(advc, at + 12, &address) || !PatchAdvc_Special(add, ADVC_MIPS_ADDU) ||
		    PatchAdvc_Rt(add) != PatchAdvc_Rd(shift) || PatchAdvc_Op(load) != ADVC_MIPS_LW || (load & 0xffff) != 0) { continue; }
		unsigned loaded = PatchAdvc_Rt(load);
		bool jumps = false;
		for (size_t next = at + 28; next <= at + 28 + 16 * 4 && next + 4 <= advc->size; next += 4)
		{
			jumps = jumps || PatchAdvc_Word(advc, next) == ((loaded << 21) | ADVC_MIPS_JR);
		}
		if (!jumps || !PatchAdvc_Contains(advc, address, ADVC_SELECTIONS * 4)) { continue; }
		*table = address;
		*reg = loaded;
		matches++;
	}
	return matches == 1;
}

/* Result of one instruction of a selection handler: still running, the level
 * stored, or an instruction the handler cannot be followed through. */
enum { ADVC_RUNNING = -1, ADVC_UNKNOWN = -2 };

static int PatchAdvc_Execute(uint32_t word, unsigned reg, int *value)
{
	unsigned op = PatchAdvc_Op(word);
	if ((op == ADVC_MIPS_ADDIU || op == ADVC_MIPS_ORI) && PatchAdvc_Rs(word) == 0 && PatchAdvc_Rt(word) == reg)
	{
		*value = op == ADVC_MIPS_ADDIU ? (int16_t)word : (int)(word & 0xffff);
	}
	if (op == ADVC_MIPS_SB && (PatchAdvc_Rt(word) == reg || PatchAdvc_Rt(word) == 0))
	{
		int stored = PatchAdvc_Rt(word) == 0 ? 0 : *value;
		return stored >= 0 && stored <= UINT8_MAX ? stored : ADVC_UNKNOWN;
	}
	return ADVC_RUNNING;
}

/* Follows an unconditional-branch handler to the first byte it stores from the
 * dispatch register: the level the selection starts. */
static int PatchAdvc_HandlerLevel(const struct PatchMusicBytes *advc, uint32_t address, unsigned reg)
{
	int value = -1;
	for (int step = 0; step < ADVC_HANDLER_STEPS; step++)
	{
		if (!PatchAdvc_Contains(advc, address, 8)) { return -1; }
		uint32_t word = PatchAdvc_Word(advc, address - s_patchAdvcBase);
		bool branch = PatchAdvc_Op(word) == ADVC_MIPS_BEQ && PatchAdvc_Rs(word) == 0 && PatchAdvc_Rt(word) == 0;
		if (PatchAdvc_Op(word) >= 1 && PatchAdvc_Op(word) <= 7 && !branch) { return -1; }
		if (PatchAdvc_Op(word) == ADVC_MIPS_SPECIAL && (word & 63) == ADVC_MIPS_JR) { return -1; }
		int result = PatchAdvc_Execute(branch ? PatchAdvc_Word(advc, address - s_patchAdvcBase + 4) : word, reg, &value);
		if (result != ADVC_RUNNING) { return result >= 0 ? result : -1; }
		/* The delay slot ran above; a branch continues at its target. */
		address = branch ? address + 4 + (uint32_t)((int32_t)(int16_t)word * 4) : address + 4;
	}
	return -1;
}

/* Level a selection starts, or -1 without a recognized menu. */
static int PatchAdvc_Level(const struct PatchMusicBytes *advc, int selection)
{
	uint32_t table;
	unsigned reg = 0;
	if (selection < 0 || selection >= ADVC_SELECTIONS || !PatchAdvc_FindJumpTable(advc, &table, &reg)) { return -1; }
	uint32_t handler = NativeBytes_ReadLE32(advc->data + table - s_patchAdvcBase + (size_t)selection * 4);
	return PatchAdvc_HandlerLevel(advc, handler, reg);
}
