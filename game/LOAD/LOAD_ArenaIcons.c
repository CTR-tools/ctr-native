#include <common.h>
#include <platform/native_renderer.h>
#include <game/DecalGlobal.h>

// The battle HUD icons (Invisibility, Super Engine, lives and points) only
// ship with the arenas, so a battle on a race track borrows them from one. Their
// pixels go into host textures, which leaves the track's VRAM untouched.
enum
{
	ARENA_ICON_COUNT = 4,
	ARENA_ICON_MAX_SIZE = 64,
	ARENA_ICON_CLUT_COLORS = 16,
	ARENA_ICON_TEXELS_PER_WORD = 4,
	ARENA_ICON_BITS_PER_TEXEL = 4,
	// A LEV payload follows the four-byte file header.
	ARENA_ICON_LEV_HEADER_BYTES = sizeof(u32),
};

static const int s_arenaIconIDs[ARENA_ICON_COUNT] = {0x11, 0x12, 0x84, 0x85};

static struct
{
	struct Icon icon;
	struct DecalIconTexture binding;
} s_arenaIcons[ARENA_ICON_COUNT];

static u32 LOAD_UploadArenaIcon(const struct TextureLayout *layout, const u8 *vram, int vramSize)
{
	const int width = layout->u1 - layout->u0 + 1;
	const int height = layout->v2 - layout->v0 + 1;
	if (width <= 0 || width > ARENA_ICON_MAX_SIZE || height <= 0 || height > ARENA_ICON_MAX_SIZE)
	{
		return 0;
	}

	// PSX texture page and CLUT coordinates, for 4-bit textures.
	const int pageX = (layout->tpage & 0xf) * 64;
	const int pageY = (layout->tpage & 0x10) != 0 ? 256 : 0;
	const int clutX = (layout->clut & 0x3f) * ARENA_ICON_CLUT_COLORS;
	const int clutY = layout->clut >> 6;
	u16 pixels[ARENA_ICON_MAX_SIZE * ARENA_ICON_MAX_SIZE];
	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			const int u = layout->u0 + x;
			u16 word;
			if (!LOAD_ReadVramFile(vram, vramSize, pageX + u / ARENA_ICON_TEXELS_PER_WORD, pageY + layout->v0 + y, &word))
			{
				return 0;
			}
			const int color = (word >> (u % ARENA_ICON_TEXELS_PER_WORD * ARENA_ICON_BITS_PER_TEXEL)) & (ARENA_ICON_CLUT_COLORS - 1);
			if (!LOAD_ReadVramFile(vram, vramSize, clutX + color, clutY, &pixels[y * width + x]))
			{
				return 0;
			}
		}
	}
	return NativeRenderer_UploadIcon(pixels, width, height);
}

static void LOAD_PrepareArenaIcon(int slot, const struct Icon *source, const u8 *vram, int vramSize)
{
	const u32 texture = LOAD_UploadArenaIcon(&source->texLayout, vram, vramSize);
	if (texture == 0)
	{
		return;
	}
	struct Icon *icon = &s_arenaIcons[slot].icon;
	*icon = *source;
	icon->texLayout.u0 = icon->texLayout.u2 = 0;
	icon->texLayout.v0 = icon->texLayout.v1 = 0;
	icon->texLayout.u1 = icon->texLayout.u3 = source->texLayout.u1 - source->texLayout.u0;
	icon->texLayout.v2 = icon->texLayout.v3 = source->texLayout.v2 - source->texLayout.v0;
	icon->texLayout.tpage = 0x100;
	DecalGlobal_RegisterIconTexture(&s_arenaIcons[slot].binding, icon, texture);
}

// Decodes the icons once; they stay valid for the rest of the process.
static void LOAD_ReadArenaIcons(struct BigHeader *bigfile)
{
	int levSize = 0;
	int vramSize = 0;
	u8 *lev = LOAD_ReadFileToHost(bigfile, LOAD_GetBigfileIndex(NITRO_COURT, LOAD_LEVEL_LOD_1P, LVI_LEV), &levSize);
	u8 *vram = LOAD_ReadFileToHost(bigfile, LOAD_GetBigfileIndex(NITRO_COURT, LOAD_LEVEL_LOD_1P, LVI_VRAM), &vramSize);
	if (lev != NULL && vram != NULL && levSize >= ARENA_ICON_LEV_HEADER_BYTES + (int)sizeof(struct Level))
	{
		// Pointers are still file offsets: nothing is relocated.
		const u8 *payload = lev + ARENA_ICON_LEV_HEADER_BYTES;
		const u32 payloadSize = levSize - ARENA_ICON_LEV_HEADER_BYTES;
		const u32 lookupOffset = CTR_ReadU32LE(payload + offsetof(struct Level, levTexLookup));
		if (lookupOffset <= payloadSize - sizeof(struct LevTexLookup))
		{
			const u32 count = CTR_ReadU32LE(payload + lookupOffset + offsetof(struct LevTexLookup, numIcon));
			const u32 first = CTR_ReadU32LE(payload + lookupOffset + offsetof(struct LevTexLookup, firstIcon));
			if (first <= payloadSize && count <= (payloadSize - first) / sizeof(struct Icon))
			{
				const struct Icon *icons = (const struct Icon *)(payload + first);
				for (u32 i = 0; i < count; i++)
				{
					for (int slot = 0; slot < ARENA_ICON_COUNT; slot++)
					{
						if (icons[i].global_IconArray_Index == s_arenaIconIDs[slot])
						{
							LOAD_PrepareArenaIcon(slot, &icons[i], vram, vramSize);
						}
					}
				}
			}
		}
	}
	free(lev);
	free(vram);
}

// Fills the icons the loaded level does not provide itself.
static void LOAD_BorrowArenaIcons(struct GameTracker *gGT, struct BigHeader *bigfile)
{
	static bool s_read;
	for (int slot = 0; slot < ARENA_ICON_COUNT; slot++)
	{
		const int id = s_arenaIconIDs[slot];
		if (gGT->ptrIcons[id] != NULL)
		{
			continue;
		}
		if (!s_read)
		{
			s_read = true;
			LOAD_ReadArenaIcons(bigfile);
		}
		if (s_arenaIcons[slot].binding.texture != 0)
		{
			gGT->ptrIcons[id] = &s_arenaIcons[slot].icon;
		}
	}
}
