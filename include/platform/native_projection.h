#pragma once

#include <macros.h>

void NativeProjection_SaveView(void);
void NativeProjection_RestoreView(void);
void NativeProjection_Reset(void);
void NativeProjection_LoadTransform(const void *key, const s16 *rotation, const s32 *translation, int bank);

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
} NativeProjectionVertex;

// GTE input vectors V0..V2. Set after the MTC2s that load the vertex.
void NativeProjection_SetInput(int slot, const s16 *vector, const float *precise);
int NativeProjection_GetInput(int slot, s16 vx, s16 vy, s16 vz, double *out);

// Exact MAC1..MAC3 of the last MVMVA, matched against the IR1..IR3 it produced.
// The clip record projects through LLV0BK, so its transformed vertex has to come
// from somewhere: the game keeps only the saturated integers.
void NativeProjection_SetMvmvaResult(const double *precise, s16 ir1, s16 ir2, s16 ir3);
int NativeProjection_GetMvmvaResult(const s16 *ir, float *out);

// GTE side: mirror of the SXY0..SXY2 FIFO.
NativeProjectionVertex NativeProjection_Read(int slot);
void NativeProjection_ProjectAt(int slot, float x, float y, float w, u32 value);
void NativeProjection_Project(float x, float y, float w, u32 value);
// NCLIP from the precise SXY0..SXY2; returns 0 when any of them is unknown.
int NativeProjection_Nclip(u32 sxy0, u32 sxy1, u32 sxy2, s64 *out);

// Loading a vector register drops its exact value, so set the precise input after
// the MTC2s that load the vertex.
void NativeProjection_InvalidateInput(int reg);

void NativeProjection_LoadBank(int bank, const double *rotation, const double *translation);
void NativeProjection_InvalidateTransform(int reg);
// Same as NativeProjection_Transform when both banks hold precise values. Returns 0, leaving
// the result untouched, when the retail registers have to be passed instead.
int NativeProjection_TransformPrecise(int mx, int cv, const double *input, double *result);
void NativeProjection_Transform(int mx, int cv, const double *rotation, const double *translation, const double *input, double *result);

// Camera rotation matrix in Q12 from float angles, before ConvertRotToMatrix
// rounds it.
void NativeProjection_CameraRotation(const float *angles, double *rotation);
// Matrix->view translation, following the GTE's signed input and IR saturation.
void NativeProjection_ModelViewTranslation(const double *view, const s32 *position, const s16 *fraction,
                                     const s16 *camera, const float *preciseCamera, double *translation);

static inline s64 NativeProjection_Area(const NativeProjectionVertex *v0, const NativeProjectionVertex *v1, const NativeProjectionVertex *v2)
{
	// Same winding test as NCLIP, on the positions the GPU will draw. A sliver
	// that rounds to zero or negative area on the integer grid can still cover
	// pixels at its precise position, and culling it leaves a hole.
	double nclip = ((double)v0->x * v1->y) + ((double)v1->x * v2->y) + ((double)v2->x * v0->y) - ((double)v0->x * v2->y) - ((double)v1->x * v0->y) -
	               ((double)v2->x * v1->y);

	// Keep small fractional areas from truncating to zero, as DuckStation does.
	const double nclipAbs = (nclip < 0.0) ? -nclip : nclip;
	if ((nclipAbs > 0.1) && (nclipAbs < 1.0))
	{
		nclip += (nclip < 0.0) ? -1.0 : 1.0;
	}

	// The guarded screen normally fits a signed 32-bit area. Avoid an x87
	// conversion to 64 bits on that path, retaining wide MAC0 input at the edges.
	return nclip >= INT32_MIN && nclip <= INT32_MAX ? (s32)nclip : (s64)nclip;
}
