/*
 * Derived from REDRIVER2/PsyCross MIT source:
 * externals/PsyCross/src/gte/PsyX_GTE.cpp
 * See THIRD_PARTY_NOTICES.md for copyright and license details.
 */

#include <macros.h>
#include <stdlib.h>
#include <ctr_gte.h>
#pragma push_macro("memmove")
#undef memmove
#include <SDL3/SDL_bits.h>
#pragma pop_macro("memmove")
#include <platform/native_pgxp.h>
#include <psx/gtereg.h>
#include <psx/libgte.h>

GTERegisters gteRegs;

#define GTE_SF(op)    ((op >> 19) & 1)
#define GTE_MX(op)    ((op >> 17) & 3)
#define GTE_V(op)     ((op >> 15) & 3)
#define GTE_CV(op)    ((op >> 13) & 3)
#define GTE_LM(op)    ((op >> 10) & 1)
#define GTE_FUNCT(op) (op & 63)

#define gteop(code)   (code & 0x1ffffff)

#define VX(n)         (n < 3 ? gteRegs.CP2D.p[n << 1].sw.l : C2_IR1)
#define VY(n)         (n < 3 ? gteRegs.CP2D.p[n << 1].sw.h : C2_IR2)
#define VZ(n)         (n < 3 ? gteRegs.CP2D.p[(n << 1) + 1].sw.l : C2_IR3)
#define MX11(n)       (n < 3 ? gteRegs.CP2C.p[(n << 3)].sw.l : -C2_R << 4)
#define MX12(n)       (n < 3 ? gteRegs.CP2C.p[(n << 3)].sw.h : C2_R << 4)
#define MX13(n)       (n < 3 ? gteRegs.CP2C.p[(n << 3) + 1].sw.l : C2_IR0)
#define MX21(n)       (n < 3 ? gteRegs.CP2C.p[(n << 3) + 1].sw.h : C2_R13)
#define MX22(n)       (n < 3 ? gteRegs.CP2C.p[(n << 3) + 2].sw.l : C2_R13)
#define MX23(n)       (n < 3 ? gteRegs.CP2C.p[(n << 3) + 2].sw.h : C2_R13)
#define MX31(n)       (n < 3 ? gteRegs.CP2C.p[(n << 3) + 3].sw.l : C2_R22)
#define MX32(n)       (n < 3 ? gteRegs.CP2C.p[(n << 3) + 3].sw.h : C2_R22)
#define MX33(n)       (n < 3 ? gteRegs.CP2C.p[(n << 3) + 4].sw.l : C2_R22)
#define CV1(n)        (n < 3 ? gteRegs.CP2C.p[(n << 3) + 5].sd : 0)
#define CV2(n)        (n < 3 ? gteRegs.CP2C.p[(n << 3) + 6].sd : 0)
#define CV3(n)        (n < 3 ? gteRegs.CP2C.p[(n << 3) + 7].sd : 0)

global_variable int m_sf;
global_variable s64 m_mac0;
global_variable s64 m_mac3;

u32 gte_leadingzerocount(u32 lzcs)
{
	// LZCR counts leading sign bits. SDL returns -1 for an all-zero word.
	const u32 magnitude = (s32)lzcs < 0 ? ~lzcs : lzcs;
	return 31 - SDL_MostSignificantBitIndex32(magnitude);
}

int LIM(int value, int max, int min, unsigned int flag)
{
	if (value > max)
	{
		C2_FLAG |= flag;
		return max;
	}
	else if (value < min)
	{
		C2_FLAG |= flag;
		return min;
	}

	return value;
}

internal inline s64 gte_shift(s64 a, int sf)
{
	if (sf > 0)
	{
		return a >> 12;
	}
	else if (sf < 0)
	{
		return a * 4096;
	}

	return a;
}

internal int BOUNDS(/*int44*/ s64 value, u32 max_flag, u32 min_flag)
{
	if (value /*.positive_overflow()*/ > (s64)0x7ffffffffff)
	{
		C2_FLAG |= max_flag;
	}

	if (value /*.negative_overflow()*/ < (s64)-0x8000000000)
	{
		C2_FLAG |= min_flag;
	}

	return (int)(gte_shift(value /*.value()*/, m_sf));
}

internal u32 gte_divide(u16 numerator, u16 denominator)
{
	if (numerator < (denominator * 2))
	{
		local_persist const u8 table[] = {
		    0xff, 0xfd, 0xfb, 0xf9, 0xf7, 0xf5, 0xf3, 0xf1, 0xef, 0xee, 0xec, 0xea, 0xe8, 0xe6, 0xe4, 0xe3, 0xe1, 0xdf, 0xdd, 0xdc, 0xda, 0xd8, 0xd6, 0xd5,
		    0xd3, 0xd1, 0xd0, 0xce, 0xcd, 0xcb, 0xc9, 0xc8, 0xc6, 0xc5, 0xc3, 0xc1, 0xc0, 0xbe, 0xbd, 0xbb, 0xba, 0xb8, 0xb7, 0xb5, 0xb4, 0xb2, 0xb1, 0xb0,
		    0xae, 0xad, 0xab, 0xaa, 0xa9, 0xa7, 0xa6, 0xa4, 0xa3, 0xa2, 0xa0, 0x9f, 0x9e, 0x9c, 0x9b, 0x9a, 0x99, 0x97, 0x96, 0x95, 0x94, 0x92, 0x91, 0x90,
		    0x8f, 0x8d, 0x8c, 0x8b, 0x8a, 0x89, 0x87, 0x86, 0x85, 0x84, 0x83, 0x82, 0x81, 0x7f, 0x7e, 0x7d, 0x7c, 0x7b, 0x7a, 0x79, 0x78, 0x77, 0x75, 0x74,
		    0x73, 0x72, 0x71, 0x70, 0x6f, 0x6e, 0x6d, 0x6c, 0x6b, 0x6a, 0x69, 0x68, 0x67, 0x66, 0x65, 0x64, 0x63, 0x62, 0x61, 0x60, 0x5f, 0x5e, 0x5d, 0x5d,
		    0x5c, 0x5b, 0x5a, 0x59, 0x58, 0x57, 0x56, 0x55, 0x54, 0x53, 0x53, 0x52, 0x51, 0x50, 0x4f, 0x4e, 0x4d, 0x4d, 0x4c, 0x4b, 0x4a, 0x49, 0x48, 0x48,
		    0x47, 0x46, 0x45, 0x44, 0x43, 0x43, 0x42, 0x41, 0x40, 0x3f, 0x3f, 0x3e, 0x3d, 0x3c, 0x3c, 0x3b, 0x3a, 0x39, 0x39, 0x38, 0x37, 0x36, 0x36, 0x35,
		    0x34, 0x33, 0x33, 0x32, 0x31, 0x31, 0x30, 0x2f, 0x2e, 0x2e, 0x2d, 0x2c, 0x2c, 0x2b, 0x2a, 0x2a, 0x29, 0x28, 0x28, 0x27, 0x26, 0x26, 0x25, 0x24,
		    0x24, 0x23, 0x22, 0x22, 0x21, 0x20, 0x20, 0x1f, 0x1e, 0x1e, 0x1d, 0x1d, 0x1c, 0x1b, 0x1b, 0x1a, 0x19, 0x19, 0x18, 0x18, 0x17, 0x16, 0x16, 0x15,
		    0x15, 0x14, 0x14, 0x13, 0x12, 0x12, 0x11, 0x11, 0x10, 0x0f, 0x0f, 0x0e, 0x0e, 0x0d, 0x0d, 0x0c, 0x0c, 0x0b, 0x0a, 0x0a, 0x09, 0x09, 0x08, 0x08,
		    0x07, 0x07, 0x06, 0x06, 0x05, 0x05, 0x04, 0x04, 0x03, 0x03, 0x02, 0x02, 0x01, 0x01, 0x00, 0x00, 0x00};

		int shift = gte_leadingzerocount(denominator) - 16;

		int r1 = (denominator << shift) & 0x7fff;
		int r2 = table[((r1 + 0x40) >> 7)] + 0x101;
		int r3 = ((0x80 - (r2 * (r1 + 0x8000))) >> 8) & 0x1ffff;
		u32 reciprocal = ((r2 * r3) + 0x80) >> 8;

		return (u32)((((u64)reciprocal * (numerator << shift)) + 0x8000) >> 16);
	}

	return 0xffffffff;
}

