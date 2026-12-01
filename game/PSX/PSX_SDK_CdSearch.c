#include "PSX_SDK_CdBiosInternal.h"
#include <psx/strings.h>

struct PsxCdDirEntry
{
	s32 id;
	s32 parent;
	u32 loc;
	s8 name[32];
};

typedef u32 CTR_MAY_ALIAS PsxCdAliasU32;

extern CdlFILE psxCdFileTable[64];
extern struct PsxCdDirEntry psxCdDirTable[128];
extern u32 psxCdMediaId;

extern s32 CD_newmedia(void);
extern s32 CD_cachefile(s32 dirId);

s32 psxCdCompareName(const s8 *a, const s8 *b);
s32 CD_searchdir(s32 parent, const s8 *name);
s32 cd_read(s32 sectors, s32 loc, void *buf);

CdlFILE *CdSearchFile(CdlFILE *fp, char *name)
{
	s8 part[32];
	// NOTE(aalhendi): Match retail PsyQ iso9660 callee-saved register layout
	// (src=s0, dst=s1, depth=s2, name=s3, notFound=s4, slash=s5, fp=s6).
	register const s8 *src CTR_PSX_REGISTER("$16");
	register s8 *dst CTR_PSX_REGISTER("$17");
	s32 dirId;
	register s32 depth CTR_PSX_REGISTER("$18");
	register s32 slash CTR_PSX_REGISTER("$21");
	register s32 notFound CTR_PSX_REGISTER("$20");

	if (psxCdMediaId != CD_nopen)
	{
		if (CD_newmedia() == 0)
		{
			return NULL;
		}
		psxCdMediaId = CD_nopen;
	}

	if (*(const s8 *)name != '\\')
	{
		return NULL;
	}

	part[0] = '\0';
	dirId = 1;
	src = (const s8 *)name;
	depth = 0;
	// NOTE(aalhendi): Pin the loop-invariant delimiter and sentinel loads into
	// s5/s4 ahead of the loop rather than letting GCC rematerialize them inside
	// each iteration.
	CTR_PSX_LOAD_IMMEDIATE(slash, '\\');
	CTR_PSX_LOAD_IMMEDIATE(notFound, -1);
	for (; depth < 8; depth++)
	{
		s32 ch = *src;
		u32 uch = *(const u8 *)src;

		dst = part;
		if (ch != slash)
		{
			// NOTE(aalhendi): Retail keeps '\\' in a1 inside the inner copy
			// loop while holding the outer delimiter constant in s5.
			register s32 innerSlash CTR_PSX_REGISTER("$5") = '\\';

			do
			{
				if (uch == 0)
				{
					goto parsed;
				}
				src++;
				*dst++ = (s8)uch;
				ch = *src;
				uch = *(const u8 *)src;
			} while (ch != innerSlash);
		}
		if (*src == '\0')
		{
			break;
		}
		src++;
		*dst = '\0';
		dirId = CD_searchdir(dirId, part);
		if (dirId == notFound)
		{
			part[0] = '\0';
			break;
		}
	}

parsed:
	if (depth >= 8)
	{
		if (CD_debug > 0)
		{
			printf("%s: path level (%d) error\n", name, depth);
		}
		return NULL;
	}
	if (part[0] == '\0')
	{
		if (CD_debug > 0)
		{
			printf("%s: dir was not found\n", name);
		}
		return NULL;
	}

	*dst = '\0';
	if (CD_cachefile(dirId) == 0)
	{
		if (CD_debug > 0)
		{
			printf("CdSearchFile: disc error\n");
		}
		return NULL;
	}

	if (CD_debug >= 2)
	{
		printf("CdSearchFile: searching %s...\n", part);
	}

	{
		// NOTE(aalhendi): Reuse s0/s1/s2/s3 for entry, byteOff, depth, and
		// entryName; anchor at &psxCdFileTable[0] + 8 in v0 and zero byteOff
		// from $zero rather than CSE-copying depth.
		register CdlFILE *entry CTR_PSX_REGISTER("$16");
		register s8 *entryName CTR_PSX_REGISTER("$19");
		register s32 byteOff CTR_PSX_REGISTER("$17");
		register s8 *tableNameBase CTR_PSX_REGISTER("$2");

		depth = 0;
		tableNameBase = (s8 *)(void *)&psxCdFileTable[0] + 8;
		CTR_PSX_KEEP_VALUE(tableNameBase);
		entry = (CdlFILE *)(void *)(tableNameBase - 8);
		entryName = tableNameBase;
		CTR_PSX_ZERO_VALUE(byteOff);
		for (; depth < 64 && *(const s8 *)((const u8 *)psxCdFileTable + byteOff + 8) != '\0'; depth++)
		{
			if (psxCdCompareName(entryName, part) != 0)
			{
				PsxCdAliasU32 *dstW;
				const PsxCdAliasU32 *srcW;
				// NOTE(aalhendi): Retail GCC 2.6.3 copies the 24-byte CdlFILE
				// struct through v0/v1/a0/a1 (GCC 2.8.1's movstrsi_internal
				// skips those call-clobbered regs via bad_spill_regs).
				register u32 w0 CTR_PSX_REGISTER("$2");
				register u32 w1 CTR_PSX_REGISTER("$3");
				register u32 w2 CTR_PSX_REGISTER("$4");
				register u32 w3 CTR_PSX_REGISTER("$5");

				// NOTE(aalhendi): Keep entryName and depth live on the match
				// path so GCC does not hoist their loop increments into the
				// psxCdCompareName branch delay slot.
				CTR_PSX_OBSERVE_VALUE(entryName);
				CTR_PSX_OBSERVE_VALUE(depth);
				if (CD_debug >= 2)
				{
					printf("%s:  found\n", part);
				}
				dstW = (PsxCdAliasU32 *)(void *)fp;
				srcW = (const PsxCdAliasU32 *)(const void *)entry;
				w0 = srcW[0];
				w1 = srcW[1];
				w2 = srcW[2];
				w3 = srcW[3];
				dstW[0] = w0;
				dstW[1] = w1;
				dstW[2] = w2;
				dstW[3] = w3;
				w0 = srcW[4];
				w1 = srcW[5];
				dstW[4] = w0;
				dstW[5] = w1;
				// NOTE(aalhendi): Prevent the final struct store from sliding
				// into the return jump delay slot ahead of move v0,s0.
				CTR_PSX_MEMORY_BARRIER();
				return entry;
			}
			entry++;
			entryName += sizeof(CdlFILE);
			byteOff += (s32)sizeof(CdlFILE);
		}
	}

	if (CD_debug > 0)
	{
		printf("%s: not found\n", part);
	}
	return NULL;
}

