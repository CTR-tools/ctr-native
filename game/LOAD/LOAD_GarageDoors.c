#include <common.h>
#include <game/adventure-rules/AdventureSession.h>
#include <platform/graphics/native_vram_extension.h>
#include <platform/native_memory.h>

// A hub LEV only ships the garage door of its own boss. When an adventure moves the bosses
// around, the doors are taken from the hubs they belong to.
enum
{
	// Color indices take seven bits of a model command.
	GARAGE_DOOR_COLOR_COUNT = 128,
	// Oxide's door alone has textures, all on one page.
	GARAGE_DOOR_MAX_LAYOUTS = 8,
	GARAGE_DOOR_PAGE_HEIGHT = NATIVE_VRAM_EXTENSION_PAGE_HEIGHT,
	GARAGE_DOOR_PAGE_WIDTH = NATIVE_VRAM_EXTENSION_PAGE_WIDTH,
	GARAGE_DOOR_PALETTE_WORDS = NATIVE_VRAM_EXTENSION_PALETTE_WORDS,
	// Model, command list, frame, layouts and colors.
	GARAGE_DOOR_HEADER_POINTERS = 5,
};

static const s16 s_garageDoorModelIDs[LOAD_ADV_HUB_COUNT] = {
    [ADV_BOSS_NITROS_OXIDE] = STATIC_OXIDEGARAGE, [ADV_BOSS_RIPPER_ROO] = STATIC_ROOGARAGE, [ADV_BOSS_PAPU_PAPU] = STATIC_PAPUGARAGE,
    [ADV_BOSS_KOMODO_JOE] = STATIC_JOEGARAGE,     [ADV_BOSS_PINSTRIPE] = STATIC_PINGARAGE,
};

static struct NativeVramExtensionPlace s_garageDoorTextures;

// A door in host memory whose pointers are still offsets from its start.
struct GarageDoorCopy
{
	u8 *bytes;
	int pointers[GARAGE_DOOR_HEADER_POINTERS + GARAGE_DOOR_MAX_LAYOUTS];
	int pointerCount;
	u32 layouts[GARAGE_DOOR_MAX_LAYOUTS];
	int layoutCount;
};

// The LEV's pointers are still file offsets here: nothing is relocated.
static const struct Model *LOAD_FindGarageDoor(const u8 *lev, u32 size, int modelID)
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

static void LOAD_AddGarageDoorPointer(struct GarageDoorCopy *door, size_t at, u32 start)
{
	CTR_WriteU32LE(door->bytes + at, CTR_ReadU32LE(door->bytes + at) - start);
	door->pointers[door->pointerCount++] = (int)at;
}

// Copies a door in its nearest detail, whose data lies together in the LEV in this order:
// model, headers, commands, frame, layouts, colors. The farther details are a textured square.
static bool LOAD_CopyGarageDoor(const u8 *lev, u32 size, int modelID, struct GarageDoorCopy *door)
{
	const struct Model *model = LOAD_FindGarageDoor(lev, size, modelID);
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
	const u32 colorBytes = GARAGE_DOOR_COLOR_COUNT * sizeof(u32);
	const u32 end = colors + (colorBytes < size - colors ? colorBytes : size - colors);
	*door = (struct GarageDoorCopy){.layoutCount = (int)layoutCount};
	if (layoutCount > GARAGE_DOOR_MAX_LAYOUTS || (door->bytes = Platform_ModelArenaAlloc((int)(end - start))) == NULL)
	{
		return false;
	}
	memcpy(door->bytes, model, end - start);

	struct Model *copy = (struct Model *)door->bytes;
	struct ModelHeader *near = (struct ModelHeader *)(door->bytes + headers - start);
	near->maxDistanceLOD = near[copy->numHeaders - 1].maxDistanceLOD;
	copy->numHeaders = 1;
	LOAD_AddGarageDoorPointer(door, offsetof(struct Model, headers), start);
	LOAD_AddGarageDoorPointer(door, headers - start + offsetof(struct ModelHeader, ptrCommandList), start);
	LOAD_AddGarageDoorPointer(door, headers - start + offsetof(struct ModelHeader, ptrFrameData), start);
	LOAD_AddGarageDoorPointer(door, headers - start + offsetof(struct ModelHeader, ptrTexLayout), start);
	LOAD_AddGarageDoorPointer(door, headers - start + offsetof(struct ModelHeader, ptrColors), start);
	for (u32 i = 0; i < layoutCount; i++)
	{
		const u32 at = layouts - start + i * sizeof(u32);
		LOAD_AddGarageDoorPointer(door, at, start);
		door->layouts[i] = CTR_ReadU32LE(door->bytes + at);
		if (door->layouts[i] > end - start - sizeof(struct TextureLayout))
		{
			return false;
		}
	}
	return true;
}