/* Setting bits 12 & 19-22 in FLAG does not set bit 31 */

internal int A1(/*int44*/ s64 a)
{
	return BOUNDS(a, (1u << 31) | (1 << 30), (1u << 31) | (1 << 27));
}
internal int A2(/*int44*/ s64 a)
{
	return BOUNDS(a, (1u << 31) | (1 << 29), (1u << 31) | (1 << 26));
}
internal int A3(/*int44*/ s64 a)
{
	m_mac3 = a;
	return BOUNDS(a, (1u << 31) | (1 << 28), (1u << 31) | (1 << 25));
}
internal int Lm_B1(int a, int lm)
{
	return LIM(a, 0x7fff, -0x8000 * !lm, (1u << 31) | (1 << 24));
}
internal int Lm_B2(int a, int lm)
{
	return LIM(a, 0x7fff, -0x8000 * !lm, (1u << 31) | (1 << 23));
}
internal int Lm_B3(int a, int lm)
{
	return LIM(a, 0x7fff, -0x8000 * !lm, (1 << 22));
}

internal int Lm_B3_sf(s64 value, int sf, int lm)
{
	int value_sf = (int)(gte_shift(value, sf));
	int value_12 = (int)(gte_shift(value, 1));
	int max = 0x7fff;
	int min = 0;
	if (lm == 0)
	{
		min = -0x8000;
	}

	if (value_12 < -0x8000 || value_12 > 0x7fff)
	{
		C2_FLAG |= (1 << 22);
	}

	if (value_sf > max)
	{
		return max;
	}
	else if (value_sf < min)
	{
		return min;
	}

	return value_sf;
}

internal int Lm_C1(int a)
{
	return LIM(a, 0x00ff, 0x0000, (1 << 21));
}
internal int Lm_C2(int a)
{
	return LIM(a, 0x00ff, 0x0000, (1 << 20));
}
internal int Lm_C3(int a)
{
	return LIM(a, 0x00ff, 0x0000, (1 << 19));
}
internal int Lm_D(s64 a, int sf)
{
	return LIM((int)(gte_shift(a, sf)), 0xffff, 0x0000, (1u << 31) | (1 << 18));
}

internal u32 Lm_E(u32 result)
{
	if (result == 0xffffffff)
	{
		C2_FLAG |= (1u << 31) | (1 << 17);
		return 0x1ffff;
	}

	if (result > 0x1ffff)
	{
		return 0x1ffff;
	}

	return result;
}

internal s64 F(s64 a)
{
	m_mac0 = a;

	if (a > 0x7fffffffLL)
	{
		C2_FLAG |= (1u << 31) | (1 << 16);
	}

	if (a < -0x80000000LL)
	{
		C2_FLAG |= (1u << 31) | (1 << 15);
	}

	return a;
}

internal int Lm_G1(s64 a)
{
	if (a > 0x3ff)
	{
		C2_FLAG |= (1u << 31) | (1 << 14);
		return 0x3ff;
	}
	if (a < -0x400)
	{
		C2_FLAG |= (1u << 31) | (1 << 14);
		return -0x400;
	}

	return (int)(a);
}

internal int Lm_G2(s64 a)
{
	if (a > 0x3ff)
	{
		C2_FLAG |= (1u << 31) | (1 << 13);
		return 0x3ff;
	}

	if (a < -0x400)
	{
		C2_FLAG |= (1u << 31) | (1 << 13);
		return -0x400;
	}

	return (int)(a);
}

internal int Lm_H(s64 value, int sf)
{
	s64 value_sf = gte_shift(value, sf);
	int value_12 = (int)(gte_shift(value, 1));
	int max = 0x1000;
	int min = 0x0000;

	if (value_sf < min || value_sf > max)
	{
		C2_FLAG |= (1 << 12);
	}

	if (value_12 > max)
	{
		return max;
	}

	if (value_12 < min)
	{
		return min;
	}

	return value_12;
}

// NOTE: Repeats the RTPS/RTPT projection without the truncations the hardware
// applies (MAC >> 12, IR clamp to integers, UNR division, SX/SY >> 16) so the
// GPU can place the vertex at its sub-pixel position. Divide overflow keeps its
// retail result so the polygon shape matches what the game culled and sorted.
// Screen saturation does not: SXY still clamps for the game, but the precise
// vertex keeps its real position and depth.
#define GTE_SCREEN_GUARD 16384.0
enum { GTE_SXY0_REG = 12, GTE_SZ1_REG = 17 };
CTR_SSE_MATH internal void GTE_ProjectPrecise(double viewX, double viewY, double viewZ, u32 hOverSz3, int lm, int slot, bool triple)
{
	const double irScale = m_sf ? (1.0 / 4096.0) : 1.0;
	const double irMin = lm ? 0.0 : -32768.0;
	const double depth = viewZ / 4096.0;
	double ir1 = viewX * irScale;
	double ir2 = viewY * irScale;
	double hOverDepth;
	float w = (float)depth;

	ir1 = ir1 < irMin ? irMin : (ir1 > 32767.0 ? 32767.0 : ir1);
	ir2 = ir2 < irMin ? irMin : (ir2 > 32767.0 ? 32767.0 : ir2);

	if ((hOverSz3 >= 0x1ffff) || !(depth > 0.0))
	{
		hOverDepth = (double)hOverSz3 / 65536.0;
		w = 0.0f;
	}
	else
	{
		hOverDepth = (double)(u16)C2_H / depth;
	}

	double screenX = (double)C2_OFX / 65536.0 + ir1 * hOverDepth;
	double screenY = (double)C2_OFY / 65536.0 + ir2 * hOverDepth;

	// Hardware draws a saturated vertex at the clamped SX/SY, which bends the
	// polygon. Near the camera that hits most large track polygons (CTR's near
	// plane magnifies about 4x), and clamping them here would also force the
	// whole polygon affine. The host rasteriser clips, so keep the unclamped
	// position and its depth. Only a vertex without usable depth, or one too far
	// out for float precision, keeps the retail clamp.
	const b32 unprojected = !(w > 0.0f);
	const b32 outsideGuard = (screenX < -GTE_SCREEN_GUARD) || (screenX > GTE_SCREEN_GUARD) || (screenY < -GTE_SCREEN_GUARD) ||
	                         (screenY > GTE_SCREEN_GUARD);
	if ((unprojected || outsideGuard) && ((screenX < -1024.0) || (screenX > 1023.0) || (screenY < -1024.0) || (screenY > 1023.0)))
	{
		screenX = screenX < -1024.0 ? -1024.0 : (screenX > 1023.0 ? 1023.0 : screenX);
		screenY = screenY < -1024.0 ? -1024.0 : (screenY > 1023.0 ? 1023.0 : screenY);
		w = 0.0f;
	}

	if (triple)
	{
		NativeProjection_ProjectAt(slot, (float)screenX, (float)screenY, w, gteRegs.CP2D.p[GTE_SXY0_REG + slot].d);
	}
	else
	{
		NativeProjection_Project((float)screenX, (float)screenY, w, (u32)C2_SXY2);
	}
}

