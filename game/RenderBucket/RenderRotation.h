#pragma once

#include <common.h>
#include <math.h>

struct RenderRotation
{
	double q[4]; // x, y, z, w
	double scale[3];
};

static inline bool RenderRotation_Read(const MATRIX *matrix, struct RenderRotation *out)
{
	// Some effects bake scale and a mirrored X axis into the model matrix.
	double m[3][3];
	for (int col = 0; col < 3; col++)
	{
		double lengthSquared = 0;
		for (int row = 0; row < 3; row++)
		{
			const double value = matrix->m[row][col];
			lengthSquared += value * value;
		}
		if (lengthSquared == 0)
		{
			return false;
		}
		out->scale[col] = sqrt(lengthSquared);
		for (int row = 0; row < 3; row++)
		{
			m[row][col] = matrix->m[row][col] / out->scale[col];
		}
	}

	// Allow fixed-point rounding, but do not turn an intentional shear into a rotation.
	const double maxAxisDot = 0.01;
	for (int i = 0; i < 3; i++)
	{
		const int j = (i + 1) % 3;
		const double dot = m[0][i] * m[0][j] + m[1][i] * m[1][j] + m[2][i] * m[2][j];
		if (fabs(dot) > maxAxisDot)
		{
			return false;
		}
	}
	const double determinant = m[0][0] * (m[1][1] * m[2][2] - m[2][1] * m[1][2])
	                         - m[1][0] * (m[0][1] * m[2][2] - m[2][1] * m[0][2])
	                         + m[2][0] * (m[0][1] * m[1][2] - m[1][1] * m[0][2]);
	if (determinant < 0)
	{
		out->scale[0] = -out->scale[0];
		for (int row = 0; row < 3; row++)
		{
			m[row][0] = -m[row][0];
		}
	}

	double *q = out->q;
	const double trace = m[0][0] + m[1][1] + m[2][2];
	if (trace > 0)
	{
		q[3] = 1 + trace;
		q[0] = m[2][1] - m[1][2];
		q[1] = m[0][2] - m[2][0];
		q[2] = m[1][0] - m[0][1];
	}
	else
	{
		// Near a half turn the scalar component vanishes. Use the dominant axis.
		int i = m[0][0] >= m[1][1] ? 0 : 1;
		if (m[2][2] > m[i][i])
		{
			i = 2;
		}
		const int j = (i + 1) % 3;
		const int k = (i + 2) % 3;
		q[i] = 1 + m[i][i] - m[j][j] - m[k][k];
		q[j] = m[i][j] + m[j][i];
		q[k] = m[i][k] + m[k][i];
		q[3] = m[k][j] - m[j][k];
	}
	const double norm = sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
	for (int i = 0; i < 4; i++)
	{
		q[i] /= norm;
	}
	return true;
}

// The destination starts as the previous pose. Preserve it for discontinuities.
static inline void RenderRotation_Sample(MATRIX *result, const MATRIX *from, const MATRIX *to, int phase)
{
	if (memcmp(from->m, to->m, sizeof(from->m)) == 0)
	{
		return;
	}
	struct RenderRotation a, b;
	if (!RenderRotation_Read(from, &a) || !RenderRotation_Read(to, &b) || a.scale[0] * b.scale[0] < 0)
	{
		return;
	}

	double dot = 0;
	for (int i = 0; i < 4; i++)
	{
		dot += a.q[i] * b.q[i];
	}
	const double t = (double)phase / FP_ONE;
	double left = 1 - t, right = t;
	// At small angles normalized linear interpolation avoids division by sin(0).
	const double linearThreshold = 0.9995;
	if (fabs(dot) < linearThreshold)
	{
		const double angle = acos(fabs(dot));
		left = sin(left * angle);
		right = sin(right * angle);
	}
	if (dot < 0)
	{
		right = -right;
	}
	double q[4], normSquared = 0;
	for (int i = 0; i < 4; i++)
	{
		q[i] = left * a.q[i] + right * b.q[i];
		normSquared += q[i] * q[i];
	}

	const double factor = 2 / normSquared;
	for (int i = 0; i < 3; i++)
	{
		const int j = (i + 1) % 3;
		const int k = (i + 2) % 3;
		const double scale = a.scale[i] + (b.scale[i] - a.scale[i]) * t;
		const double column[3] = {
			1 - factor * (q[j] * q[j] + q[k] * q[k]),
			factor * (q[i] * q[j] + q[3] * q[k]),
			factor * (q[i] * q[k] - q[3] * q[j]),
		};
		for (int n = 0; n < 3; n++)
		{
			const long value = lround(column[n] * scale);
			result->m[(i + n) % 3][i] = value < INT16_MIN ? INT16_MIN : value > INT16_MAX ? INT16_MAX : (s16)value;
		}
	}
}