s32 psxCdCompareName(const s8 *a, const s8 *b)
{
	return strncmp((const char *)a, (const char *)b, 12) == 0;
}

s32 CD_searchdir(s32 parent, const s8 *name)
{
	// NOTE(aalhendi): Match retail's s0/s1/s2 loop registers and zero byteOff
	// from $zero rather than CSE-copying i.
	register s32 i CTR_PSX_REGISTER("$16");
	register s8 *entryName CTR_PSX_REGISTER("$18");
	register s32 byteOff CTR_PSX_REGISTER("$17");

	i = 0;
	entryName = psxCdDirTable[0].name;
	CTR_PSX_ZERO_VALUE(byteOff);
	for (; i < 128 && ((const struct PsxCdDirEntry *)(const void *)((const u8 *)psxCdDirTable + byteOff))->parent != 0; i++)
	{
		if (((const struct PsxCdDirEntry *)(const void *)((const u8 *)psxCdDirTable + byteOff))->parent == parent &&
		    strcmp((const char *)name, (const char *)entryName) == 0)
		{
			return i + 1;
		}
		entryName += sizeof(struct PsxCdDirEntry);
		byteOff += (s32)sizeof(struct PsxCdDirEntry);
	}
	return -1;
}

s32 cd_read(s32 sectors, s32 loc, void *buf)
{
	CdlLOC pos;
	u8 *res;
	s32 ok;

	CdIntToPos(loc, &pos);
	CdControl(CdlSetloc, (u8 *)&pos, NULL);
	CdRead(sectors, (u32 *)buf, CdlModeSpeed);
	// NOTE(aalhendi): Zero res directly from $zero and keep ok live before
	// epilogue restores so sltiu v0,v0,1 stays ahead of lw ra,32(sp).
	CTR_PSX_ZERO_VALUE(res);
	ok = (CdReadSync(0, res) == 0);
	CTR_PSX_KEEP_VALUE(ok);
	return ok;
}
