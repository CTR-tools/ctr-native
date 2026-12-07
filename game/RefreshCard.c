#include <common.h>

char s_BASCUS_94426_SLOTS[0x14] CTR_PSX_MATCH_SECTION(".data.s_BASCUS_94426_SLOTS") = "BASCUS-94426-SLOTS";
u8 memcardIcon_HeaderSLOTS[0x38] CTR_PSX_MATCH_SECTION(".data.memcardIcon_HeaderSLOTS") = {
    0x82, 0x62, 0x82, 0x73, 0x82, 0x71, 0x81, 0x46, 0x82, 0x72, 0x82, 0x81, 0x82, 0x96, 0x82, 0x85, 0x82, 0x84, 0x81,
    0x40, 0x82, 0x66, 0x82, 0x81, 0x82, 0x8d, 0x82, 0x85, 0x82, 0x93, 0x81, 0x40, 0x82, 0x81, 0x82, 0x8e, 0x82, 0x84,
    0x81, 0x40, 0x82, 0x72, 0x82, 0x83, 0x82, 0x8f, 0x82, 0x92, 0x82, 0x85, 0x82, 0x93, 0x00, 0x00, 0x00, 0x00, // null terminator
};
struct RefreshCardGhostPatterns s_refreshCardGhostPatterns CTR_PSX_MATCH_SECTION(".data.s_refreshCardGhostPatterns") = {
    "BASCUS-94426G??????",
    "BASCUS-94426G*",
};
struct MenuRow rowsSaveGame[3] CTR_PSX_MATCH_SECTION(".data.rowsSaveGame") = {
    {0xD2, 0, 1, 0, 0}, // YES
    {0xD3, 0, 1, 1, 1}, // NO
    {-1, 0, 0, 0, 0}    // NULL
};
struct RectMenu menuSaveGame CTR_PSX_MATCH_SECTION(".data.menuSaveGame") = {
    .stringIndexTitle = LNG_SAVE_GAME,
    .posX_curr = 0x100,
    .posY_curr = 0x96,
    .unk1 = 0,
    .state = RECTMENU_STATE_SMALL_EXEC_CENTER_X,
    .rows = &rowsSaveGame[0],
    .funcPtr = TakeCupProgress_MenuProc,
    .drawStyle = 4,
};

char memcardBytes[0x1680] CTR_PSX_MATCH_SECTION(".bss.memcardBytes") = {0};
char memcardIcon_HeaderGHOST[0x40] CTR_PSX_MATCH_SECTION(".bss.memcardIcon_HeaderGHOST") = {0};
struct MemcardState g_memcardState CTR_PSX_MATCH_SECTION(".bss.g_memcardState") = {0};
void *ptrToMemcardBuffer1 CTR_PSX_MATCH_SECTION(".sdata.ptrToMemcardBuffer1") = &memcardBytes[0];
void *ptrToMemcardBuffer2 CTR_PSX_MATCH_SECTION(".sdata.ptrToMemcardBuffer2") = &memcardBytes[0];
s16 mcStart CTR_PSX_MATCH_SECTION(".sdata.mcStart") = 2;
s16 mcScreenText CTR_PSX_MATCH_SECTION(".sdata.mcScreenText") = 5;
s16 LoadSave_SpinRateY[4] CTR_PSX_MATCH_SECTION(".data.LoadSave_SpinRateY") = {64, -47, 51, 0};
char stringFormat1[8] CTR_PSX_MATCH_SECTION(".data.stringFormat1") = "%02ld";
char stringFormat2[4] CTR_PSX_MATCH_SECTION(".data.stringFormat2") = "%ld";
s32 greyColor CTR_PSX_MATCH_SECTION(".data.greyColor") = 0x808080;
s32 greenColor CTR_PSX_MATCH_SECTION(".data.greenColor") = 0x20c020;
s32 s_percent_sign CTR_PSX_MATCH_SECTION(".data.s_percent_sign") = 0x25;
s32 redColor CTR_PSX_MATCH_SECTION(".data.redColor") = 0xA0A000;
s32 ghostIconColor CTR_PSX_MATCH_SECTION(".data.ghostIconColor") = 0x808080;
char unk_BeforeTokenMenu[8] CTR_PSX_MATCH_SECTION(".data.unk_BeforeTokenMenu") = {
    (char)0xEC, (char)0xFF, 0x14, 0x0, 0x28, 0x2, (char)0xAA, 0x0,
};
char str_underscore[4] CTR_PSX_MATCH_SECTION(".data.str_underscore") = "_";

b16 boolReplayHumanGhost CTR_PSX_MATCH_SECTION(".sbss.boolReplayHumanGhost") = 0;
b16 unk_memcardRelated_8008d928 CTR_PSX_MATCH_SECTION(".sbss.unk_memcardRelated_8008d928") = 0;
b16 boolMemcardDataOutdated CTR_PSX_MATCH_SECTION(".sbss.boolMemcardDataOutdated") = 0;
b16 unk8008d95c CTR_PSX_MATCH_SECTION(".sbss.unk8008d95c") = 0;
b16 unk8008d964 CTR_PSX_MATCH_SECTION(".sbss.unk8008d964") = 0;
b16 boolAdvProfilesChecked CTR_PSX_MATCH_SECTION(".sbss.boolAdvProfilesChecked") = 0;
s16 memcardAction CTR_PSX_MATCH_SECTION(".sbss.memcardAction") = 0;
b16 boolError CTR_PSX_MATCH_SECTION(".sbss.boolError") = 0;
char ghostFileNameFinal[0x20] CTR_PSX_MATCH_SECTION(".bss.ghostFileNameFinal") = {0};

