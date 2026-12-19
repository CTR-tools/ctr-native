#ifndef NATIVE_PGXP_H
#define NATIVE_PGXP_H

#include <macros.h>
#include <platform/config/native_config.h>
#include <stddef.h>

// NOTE: Precision geometry transform pipeline, modelled on DuckStation's PGXP
// (Stenzek, https://github.com/stenzek/duckstation), itself descended from
// iCatButler's original PGXP. This is a separate implementation written for the
// decompiled source, following CameronRedmore's Crash Team Racing: Turbocharged.
// RTPS/RTPT truncate every projected vertex to an integer SXY before the CPU
// writes it into a GPU packet. That truncation is what makes PS1 polygons
// wobble as the camera moves, and the missing depth is why the GPU can only map
// textures affinely. Native keeps the sub-pixel screen position and view depth
// of each projection next to the retail integer, follows it through the GTE SXY
// FIFO and the memory words game code stores it into, and lets the GPU parser
// look it up by packet address. Every lookup is validated against the integer
// the packet actually holds, so anything the game computed some other way falls
// back to retail data.

static inline int NativePgxp_Mode(void)
{
	// Native uses perspective primitives for geometry outside the resident mesh.
	switch (g_config.renderer)
	{
	case RENDERER_NATIVE:
	case RENDERER_PGXP_PERSPECTIVE:
		return PGXP_MODE_PERSPECTIVE;
	case RENDERER_PGXP_GEOMETRY:
		return PGXP_MODE_GEOMETRY;
	default:
		return PGXP_MODE_OFF;
	}
}

#define NATIVE_PGXP_ACTIVE()          (NativePgxp_Mode() != PGXP_MODE_OFF)
#define NATIVE_PGXP_GEOMETRY_ACTIVE() (NativePgxp_Mode() >= PGXP_MODE_GEOMETRY)
#define NATIVE_PGXP_TEXTURES_ACTIVE() (NativePgxp_Mode() >= PGXP_MODE_PERSPECTIVE)

typedef struct
{
	// Sub-pixel screen position, in the drawing space the GTE projected into.
	float x;
	float y;
	// Perspective divisor, in the same units as the GTE's IR3 (MAC3 >> 12). Only
	// its ratio across a polygon matters, since the GPU divides it back out.
	// <= 0 when the projection had no usable depth, which keeps the polygon on
	// retail affine texture mapping.
	float w;
	// Retail packed SXY (x low, y high) this vertex was truncated to. Every
	// lookup compares it, so a stale shadow can never apply precision to a
	// packet word that holds a different vertex.
	u32 value;
} NativePgxpVertex;

// gGT->db[0] and db[1] allocate their primitive memory separately, so the
// shadow tables cover two host ranges rather than one.
enum
{
	NATIVE_PGXP_SAMPLE_REGION = 2,
	NATIVE_PGXP_PRIM_REGION_COUNT
};

bool NativePgxp_BeginSample(const void *start, size_t size);
void NativePgxp_EndSample(void);
void NativePgxp_ReleaseSample(void);
void NativePgxp_SetPrimRegion(int index, const void *start, size_t size);

// CPU-side precision (like DuckStation's "PGXP CPU"): the vertices CTR builds
// itself rather than reading from the level. Retail builds subdivision
// midpoints, LOD fades and near-plane clip vertices from truncated integers, so
// they sit slightly off the edges they split; at sub-pixel projection that
// opens a visible crack against neighbours drawn without the split.
//
// An exact position is keyed by the address of an s16 xyz triplet and only
// trusted while that triplet still holds the integers it was stored with.
void NativePgxp_SetPosition(const void *key, const s16 *vector, const float *precise);
void NativePgxp_ClearPosition(const void *key);
// Returns 1 with the exact position, or 0 with `vector` converted to float.
int NativePgxp_GetPosition(const void *key, const s16 *vector, float *out);
void NativePgxp_CopyPosition(const void *dstKey, const void *srcKey, const s16 *vector);

// GTE input vectors V0..V2. Set after the MTC2s that load the vertex.
void NativePgxp_GteSetInput(int slot, const s16 *vector, const float *precise);
int NativePgxp_GteGetInput(int slot, s16 vx, s16 vy, s16 vz, double *out);
// Hints that the precise vertices of a primitive packet are about to be looked up.
void NativePgxp_PrefetchShadow(const void *packet, unsigned words);