static inline void GTE_ShiftProjection(void)
{
	C2_SZ0 = C2_SZ1;
	C2_SZ1 = C2_SZ2;
	C2_SZ2 = C2_SZ3;
	C2_SXY0 = C2_SXY1;
	C2_SXY1 = C2_SXY2;
}

CTR_SSE_MATH internal int GTE_ProjectTransformed(s32 vx, s32 vy, s32 vz, int idx, int lm, bool triple, u16 depth)
{
	if (!triple)
	{
		GTE_ShiftProjection();
	}
	const int slot = triple ? idx : 2;
	gteRegs.CP2D.p[GTE_SZ1_REG + slot].w.l = depth;
	int h_over_sz3 = Lm_E(gte_divide(C2_H, depth));
	gteRegs.CP2D.p[GTE_SXY0_REG + slot].sw.l = Lm_G1(F((s64)C2_OFX + ((s64)C2_IR1 * h_over_sz3)) >> 16);
	gteRegs.CP2D.p[GTE_SXY0_REG + slot].sw.h = Lm_G2(F((s64)C2_OFY + ((s64)C2_IR2 * h_over_sz3)) >> 16);
	if (NativeProjection_Enabled())
	{
		// Rebuild the view-space point through the unrounded matrix, so the
		// projection starts sub-pixel instead of at the truncated integer.
		// See NativePgxp_SetTransform for why both sides of an edge have to go
		// through the same matrix.
		double input[3];
		double result[3];

		input[0] = (double)vx;
		input[1] = (double)vy;
		input[2] = (double)vz;
		if (idx >= 0)
		{
			NativeProjection_GetInput(idx, (s16)vx, (s16)vy, (s16)vz, input);
		}
		if (!NativeProjection_TransformPrecise(0, 0, input, result))
		{
			const double rotation[9] = {C2_R11, C2_R12, C2_R13, C2_R21, C2_R22, C2_R23, C2_R31, C2_R32, C2_R33};
			const double translation[3] = {C2_TRX, C2_TRY, C2_TRZ};

			NativeProjection_Transform(0, 0, rotation, translation, input, result);
		}

		GTE_ProjectPrecise(result[0], result[1], result[2], (u32)h_over_sz3, lm, slot, triple);
	}

	return h_over_sz3;
}

CTR_SSE_MATH internal int GTE_RotTransPersInput(s32 vx, s32 vy, s32 vz, int idx, int lm, bool triple)
{
	const s64 viewX = (s64)C2_TRX * 4096 + (s64)C2_R11 * vx + (s64)C2_R12 * vy + (s64)C2_R13 * vz;
	const s64 viewY = (s64)C2_TRY * 4096 + (s64)C2_R21 * vx + (s64)C2_R22 * vy + (s64)C2_R23 * vz;
	const s64 viewZ = (s64)C2_TRZ * 4096 + (s64)C2_R31 * vx + (s64)C2_R32 * vy + (s64)C2_R33 * vz;
	C2_MAC1 = A1(viewX);
	C2_MAC2 = A2(viewY);
	C2_MAC3 = A3(viewZ);
	C2_IR1 = Lm_B1(C2_MAC1, lm);
	C2_IR2 = Lm_B2(C2_MAC2, lm);
	C2_IR3 = Lm_B3_sf(m_mac3, m_sf, lm);
	return GTE_ProjectTransformed(vx, vy, vz, idx, lm, triple, Lm_D(m_mac3, 1));
}

static void GTE_FinishProjection(int ratio)
{
	C2_MAC0 = (int)F((s64)C2_DQB + (s64)C2_DQA * ratio);
	C2_IR0 = Lm_H(m_mac0, 1);
}

void NativeGte_ProjectWide(s32 x, s32 y, s32 z)
{
	// Native geometry can exceed V0's signed-16-bit range. Keep the full input
	// through rotation, then use the same projection, depth FIFO and PGXP path.
	m_sf = 1;
	C2_FLAG = 0;
	int h_over_sz3 = GTE_RotTransPersInput(x, y, z, -1, 0, false);
	GTE_FinishProjection(h_over_sz3);
}

// Grid and subdivision projections share the same view lifetime, but only
// subdivision vertices need a fractional key. Clip points use ordinary RTPS.
enum { LEVEL_PROJECTION_COUNT = 2048 };
typedef struct
{
	s64 mac3;
	NativeProjectionVertex screen;
	u32 view, xy, flags;
	s32 mac[3];
	int ratio;
	s16 ir[3], z;
	u16 depth;
} LevelProjection;

static LevelProjection s_levelProjections[LEVEL_PROJECTION_COUNT];
enum { MIDPOINT_HASH_BITS = 9 };
static struct MidpointProjection
{
	LevelProjection projection;
	float position[3];
} s_midpoints[1u << MIDPOINT_HASH_BITS];
static u32 s_levelView = 1;

// A level view keeps the same camera for all signed 16-bit grid points and midpoints.
static bool s_levelFits32;

static bool GTE_LevelRowFits32(s16 x, s16 y, s16 z, s32 translation)
{
	const s64 limit = (s64)(abs(x) + abs(y) + abs(z)) * 32768;
	const s64 offset = (s64)translation * 4096;
	return offset - limit >= INT32_MIN && offset + limit <= INT32_MAX;
}