s16 RefreshCard_CountGhostProfilesForLEV(s16 trackID)
{
	s16 i;
	s16 count = 0;
	s16 numGhosts;
	s16 levelID = trackID;
	struct MemcardState *card;
	struct MemcardState *loopCard;

	card = &g_memcardState;
	numGhosts = card->numGhostProfilesSaved;
	i = 0;
	if (numGhosts > 0)
	{
		CTR_PSX_COPY_VALUE(loopCard, card);
		do
		{
			// NOTE(aalhendi): Offset-first addition preserves retail's MIPS
			// operand order while still addressing the shared ghost array.
			if (((struct GhostProfile *)((i * sizeof(struct GhostProfile)) + (u8 *)loopCard + offsetof(struct MemcardState, ghostProfile_memcard)))->trackID ==
			    levelID)
			{
				count++;
			}
			i++;
		} while (i < numGhosts);
	}

	return (s16)count;
}


void RefreshCard_Unknown1(void)
{
	s32 *status = &g_memcardState.memcardUnk1;
	*status = (*status | 6) & ~8;
}


b32 RefreshCard_GetResult(int result)
{
	int originalResult;
	s16 result16 = result;
	struct MemcardState *card;
	b32 matches;

	// NOTE(aalhendi): Retail retains the untruncated result for its final
	// comparison, then sign-extends it only on that path.
	CTR_PSX_COPY_VALUE(originalResult, result);
	card = &g_memcardState;

	if (result16 == 8)
	{
		if ((card->memcardUnk1 & 6) != 0)
		{
			return true;
		}
	}

	matches = false;
	if ((card->memcardUnk1 & 6) != 0)
	{
		goto done;
	}

	if (card->frame3_memcardAction != card->frame4_memcardAction)
	{
		goto done;
	}

	if (card->frame3_memcardSlot != card->frame4_memcardSlot)
	{
		goto done;
	}

	matches = card->desired_memcardResult == (s16)originalResult;

done:
	return matches;
}


u32 RefreshCard_GhostEncodeByte(int currByte)
{
	int originalByte;
	s16 byte = currByte;
	// NOTE(aalhendi): Retail tests the signed halfword but encodes the
	// original integer argument.
	CTR_PSX_COPY_VALUE(originalByte, currByte);

	if (byte < 10)
	{
		return (originalByte + '0') & 0xff;
	}

	if (byte < 0x24)
	{
		return (originalByte + 0x37) & 0xff;
	}

	if (byte < 0x3e)
	{
		return (originalByte + 0x3d) & 0xff;
	}

	if (byte == 0x3e)
	{
		return '-';
	}

	return '_';
}


void RefreshCard_NextMemcardAction(int slot, int action, char *fileName, char *fileIconHeader, struct GhostHeader *ptrGhostHeader, int fileSize)
{
	g_memcardState.frame4_memcardAction = action;
	g_memcardState.frame2_memcardAction = action;
	g_memcardState.frame4_memcardSlot = slot;
	g_memcardState.frame2_memcardSlot = slot;
	g_memcardState.ghostProfile_fileName = fileName;
	g_memcardState.ghostProfile_fileIconHeader = fileIconHeader;
	g_memcardState.memcardUnk1 &= ~8;
	g_memcardState.ghostProfile_ptrGhostHeader = ptrGhostHeader;
	g_memcardState.ghostProfile_size3E00 = fileSize;
}


#ifndef RETAIL_GHOST_TEMPLATE_LOW
#define RETAIL_GHOST_TEMPLATE_LOW 0
#endif

