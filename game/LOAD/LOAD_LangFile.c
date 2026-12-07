#include <common.h>

char s_lang_buffer[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_lang_buffer") = "lang buffer";
s32 langBufferSize CTR_PSX_MATCH_SECTION(".data.langBufferSize") = 0x3F04;
s32 numLngStrings CTR_PSX_MATCH_SECTION(".data.numLngStrings") = 0;
void *lngFile CTR_PSX_MATCH_SECTION(".sbss.lngFile") = NULL;

struct LngFile
{
	s32 numStrings;
	s32 offsetToPtrArr;
};

// Language index: 0 ja, 1 en, 2 en2, 3 fr, 4 de, 5 it, 6 es, 7 ne.
void LOAD_LangFile(s32 bigfilePtr, s32 lang)
{
	register struct LngFile *loadedLng CTR_PSX_REGISTER("$6");
	u32 size;
	s16 i;
	s32 numStrings;
	char **strArray;

	if (lngFile == NULL)
	{
		lngFile = MEMPACK_AllocMem(langBufferSize, s_lang_buffer);
	}

	{
		register struct BigHeader *header CTR_PSX_REGISTER("$4") = (struct BigHeader *)bigfilePtr;
		register s32 loadType CTR_PSX_REGISTER("$5") = LT_SETADDR;
		register u32 *sizeOut CTR_PSX_REGISTER("$2") = &size;

		// NOTE(aalhendi): Finish call-input lifetimes before a2 becomes the returned file pointer.
		CTR_PSX_ORDER_VALUES(header, loadType);
		CTR_PSX_OBSERVE_VALUE(sizeOut);
		loadedLng = LOAD_ReadFile_ex(header, loadType, BI_LANGUAGEFILE + lang, lngFile, sizeOut, NULL);
	}
	if (loadedLng == NULL)
	{
		return;
	}

	{
		register char **loadedStrings CTR_PSX_REGISTER("$2");
		register s32 loadedCount CTR_PSX_REGISTER("$3");

		// NOTE(aalhendi): Header temporaries end here so v0/v1 can hold the loop address and increment.
		CTR_PSX_KEEP_VALUE(loadedLng);
		loadedStrings = (char **)((u32)loadedLng + loadedLng->offsetToPtrArr);
		loadedCount = loadedLng->numStrings;
		GAME_LANGUAGE_STRING_COUNT = loadedCount;
		lngStrings = loadedStrings;
		i = 0;
		if (loadedCount <= 0)
		{
			return;
		}
		strArray = loadedStrings;
		numStrings = loadedCount;
	}

	// NOTE(aalhendi): Retail sign-extends the 16-bit index on both addressing and comparison.
	do
	{
		strArray[i] = (char *)((u32)strArray[i] + (u32)loadedLng);
		i++;
	} while (i < numStrings);
}