// Gives the door's textures VRAM of their own: the hub it is moved to uses the original place.
static bool LOAD_BindGarageDoorTextures(struct GarageDoorCopy *door, const u8 *vram, int vramSize)
{
	static u16 page[GARAGE_DOOR_PAGE_HEIGHT * GARAGE_DOOR_PAGE_WIDTH];
	u16 palettes[GARAGE_DOOR_MAX_LAYOUTS][GARAGE_DOOR_PALETTE_WORDS];
	const int tpage = ((const struct TextureLayout *)(door->bytes + door->layouts[0]))->tpage;
	if (!LOAD_ReadVramFileRect(vram, vramSize, &(RECT){(tpage & 0xf) * GARAGE_DOOR_PAGE_WIDTH, (tpage & 0x10) != 0 ? GARAGE_DOOR_PAGE_HEIGHT : 0,
	                           GARAGE_DOOR_PAGE_WIDTH, GARAGE_DOOR_PAGE_HEIGHT}, page))
	{
		return false;
	}
	for (int i = 0; i < door->layoutCount; i++)
	{
		struct TextureLayout *layout = (struct TextureLayout *)(door->bytes + door->layouts[i]);
		const RECT palette = {(layout->clut & 0x3f) * GARAGE_DOOR_PALETTE_WORDS, layout->clut >> 6, GARAGE_DOOR_PALETTE_WORDS, 1};
		if (layout->tpage != tpage || !LOAD_ReadVramFileRect(vram, vramSize, &palette, palettes[i]))
		{
			return false;
		}
		layout->tpage = (u16)((tpage & ~NATIVE_VRAM_EXTENSION_PAGE_MASK) | NATIVE_VRAM_EXTENSION_LOCAL_BIT);
		layout->clut = (u16)i;
	}
	const struct NativeVramExtensionImages images = {
	    .pageCount = 1,
	    .paletteCount = (unsigned int)door->layoutCount,
	    .pageHeights = {GARAGE_DOOR_PAGE_HEIGHT},
	    .pages = {page},
	    .palettes = palettes[0],
	};
	return NativeVramExtension_Place(&s_garageDoorTextures, &images, LOAD_UploadTexels) &&
	       NativeVramExtension_BindLayouts(&s_garageDoorTextures, door->bytes, door->layouts, (size_t)door->layoutCount);
}

static struct Model *LOAD_ReadGarageDoor(struct BigHeader *bigfile, int boss)
{
	const int hubLevel = GEM_STONE_VALLEY + boss;
	const int header = sizeof(u32);
	int levSize = 0;
	struct GarageDoorCopy door;
	u8 *lev = LOAD_ReadFileToHost(bigfile, LOAD_GetBigfileIndex(hubLevel, LOAD_LEVEL_LOD_1P, LVI_LEV), &levSize);
	bool loaded = lev != NULL && levSize >= header + (int)sizeof(struct Level) &&
	              LOAD_CopyGarageDoor(lev + header, (u32)(levSize - header), s_garageDoorModelIDs[boss], &door);
	free(lev);
	if (loaded && door.layoutCount > 0)
	{
		int vramSize = 0;
		u8 *vram = LOAD_ReadFileToHost(bigfile, LOAD_GetBigfileIndex(hubLevel, LOAD_LEVEL_LOD_1P, LVI_VRAM), &vramSize);
		loaded = vram != NULL && LOAD_BindGarageDoorTextures(&door, vram, vramSize);
		free(vram);
	}
	if (!loaded)
	{
		Platform_LogWarn("[Adventure] Cannot load the garage door of boss %d; keeping each hub's own\n", boss);
		return NULL;
	}
	LOAD_RunPtrMap((char *)door.bytes, door.pointers, door.pointerCount);
	return (struct Model *)door.bytes;
}

// Lets go of the doors before the model arena empties.
void LOAD_ResetGarageDoors(void)
{
	NativeVramExtension_Free(&s_garageDoorTextures);
	memset(sdata->garageDoorModels, 0, sizeof(sdata->garageDoorModels));
}

// Reads every door that stands away from its own hub, so walking between hubs reads nothing.
static void LOAD_PrepareGarageDoors(struct BigHeader *bigfile)
{
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		const int boss = AdventureSession_Rules()->bosses[hub].character;
		if (boss != hub && sdata->garageDoorModels[boss] == NULL)
		{
			sdata->garageDoorModels[boss] = LOAD_ReadGarageDoor(bigfile, boss);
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
	const int boss = AdventureSession_Rules()->bosses[hub].character;
	struct Model *door = sdata->garageDoorModels[boss];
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