void RefreshCard_GhostEncodeProfile(u32 slotIndex, s16 characterID, s16 levelID, int time, char *name)
{
	char description[0x80];
	// NOTE(aalhendi): The aligned icon-copy branch requires a word-aligned source.
	union
	{
		u32 alignment;
		char bytes[0x80];
	} scrambledStorage;
	register s32 clampedTime CTR_PSX_REGISTER("$20") = time;
	register u32 slot CTR_PSX_REGISTER("$21") = slotIndex;
	register u16 level CTR_PSX_REGISTER("$23") = levelID;
	u16 characterCopy;
	s32 characterID32;
	register u32 packed CTR_PSX_REGISTER("$16");
	u32 encoded18;
	register u32 questionPage CTR_PSX_REGISTER("$22");
	s16 i;
	b32 isUnique;
	register char *question CTR_PSX_REGISTER("$17");
	char *questionArg;
	char *colon;
	register char *iconHeader CTR_PSX_REGISTER("$2");
	register struct MemcardState *card CTR_PSX_REGISTER("$18");
	register struct MemcardState *cardStart CTR_PSX_REGISTER("$4");
	register s32 numGhosts CTR_PSX_REGISTER("$3");
	register u32 nextSlot CTR_PSX_REGISTER("$2");
	register b32 loopUnique CTR_PSX_REGISTER("$2");
	u32 cardPage;
	s32 descriptionLen;
	register char *descriptionPtr CTR_PSX_REGISTER("$16");
	register char *descriptionArg CTR_PSX_REGISTER("$4");
	struct GhostProfile *ghostList;
	struct GhostProfile *profile;
	struct MemcardState *profileCard;

	CTR_PSX_KEEP_VALUE_RELAXED(level);
	characterCopy = characterID;
	characterID32 = (s16)characterID;
	CTR_PSX_LOAD_SYMBOL_PAGE(questionPage, RETAIL_GHOST_TEMPLATE_ASM_NAME);
	CTR_PSX_ADD_SYMBOL_LOW(question, questionPage, RETAIL_GHOST_TEMPLATE_ASM_NAME, s_refreshCardGhostPatterns.question);
	ghostList = g_memcardState.ghostProfile_memcard;

	do
	{
		register u32 timeBits CTR_PSX_REGISTER("$2");

		isUnique = 1;

		if (clampedTime > 0x8c9ff)
		{
			clampedTime = 0x8c9ff;
		}

		packed = (u32)((s32)(s16)level << 4);
		timeBits = (u32)clampedTime << 9;
		packed = (u32)characterID32 | packed;
		packed |= timeBits;
		packed |= slot << 0x1d;
		question[13] = RefreshCard_GhostEncodeByte(packed & 0x3f);
		question[14] = RefreshCard_GhostEncodeByte((packed >> 6) & 0x3f);
		question[15] = RefreshCard_GhostEncodeByte((packed >> 0xc) & 0x3f);
		question[16] = RefreshCard_GhostEncodeByte((packed >> 0x12) & 0x3f);
		question[17] = RefreshCard_GhostEncodeByte((packed >> 0x18) & 0x3f);
		encoded18 = RefreshCard_GhostEncodeByte(packed >> 0x1e);
		CTR_PSX_LOAD_SYMBOL_PAGE(cardPage, RETAIL_MEMCARD_STATE_ASM_NAME);
		CTR_PSX_ADD_SYMBOL_LOW(cardStart, cardPage, RETAIL_MEMCARD_STATE_ASM_NAME, &g_memcardState);
		numGhosts = cardStart->numGhostProfilesSaved;
		i = 0;
		question[18] = encoded18;
		question[19] = '\0';
		if (numGhosts > 0)
		{
			CTR_PSX_COPY_VALUE(card, cardStart);
			do
			{
				questionArg = &CTR_PSX_PAGE_LVALUE(char, questionPage, (s16)RETAIL_GHOST_TEMPLATE_LOW, *question);
				// NOTE(aalhendi): Both targets use 32-bit addresses; offset-first addition
				// preserves the retail pointer-add operand order.
				if (strcmp(questionArg, (char *)(i * sizeof(struct GhostProfile) + (u32)ghostList)) == 0)
				{
					isUnique = 0;
					break;
				}
				i++;
			} while (i < card->numGhostProfilesSaved);
		}

		nextSlot = slot + 1;
		slot = nextSlot & 7;
		loopUnique = isUnique;
	} while (loopUnique == 0);

	description[0] = '\0';
	CTR_PSX_OBSERVE_MEMORY(description[0]);

	descriptionLen = strlen(description);
	strcat(description + descriptionLen, lngStrings[GAME_LEVEL_METADATA[(s16)level].name_LNG]);
	descriptionPtr = description;
	CTR_PSX_COPY_VALUE(descriptionArg, descriptionPtr);
	colon = strcatData1_colon;
	strcat(descriptionArg, colon);
	strcat(descriptionPtr + strlen(descriptionPtr), lngStrings[GAME_CHARACTER_METADATA[(s16)characterCopy].name_LNG_short]);
	strcat(descriptionPtr, colon);
	strcat(descriptionPtr, (char *)RECTMENU_DrawTime(clampedTime));

#if defined(CTR_NATIVE)
	// NOTE(aalhendi): Native preserves zero-filled trailing icon text; retail
	// leaves the unused stack bytes untouched before the fixed-size copy.
	memset(scrambledStorage.bytes, 0, sizeof(scrambledStorage.bytes));
#endif
	CTR_ScrambleGhostString(scrambledStorage.bytes, descriptionPtr);
	// NOTE(aalhendi): Keep the 62-byte icon text copy as three 16-byte chunks
	// and a 14-byte tail. Typed pointers retain GCC 2.8.1 alignment information
	// in the aligned branch; memcpy still owns all memory accesses.
	iconHeader = memcardIcon_HeaderGHOST;
	{
		char *source = scrambledStorage.bytes;
		char *end;
		if ((u32)iconHeader & 3)
		{
			end = scrambledStorage.bytes + 48;
			do
			{
				memcpy(iconHeader, source, 16);
				source += 16;
				iconHeader += 16;
			} while (source != end);
		}
		else
		{
			u32 *destWords = (u32 *)iconHeader;
			u32 *sourceWords = (u32 *)source;
			end = scrambledStorage.bytes + 48;
			do
			{
				memcpy(destWords, sourceWords, 16);
				sourceWords = (u32 *)((char *)sourceWords + 16);
				destWords = (u32 *)((char *)destWords + 16);
			} while ((char *)sourceWords != end);
			source = (char *)sourceWords;
			iconHeader = (char *)destWords;
		}
		memcpy(iconHeader, source, 14);
	}
	CTR_PSX_MEMORY_BARRIER();

	// NOTE(aalhendi): Retail copies 21 bytes, including the first byte of
	// the adjacent star-pattern string after the 20-byte question template.
	memcpy(g_memcardState.ghostProfile_current.profile_name, (char *)&s_refreshCardGhostPatterns, 21);
	profile = &g_memcardState.ghostProfile_current;

	memcpy(profile->SubmitName_name, name, sizeof(profile->SubmitName_name));

	profileCard = (struct MemcardState *)((u8 *)profile - offsetof(struct MemcardState, ghostProfile_current));
	*(u8 *)&profileCard->ghostProfile_current.alwaysOne = 1;
	profileCard->ghostProfile_current.trackID = level;
	CTR_PSX_MEMORY_BARRIER();
	profileCard->ghostProfile_current.characterID = characterCopy;
	CTR_PSX_MEMORY_BARRIER();
	profileCard->ghostProfile_current.memcardProfileIndex = (u16)slot;
	profileCard->ghostProfile_current.trackTime = clampedTime;
}


int RefreshCard_GhostDecodeByte(int value)
{
	// NOTE(aalhendi): Retail keeps the unmasked argument in a0 while testing
	// the byte-sized value in v1, then remasks a0 on each arithmetic path.
	// The complemented constants preserve its add-and-sign-extend sequence.
	register int rawValue CTR_PSX_REGISTER("$4") = value;
	u8 byte = value;

	if (byte == '-')
	{
		return 0x3e;
	}

	if (byte == '_')
	{
		return 0x3f;
	}

	if (byte < ':')
	{
		return ((u8)rawValue) - '0';
	}

	if (byte < '[')
	{
		return (s16)((u8)rawValue + 0xffc9);
	}

	return (s16)((u8)rawValue + 0xffc3);
}


