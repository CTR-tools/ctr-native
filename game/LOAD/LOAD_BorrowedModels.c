#include <common.h>
#include <game/adventure-rules/AdventureSession.h>
#include <platform/graphics/native_vram_extension.h>
#include <platform/native_memory.h>

// Models an adventure shows in hubs that do not ship them, taken from the levels that do: the
// garage doors of the bosses moved to another hub, and the crate that stands for secret rewards.
enum
{
	// Color indices take seven bits of a model command.
	BORROWED_COLOR_COUNT = 128,
	// The crate has the most: its planks and its question marks are on two pages.
	BORROWED_MAX_LAYOUTS = 20,
	BORROWED_MAX_PAGES = 2,
	BORROWED_PAGE_HEIGHT = NATIVE_VRAM_EXTENSION_PAGE_HEIGHT,
	BORROWED_PAGE_WIDTH = NATIVE_VRAM_EXTENSION_PAGE_WIDTH,
	BORROWED_PALETTE_WORDS = NATIVE_VRAM_EXTENSION_PALETTE_WORDS,
	// Model, command list, frame, layouts and colors.
	BORROWED_HEADER_POINTERS = 5,
};

static const s16 s_garageDoorModelIDs[LOAD_ADV_HUB_COUNT] = {
    [ADV_BOSS_NITROS_OXIDE] = STATIC_OXIDEGARAGE, [ADV_BOSS_RIPPER_ROO] = STATIC_ROOGARAGE, [ADV_BOSS_PAPU_PAPU] = STATIC_PAPUGARAGE,
    [ADV_BOSS_KOMODO_JOE] = STATIC_JOEGARAGE,     [ADV_BOSS_PINSTRIPE] = STATIC_PINGARAGE,
};

static struct NativeVramExtensionPlace s_borrowedTextures[BORROWED_MODEL_COUNT];

// A model in host memory whose pointers are still offsets from its start.
struct BorrowedModelCopy
{
	u8 *bytes;
	int pointers[BORROWED_HEADER_POINTERS + BORROWED_MAX_LAYOUTS];
	int pointerCount;
	u32 layouts[BORROWED_MAX_LAYOUTS];
	int layoutCount;
};

// The LEV's pointers are still file offsets here: nothing is relocated.
static const struct Model *LOAD_FindBorrowedModel(const u8 *lev, u32 size, int modelID)
{
	const u32 table = CTR_ReadU32LE(lev + offsetof(struct Level, ptrModelsPtrArray));
	const u32 count = CTR_ReadU32LE(lev + offsetof(struct Level, numModels));
	if (table > size || count > (size - table) / sizeof(u32))
	{
		return NULL;
	}
	for (u32 i = 0; i < count; i++)
	{
		const u32 offset = CTR_ReadU32LE(lev + table + i * sizeof(u32));
		if (offset > size - sizeof(struct Model))
		{
			return NULL;
		}
		const struct Model *model = (const struct Model *)(lev + offset);
		if (model->id == modelID)
		{
			return model;
		}
	}
	return NULL;
}

static void LOAD_AddBorrowedPointer(struct BorrowedModelCopy *copy, size_t at, u32 start)
{
	CTR_WriteU32LE(copy->bytes + at, CTR_ReadU32LE(copy->bytes + at) - start);
	copy->pointers[copy->pointerCount++] = (int)at;
}