// Exact MAC1..MAC3 of the last MVMVA, matched against the IR1..IR3 it produced.
// The clip record projects through LLV0BK, so its transformed vertex has to come
// from somewhere: the game keeps only the saturated integers.
void NativePgxp_GteSetMvmvaResult(const double *precise, s16 ir1, s16 ir2, s16 ir3);
int NativePgxp_GteGetMvmvaResult(const s16 *ir, float *out);

// Transform precision. ConvertRotToMatrix rounds every element to an integer in
// Q12, so retail transforms through a matrix that has already lost precision.
// Sub-pixel positions are only self-consistent when both sides of a shared edge
// go through the same matrix, so the unrounded rotation and translation are kept
// beside the retail integers and RTPS/RTPT use those instead.
void NativePgxp_SetTransform(const void *key, const s16 *rotation, const s32 *translation, const double *preciseRotation,
                             const double *preciseTranslation);
void NativePgxp_GetTransform(const void *key, const s16 *rotation, const s32 *translation, double *preciseRotation, double *preciseTranslation);
// Bind the shadow a matrix-load macro just wrote into a GTE matrix bank. Banks
// 0..2 take rotation, 4..6 translation; 3 and 7 are the unused halves.
void NativePgxp_LoadTransform(const void *key, const s16 *rotation, const s32 *translation, int bank);
// A CTC2 can overwrite any matrix at any time, so a write retires the banks it
// could have landed in.
void NativePgxp_InvalidateTransform(int reg);
// Camera rotation matrix in Q12 from float angles, before ConvertRotToMatrix
// rounds it.
void NativePgxp_CameraRotation(const float *angles, double *rotation);
// Matrix->view translation, following the GTE's signed input and IR saturation.
void NativePgxp_ModelViewTranslation(const double *view, const s32 *position, const s16 *fraction,
                                     const s16 *camera, const float *preciseCamera, double *translation);
// Same as NativePgxp_Transform when both banks hold precise values. Returns 0, leaving
// the result untouched, when the retail registers have to be passed instead.
int NativePgxp_TransformPrecise(int mx, int cv, const double *input, double *result);
void NativePgxp_Transform(int mx, int cv, const double *rotation, const double *translation, const double *input, double *result);

// GTE side: mirror of the SXY0..SXY2 FIFO.
NativePgxpVertex NativePgxp_GteProjection(int slot);
void NativePgxp_GteProjectAt(int slot, float x, float y, float w, u32 value);
void NativePgxp_GteProject(float x, float y, float w, u32 value);
void NativePgxp_GteWriteSXY(int reg, u32 value);
void NativePgxp_GteReadSXY(int reg, u32 value);
// Restores a FIFO register from the precise vertex at `src`. MTC2 can only match
// by value, so it cannot recover a vertex the recent-vertex ring has already
// evicted; a helper that re-loads a stored SXY register has the address and does.
void NativePgxp_GteLoadSXY(int reg, const void *src, u32 value);
void NativePgxp_LoadTriangle(const void *a, const void *b, const void *c, u32 sxy0, u32 sxy1, u32 sxy2);
// NCLIP from the precise SXY0..SXY2; returns 0 when any of them is unknown.
int NativePgxp_GteNclip(u32 sxy0, u32 sxy1, u32 sxy2, s64 *out);

// Memory side: `dst` is the address of a packed SXY word, or of a primitive's x
// field, and `value` the packed SXY being stored there.
void NativePgxp_StoreGteSXY(const void *dst, int reg, u32 value);
void NativePgxp_CopyXY(const void *dst, const void *src, u32 value);
// Bind by value alone, for the game code that writes an MFC2 result straight
// into a packet without routing it through a register store.
void NativePgxp_BindWrittenXY(const void *dst, u32 value);

// HUD and menu drawing never goes through the GTE, so it must not bind its own
// screen coordinates to a world vertex that happens to share the same integer.
void NativePgxp_SetWorldPhase(int active);

// Loading a vector register drops its exact value, so set the precise input after
// the MTC2s that load the vertex.
void NativePgxp_GteInvalidateInput(int reg);

// GPU side.
int NativePgxp_Lookup(const void *addr, u32 value, NativePgxpVertex *out);

void NativePgxp_EndFrame(void);

#endif