void RefreshCard_GhostDecodeProfile(struct GhostProfile *profile, char *fileName)
{
	u32 packed;
	u32 timeMask;
	int decoded0;
	int decoded1;
	int decoded2;
	int decoded3;
	int decoded4;
	int decoded5;

	decoded0 = RefreshCard_GhostDecodeByte(fileName[13]);
	decoded1 = RefreshCard_GhostDecodeByte(fileName[14]);
	decoded2 = RefreshCard_GhostDecodeByte(fileName[15]);
	decoded3 = RefreshCard_GhostDecodeByte(fileName[16]);
	decoded4 = RefreshCard_GhostDecodeByte(fileName[17]);
	decoded5 = RefreshCard_GhostDecodeByte(fileName[18]);
	timeMask = 0xfffff;

	packed = (s16)decoded0;
	packed |= (s16)decoded1 << 6;
	packed |= (s16)decoded2 << 12;
	packed |= decoded3 << 18;
	packed |= decoded4 << 24;
	packed |= decoded5 << 30;

	profile->characterID = packed & 0xf;
	profile->trackID = (packed >> 4) & 0x1f;
	profile->trackTime = (packed >> 9) & timeMask;
	profile->memcardProfileIndex = (u32)packed >> 29;

	*(u8 *)&profile->alwaysOne = 0;
	memcpy(profile->profile_name, fileName, sizeof(profile->profile_name));
	*((u8 *)&profile->trackID + 1) = 0;
}


// NOTE(aalhendi): Keep the final stores before jr; GCC otherwise moves them
// into its delay slot and changes both retail function lengths.
void RefreshCard_StartMemcardAction(int action)
{
	mcStart = action;
	boolError = 0;
	unk8008d964 = 0;
	CTR_PSX_MEMORY_BARRIER();
}


void RefreshCard_StopMemcardAction(void)
{
	unk8008d964 = 1;
	mcStart = 2;
	CTR_PSX_MEMORY_BARRIER();
}


void RefreshCard_SetScreenText(int screenText)
{
	// NOTE(aalhendi): The explicit store keeps the retail nop after jal.
	CTR_PSX_STORE_HALF(mcScreenText, screenText);
	RefreshCard_Unknown1();
}


#ifdef CTR_NATIVE
void RefreshCard_Unknown2(void)
{
	if (boolAdvProfilesChecked == 0)
	{
		GAMEPROG_InitFullMemcard((struct MemcardProfile *)ptrToMemcardBuffer2);
		boolAdvProfilesChecked = 1;
	}

	unk8008d95c = 1;
	unk_memcardRelated_8008d928 = 0;
}
#else
// NOTE(aalhendi): Retail checks the halfword before the stack prologue and
// saves ra in the branch delay slot. GCC 2.8.1 does not emit that order here;
// ASPSX supplies the nop after jal, so there is no source nop at that point.
__asm__(".section .RefreshCard_Unknown2,\"ax\",@progbits\n"
        ".align 2\n"
        ".ent RefreshCard_Unknown2\n"
        ".set noreorder\n"
        ".globl RefreshCard_Unknown2\n"
        "RefreshCard_Unknown2:\n"
        "lh $2,2556($28)\n"
        "addiu $29,$29,-24\n"
        "bnez $2,.LRefreshCard_Unknown2_resetFlags\n"
        "sw $31,16($29)\n"
        "lw $4,1288($28)\n"
        "jal GAMEPROG_InitFullMemcard\n"
        "li $2,1\n"
        "sh $2,2556($28)\n"
        ".LRefreshCard_Unknown2_resetFlags:\n"
        "lw $31,16($29)\n"
        "li $2,1\n"
        "sh $2,2544($28)\n"
        "sh $0,2492($28)\n"
        "jr $31\n"
        "addiu $29,$29,24\n"
        ".end RefreshCard_Unknown2\n"
        ".set reorder\n"
        ".text\n");
#endif


void RefreshCard_GetNumGhostsTotal(void)
{
	g_memcardState.numGhostProfilesSaved = 0;
}


