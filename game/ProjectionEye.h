#pragma once

static inline void ProjectionEye_FromRows(double eye[4], const float rows[3][4])
{
	// Cofactors of the world-to-eye matrix give the camera in homogeneous
	// coordinates, including the orientation of a reflected view.
	for (int i = 0; i < 4; i++)
	{
		const int a = i == 0 ? 1 : 0;
		const int b = i < 2 ? 2 : 1;
		const int c = i < 3 ? 3 : 2;
		const double minor =
		    rows[0][a] * ((double)rows[1][b] * rows[2][c] - (double)rows[1][c] * rows[2][b]) -
		    rows[0][b] * ((double)rows[1][a] * rows[2][c] - (double)rows[1][c] * rows[2][a]) +
		    rows[0][c] * ((double)rows[1][a] * rows[2][b] - (double)rows[1][b] * rows[2][a]);
		eye[i] = i % 2 ? minor : -minor;
	}
}