static int GTE_ProjectLevelPoint(s16 x, s16 y, s16 z, int slot, bool triple)
{
	if (!s_levelFits32)
	{
		return GTE_RotTransPersInput(x, y, z, slot, 0, triple);
	}

	// Level projections always shift by 12, with signed IR saturation.
	const s32 viewX = C2_TRX * 4096 + C2_R11 * x + C2_R12 * y + C2_R13 * z;
	const s32 viewY = C2_TRY * 4096 + C2_R21 * x + C2_R22 * y + C2_R23 * z;
	const s32 viewZ = C2_TRZ * 4096 + C2_R31 * x + C2_R32 * y + C2_R33 * z;
	m_mac3 = viewZ;
	C2_MAC1 = viewX >> 12;
	C2_MAC2 = viewY >> 12;
	C2_MAC3 = viewZ >> 12;
	C2_IR1 = Lm_B1(C2_MAC1, 0);
	C2_IR2 = Lm_B2(C2_MAC2, 0);
	C2_IR3 = Lm_B3(C2_MAC3, 0);
	return GTE_ProjectTransformed(x, y, z, slot, 0, triple, Lm_D(viewZ, 1));
}

void NativeGte_BeginLevelView(void)
{
	s_levelFits32 = GTE_LevelRowFits32(C2_R11, C2_R12, C2_R13, C2_TRX) &&
	                GTE_LevelRowFits32(C2_R21, C2_R22, C2_R23, C2_TRY) &&
	                GTE_LevelRowFits32(C2_R31, C2_R32, C2_R33, C2_TRZ);
	if (++s_levelView == 0)
	{
		memset(s_levelProjections, 0, sizeof(s_levelProjections));
		memset(s_midpoints, 0, sizeof(s_midpoints));
		s_levelView = 1;
	}
}

static inline void GTE_SaveProjection(LevelProjection *p, u32 xy, s16 z, int slot)
{
	p->view = s_levelView;
	p->xy = xy;
	p->z = z;
	p->flags = C2_FLAG;
	p->depth = gteRegs.CP2D.p[GTE_SZ1_REG + slot].w.l;
	p->screen.value = gteRegs.CP2D.p[GTE_SXY0_REG + slot].d;
	if (NativeProjection_Enabled())
	{
		p->screen = NativeProjection_Read(slot);
	}
	p->mac3 = m_mac3;
	p->mac[0] = C2_MAC1;
	p->mac[1] = C2_MAC2;
	p->mac[2] = C2_MAC3;
	p->ir[0] = C2_IR1;
	p->ir[1] = C2_IR2;
	p->ir[2] = C2_IR3;
}

static inline void GTE_RestoreAccumulators(const LevelProjection *p)
{
	m_mac3 = p->mac3;
	C2_MAC1 = p->mac[0];
	C2_MAC2 = p->mac[1];
	C2_MAC3 = p->mac[2];
	C2_IR1 = p->ir[0];
	C2_IR2 = p->ir[1];
	C2_IR3 = p->ir[2];
}

static inline bool GTE_MatchesLevelPoint(const LevelProjection *p, u32 xy, s16 z)
{
	return p->view == s_levelView && p->xy == xy && p->z == z;
}

static inline void GTE_ProjectLevelSingle(LevelProjection *p, bool hit)
{
	m_sf = 1;
	if (hit)
	{
		GTE_ShiftProjection();
		C2_SXY2 = p->screen.value;
		C2_SZ3 = p->depth;
		if (NativeProjection_Enabled())
		{
			NativeProjection_Project(p->screen.x, p->screen.y, p->screen.w, p->screen.value);
		}
		GTE_RestoreAccumulators(p);
		C2_FLAG = p->flags;
	}
	else
	{
		C2_FLAG = 0;
		p->ratio = GTE_ProjectLevelPoint(VX(0), VY(0), VZ(0), 0, false);
		GTE_SaveProjection(p, gteRegs.CP2D.p[0].d, VZ(0), 2);
	}
	GTE_FinishProjection(p->ratio);
}

void NativeGte_ProjectLevelVertex(u16 index)
{
	// RTPS consumes V0 and shifts the FIFO even when an earlier RTPT supplied the point.
	LevelProjection *p = &s_levelProjections[index % LEVEL_PROJECTION_COUNT];
	GTE_ProjectLevelSingle(p, GTE_MatchesLevelPoint(p, gteRegs.CP2D.p[0].d, VZ(0)));
}

void NativeGte_ProjectLevelMidpoint(const s16 *vector, const float *position)
{
	CTR_GteLoadS16TripletV0(vector);
	if (position)
	{
		NativeProjection_SetInput(0, vector, position);
	}
	const u32 xy = CTR_PackS16Pair(vector[0], vector[1]);
	const s16 z = vector[2];
	// Mix all three integer axes. Fractional differences are checked on a hit.
	const u32 hash = (xy ^ (u32)z * 2246822519u) * 2654435761u;
	struct MidpointProjection *entry = &s_midpoints[hash >> (32 - MIDPOINT_HASH_BITS)];
	LevelProjection *p = &entry->projection;
	const bool hit = GTE_MatchesLevelPoint(p, xy, z) &&
	                 (!position || !memcmp(entry->position, position, sizeof(entry->position)));
	GTE_ProjectLevelSingle(p, hit);
	if (!hit && position)
	{
		memcpy(entry->position, position, sizeof(entry->position));
	}
}

void NativeGte_ProjectLevelTriple(u16 a, u16 b, u16 c)
{
	const u16 indices[] = {a, b, c};
	u32 flags = 0;
	m_sf = 1;
	C2_SZ0 = C2_SZ3;
	for (int i = 0; i < 3; i++)
	{
		LevelProjection *p = &s_levelProjections[indices[i] % LEVEL_PROJECTION_COUNT];
		const u32 xy = gteRegs.CP2D.p[i * 2].d;
		const s16 z = VZ(i);
		if (!GTE_MatchesLevelPoint(p, xy, z))
		{
			C2_FLAG = 0;
			p->ratio = GTE_ProjectLevelPoint(VX(i), VY(i), z, i, true);
			GTE_SaveProjection(p, xy, z, i);
		}
		else
		{
			gteRegs.CP2D.p[GTE_SZ1_REG + i].w.l = p->depth;
			gteRegs.CP2D.p[GTE_SXY0_REG + i].d = p->screen.value;
			if (NativeProjection_Enabled())
			{
				NativeProjection_ProjectAt(i, p->screen.x, p->screen.y, p->screen.w, p->screen.value);
			}
			// Only the final vertex leaves accumulator state visible after RTPT.
			if (i == 2)
			{
				GTE_RestoreAccumulators(p);
			}
		}
		flags |= p->flags;
		if (i == 2)
		{
			C2_FLAG = flags;
			GTE_FinishProjection(p->ratio);
		}
	}
}

static s32 GTE_Nclip(void)
{
	s64 nclip;
	if (!NativeProjection_Enabled() || !NativeProjection_Nclip(C2_SXY0, C2_SXY1, C2_SXY2, &nclip))
	{
		nclip = (s64)(C2_SX0 * C2_SY1) + (C2_SX1 * C2_SY2) + (C2_SX2 * C2_SY0) -
		        (C2_SX0 * C2_SY2) - (C2_SX1 * C2_SY0) - (C2_SX2 * C2_SY1);
	}
	C2_MAC0 = (int)F(nclip);
	C2_FLAG = 0;
	return C2_MAC0;
}