#ifdef CTR_NATIVE
void RefreshCard_GameProgressAndOptions(void)
{
	struct MemcardProfile *memcard;

	unk8008d95c = 1;
	unk_memcardRelated_8008d928 = 1;
	advProfileIndex = -1;

	GAMEPROG_SyncGameAndCard(&((struct MemcardProfile *)ptrToMemcardBuffer2)->gameSave.progress, &GAME_SAVE.progress);
	memcard = (struct MemcardProfile *)ptrToMemcardBuffer2;
	memcpy(&GAME_SAVE, &memcard->gameSave, sizeof(struct GameSave));
	RaceConfig_LoadGameOptions();
}
#else
// NOTE(aalhendi): GCC 2.8.1 saves s0/ra before the first two card-state
// stores; retail interleaves those saves with argument setup. The native
// implementation above retains the same buffer and 16-bit index semantics.
__asm__(".section .RefreshCard_GameProgressAndOptions,\"ax\",@progbits\n"
        ".align 2\n"
        ".ent RefreshCard_GameProgressAndOptions\n"
        ".set\tnoreorder\n"
        ".globl RefreshCard_GameProgressAndOptions\n"
        "RefreshCard_GameProgressAndOptions:\n"
        "addiu $sp,$sp,-24\n"
        "li $v0,1\n"
        "sh $v0,2544($gp)\n"
        "sh $v0,2492($gp)\n"
        "li $v0,-1\n"
        "sw $s0,16($sp)\n"
        "lui $s0,%hi(gameSave)\n"
        "addiu $s0,$s0,%lo(gameSave)\n"
        "lw $a0,1288($gp)\n"
        "move $a1,$s0\n"
        "sw $ra,20($sp)\n"
        "sh $v0,2560($gp)\n"
        "jal GAMEPROG_SyncGameAndCard\n"
        "addiu $a0,$a0,324\n"
        "lw $v0,1288($gp)\n"
        "nop\n"
        "addiu $v1,$v0,324\n"
        "addiu $v0,$v0,5620\n"
        ".LRefreshCard_GameProgress_copy:\n"
        "lw $a2,0($v1)\n"
        "lw $a3,4($v1)\n"
        "lw $t0,8($v1)\n"
        "lw $t1,12($v1)\n"
        "sw $a2,0($s0)\n"
        "sw $a3,4($s0)\n"
        "sw $t0,8($s0)\n"
        "sw $t1,12($s0)\n"
        "addiu $v1,$v1,16\n"
        "bne $v1,$v0,.LRefreshCard_GameProgress_copy\n"
        "addiu $s0,$s0,16\n"
        "lw $a2,0($v1)\n"
        "lw $a3,4($v1)\n"
        "lw $t0,8($v1)\n"
        "sw $a2,0($s0)\n"
        "sw $a3,4($s0)\n"
        "jal RaceConfig_LoadGameOptions\n"
        "sw $t0,8($s0)\n"
        "lw $ra,20($sp)\n"
        "lw $s0,16($sp)\n"
        "jr $ra\n"
        "addiu $sp,$sp,24\n"
        ".end RefreshCard_GameProgressAndOptions\n"
        ".set\treorder\n"
        ".text\n");
#endif


// NOTE(aalhendi): The resident ABI gives these fields individual symbols; native
// accesses their canonical aggregate storage. Symbolic GP stores retain retail
// scheduling under GCC 2.8.1.
static __inline__ void RefreshCard_QueueGetInfo(void)
{
	RefreshCard_NextMemcardAction(0, MC_ACTION_GetInfo, s_BASCUS_94426_SLOTS, NULL, NULL, 0);
}

static __inline__ void RefreshCard_QueueMainLoad(void)
{
	RefreshCard_NextMemcardAction(0, MC_ACTION_Load, s_BASCUS_94426_SLOTS, NULL, (struct GhostHeader *)ptrToMemcardBuffer1, 0x1680);
}


static __inline__ void RefreshCard_QueueMainSave(void)
{
	RefreshCard_NextMemcardAction(0, MC_ACTION_Save, s_BASCUS_94426_SLOTS, (char *)memcardIcon_HeaderSLOTS, (struct GhostHeader *)ptrToMemcardBuffer1, 0x1680);
}

static __inline__ void RefreshCard_QueueGhostSave(void)
{
	RefreshCard_NextMemcardAction(0, MC_ACTION_Save, s_refreshCardGhostPatterns.question, memcardIcon_HeaderGHOST, GhostRecording.ptrGhost, 0x3e00);
}

static __inline__ void RefreshCard_QueueGhostLoad(void)
{
	RefreshCard_NextMemcardAction(0, MC_ACTION_Load, g_memcardState.ghostProfile_memcard[g_memcardState.ghostProfile_indexLoad].profile_name, NULL,
	                              ptrGhostTapePlaying, 0x3e00);
}

static __inline__ void RefreshCard_SetScreenAndPoll(s32 screenText)
{
	RefreshCard_SetScreenText(screenText);
	RefreshCard_QueueGetInfo();
	boolError = 1;
}