// Copies a model in its nearest detail, whose data lies together in the LEV in this order:
// model, headers, commands, frame, layouts, colors. The farther details are a textured square.
static bool LOAD_CopyBorrowedModel(const u8 *lev, u32 size, int modelID, struct BorrowedModelCopy *copy)
{
	const struct Model *model = LOAD_FindBorrowedModel(lev, size, modelID);
	if (model == NULL || model->numHeaders <= 0)
	{
		return false;
	}
	const u32 start = (u32)((const u8 *)model - lev);
	const u32 headers = CTR_ReadU32LE((const u8 *)model + offsetof(struct Model, headers));
	const u32 headersEnd = headers + model->numHeaders * sizeof(struct ModelHeader);
	if (headers < start + sizeof(struct Model) || headers > size || headersEnd > size)
	{
		return false;
	}
	const u8 *header = lev + headers;
	const u32 commands = CTR_ReadU32LE(header + offsetof(struct ModelHeader, ptrCommandList));
	const u32 frame = CTR_ReadU32LE(header + offsetof(struct ModelHeader, ptrFrameData));
	const u32 layouts = CTR_ReadU32LE(header + offsetof(struct ModelHeader, ptrTexLayout));
	const u32 colors = CTR_ReadU32LE(header + offsetof(struct ModelHeader, ptrColors));
	if (commands < headersEnd || frame < commands || layouts < frame || colors < layouts || colors > size)
	{
		return false;
	}
	// The layouts follow the array that points to them.
	const u32 layoutCount = (colors - layouts) / (sizeof(u32) + sizeof(struct TextureLayout));
	const u32 colorBytes = BORROWED_COLOR_COUNT * sizeof(u32);
	const u32 end = colors + (colorBytes < size - colors ? colorBytes : size - colors);
	*copy = (struct BorrowedModelCopy){.layoutCount = (int)layoutCount};
	if (layoutCount > BORROWED_MAX_LAYOUTS || (copy->bytes = Platform_ModelArenaAlloc((int)(end - start))) == NULL)
	{
		return false;
	}
	memcpy(copy->bytes, model, end - start);

	struct Model *copied = (struct Model *)copy->bytes;
	struct ModelHeader *near = (struct ModelHeader *)(copy->bytes + headers - start);
	near->maxDistanceLOD = near[copied->numHeaders - 1].maxDistanceLOD;
	copied->numHeaders = 1;
	LOAD_AddBorrowedPointer(copy, offsetof(struct Model, headers), start);
	LOAD_AddBorrowedPointer(copy, headers - start + offsetof(struct ModelHeader, ptrCommandList), start);
	LOAD_AddBorrowedPointer(copy, headers - start + offsetof(struct ModelHeader, ptrFrameData), start);
	LOAD_AddBorrowedPointer(copy, headers - start + offsetof(struct ModelHeader, ptrTexLayout), start);
	LOAD_AddBorrowedPointer(copy, headers - start + offsetof(struct ModelHeader, ptrColors), start);
	for (u32 i = 0; i < layoutCount; i++)
	{
		const u32 at = layouts - start + i * sizeof(u32);
		LOAD_AddBorrowedPointer(copy, at, start);
		copy->layouts[i] = CTR_ReadU32LE(copy->bytes + at);
		if (copy->layouts[i] > end - start - sizeof(struct TextureLayout))
		{
			return false;
		}
	}
	return true;
}

// The index of a texture page among those read so far, reading it when it is a new one; -1 when it cannot be.
static int LOAD_ReadBorrowedPage(int tpage, int pages[BORROWED_MAX_PAGES], int *pageCount, const u8 *vram, int vramSize,
                                 u16 texels[BORROWED_MAX_PAGES][BORROWED_PAGE_HEIGHT * BORROWED_PAGE_WIDTH])
{
	const int page = tpage & NATIVE_VRAM_EXTENSION_PAGE_MASK;
	for (int i = 0; i < *pageCount; i++)
	{
		if (pages[i] == page)
		{
			return i;
		}
	}
	const RECT rect = {(page & 0xf) * BORROWED_PAGE_WIDTH, (page & 0x10) != 0 ? BORROWED_PAGE_HEIGHT : 0, BORROWED_PAGE_WIDTH, BORROWED_PAGE_HEIGHT};
	if (*pageCount == BORROWED_MAX_PAGES || !LOAD_ReadVramFileRect(vram, vramSize, &rect, texels[*pageCount]))
	{
		return -1;
	}
	pages[*pageCount] = page;
	return (*pageCount)++;
}

// Gives the model's textures VRAM of their own: the hub it is moved to uses the original place.
static bool LOAD_BindBorrowedTextures(struct BorrowedModelCopy *copy, struct NativeVramExtensionPlace *place, const u8 *vram, int vramSize)
{
	static u16 texels[BORROWED_MAX_PAGES][BORROWED_PAGE_HEIGHT * BORROWED_PAGE_WIDTH];
	u16 palettes[BORROWED_MAX_LAYOUTS][BORROWED_PALETTE_WORDS];
	int pages[BORROWED_MAX_PAGES];
	int pageCount = 0;
	for (int i = 0; i < copy->layoutCount; i++)
	{
		struct TextureLayout *layout = (struct TextureLayout *)(copy->bytes + copy->layouts[i]);
		const RECT palette = {(layout->clut & 0x3f) * BORROWED_PALETTE_WORDS, layout->clut >> 6, BORROWED_PALETTE_WORDS, 1};
		const int page = LOAD_ReadBorrowedPage(layout->tpage, pages, &pageCount, vram, vramSize, texels);
		if (page < 0 || !LOAD_ReadVramFileRect(vram, vramSize, &palette, palettes[i]))
		{
			return false;
		}
		layout->tpage = (u16)((layout->tpage & ~NATIVE_VRAM_EXTENSION_PAGE_MASK) | NATIVE_VRAM_EXTENSION_LOCAL_BIT | page);
		layout->clut = (u16)i;
	}
	struct NativeVramExtensionImages images = {
	    .pageCount = (unsigned int)pageCount,
	    .paletteCount = (unsigned int)copy->layoutCount,
	    .palettes = palettes[0],
	};
	for (int i = 0; i < pageCount; i++)
	{
		images.pageHeights[i] = BORROWED_PAGE_HEIGHT;
		images.pages[i] = texels[i];
	}
	return NativeVramExtension_Place(place, &images, LOAD_UploadTexels) &&
	       NativeVramExtension_BindLayouts(place, copy->bytes, copy->layouts, (size_t)copy->layoutCount);
}

