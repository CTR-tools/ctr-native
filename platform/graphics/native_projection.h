#pragma once

#include <platform/native_projection.h>

typedef struct
{
	NativeProjectionVertex vertex;
	b32 valid;
} NativeProjectionRegister;

typedef struct
{
	s16 vector[3];
	b32 valid;
	float precise[3];
} NativeProjectionInput;

typedef struct
{
	NativeProjectionRegister fifo[3];
	NativeProjectionInput inputs[3];
	NativeProjectionInput result;
	double rotation[3][9], translation[3][3];
	bool rotationValid[3], translationValid[3];
} NativeProjectionState;

static NativeProjectionState s_projection;
static NativeProjectionState s_confirmedProjection;

void NativeProjection_SaveView(void)
{
	s_confirmedProjection = s_projection;
}

void NativeProjection_RestoreView(void)
{
	s_projection = s_confirmedProjection;
}

void NativeProjection_Reset(void)
{
	memset(&s_projection, 0, sizeof(s_projection));
}

void NativeProjection_SetMvmvaResult(const double *precise, s16 ir1, s16 ir2, s16 ir3)
{
	s_projection.result.vector[0] = ir1;
	s_projection.result.vector[1] = ir2;
	s_projection.result.vector[2] = ir3;
	s_projection.result.precise[0] = (float)precise[0];
	s_projection.result.precise[1] = (float)precise[1];
	s_projection.result.precise[2] = (float)precise[2];
	s_projection.result.valid = 1;
}

int NativeProjection_GetMvmvaResult(const s16 *ir, float *out)
{
	if (!s_projection.result.valid || (s_projection.result.vector[0] != ir[0]) || (s_projection.result.vector[1] != ir[1]) ||
	    (s_projection.result.vector[2] != ir[2]))
	{
		return 0;
	}

	out[0] = s_projection.result.precise[0];
	out[1] = s_projection.result.precise[1];
	out[2] = s_projection.result.precise[2];
	return 1;
}

void NativeProjection_SetInput(int slot, const s16 *vector, const float *precise)
{
	if ((slot < 0) || (slot >= 3))
	{
		return;
	}

	NativeProjectionInput *input = &s_projection.inputs[slot];

	input->vector[0] = vector[0];
	input->vector[1] = vector[1];
	input->vector[2] = vector[2];
	input->precise[0] = precise[0];
	input->precise[1] = precise[1];
	input->precise[2] = precise[2];
	input->valid = 1;
}

int NativeProjection_GetInput(int slot, s16 vx, s16 vy, s16 vz, double *out)
{
	if ((slot < 0) || (slot >= 3))
	{
		return 0;
	}

	const NativeProjectionInput *input = &s_projection.inputs[slot];

	// The integers are the check: any MTC2 that overwrote the register, and so
	// dropped its exact value, makes these disagree.
	if (!input->valid || (input->vector[0] != vx) || (input->vector[1] != vy) || (input->vector[2] != vz))
	{
		return 0;
	}

	out[0] = input->precise[0];
	out[1] = input->precise[1];
	out[2] = input->precise[2];
	return 1;
}

internal NativeProjectionRegister *NativeProjection_FifoRegister(int reg)
{
	// SXYP (15) reads back as SXY2.
	return &s_projection.fifo[(reg >= 14) ? 2 : (reg - 12)];
}

internal const NativeProjectionVertex *NativeProjection_FifoMatch(int reg, u32 value)
{
	const NativeProjectionRegister *fifoReg = NativeProjection_FifoRegister(reg);

	return (fifoReg->valid && (fifoReg->vertex.value == value)) ? &fifoReg->vertex : NULL;
}

void NativeProjection_InvalidateInput(int reg)
{
	if ((reg >= 0) && (reg <= 5))
	{
		s_projection.inputs[reg >> 1].valid = 0;
	}
}

NativeProjectionVertex NativeProjection_Read(int slot)
{
	return s_projection.fifo[slot].vertex;
}

void NativeProjection_ProjectAt(int slot, float x, float y, float w, u32 value)
{
	s_projection.fifo[slot].vertex = (NativeProjectionVertex){x, y, w, value};
	s_projection.fifo[slot].valid = 1;
}

void NativeProjection_Project(float x, float y, float w, u32 value)
{
	s_projection.fifo[0] = s_projection.fifo[1];
	s_projection.fifo[1] = s_projection.fifo[2];
	NativeProjection_ProjectAt(2, x, y, w, value);
}