void RefreshCard_Unknown3(void)
{
	b32 keepPolling = false;

	switch (mcScreenText)
	{
	case MC_SCREEN_WARNING_NOCARD:
	{
		register b32 error CTR_PSX_REGISTER("$2");
		keepPolling = true;
		// NOTE(aalhendi): Keep the polling flag in s2 without fixing its C lifetime.
		CTR_PSX_CLOBBER("$17");
		mcStart = 2;
		// NOTE(aalhendi): The no-card stores remain separate from the shared error tail.
		CTR_PSX_OBSERVE_MEMORY(mcStart);
		CTR_PSX_COPY_VALUE(error, keepPolling);
		boolError = error;
		CTR_PSX_MEMORY_BARRIER();
		break;
	}

	case MC_SCREEN_WARNING_UNFORMATTED:
		if (mcStart == 7)
		{
			mcStart = 2;
			RefreshCard_SetScreenText(MC_SCREEN_FORMATTING);
			RefreshCard_NextMemcardAction(0, MC_ACTION_Format, s_BASCUS_94426_SLOTS, NULL, NULL, 0);
			boolError = 0;
		}
		else
		{
			mcStart = 2;
			goto pollError;
		}
		break;

	case MC_SCREEN_CHECKING:
	case MC_SCREEN_ERROR_FULL:
		keepPolling = true;
		break;

	case MC_SCREEN_ERROR_TIMEOUT:
	case MC_SCREEN_NULL:
	case MC_SCREEN_ERROR_NODATA:
		switch (mcStart)
		{
		case 3:
			mcStart = 2;
			RefreshCard_SetScreenText(MC_SCREEN_SAVING);
			RefreshCard_QueueMainSave();
			boolError = 0;
			break;
		case 6:
		{
			struct MemcardState *card = &g_memcardState;
			struct GhostProfile *profiles;
			if (card->ghostProfile_rowSelect >= 0)
			{
				register s32 remaining CTR_PSX_REGISTER("$7");
				s32 count;
				s32 row;
				char *profileName;
				register char *finalName CTR_PSX_REGISTER("$16") = ghostFileNameFinal;
				profiles = card->ghostProfile_memcard;
				profileName = (char *)(card->ghostProfile_rowSelect * sizeof(struct GhostProfile) + (u32)profiles);

				memcpy(finalName, profileName, sizeof(card->ghostProfile_memcard[0].profile_name));
				RefreshCard_SetScreenText(MC_SCREEN_SAVING);
				RefreshCard_NextMemcardAction(0, MC_ACTION_Erase, finalName, NULL, NULL, 0);
				boolError = 0;

				count = card->numGhostProfilesSaved;
				row = card->ghostProfile_rowSelect;
				// NOTE(aalhendi): Retail decrements the count before subtracting the row.
				CTR_PSX_SUBTRACT(remaining, count - 1, row);
				if (remaining != 0)
				{
					register char *nextProfiles CTR_PSX_REGISTER("$5");
					char *destination = (char *)(row * sizeof(struct GhostProfile) + (u32)profiles);
					CTR_PSX_OBSERVE_VALUE(destination);
					CTR_PSX_ADD_POINTER_IMMEDIATE(nextProfiles, card, offsetof(struct MemcardState, ghostProfile_memcard) + sizeof(struct GhostProfile),
					                              (char *)&card->ghostProfile_memcard[1]);
					memmove(destination, (char *)(row * sizeof(struct GhostProfile) + (u32)nextProfiles), remaining * sizeof(struct GhostProfile));
				}
				card->numGhostProfilesSaved--;
				break;
			}

			RefreshCard_SetScreenText(MC_SCREEN_SAVING);
			RefreshCard_QueueGhostSave();
			boolError = 0;
			break;
		}

		case 5:
			RefreshCard_SetScreenText(MC_SCREEN_LOADING);
			RefreshCard_QueueGhostLoad();
			boolError = 0;
			// NOTE(aalhendi): Ghost loading deliberately resumes error polling.
			// fall through
		default:
		pollError:
			keepPolling = true;
			CTR_PSX_STORE_HALF(boolError, keepPolling);
			break;
		}
		break;
	}

	if (RefreshCard_GetResult(MC_RESULT_NEWCARD))
	{
		RefreshCard_Unknown2();
		RefreshCard_GetNumGhostsTotal();
		goto done;
	}

	if (RefreshCard_GetResult(MC_RESULT_ERROR_NOCARD))
	{
		RefreshCard_Unknown2();
		RefreshCard_GetNumGhostsTotal();
		RefreshCard_SetScreenAndPoll(MC_SCREEN_WARNING_NOCARD);
		keepPolling = false;
		goto done;
	}

	if (RefreshCard_GetResult(MC_RESULT_FULL))
	{
		RefreshCard_SetScreenAndPoll(MC_SCREEN_ERROR_FULL);
		keepPolling = false;
		goto done;
	}

	if (RefreshCard_GetResult(MC_RESULT_ERROR_TIMEOUT))
	{
		RefreshCard_Unknown2();
		RefreshCard_SetScreenAndPoll(MC_SCREEN_ERROR_TIMEOUT);
		keepPolling = false;
		goto done;
	}

	if (RefreshCard_GetResult(MC_RESULT_ERROR_NODATA))
	{
		boolMemcardDataOutdated = 0;
		RefreshCard_Unknown2();
		boolError = 1;

		switch (memcardAction)
		{
		case 0:
			RefreshCard_SetScreenText(MC_SCREEN_ERROR_NODATA);
			RefreshCard_QueueGetInfo();
			keepPolling = false;
			break;
		case 1:
		case 2:
			RefreshCard_SetScreenText(MC_SCREEN_NULL);
			RefreshCard_QueueGetInfo();
			keepPolling = false;
			break;
		}
		goto done;
	}

	if (RefreshCard_GetResult(MC_RESULT_READY_LOAD))
	{
		RefreshCard_Unknown2();
		unk8008d95c = 0;
		boolAdvProfilesChecked = 0;
		RefreshCard_SetScreenText(MC_SCREEN_LOADING);
		RefreshCard_QueueMainLoad();
		boolError = 0;
		keepPolling = false;
		goto done;
	}

	if (RefreshCard_GetResult(MC_RESULT_ERROR_UNFORMATTED))
	{
		RefreshCard_GetNumGhostsTotal();
		RefreshCard_Unknown2();
		RefreshCard_SetScreenAndPoll(MC_SCREEN_WARNING_UNFORMATTED);
		keepPolling = false;
		goto done;
	}

	if (!RefreshCard_GetResult(MC_RESULT_READY_SAVE))
	{
		goto done;
	}

	boolError = 1;

	switch (mcScreenText)
	{
	case MC_SCREEN_FORMATTING:
	{
		RefreshCard_GetNumGhostsTotal();
		RefreshCard_Unknown2();
		unk_memcardRelated_8008d928 = 1;

		switch (memcardAction)
		{
		case 2:
			boolError = 1;
			break;
		case 0:
		case 1:
			keepPolling = false;
			GAMEPROG_InitFullMemcard(ptrToMemcardBuffer2);
			// NOTE(aalhendi): Preserve the reset across Init before preparing queue arguments.
			CTR_PSX_KEEP_VALUE(keepPolling);
			RefreshCard_SetScreenText(MC_SCREEN_NULL);
			RefreshCard_QueueGetInfo();
			break;
		}
		break;
	}
	case MC_SCREEN_LOADING:
	{
		if (mcStart == 5)
		{
			boolReplayHumanGhost = 1;
			unk8008d964 = 1;
			RefreshCard_SetScreenText(MC_SCREEN_NULL);
		}
		else if (CTR_ReadU32LE(ptrToMemcardBuffer2) != 0x1600ffee)
		{
			boolMemcardDataOutdated = 1;
			RefreshCard_Unknown2();
			RefreshCard_SetScreenText(MC_SCREEN_ERROR_NODATA);
		}
		else
		{
			boolMemcardDataOutdated = 0;
			RefreshCard_GameProgressAndOptions();
			RefreshCard_SetScreenText(MC_SCREEN_NULL);
		}

		mcStart = 2;
		RefreshCard_QueueGetInfo();
		keepPolling = false;

		break;
	}
	case MC_SCREEN_SAVING:
	{
		register s32 screenText CTR_PSX_REGISTER("$4");
		if (mcStart == 6)
		{
			struct MemcardState *card = &g_memcardState;
			if (card->ghostProfile_rowSelect >= 0)
			{
				card->ghostProfile_rowSelect = -1;
				RefreshCard_SetScreenText(MC_SCREEN_SAVING);
				RefreshCard_QueueGhostSave();
				boolError = 0;
				keepPolling = false;
				goto done;
			}

			{
				register s32 remaining CTR_PSX_REGISTER("$7");
				s32 count = card->numGhostProfilesSaved;
				s32 row = card->ghostProfile_indexSave;
				CTR_PSX_SUBTRACT(remaining, count - 1, row);

				if (remaining != 0)
				{
					register char *destination CTR_PSX_REGISTER("$4") = (char *)&card->ghostProfile_memcard[1];
					register char *source CTR_PSX_REGISTER("$5");
					CTR_PSX_KEEP_VALUE_RELAXED(destination);
					destination = (char *)(row * sizeof(struct GhostProfile) + (u32)destination);
					CTR_PSX_OBSERVE_VALUE(destination);
					CTR_PSX_ADD_POINTER_IMMEDIATE(source, card, offsetof(struct MemcardState, ghostProfile_memcard), (char *)card->ghostProfile_memcard);
					memmove(destination, (char *)(row * sizeof(struct GhostProfile) + (u32)source), remaining * sizeof(struct GhostProfile));
				}

				{
					// NOTE(aalhendi): One aligned 52-byte copy keeps the retail 16-byte loop and word tail.
					u32 *source = (u32 *)&card->ghostProfile_current;
					struct GhostProfile *profiles = card->ghostProfile_memcard;
					register u32 *destination CTR_PSX_REGISTER("$2");
					destination = (u32 *)(card->ghostProfile_indexSave * sizeof(struct GhostProfile) + (u32)profiles);
					card->numGhostProfilesSaved++;
					memcpy(destination, source, sizeof(struct GhostProfile));
					screenText = MC_SCREEN_NULL;
				}
			}
			unk8008d964 = 1;
			boolError = 1;
			mcStart = 2;
		}
		else
		{
			screenText = MC_SCREEN_NULL;
			unk8008d964 = 1;
			boolError = 1;
			mcStart = 2;
		}
		RefreshCard_SetScreenText(screenText);
		RefreshCard_QueueGetInfo();
		keepPolling = false;
		goto done;
	}
	case MC_SCREEN_CHECKING:
	{
		RefreshCard_GetNumGhostsTotal();
		RefreshCard_Unknown2();
		unk8008d95c = 0;
		boolAdvProfilesChecked = 0;
		RefreshCard_SetScreenText(MC_SCREEN_LOADING);
		RefreshCard_QueueMainLoad();
		boolError = 0;
		keepPolling = false;
		break;
	}
	}

done:
{
	register b32 pollResult CTR_PSX_REGISTER("$2");
	// NOTE(aalhendi): Keep the final copy in v0 available to incoming branch delay slots.
	pollResult = keepPolling;
	CTR_PSX_KEEP_VALUE_RELAXED(pollResult);
	if (pollResult && !RefreshCard_GetResult(MC_RESULT_PENDING))
	{
		RefreshCard_QueueGetInfo();
	}
}
}