s32 NativeGte_NclipProjectedTriangle(const s16 *a, const s16 *b, const s16 *c)
{
	C2_SXY0 = CTR_PackS16Pair(a[0], a[1]);
	C2_SXY1 = CTR_PackS16Pair(b[0], b[1]);
	C2_SXY2 = CTR_PackS16Pair(c[0], c[1]);
	if (NATIVE_PGXP_ACTIVE())
	{
		NativePgxp_LoadTriangle(a, b, c, C2_SXY0, C2_SXY1, C2_SXY2);
	}
	m_sf = 0;
	return GTE_Nclip();
}

int GTE_operator(int op)
{
	int v;
	int cv;
	int mx;
	int h_over_sz3 = 0;

	int lm = GTE_LM(gteop(op));
	m_sf = GTE_SF(gteop(op));

	C2_FLAG = 0;

	switch (GTE_FUNCT(gteop(op)))
	{
	case 0x00:
	case 0x01:
		h_over_sz3 = GTE_RotTransPersInput(VX(0), VY(0), VZ(0), 0, lm, false);

		GTE_FinishProjection(h_over_sz3);

		return 1;

	case 0x06:
		GTE_Nclip();
		return 1;

	case 0x0c:

		C2_MAC1 = A1((s64)(C2_R22 * C2_IR3) - (C2_R33 * C2_IR2));
		C2_MAC2 = A2((s64)(C2_R33 * C2_IR1) - (C2_R11 * C2_IR3));
		C2_MAC3 = A3((s64)(C2_R11 * C2_IR2) - (C2_R22 * C2_IR1));
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		return 1;

	case 0x10:

		C2_MAC1 = A1((C2_R << 16) + (C2_IR0 * Lm_B1(A1(((s64)C2_RFC << 12) - (C2_R << 16)), 0)));
		C2_MAC2 = A2((C2_G << 16) + (C2_IR0 * Lm_B2(A2(((s64)C2_GFC << 12) - (C2_G << 16)), 0)));
		C2_MAC3 = A3((C2_B << 16) + (C2_IR0 * Lm_B3(A3(((s64)C2_BFC << 12) - (C2_B << 16)), 0)));
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		C2_RGB0 = C2_RGB1;
		C2_RGB1 = C2_RGB2;
		C2_CD2 = C2_CODE;
		C2_R2 = Lm_C1(C2_MAC1 >> 4);
		C2_G2 = Lm_C2(C2_MAC2 >> 4);
		C2_B2 = Lm_C3(C2_MAC3 >> 4);
		return 1;

	case 0x11:

		C2_MAC1 = A1((C2_IR1 << 12) + (C2_IR0 * Lm_B1(A1(((s64)C2_RFC << 12) - (C2_IR1 << 12)), 0)));
		C2_MAC2 = A2((C2_IR2 << 12) + (C2_IR0 * Lm_B2(A2(((s64)C2_GFC << 12) - (C2_IR2 << 12)), 0)));
		C2_MAC3 = A3((C2_IR3 << 12) + (C2_IR0 * Lm_B3(A3(((s64)C2_BFC << 12) - (C2_IR3 << 12)), 0)));
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		C2_RGB0 = C2_RGB1;
		C2_RGB1 = C2_RGB2;
		C2_CD2 = C2_CODE;
		C2_R2 = Lm_C1(C2_MAC1 >> 4);
		C2_G2 = Lm_C2(C2_MAC2 >> 4);
		C2_B2 = Lm_C3(C2_MAC3 >> 4);
		return 1;

	case 0x12:

		mx = GTE_MX(gteop(op));
		v = GTE_V(gteop(op));
		cv = GTE_CV(gteop(op));

		switch (cv)
		{
		case 2:
			C2_MAC1 = A1((s64)(MX12(mx) * VY(v)) + (MX13(mx) * VZ(v)));
			C2_MAC2 = A2((s64)(MX22(mx) * VY(v)) + (MX23(mx) * VZ(v)));
			C2_MAC3 = A3((s64)(MX32(mx) * VY(v)) + (MX33(mx) * VZ(v)));
			Lm_B1(A1(((s64)CV1(cv) * 4096) + (MX11(mx) * VX(v))), 0);
			Lm_B2(A2(((s64)CV2(cv) * 4096) + (MX21(mx) * VX(v))), 0);
			Lm_B3(A3(((s64)CV3(cv) * 4096) + (MX31(mx) * VX(v))), 0);
			break;

		default:
			C2_MAC1 = A1(/*int44*/ (s64)((s64)CV1(cv) * 4096) + (MX11(mx) * VX(v)) + (MX12(mx) * VY(v)) + (MX13(mx) * VZ(v)));
			C2_MAC2 = A2(/*int44*/ (s64)((s64)CV2(cv) * 4096) + (MX21(mx) * VX(v)) + (MX22(mx) * VY(v)) + (MX23(mx) * VZ(v)));
			C2_MAC3 = A3(/*int44*/ (s64)((s64)CV3(cv) * 4096) + (MX31(mx) * VX(v)) + (MX32(mx) * VY(v)) + (MX33(mx) * VZ(v)));
			break;
		}

		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);

		// MVMVA counterpart: the clip record transforms through LLV0BK and keeps
		// only the saturated IR vector, so the exact product is kept here for it
		// to read back.
		if (NativeProjection_Enabled() && cv != 2 && mx < 3 && v < 3)
		{
			double input[3] = {(double)VX(v), (double)VY(v), (double)VZ(v)};
			double result[3];
			// A shadow can be evicted by another matrix. Fall back to the banks
			// selected by MVMVA, not RTPS's bank 0 (the clip pass uses bank 1).
			const double rotation[9] = {MX11(mx), MX12(mx), MX13(mx), MX21(mx), MX22(mx), MX23(mx), MX31(mx), MX32(mx), MX33(mx)};
			const double translation[3] = {CV1(cv), CV2(cv), CV3(cv)};

			NativeProjection_GetInput(v, (s16)VX(v), (s16)VY(v), (s16)VZ(v), input);
			NativeProjection_Transform(mx, cv, rotation, translation, input, result);

			const double scale = m_sf ? 1.0 / 4096.0 : 1.0;
			const double minIr = lm ? 0.0 : -32768.0;
			for (int axis = 0; axis < 3; axis++)
			{
				const double ir = result[axis] * scale;
				result[axis] = ir < minIr ? minIr : (ir > 32767.0 ? 32767.0 : ir);
			}
			NativeProjection_SetMvmvaResult(result, C2_IR1, C2_IR2, C2_IR3);
		}
		return 1;

	case 0x13:

		C2_MAC1 = A1((s64)(C2_L11 * C2_VX0) + (C2_L12 * C2_VY0) + (C2_L13 * C2_VZ0));
		C2_MAC2 = A2((s64)(C2_L21 * C2_VX0) + (C2_L22 * C2_VY0) + (C2_L23 * C2_VZ0));
		C2_MAC3 = A3((s64)(C2_L31 * C2_VX0) + (C2_L32 * C2_VY0) + (C2_L33 * C2_VZ0));
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		C2_MAC1 = A1(/*int44*/ (s64)((s64)C2_RBK << 12) + (C2_LR1 * C2_IR1) + (C2_LR2 * C2_IR2) + (C2_LR3 * C2_IR3));
		C2_MAC2 = A2(/*int44*/ (s64)((s64)C2_GBK << 12) + (C2_LG1 * C2_IR1) + (C2_LG2 * C2_IR2) + (C2_LG3 * C2_IR3));
		C2_MAC3 = A3(/*int44*/ (s64)((s64)C2_BBK << 12) + (C2_LB1 * C2_IR1) + (C2_LB2 * C2_IR2) + (C2_LB3 * C2_IR3));
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		C2_MAC1 = A1(((C2_R << 4) * C2_IR1) + (C2_IR0 * Lm_B1(A1(((s64)C2_RFC << 12) - ((C2_R << 4) * C2_IR1)), 0)));
		C2_MAC2 = A2(((C2_G << 4) * C2_IR2) + (C2_IR0 * Lm_B2(A2(((s64)C2_GFC << 12) - ((C2_G << 4) * C2_IR2)), 0)));
		C2_MAC3 = A3(((C2_B << 4) * C2_IR3) + (C2_IR0 * Lm_B3(A3(((s64)C2_BFC << 12) - ((C2_B << 4) * C2_IR3)), 0)));
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		C2_RGB0 = C2_RGB1;
		C2_RGB1 = C2_RGB2;
		C2_CD2 = C2_CODE;
		C2_R2 = Lm_C1(C2_MAC1 >> 4);
		C2_G2 = Lm_C2(C2_MAC2 >> 4);
		C2_B2 = Lm_C3(C2_MAC3 >> 4);
		return 1;

	case 0x14:

		C2_MAC1 = A1(/*int44*/ (s64)((s64)C2_RBK << 12) + (C2_LR1 * C2_IR1) + (C2_LR2 * C2_IR2) + (C2_LR3 * C2_IR3));
		C2_MAC2 = A2(/*int44*/ (s64)((s64)C2_GBK << 12) + (C2_LG1 * C2_IR1) + (C2_LG2 * C2_IR2) + (C2_LG3 * C2_IR3));
		C2_MAC3 = A3(/*int44*/ (s64)((s64)C2_BBK << 12) + (C2_LB1 * C2_IR1) + (C2_LB2 * C2_IR2) + (C2_LB3 * C2_IR3));
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		C2_MAC1 = A1(((C2_R << 4) * C2_IR1) + (C2_IR0 * Lm_B1(A1(((s64)C2_RFC << 12) - ((C2_R << 4) * C2_IR1)), 0)));
		C2_MAC2 = A2(((C2_G << 4) * C2_IR2) + (C2_IR0 * Lm_B2(A2(((s64)C2_GFC << 12) - ((C2_G << 4) * C2_IR2)), 0)));
		C2_MAC3 = A3(((C2_B << 4) * C2_IR3) + (C2_IR0 * Lm_B3(A3(((s64)C2_BFC << 12) - ((C2_B << 4) * C2_IR3)), 0)));
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		C2_RGB0 = C2_RGB1;
		C2_RGB1 = C2_RGB2;
		C2_CD2 = C2_CODE;
		C2_R2 = Lm_C1(C2_MAC1 >> 4);
		C2_G2 = Lm_C2(C2_MAC2 >> 4);
		C2_B2 = Lm_C3(C2_MAC3 >> 4);
		return 1;

	case 0x16:

		for (v = 0; v < 3; v++)
		{
			C2_MAC1 = A1((s64)(C2_L11 * VX(v)) + (C2_L12 * VY(v)) + (C2_L13 * VZ(v)));
			C2_MAC2 = A2((s64)(C2_L21 * VX(v)) + (C2_L22 * VY(v)) + (C2_L23 * VZ(v)));
			C2_MAC3 = A3((s64)(C2_L31 * VX(v)) + (C2_L32 * VY(v)) + (C2_L33 * VZ(v)));
			C2_IR1 = Lm_B1(C2_MAC1, lm);
			C2_IR2 = Lm_B2(C2_MAC2, lm);
			C2_IR3 = Lm_B3(C2_MAC3, lm);
			C2_MAC1 = A1(/*int44*/ (s64)((s64)C2_RBK << 12) + (C2_LR1 * C2_IR1) + (C2_LR2 * C2_IR2) + (C2_LR3 * C2_IR3));
			C2_MAC2 = A2(/*int44*/ (s64)((s64)C2_GBK << 12) + (C2_LG1 * C2_IR1) + (C2_LG2 * C2_IR2) + (C2_LG3 * C2_IR3));
			C2_MAC3 = A3(/*int44*/ (s64)((s64)C2_BBK << 12) + (C2_LB1 * C2_IR1) + (C2_LB2 * C2_IR2) + (C2_LB3 * C2_IR3));
			C2_IR1 = Lm_B1(C2_MAC1, lm);
			C2_IR2 = Lm_B2(C2_MAC2, lm);
			C2_IR3 = Lm_B3(C2_MAC3, lm);
			C2_MAC1 = A1(((C2_R << 4) * C2_IR1) + (C2_IR0 * Lm_B1(A1(((s64)C2_RFC << 12) - ((C2_R << 4) * C2_IR1)), 0)));
			C2_MAC2 = A2(((C2_G << 4) * C2_IR2) + (C2_IR0 * Lm_B2(A2(((s64)C2_GFC << 12) - ((C2_G << 4) * C2_IR2)), 0)));
			C2_MAC3 = A3(((C2_B << 4) * C2_IR3) + (C2_IR0 * Lm_B3(A3(((s64)C2_BFC << 12) - ((C2_B << 4) * C2_IR3)), 0)));
			C2_IR1 = Lm_B1(C2_MAC1, lm);
			C2_IR2 = Lm_B2(C2_MAC2, lm);
			C2_IR3 = Lm_B3(C2_MAC3, lm);
			C2_RGB0 = C2_RGB1;
			C2_RGB1 = C2_RGB2;
			C2_CD2 = C2_CODE;
			C2_R2 = Lm_C1(C2_MAC1 >> 4);
			C2_G2 = Lm_C2(C2_MAC2 >> 4);
			C2_B2 = Lm_C3(C2_MAC3 >> 4);
		}
		return 1;

	case 0x1b:

		C2_MAC1 = A1((s64)(C2_L11 * C2_VX0) + (C2_L12 * C2_VY0) + (C2_L13 * C2_VZ0));
		C2_MAC2 = A2((s64)(C2_L21 * C2_VX0) + (C2_L22 * C2_VY0) + (C2_L23 * C2_VZ0));
		C2_MAC3 = A3((s64)(C2_L31 * C2_VX0) + (C2_L32 * C2_VY0) + (C2_L33 * C2_VZ0));
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		C2_MAC1 = A1(/*int44*/ (s64)((s64)C2_RBK << 12) + (C2_LR1 * C2_IR1) + (C2_LR2 * C2_IR2) + (C2_LR3 * C2_IR3));
		C2_MAC2 = A2(/*int44*/ (s64)((s64)C2_GBK << 12) + (C2_LG1 * C2_IR1) + (C2_LG2 * C2_IR2) + (C2_LG3 * C2_IR3));
		C2_MAC3 = A3(/*int44*/ (s64)((s64)C2_BBK << 12) + (C2_LB1 * C2_IR1) + (C2_LB2 * C2_IR2) + (C2_LB3 * C2_IR3));
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		C2_MAC1 = A1((C2_R << 4) * C2_IR1);
		C2_MAC2 = A2((C2_G << 4) * C2_IR2);
		C2_MAC3 = A3((C2_B << 4) * C2_IR3);
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		C2_RGB0 = C2_RGB1;
		C2_RGB1 = C2_RGB2;
		C2_CD2 = C2_CODE;
		C2_R2 = Lm_C1(C2_MAC1 >> 4);
		C2_G2 = Lm_C2(C2_MAC2 >> 4);
		C2_B2 = Lm_C3(C2_MAC3 >> 4);
		return 1;

	case 0x1c:

		C2_MAC1 = A1(/*int44*/ (s64)(((s64)C2_RBK) << 12) + (C2_LR1 * C2_IR1) + (C2_LR2 * C2_IR2) + (C2_LR3 * C2_IR3));
		C2_MAC2 = A2(/*int44*/ (s64)(((s64)C2_GBK) << 12) + (C2_LG1 * C2_IR1) + (C2_LG2 * C2_IR2) + (C2_LG3 * C2_IR3));
		C2_MAC3 = A3(/*int44*/ (s64)(((s64)C2_BBK) << 12) + (C2_LB1 * C2_IR1) + (C2_LB2 * C2_IR2) + (C2_LB3 * C2_IR3));
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		C2_MAC1 = A1((C2_R << 4) * C2_IR1);
		C2_MAC2 = A2((C2_G << 4) * C2_IR2);
		C2_MAC3 = A3((C2_B << 4) * C2_IR3);
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		C2_RGB0 = C2_RGB1;
		C2_RGB1 = C2_RGB2;
		C2_CD2 = C2_CODE;
		C2_R2 = Lm_C1(C2_MAC1 >> 4);
		C2_G2 = Lm_C2(C2_MAC2 >> 4);
		C2_B2 = Lm_C3(C2_MAC3 >> 4);
		return 1;

	case 0x1e:

		C2_MAC1 = A1((s64)(C2_L11 * C2_VX0) + (C2_L12 * C2_VY0) + (C2_L13 * C2_VZ0));
		C2_MAC2 = A2((s64)(C2_L21 * C2_VX0) + (C2_L22 * C2_VY0) + (C2_L23 * C2_VZ0));
		C2_MAC3 = A3((s64)(C2_L31 * C2_VX0) + (C2_L32 * C2_VY0) + (C2_L33 * C2_VZ0));
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		C2_MAC1 = A1(/*int44*/ (s64)((s64)C2_RBK << 12) + (C2_LR1 * C2_IR1) + (C2_LR2 * C2_IR2) + (C2_LR3 * C2_IR3));
		C2_MAC2 = A2(/*int44*/ (s64)((s64)C2_GBK << 12) + (C2_LG1 * C2_IR1) + (C2_LG2 * C2_IR2) + (C2_LG3 * C2_IR3));
		C2_MAC3 = A3(/*int44*/ (s64)((s64)C2_BBK << 12) + (C2_LB1 * C2_IR1) + (C2_LB2 * C2_IR2) + (C2_LB3 * C2_IR3));
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		C2_RGB0 = C2_RGB1;
		C2_RGB1 = C2_RGB2;
		C2_CD2 = C2_CODE;
		C2_R2 = Lm_C1(C2_MAC1 >> 4);
		C2_G2 = Lm_C2(C2_MAC2 >> 4);
		C2_B2 = Lm_C3(C2_MAC3 >> 4);
		return 1;

	case 0x20:

		for (v = 0; v < 3; v++)
		{
			C2_MAC1 = A1((s64)(C2_L11 * VX(v)) + (C2_L12 * VY(v)) + (C2_L13 * VZ(v)));
			C2_MAC2 = A2((s64)(C2_L21 * VX(v)) + (C2_L22 * VY(v)) + (C2_L23 * VZ(v)));
			C2_MAC3 = A3((s64)(C2_L31 * VX(v)) + (C2_L32 * VY(v)) + (C2_L33 * VZ(v)));
			C2_IR1 = Lm_B1(C2_MAC1, lm);
			C2_IR2 = Lm_B2(C2_MAC2, lm);
			C2_IR3 = Lm_B3(C2_MAC3, lm);
			C2_MAC1 = A1(/*int44*/ (s64)((s64)C2_RBK << 12) + (C2_LR1 * C2_IR1) + (C2_LR2 * C2_IR2) + (C2_LR3 * C2_IR3));
			C2_MAC2 = A2(/*int44*/ (s64)((s64)C2_GBK << 12) + (C2_LG1 * C2_IR1) + (C2_LG2 * C2_IR2) + (C2_LG3 * C2_IR3));
			C2_MAC3 = A3(/*int44*/ (s64)((s64)C2_BBK << 12) + (C2_LB1 * C2_IR1) + (C2_LB2 * C2_IR2) + (C2_LB3 * C2_IR3));
			C2_IR1 = Lm_B1(C2_MAC1, lm);
			C2_IR2 = Lm_B2(C2_MAC2, lm);
			C2_IR3 = Lm_B3(C2_MAC3, lm);
			C2_RGB0 = C2_RGB1;
			C2_RGB1 = C2_RGB2;
			C2_CD2 = C2_CODE;
			C2_R2 = Lm_C1(C2_MAC1 >> 4);
			C2_G2 = Lm_C2(C2_MAC2 >> 4);
			C2_B2 = Lm_C3(C2_MAC3 >> 4);
		}
		return 1;

	case 0x28:

		C2_MAC1 = A1(C2_IR1 * C2_IR1);
		C2_MAC2 = A2(C2_IR2 * C2_IR2);
		C2_MAC3 = A3(C2_IR3 * C2_IR3);
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		return 1;

	case 0x29:

		C2_MAC1 = A1(((C2_R << 4) * C2_IR1) + (C2_IR0 * Lm_B1(A1(((s64)C2_RFC << 12) - ((C2_R << 4) * C2_IR1)), 0)));
		C2_MAC2 = A2(((C2_G << 4) * C2_IR2) + (C2_IR0 * Lm_B2(A2(((s64)C2_GFC << 12) - ((C2_G << 4) * C2_IR2)), 0)));
		C2_MAC3 = A3(((C2_B << 4) * C2_IR3) + (C2_IR0 * Lm_B3(A3(((s64)C2_BFC << 12) - ((C2_B << 4) * C2_IR3)), 0)));
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		C2_RGB0 = C2_RGB1;
		C2_RGB1 = C2_RGB2;
		C2_CD2 = C2_CODE;
		C2_R2 = Lm_C1(C2_MAC1 >> 4);
		C2_G2 = Lm_C2(C2_MAC2 >> 4);
		C2_B2 = Lm_C3(C2_MAC3 >> 4);
		return 1;

	case 0x2a:

		for (v = 0; v < 3; v++)
		{
			C2_MAC1 = A1((C2_R0 << 16) + (C2_IR0 * Lm_B1(A1(((s64)C2_RFC << 12) - (C2_R0 << 16)), 0)));
			C2_MAC2 = A2((C2_G0 << 16) + (C2_IR0 * Lm_B2(A2(((s64)C2_GFC << 12) - (C2_G0 << 16)), 0)));
			C2_MAC3 = A3((C2_B0 << 16) + (C2_IR0 * Lm_B3(A3(((s64)C2_BFC << 12) - (C2_B0 << 16)), 0)));
			C2_IR1 = Lm_B1(C2_MAC1, lm);
			C2_IR2 = Lm_B2(C2_MAC2, lm);
			C2_IR3 = Lm_B3(C2_MAC3, lm);
			C2_RGB0 = C2_RGB1;
			C2_RGB1 = C2_RGB2;
			C2_CD2 = C2_CODE;
			C2_R2 = Lm_C1(C2_MAC1 >> 4);
			C2_G2 = Lm_C2(C2_MAC2 >> 4);
			C2_B2 = Lm_C3(C2_MAC3 >> 4);
		}
		return 1;

	case 0x2d:

		C2_MAC0 = (int)(F((s64)(C2_ZSF3 * C2_SZ1) + (C2_ZSF3 * C2_SZ2) + (C2_ZSF3 * C2_SZ3)));
		C2_OTZ = Lm_D(m_mac0, 1);
		return 1;

	case 0x2e:

		C2_MAC0 = (int)(F((s64)(C2_ZSF4 * C2_SZ0) + (C2_ZSF4 * C2_SZ1) + (C2_ZSF4 * C2_SZ2) + (C2_ZSF4 * C2_SZ3)));
		C2_OTZ = Lm_D(m_mac0, 1);
		return 1;

	case 0x30:
		// RTPT replaces all three projected points. Only the previous SZ3 survives.
		C2_SZ0 = C2_SZ3;
		for (v = 0; v < 3; v++)
		{
			h_over_sz3 = GTE_RotTransPersInput(VX(v), VY(v), VZ(v), v, lm, true);
		}

		GTE_FinishProjection(h_over_sz3);
		return 1;

	case 0x3d:

		C2_MAC1 = A1(C2_IR0 * C2_IR1);
		C2_MAC2 = A2(C2_IR0 * C2_IR2);
		C2_MAC3 = A3(C2_IR0 * C2_IR3);
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		C2_RGB0 = C2_RGB1;
		C2_RGB1 = C2_RGB2;
		C2_CD2 = C2_CODE;
		C2_R2 = Lm_C1(C2_MAC1 >> 4);
		C2_G2 = Lm_C2(C2_MAC2 >> 4);
		C2_B2 = Lm_C3(C2_MAC3 >> 4);
		return 1;

	case 0x3e:

		C2_MAC1 = A1(gte_shift(C2_MAC1, -m_sf) + (C2_IR0 * C2_IR1));
		C2_MAC2 = A2(gte_shift(C2_MAC2, -m_sf) + (C2_IR0 * C2_IR2));
		C2_MAC3 = A3(gte_shift(C2_MAC3, -m_sf) + (C2_IR0 * C2_IR3));
		C2_IR1 = Lm_B1(C2_MAC1, lm);
		C2_IR2 = Lm_B2(C2_MAC2, lm);
		C2_IR3 = Lm_B3(C2_MAC3, lm);
		C2_RGB0 = C2_RGB1;
		C2_RGB1 = C2_RGB2;
		C2_CD2 = C2_CODE;
		C2_R2 = Lm_C1(C2_MAC1 >> 4);
		C2_G2 = Lm_C2(C2_MAC2 >> 4);
		C2_B2 = Lm_C3(C2_MAC3 >> 4);
		return 1;

	case 0x3f:

		for (v = 0; v < 3; v++)
		{
			C2_MAC1 = A1((s64)(C2_L11 * VX(v)) + (C2_L12 * VY(v)) + (C2_L13 * VZ(v)));
			C2_MAC2 = A2((s64)(C2_L21 * VX(v)) + (C2_L22 * VY(v)) + (C2_L23 * VZ(v)));
			C2_MAC3 = A3((s64)(C2_L31 * VX(v)) + (C2_L32 * VY(v)) + (C2_L33 * VZ(v)));
			C2_IR1 = Lm_B1(C2_MAC1, lm);
			C2_IR2 = Lm_B2(C2_MAC2, lm);
			C2_IR3 = Lm_B3(C2_MAC3, lm);
			C2_MAC1 = A1(/*int44*/ (s64)((s64)C2_RBK << 12) + (C2_LR1 * C2_IR1) + (C2_LR2 * C2_IR2) + (C2_LR3 * C2_IR3));
			C2_MAC2 = A2(/*int44*/ (s64)((s64)C2_GBK << 12) + (C2_LG1 * C2_IR1) + (C2_LG2 * C2_IR2) + (C2_LG3 * C2_IR3));
			C2_MAC3 = A3(/*int44*/ (s64)((s64)C2_BBK << 12) + (C2_LB1 * C2_IR1) + (C2_LB2 * C2_IR2) + (C2_LB3 * C2_IR3));
			C2_IR1 = Lm_B1(C2_MAC1, lm);
			C2_IR2 = Lm_B2(C2_MAC2, lm);
			C2_IR3 = Lm_B3(C2_MAC3, lm);
			C2_MAC1 = A1((C2_R << 4) * C2_IR1);
			C2_MAC2 = A2((C2_G << 4) * C2_IR2);
			C2_MAC3 = A3((C2_B << 4) * C2_IR3);
			C2_IR1 = Lm_B1(C2_MAC1, lm);
			C2_IR2 = Lm_B2(C2_MAC2, lm);
			C2_IR3 = Lm_B3(C2_MAC3, lm);
			C2_RGB0 = C2_RGB1;
			C2_RGB1 = C2_RGB2;
			C2_CD2 = C2_CODE;
			C2_R2 = Lm_C1(C2_MAC1 >> 4);
			C2_G2 = Lm_C2(C2_MAC2 >> 4);
			C2_B2 = Lm_C3(C2_MAC3 >> 4);
		}
		return 1;
	}

	return 0;
}
