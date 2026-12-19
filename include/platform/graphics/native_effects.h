#pragma once

#include <macros.h>

struct NativeEffectPoint
{
	float x, y;
};

struct NativeEffectLine
{
	u32 link;
	u8 rgb[3], code;
	u32 endColor, drawMode;
	struct NativeEffectPoint points[2];
};

struct NativeEffectQuad
{
	u32 link;
	u8 rgb[3], code;
	struct NativeEffectPoint points[4];
};

enum
{
	NATIVE_EFFECT_LINE = 0xdc,
	NATIVE_EFFECT_QUAD = 0xdd,
	NATIVE_EFFECT_BLEND = 2,
	NATIVE_EFFECT_LINE_WORDS = sizeof(struct NativeEffectLine) / sizeof(u32) - 1,
	NATIVE_EFFECT_QUAD_WORDS = sizeof(struct NativeEffectQuad) / sizeof(u32) - 1
};

// Sky vertices retain subpixel positions without binding their addresses to PGXP.
struct NativeSkyFace
{
	u32 link;
	u8 rgb[3], code;
	u32 colors[3];
	struct NativeEffectPoint points[4];
};

enum
{
	// Keep the full flag range outside the 0xb0 Psy-X family (including text).
	NATIVE_SKY_FACE = 0xf0,
	NATIVE_SKY_QUAD = 1,
	NATIVE_SKY_BLEND = 2,
	NATIVE_SKY_GRADIENT = 4,
	NATIVE_SKY_CLEAR = 0xf8,
	NATIVE_EFFECT_MODE = 0xf9,
	NATIVE_SKY_TRI_WORDS = offsetof(struct NativeSkyFace, points[3]) / sizeof(u32) - 1,
	NATIVE_SKY_QUAD_WORDS = sizeof(struct NativeSkyFace) / sizeof(u32) - 1
};

struct NativeEffectMode
{
	u32 link;
	u16 page;
	u8 dither, code;
};

struct NativeSkyClear
{
	u32 link;
	u8 rgb[3], code;
	RECT16 rect;
};

enum
{
	NATIVE_EFFECT_MODE_WORDS = sizeof(struct NativeEffectMode) / sizeof(u32) - 1,
	NATIVE_SKY_CLEAR_WORDS = sizeof(struct NativeSkyClear) / sizeof(u32) - 1,
};
