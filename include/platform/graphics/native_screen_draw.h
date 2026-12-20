#pragma once

// Keep only the ordering link shared with the other scene streams.
// Positions follow the game corner order (top left, top right, bottom left, bottom right).
enum
{
	NATIVE_SCREEN_IMAGE = 0x90,
	NATIVE_SCREEN_TINTED,
	NATIVE_SCREEN_GLYPH,
	NATIVE_SCREEN_FLAT,
	NATIVE_SCREEN_MASK,
	NATIVE_SCREEN_SOLID,
	NATIVE_SCREEN_GRADIENT,
	NATIVE_SCREEN_CLEAR,
	NATIVE_SCREEN_LINE,
	NATIVE_SCREEN_CORNER,
	NATIVE_SCREEN_PANEL,
	NATIVE_SCREEN_TRIANGLE,
	NATIVE_SCREEN_DIAL,
	NATIVE_SCREEN_ARROW,
	NATIVE_SCREEN_FLAT_TRIANGLE,
	NATIVE_SCREEN_ADDITIVE_PANEL,
};

// Host texture binds bracket UI draws. A zero handle restores page sampling.
enum
{
	NATIVE_SCREEN_TEXTURE = 0xb1,
	NATIVE_SCREEN_TEXTURE_WORDS = 2,
};

struct NativeScreenImage
{
	u32 link;
	u16 page;
	u8 blend, code;
	union
	{
		Point points[4];
		struct { float left, right, top, bottom; } glyph;
	};
	u8 uv[4][2];
	u16 clut, reserved;
};

struct NativeScreenFlat
{
	struct NativeScreenImage image;
	u32 color;
};

struct NativeScreenTinted
{
	struct NativeScreenImage image;
	u8 colors[4][4];
};

struct NativeScreenTriangle
{
	u32 link;
	u8 rgb[3], code;
	Point points[3];
	u32 colors[2];
};

struct NativeScreenPanel
{
	u32 link;
	u8 rgb[3], code;
	Point points[4];
	u32 colors[3];
};

struct NativeScreenBox
{
	u32 link;
	u8 rgb[3], code;
	Point from, to;
	union
	{
		u8 bottom[4];
		u32 blend;
		Point corner;
	};
};

enum
{
	NATIVE_SCREEN_FLAT_WORDS = sizeof(struct NativeScreenFlat) / sizeof(u32) - 1,
	NATIVE_SCREEN_IMAGE_WORDS = sizeof(struct NativeScreenImage) / sizeof(u32) - 1,
	NATIVE_SCREEN_TINTED_WORDS = sizeof(struct NativeScreenTinted) / sizeof(u32) - 1,
	NATIVE_SCREEN_TRIANGLE_WORDS = sizeof(struct NativeScreenTriangle) / sizeof(u32) - 1,
	NATIVE_SCREEN_PANEL_WORDS = sizeof(struct NativeScreenPanel) / sizeof(u32) - 1,
	NATIVE_SCREEN_BOX_WORDS = sizeof(struct NativeScreenBox) / sizeof(u32) - 1,
	NATIVE_SCREEN_LINE_WORDS = offsetof(struct NativeScreenBox, corner) / sizeof(u32) - 1,
};

// Fixed-stride callers walk these allocations when building preview chains.
CTR_STATIC_ASSERT(sizeof(struct NativeScreenFlat) == sizeof(POLY_FT4));
CTR_STATIC_ASSERT(sizeof(struct NativeScreenTinted) == sizeof(POLY_GT4));
CTR_STATIC_ASSERT(sizeof(struct NativeScreenPanel) == sizeof(POLY_G4));
CTR_STATIC_ASSERT(sizeof(struct NativeScreenTriangle) == sizeof(POLY_G3));
