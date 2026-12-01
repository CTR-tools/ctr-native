#include <common.h>

struct PsxBiosDcb
{
	const char *name;
	u32 pad04[12];
	struct DIRENTRY *(*firstfileCb)(void *fcb, char *name, struct DIRENTRY *dir);
	u32 pad38[6];
};

extern struct DIRENTRY *firstfile2(char *name, struct DIRENTRY *dir);
extern struct DIRENTRY *(*psxFirstFileOrigCb)(void *fcb, char *name, struct DIRENTRY *dir);
extern char psxFirstFileDevName[];

extern struct DIRENTRY *psxFirstFileHook(void *fcb, char *name, struct DIRENTRY *dir);

struct DIRENTRY *firstfile(char *name, struct DIRENTRY *dir)
{
	const s8 *src;
	char *dst;
	struct PsxBiosDcb *dcb;
	// NOTE(aalhendi): Compute the DCB table end pointer in $v1 before copying
	// into $s1 inside each non-empty scan loop matching retail libapi.
	register struct PsxBiosDcb *end0 CTR_PSX_REGISTER("$3");
	s32 found;

	src = (const s8 *)name;
	dst = psxFirstFileDevName;
	while (*src > ':')
	{
		*dst++ = (char)*src++;
	}
	*dst = '\0';

	{
		// NOTE(aalhendi): Pin the divided DCB entry count in $v1 so the 80-byte
		// stride multiply uses $v0/$v1 matching retail libapi.
		register u32 cnt CTR_PSX_REGISTER("$3") = *(u32 *)0x154u / sizeof(struct PsxBiosDcb);

		dcb = *(struct PsxBiosDcb **)0x150u;
		CTR_PSX_KEEP_VALUE(cnt);
		end0 = &dcb[cnt];
	}
	CTR_PSX_KEEP_VALUE(end0);
	if (dcb < end0)
	{
		register struct PsxBiosDcb *end CTR_PSX_REGISTER("$17");

		// NOTE(aalhendi): Keep move $s1, $v1 out of the entry branch delay slot.
		CTR_PSX_MEMORY_BARRIER();
		end = end0;
		CTR_PSX_KEEP_VALUE(end);
		do
		{
			if (dcb->name != NULL && strcmp(dcb->name, psxFirstFileDevName) == 0)
			{
				psxFirstFileOrigCb = dcb->firstfileCb;
				found = 1;
				goto check_found;
			}
			dcb++;
		} while (dcb < end);
	}
	// NOTE(aalhendi): Keep the not-found zeroing after the scan loop instead of
	// hoisting it into the loop-exit delay slot.
	CTR_PSX_MEMORY_BARRIER();
	found = 0;
check_found:
	if (found == 0)
	{
		return NULL;
	}

	{
		// NOTE(aalhendi): Pin the divided DCB entry count in $v1 matching the
		// retail 80-byte stride sequence.
		register u32 cnt CTR_PSX_REGISTER("$3") = *(u32 *)0x154u / sizeof(struct PsxBiosDcb);

		dcb = *(struct PsxBiosDcb **)0x150u;
		CTR_PSX_KEEP_VALUE(cnt);
		end0 = &dcb[cnt];
	}
	CTR_PSX_KEEP_VALUE(end0);
	if (dcb < end0)
	{
		register struct PsxBiosDcb *end CTR_PSX_REGISTER("$17");

		// NOTE(aalhendi): Keep move $s1, $v1 out of the entry branch delay slot
		// so move $a0, $s2 fills it matching retail libapi.
		CTR_PSX_MEMORY_BARRIER();
		end = end0;
		CTR_PSX_KEEP_VALUE(end);
		do
		{
			if (dcb->name != NULL && strcmp(dcb->name, psxFirstFileDevName) == 0)
			{
				dcb->firstfileCb = psxFirstFileHook;
				break;
			}
			dcb++;
		} while (dcb < end);
	}
	return firstfile2(name, dir);
}

struct DIRENTRY *psxFirstFileHook(void *fcb, char *name, struct DIRENTRY *dir)
{
	struct PsxBiosDcb *dcb;
	// NOTE(aalhendi): Compute the DCB table end pointer in $v1 and hold the
	// saved original callback in $s3 matching retail libapi.
	register struct PsxBiosDcb *end0 CTR_PSX_REGISTER("$3");
	register struct DIRENTRY *(*orig)(void *, char *, struct DIRENTRY *)CTR_PSX_REGISTER("$19");

	if (*(s32 *)fcb == 0)
	{
		*(s32 *)fcb = 1;
	}
	{
		// NOTE(aalhendi): Pin the divided DCB entry count in $v1 matching the
		// retail 80-byte stride sequence.
		register u32 cnt CTR_PSX_REGISTER("$3") = *(u32 *)0x154u / sizeof(struct PsxBiosDcb);

		dcb = *(struct PsxBiosDcb **)0x150u;
		orig = psxFirstFileOrigCb;
		CTR_PSX_KEEP_VALUE(cnt);
		end0 = &dcb[cnt];
	}
	CTR_PSX_KEEP_VALUE(end0);
	if (dcb < end0)
	{
		register struct PsxBiosDcb *end CTR_PSX_REGISTER("$17");

		// NOTE(aalhendi): Keep move $s1, $v1 out of the entry branch delay slot
		// so move $a0, $s2 fills it matching retail libapi.
		CTR_PSX_MEMORY_BARRIER();
		end = end0;
		CTR_PSX_KEEP_VALUE(end);
		do
		{
			if (dcb->name != NULL && strcmp(dcb->name, psxFirstFileDevName) == 0)
			{
				dcb->firstfileCb = orig;
				break;
			}
			dcb++;
		} while (dcb < end);
	}
	return psxFirstFileOrigCb(fcb, name, dir);
}
