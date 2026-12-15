#include <shared/ctr_test.h>
#include <common.h>
#include <math.h>

NativeConfig g_config;
struct sData sdata_static;

#include "platform/native_pgxp.c"
#include "platform/native_gte_core.c"
#include "platform/native_inline_c.c"
#include "game/widescreen.c"
#include "game/PushBuffer.c"

// Draw-environment and primitive emission belong to other PushBuffer paths; the
// view-projection setup under test never reaches them.
void AddPrim(void *ot, void *primitive)
{
	(void)ot;
	(void)primitive;
}

void SetDrawEnv(DR_ENV *primitive, DRAWENV *drawEnv)
{
	(void)primitive;
	(void)drawEnv;
}

int SquareRoot0_stub(int value)
{
	return (int)sqrt((double)value);
}

static u8 s_scratchpad[0x1000];

// Identity camera rotation: the measurement only needs the aspect-dependent
// scale terms, not the trigonometry of a particular camera angle.
void ConvertRotToMatrix(MATRIX *m, const SVec3 *rot)
{
	(void)rot;
	for (int row = 0; row < 3; row++)
	{
		for (int column = 0; column < 3; column++)
		{
			m->m[row][column] = (row == column) ? 0x1000 : 0;
		}
		m->t[row] = 0;
	}
}

// Presented frame aspect, mirroring NativeRenderer's aspect table.
static void PresentedAspect(int aspectRatio, double *width, double *height)
{
	switch (aspectRatio)
	{
		case 1: *width = 16; *height = 9; break;
		case 2: *width = 16; *height = 10; break;
		case 3: *width = 64; *height = 27; break;
		default: *width = 4; *height = 3; break;
	}
}

static double RowNorm(const MATRIX *matrix, int row)
{
	double sum = 0;
	for (int column = 0; column < 3; column++)
	{
		double value = matrix->m[row][column];
		sum += value * value;
	}
	return sqrt(sum);
}

// Pixels per unit of a camera-aligned circle: a round object keeps this ratio
// at 1 when the presented frame has the aspect it was projected for.
static double CircleRatio(int aspectRatio)
{
	struct PushBuffer pb = {0};
	pb.rect.w = 0x200;
	pb.rect.h = 0xf0;
	g_config.aspectRatio = aspectRatio;
	PushBuffer_SetMatrixVP(&pb);

	double frameWidth;
	double frameHeight;
	PresentedAspect(aspectRatio, &frameWidth, &frameHeight);

	double xScale = RowNorm(&pb.matrix_ViewProj, 0);
	double yScale = RowNorm(&pb.matrix_ViewProj, 1);
	return (xScale / yScale) * (frameWidth / frameHeight);
}

static void TestCircleStaysRound(void)
{
	CTR_TEST_SECTION("a camera-aligned circle keeps its shape at every aspect ratio");
	const double reference = CircleRatio(0);
	for (int aspect = 1; aspect < 4; aspect++)
	{
		const double ratio = CircleRatio(aspect);
		const double deviation = fabs(ratio / reference - 1.0);
		// Expected deviation is zero; the tolerance covers the fixed-point rounding of the
		// Q12 scale multiplications.
		CTR_TEST_CHECK(deviation < 0.01, "the widened view keeps X and Y scale proportional to the presented frame");
	}
}

u8 *gCTRNativeScratchpadBase;

int main(void)
{
	gCTRNativeScratchpadBase = s_scratchpad;
	g_config.aspectRatio = 0;
	TestCircleStaysRound();
	return CtrTest_Summary();
}