CTR_SSE_MATH int NativeProjection_Nclip(u32 sxy0, u32 sxy1, u32 sxy2, s64 *out)
{
	const NativeProjectionVertex *v0 = NativeProjection_FifoMatch(12, sxy0);
	const NativeProjectionVertex *v1 = NativeProjection_FifoMatch(13, sxy1);
	const NativeProjectionVertex *v2 = NativeProjection_FifoMatch(14, sxy2);

	if ((v0 == NULL) || (v1 == NULL) || (v2 == NULL))
	{
		return 0;
	}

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
	*out = nclip >= INT32_MIN && nclip <= INT32_MAX ? (s32)nclip : (s64)nclip;
	return 1;
}

// Banks 0..2 load rotation and 4..6 load translation. CTC2 invalidates
// each half independently, including mixed-bank MVMVA instructions.
void NativeProjection_LoadBank(int bank, const double *rotation, const double *translation)
{
	const unsigned i = bank & 3;
	if (i >= 3)
	{
		return;
	}
	if (bank < 4)
	{
		s_projection.rotationValid[i] = rotation != NULL;
		if (rotation)
		{
			memcpy(s_projection.rotation[i], rotation, sizeof(s_projection.rotation[i]));
		}
	}
	else
	{
		s_projection.translationValid[i] = translation != NULL;
		if (translation)
		{
			memcpy(s_projection.translation[i], translation, sizeof(s_projection.translation[i]));
		}
	}
}

void NativeProjection_InvalidateTransform(int reg)
{
	for (int i = 0; i < 3; i++)
	{
		if (reg >= i * 8 && reg < i * 8 + 5)
		{
			s_projection.rotationValid[i] = 0;
		}
		if (reg >= i * 8 + 5 && reg < i * 8 + 8)
		{
			s_projection.translationValid[i] = 0;
		}
	}
}

CTR_SSE_MATH int NativeProjection_TransformPrecise(int mx, int cv, const double *input, double *result)
{
	if ((mx >= 3) || (cv >= 3) || !s_projection.rotationValid[mx] || !s_projection.translationValid[cv])
	{
		return 0;
	}

	const double *rotation = s_projection.rotation[mx];
	const double *translation = s_projection.translation[cv];
	for (int row = 0; row < 3; row++)
	{
		const double *r = &rotation[row * 3];

		result[row] = r[0] * input[0] + r[1] * input[1] + r[2] * input[2] + translation[row] * 4096.0;
	}

	return 1;
}

CTR_SSE_MATH void NativeProjection_Transform(int mx, int cv, const double *rotation, const double *translation, const double *input, double *result)
{
	for (int row = 0; row < 3; row++)
	{
		// Fall back to the retail matrix whenever the game has overwritten the
		// bank since the shadow was taken.
		const double *r = (mx < 3 && s_projection.rotationValid[mx]) ? &s_projection.rotation[mx][row * 3] : &rotation[row * 3];
		const double t = (cv < 3 && s_projection.translationValid[cv]) ? s_projection.translation[cv][row] : translation[row];

		result[row] = r[0] * input[0] + r[1] * input[1] + r[2] * input[2] + t * 4096.0;
	}
}

void NativeProjection_CameraRotation(const float *angles, double *rotation)
{
	const double radians = 6.28318530717958647692 / 4096.0;
	const double sx = sin(angles[0] * radians), cx = cos(angles[0] * radians);
	const double sy = sin(angles[1] * radians), cy = cos(angles[1] * radians);
	const double sz = sin(angles[2] * radians), cz = cos(angles[2] * radians);
	// ConvertRotToMatrix composes Ry * Rx * Rz.
	const double camera[9] = {cy * cz + sy * sx * sz, -cy * sz + sy * sx * cz, sy * cx, cx * sz, cx * cz, -sx,
	                          -sy * cz + cy * sx * sz, sy * sz + cy * sx * cz, cy * cx};

	memcpy(rotation, camera, sizeof(camera));
}

void NativeProjection_ModelViewTranslation(const double *view, const s32 *position, const s16 *fraction,
                                     const s16 *camera, const float *preciseCamera, double *translation)
{
	double relative[3];

	for (int col = 0; col < 3; col++)
	{
		// QueueDraw writes the integer camera-relative position to IR1..IR3,
		// which sign-extend only the low 16 bits, so the integer input has to be
		// wrapped before the camera's residual is added back.
		relative[col] = (s16)((u32)position[col] - (u32)(s32)camera[col]);
		relative[col] += (double)fraction[col] / 4096.0;
		relative[col] -= (double)preciseCamera[col] - camera[col];
	}

	for (int row = 0; row < 3; row++)
	{
		translation[row] = 0.0;
		for (int col = 0; col < 3; col++)
		{
			translation[row] += view[row * 3 + col] * relative[col] / 4096.0;
		}
		// The view-position MVMVA saturates IR before the near/DRAW_HUGE scaling.
		translation[row] = translation[row] < -32768.0 ? -32768.0 : (translation[row] > 32767.0 ? 32767.0 : translation[row]);
	}
}
