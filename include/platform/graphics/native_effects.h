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
