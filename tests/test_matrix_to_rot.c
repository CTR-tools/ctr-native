#include <shared/ctr_test.h>
#include <common.h>

struct sData sdata_static;
static u32 s_radicand;
static int s_magnitude;
static int s_calls;
static int s_arguments[3][2];

#include <game/CTR/CTR_Matrix.c>

s32 MATH_FastSqrt(u32 value, s32 shift)
{
	s_radicand = value;
	CTR_TEST_CHECK_EQ(shift, 24, "Euler extraction requests Q12 square roots");
	return s_magnitude * (1 << FRACTIONAL_BITS);
}

int ratan2(int y, int x)
{
	CTR_TEST_CHECK(s_calls < 3, "Euler extraction resolves at most three angles");
	s_arguments[s_calls][0] = y;
	s_arguments[s_calls][1] = x;
	s_calls++;
	return y - x;
}

int main(void)
{
	const u8 initial[] = {0, 1, 2, 0};
	const u8 nextAxes[] = {1, 2, 0, 1};
	memcpy(sdata->matrixToRotInitialAxis, initial, sizeof(initial));
	memcpy(sdata->matrixToRotNextAxis, nextAxes, sizeof(nextAxes));
	MATRIX matrix = {.m = {{11, 12, 13}, {21, 22, 23}, {31, 32, 33}}};
	CTR_TEST_SECTION("all Euler orders preserve regular and singular axis selection");
	for (u32 flags = 0; flags < 32; flags++)
	{
		const int axis = initial[flags >> 3];
		const int negate = (flags & 4) != 0;
		const int next = nextAxes[axis + negate];
		const int last = nextAxes[axis + !negate];
		const b32 repeated = (flags & 2) != 0;
		for (int magnitude = 16; magnitude <= 17; magnitude++)
		{
			s_magnitude = magnitude;
			s_calls = 0;
			SVECTOR rot;
			CTR_MatrixToRot(&rot, &matrix, flags);
			const int y = repeated ? magnitude : -matrix.m[last][axis];
			const int x = repeated ? matrix.m[axis][axis] : magnitude;
			CTR_TEST_CHECK(s_arguments[0][0] == y && s_arguments[0][1] == x, "middle angle uses the selected axis and magnitude");
			const int firstY = magnitude < 17 ? -matrix.m[next][last] : repeated ? matrix.m[axis][next] : matrix.m[last][next];
			const int firstX = magnitude < 17 ? matrix.m[next][next] : repeated ? matrix.m[axis][last] : matrix.m[last][last];
			int firstAngle = firstY - firstX;
			int lastAngle = magnitude < 17 ? 0 : matrix.m[next][axis] - (repeated ? -matrix.m[last][axis] : matrix.m[axis][axis]);
			const int sign = negate ? -1 : 1;
			CTR_TEST_CHECK_EQ(rot.vx, sign * ((flags & 1) != 0 ? lastAngle : firstAngle), "X applies negation and optional axis swap");
			CTR_TEST_CHECK_EQ(rot.vy, sign * (y - x), "Y applies the requested negation");
			CTR_TEST_CHECK_EQ(rot.vz, sign * ((flags & 1) != 0 ? firstAngle : lastAngle), "Z is resolved or zeroed at the singularity");
			CTR_TEST_CHECK_EQ(rot.pad, (s16)flags, "the original order flags remain in pad");
			CTR_TEST_CHECK_EQ(s_calls, magnitude < 17 ? 2 : 3, "singular extraction omits the unresolved angle");
		}
	}
	CTR_TEST_SECTION("full signed-halfword squares have an unsigned sum");
	matrix.m[0][0] = -32768;
	matrix.m[1][0] = -32768;
	s_calls = 0;
	SVECTOR rot;
	CTR_MatrixToRot(&rot, &matrix, 0);
	CTR_TEST_CHECK_EQ(s_radicand, 0x80000000u, "the squared magnitude retains bit 31 without signed addition overflow");
	return CtrTest_Summary();
}