// Reads a model from a level that ships it, once until the models are reset. NULL when it cannot.
static struct Model *LOAD_BorrowModel(struct BigHeader *bigfile, enum BorrowedModel which, int levelID, int modelID)
{
	if (sdata->borrowedModels[which] != NULL)
	{
		return sdata->borrowedModels[which];
	}
	const int header = sizeof(u32);
	int levSize = 0;
	struct BorrowedModelCopy copy;
	u8 *lev = LOAD_ReadFileToHost(bigfile, LOAD_GetBigfileIndex(levelID, LOAD_LEVEL_LOD_1P, LVI_LEV), &levSize);
	bool loaded = lev != NULL && levSize >= header + (int)sizeof(struct Level) &&
	              LOAD_CopyBorrowedModel(lev + header, (u32)(levSize - header), modelID, &copy);
	free(lev);
	if (loaded && copy.layoutCount > 0)
	{
		int vramSize = 0;
		u8 *vram = LOAD_ReadFileToHost(bigfile, LOAD_GetBigfileIndex(levelID, LOAD_LEVEL_LOD_1P, LVI_VRAM), &vramSize);
		loaded = vram != NULL && LOAD_BindBorrowedTextures(&copy, &s_borrowedTextures[which], vram, vramSize);
		free(vram);
	}
	if (!loaded)
	{
		Platform_LogWarn("[Adventure] Cannot take model %d from level %d\n", modelID, levelID);
		return NULL;
	}
	LOAD_RunPtrMap((char *)copy.bytes, copy.pointers, copy.pointerCount);
	sdata->borrowedModels[which] = (struct Model *)copy.bytes;
	return sdata->borrowedModels[which];
}

// Lets go of the models before their arena empties.
void LOAD_ResetBorrowedModels(void)
{
	for (int i = 0; i < BORROWED_MODEL_COUNT; i++)
	{
		NativeVramExtension_Free(&s_borrowedTextures[i]);
	}
	memset(sdata->borrowedModels, 0, sizeof(sdata->borrowedModels));
}

// Whose door hangs on a hub's garage: the hub's own unless another original boss waits there.
static int LOAD_GarageDoorBoss(int hub)
{
	const int boss = AdventureRules_OriginalBoss(&AdventureSession_Rules()->bosses[hub]);
	return boss == ADV_BOSS_NONE ? hub : boss;
}

// Reads every model the hubs may need, so walking between them reads nothing.
static void LOAD_PrepareBorrowedModels(struct BigHeader *bigfile)
{
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		const int boss = LOAD_GarageDoorBoss(hub);
		if (boss != hub)
		{
			LOAD_BorrowModel(bigfile, BORROWED_GARAGE_DOORS + boss, GEM_STONE_VALLEY + boss, s_garageDoorModelIDs[boss]);
		}
	}
	if (AdventureSession_IsCustom() && sdata->borrowedModels[BORROWED_SECRET_CRATE] == NULL)
	{
		// Any race track ships it.
		struct Model *crate = LOAD_BorrowModel(bigfile, BORROWED_SECRET_CRATE, DINGO_CANYON, PU_RANDOM_CRATE);
		if (crate != NULL)
		{
			// It stands on its base: make it turn around its middle, as the rewards do.
			SVec3 *origin = &crate->headers[0].ptrFrameData->pos;
			origin->y = origin->x;
		}
	}
}

// Puts the door of the boss who waits in a hub's garage on it, before its instances are born.
static void LOAD_HangGarageDoor(struct Level *hubLevel, int levelID)
{
	const int hub = levelID - GEM_STONE_VALLEY;
	if (hub < 0 || hub >= LOAD_ADV_HUB_COUNT)
	{
		return;
	}
	const int boss = LOAD_GarageDoorBoss(hub);
	struct Model *door = sdata->borrowedModels[BORROWED_GARAGE_DOORS + boss];
	if (boss == hub || door == NULL)
	{
		return;
	}
	for (u32 i = 0; i < hubLevel->numInstances; i++)
	{
		struct InstDef *definition = &hubLevel->ptrInstDefs[i];
		if (definition->model->id == s_garageDoorModelIDs[hub])
		{
			definition->model = door;
		}
	}
}

// Gives a hub the borrowed models once its own are stored, before its instances are born.
static void LOAD_StoreHubModels(struct GameTracker *gGT, struct Level *hubLevel)
{
	LOAD_HangGarageDoor(hubLevel, gGT->levelID);
	if (sdata->borrowedModels[BORROWED_SECRET_CRATE] != NULL)
	{
		gGT->modelPtr[PU_RANDOM_CRATE] = sdata->borrowedModels[BORROWED_SECRET_CRATE];
	}
}
