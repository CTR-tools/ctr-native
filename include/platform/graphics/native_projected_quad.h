#pragma once

// Self-contained projected geometry survives replay and mixed ordering tables.
enum { NATIVE_PROJECTED_QUAD = 0xd0, NATIVE_QUAD_RAW = 1, NATIVE_QUAD_BLEND = 2 };

struct NativeQuadPoint
{
	float x, y, w;
};

struct NativeProjectedQuad
{
	u32 link;
	u8 rgb[3], code;
	u16 page, clut;
	u8 uv[4][2];
	struct NativeQuadPoint points[4];
};

enum { NATIVE_QUAD_WORDS = sizeof(struct NativeProjectedQuad) / sizeof(u32) - 1 };