void RefreshCard_Unknown4(void)
{
	int result = -1;
	register int desiredResult CTR_PSX_REGISTER("$2");
	register struct MemcardState *card CTR_PSX_REGISTER("$16") = &g_memcardState;
	register s32 memcardFlags CTR_PSX_REGISTER("$4");
	register s32 nextFlags CTR_PSX_REGISTER("$6");
	register u32 action CTR_PSX_REGISTER("$8");
	register u16 slot CTR_PSX_REGISTER("$3");

	memcardFlags = card->memcardUnk1;
	if ((memcardFlags & 1) != 0)
	{
		register s32 scratch CTR_PSX_REGISTER("$2");
		register s32 actionIndex CTR_PSX_REGISTER("$2");
		scratch = ~1;
		nextFlags = memcardFlags & scratch;
		action = (u16)card->frame1_memcardAction;
		CTR_PSX_LOAD_UNSIGNED_HALF_AFTER(slot, card, 8, card->frame1_memcardSlot, action);
		scratch = memcardFlags & 2;
		card->memcardUnk1 = nextFlags;
		CTR_PSX_STORE_HALF(card->frame3_memcardAction, action);
		card->frame3_memcardSlot = slot;

		if (scratch == 0)
		{
			scratch = nextFlags & ~4;
			card->memcardUnk1 = scratch;
		}

		actionIndex = action - MC_ACTION_GetInfo;
		switch ((s16)actionIndex)
		{
		case MC_ACTION_GetInfo - MC_ACTION_GetInfo:
			result = MEMCARD_GetInfo(card->frame1_memcardSlot);
			break;
		case MC_ACTION_Save - MC_ACTION_GetInfo:
		{
			char *saveName = card->ghostProfile_fileName;
			char *saveIcon = card->ghostProfile_fileIconHeader;
			u8 *saveData = (u8 *)card->ghostProfile_ptrGhostHeader;
#if defined(CTR_NATIVE)
			result = MEMCARD_Save(card->frame1_memcardSlot, saveName, saveIcon, saveData, card->ghostProfile_size3E00, 0);
#else
			__asm__ volatile("sw $0,20($sp)" : : : "memory");
			result = RefreshCard_SaveWithPreloadedFlags(card->frame1_memcardSlot, saveName, saveIcon, saveData, card->ghostProfile_size3E00);
#endif
		}
		break;
		case MC_ACTION_Load - MC_ACTION_GetInfo:
#if defined(CTR_NATIVE)
			result =
			    MEMCARD_Load(card->frame1_memcardSlot, card->ghostProfile_fileName, (u8 *)card->ghostProfile_ptrGhostHeader, card->ghostProfile_size3E00, 0);
#else
		{
			char *loadName = card->ghostProfile_fileName;
			u8 *loadData = (u8 *)card->ghostProfile_ptrGhostHeader;
			__asm__ volatile("sw $0,16($sp)" : : : "memory");
			result = RefreshCard_LoadWithPreloadedFlags(card->frame1_memcardSlot, loadName, loadData, card->ghostProfile_size3E00);
		}
#endif
			break;
		case MC_ACTION_Format - MC_ACTION_GetInfo:
			result = MEMCARD_Format(card->frame1_memcardSlot);
			break;
		case MC_ACTION_Erase - MC_ACTION_GetInfo:
			result = MEMCARD_EraseFile(card->frame1_memcardSlot, card->ghostProfile_fileName);
			break;
		}
	}
	else if (card->frame1_memcardAction != 0)
	{
		result = MEMCARD_HandleEvent();
		card->frame3_memcardAction = card->frame1_memcardAction;
		card->frame3_memcardSlot = card->frame1_memcardSlot;
	}

	if ((card->frame1_memcardAction == MC_ACTION_GetInfo) && ((s16)result == MC_RETURN_NEWCARD))
	{
		char *fileName;
		s16 totalGhosts = 0;

		card->numGhostProfilesSaved = 0;
		fileName = MEMCARD_FindFirstGhost(card->frame1_memcardSlot, s_refreshCardGhostPatterns.star);

		while (fileName != NULL)
		{
			if (totalGhosts < 7)
			{
				RefreshCard_GhostDecodeProfile(&card->ghostProfile_memcard[totalGhosts], fileName);
				card->numGhostProfilesSaved++;
			}

			totalGhosts++;
			fileName = MEMCARD_FindNextGhost();
		}

		MEMCARD_IsFile(card->frame1_memcardSlot, card->ghostProfile_fileName);
		card->memcardUnk1 |= 8;
		result = MEMCARD_IsFile(card->frame1_memcardSlot, card->ghostProfile_fileName);
	}

	switch ((s16)result)
	{
	case MC_RETURN_IOE:
		if (card->frame1_memcardAction == MC_ACTION_GetInfo)
		{
			register s32 ioFlags CTR_PSX_REGISTER("$2");
			desiredResult = MC_RESULT_READY_LOAD;
			CTR_PSX_LOAD_WORD(ioFlags, card->memcardUnk1);
#if defined(CTR_NATIVE)
			ioFlags &= 8;
#else
			// NOTE(aalhendi): Keep the mask in v0; GCC otherwise tests v1 and
			// cannot fill the branch delay slot with the ready-load result.
			__asm__("andi %0,%0,8" : "+r"(ioFlags));
#endif
			if (ioFlags == 0)
			{
				desiredResult = MC_RESULT_READY_SAVE;
			}
			else
			{
				desiredResult = MC_RESULT_READY_LOAD;
			}
		}
		else
		{
			desiredResult = MC_RESULT_READY_SAVE;
		}
		goto set_result;
	case MC_RETURN_TIMEOUT:
		desiredResult = MC_RESULT_ERROR_TIMEOUT;
		goto set_result;
	case MC_RETURN_NOCARD:
		card->desired_memcardResult = MC_RESULT_ERROR_NOCARD;
		card->frame1_memcardAction = 0;
		goto try_next_action;
	case MC_RETURN_NEWCARD:
	{
		register s32 actionValue CTR_PSX_REGISTER("$3") = card->frame1_memcardAction;
		register s32 formatAction CTR_PSX_REGISTER("$2");
		CTR_PSX_LOAD_IMMEDIATE(formatAction, MC_ACTION_Format);
		if (actionValue == formatAction)
		{
			// NOTE(aalhendi): Keep this arm separate from the IO-error
			// result store; merging them changes retail's branch layout.
			CTR_PSX_MEMORY_BARRIER();
			desiredResult = MC_RESULT_READY_SAVE;
		}
		else
		{
			desiredResult = MC_RESULT_NEWCARD;
		}
	}
		goto set_result;
	case MC_RETURN_FULL:
		desiredResult = MC_RESULT_FULL;
		goto set_result;
	case MC_RETURN_UNFORMATTED:
		desiredResult = MC_RESULT_ERROR_UNFORMATTED;
		goto set_result;
	case MC_RETURN_NODATA:
		desiredResult = MC_RESULT_ERROR_NODATA;
		goto set_result;
	set_result:
		card->desired_memcardResult = desiredResult;
		card->frame1_memcardAction = 0;
		goto try_next_action;
	case MC_RETURN_PENDING:
		card->desired_memcardResult = MC_RESULT_PENDING;
		goto try_next_action;
	default:
		goto try_next_action;
	}

try_next_action:
	if ((card->frame1_memcardAction == 0) && (card->frame2_memcardAction != 0))
	{
		card->frame1_memcardAction = card->frame2_memcardAction;
		card->frame2_memcardAction = 0;
		card->frame1_memcardSlot = card->frame2_memcardSlot;
		card->memcardUnk1 = (card->memcardUnk1 | 1) & ~2;
	}
}


void RefreshCard_Entry(void)
{
	// NOTE(aalhendi): Direct storage makes retail load the tracker before opening its stack frame.
	if ((GAME_TRACKER->gameMode1 & DEBUG_MENU) == 0)
	{
		RefreshCard_Unknown4();
		RefreshCard_Unknown3();
	}
}
