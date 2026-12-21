#include <shared/ctr_test.h>
#include <common.h>
#include <math.h>

NativeConfig g_config;
struct sData sdata_static;
struct Data data;

#include "platform/native_pgxp.c"
#include "platform/native_gte_core.c"
#include "platform/native_inline_c.c"
#include "game/widescreen.c"
#include "game/MATH/MATH_7_MatrixStubs.c"
#include "game/CameraView.c"
#include "game/PushBuffer.c"
#include <platform/native_memtrack.h>
#include "game/RenderLevel/RenderLists.c"

const struct NativeTrackRegistry *NativeTrackLibrary_Current(void) { return NULL; }
const struct NativeTrackMetadata *NativeTrackRegistry_Get(const struct NativeTrackRegistry *registry, int levelID)
{
	(void)registry;
	(void)levelID;
	return NULL;
}
int NativeTrackLibrary_TrackRomLod(const struct NativeTrackMetadata *track) { (void)track; return 0; }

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

static u8 s_scratchpad[CTR_SCRATCHPAD_SIZE];

// Populate the packed first quadrant used by the game matrix routines.
static void InitTrigTable(void)
{
	for (int i = 0; i < ANG_HALF_PI; i++)
	{
		const double angle = i * 6.283185307179586 / ANG_TWO_PI;
		data.trigApprox[i].sin = (s16)lround(sin(angle) * FP_ONE);
		data.trigApprox[i].cos = (s16)lround(cos(angle) * FP_ONE);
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
	PushBuffer_SetUIProjection(&pb);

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

static void TestCameraViews(void)
{
	static struct GameTracker game;
	struct PushBuffer *source = &game.pushBuffer[0];
	struct PushBuffer target = {0};
	u32 ot = 0;
	target.ptrOT = &ot;
	game.numPlyrCurrGame = 2;
	PushBuffer_Init(source, 0, 2);
	PushBuffer_Init(&game.pushBuffer[1], 1, 2);
	game.pushBuffer[1].pos.z = -321;
	source->pos = (SVec3){10, -20, 100};
	source->rot.y = ANG_TWO_PI - 32;
	g_config.aspectRatio = 0;
	CameraView_PrepareTick(&game);
	const struct CameraView from = CameraView_Capture(source);
	source->pos = (SVec3){110, 40, 300};
	source->rot.y = 32;
	source->distanceToScreen_PREV = 192;
	CameraView_PrepareTick(&game);
	const struct CameraView to = CameraView_Capture(source);
	const struct PushBuffer saved = *source;
	CameraView_Rebuild(&target, 0, &from, &to, &game, FP_ONE / 2);
	CTR_TEST_CHECK(target.pos.x == 60 && target.pos.y == 10 && target.pos.z == 200, "midpoint in world coordinates");
	CTR_TEST_CHECK_EQ(target.rot.y, 0, "heading crosses zero on the short arc");
	CTR_TEST_CHECK_EQ(target.distanceToScreen_PREV, 224, "zoom uses the same phase");
	CTR_TEST_CHECK_EQ(target.matrix_ViewProj.t[0], -60, "projection follows the moving camera");
	CTR_TEST_CHECK_EQ(target.frustumReferencePoint.z, 312, "visibility reference uses sampled distance");
	CTR_TEST_CHECK(memcmp(&source->bbox, &target.bbox, sizeof(target.bbox)) != 0, "visibility bounds move with the camera");
	CTR_TEST_CHECK(target.ptrOT == &ot, "target retains its own ordering table");
	CTR_TEST_CHECK_EQ(PushBuffer_GetFrustumSavedCameraZ(), -321, "presentation preserves the last logical viewport Z");
	CTR_TEST_CHECK(memcmp(source, &saved, sizeof(saved)) == 0, "sampling leaves the original push buffer intact");
	CameraView_Rebuild(&target, 0, &from, &to, &game, FP_ONE + 1);
	CTR_TEST_CHECK(memcmp(&source->matrix_ViewProj, &target.matrix_ViewProj, sizeof(MATRIX)) == 0, "endpoint reproduces the projection");
	CTR_TEST_CHECK(memcmp(source->frustumPlanes, target.frustumPlanes, sizeof(target.frustumPlanes)) == 0, "endpoint reproduces culling planes");
	game.gameMode1 = PAUSE_ALL;
	CameraView_Rebuild(&target, 0, &from, &to, &game, FP_ONE / 2);
	CTR_TEST_CHECK_EQ(target.pos.z, 100, "pause holds the starting pose");
	game.gameMode1 = 0;
	CameraView_Rebuild(&target, 0, NULL, &to, &game, 0);
	CTR_TEST_CHECK_EQ(target.pos.z, 300, "a camera cut takes the new pose");
	const struct CameraView second = CameraView_Capture(&game.pushBuffer[1]);
	CameraView_Rebuild(&target, 0, &to, &second, &game, FP_ONE / 2);
	CTR_TEST_CHECK_EQ(target.pos.z, -321, "different viewports never blend");
}

static void TestIntegerCameraParity(void)
{
	static struct GameTracker game;
	game.numPlyrCurrGame = 1;
	struct PushBuffer *pb = &game.pushBuffer[0];
	PushBuffer_Init(pb, 0, 1);
	pb->pos = (SVec3){-3124, 176, 695};
	for (int angle = 0; angle < FP_ONE; angle += 257)
	{
		pb->rot = (SVec3){angle / 3, angle, -angle / 2};
		g_config.renderer = RENDERER_CLASSIC;
		CameraView_PrepareTick(&game);
		const struct PushBuffer classic = *pb;
		g_config.renderer = RENDERER_NATIVE;
		CameraView_PrepareTick(&game);
		CTR_TEST_CHECK(!memcmp(&classic.matrix_ViewProj, &pb->matrix_ViewProj, sizeof(pb->matrix_ViewProj)),
		               "camera rotation and translation preserve integer rounding");
		CTR_TEST_CHECK(!memcmp(classic.frustumPlanes, pb->frustumPlanes, sizeof(pb->frustumPlanes)),
		               "native visibility planes agree with the integer camera");
		CTR_TEST_CHECK(!memcmp(&classic.frustumReferencePoint, &pb->frustumReferencePoint, sizeof(pb->frustumReferencePoint)),
		               "camera reference point preserves integer visibility");
	}
}

static void TestDistantRidge(void)
{
	// Sunset Vista. Both outer rays meet the X limits before reaching the
	// ridge, while the middle of the view still extends past it.
	struct PushBuffer view = {0};
	PushBuffer_Init(&view, 0, 1);
	view.pos = (SVec3){2769, 28, 3385};
	view.rot = (SVec3){1940, 7, 0};
	view.distanceToScreen_PREV = 256;
	const struct BoundingBox ridge = {.min = {-1594, 11296, -30959}, .max = {824, 12620, -30518}};
	const struct CameraPose pose = CameraPose_FromVectors(&view.pos, &view.rot);
	g_config.aspectRatio = 1;
	g_config.increaseDrawDistance = true;
	PushBuffer_UpdateFrustum(&view, 0, &pose);
	CTR_TEST_CHECK(RenderLists_BoxPassesFrustum(&view, &ridge), "the distant ridge lies between the side planes");
	CTR_TEST_CHECK(RenderLists_BoxOverlapsPushBuffer(&ridge, &view.bbox), "the broad visibility test retains the ridge");
	g_config.increaseDrawDistance = false;
	g_config.aspectRatio = 0;
}

static void TestMovingFrustum(void)
{
	static struct GameTracker game;
	struct PushBuffer view = {0}, source = {0};
	PushBuffer_Init(&source, 0, 1);
	const struct BoundingBox box = {.min = {-16, -16, 496}, .max = {16, 16, 528}};
	source.pos.x = -1200;
	const struct CameraView left = CameraView_Capture(&source);
	source.pos.x = 1200;
	const struct CameraView right = CameraView_Capture(&source);
	CameraView_Rebuild(&view, 0, &left, &right, &game, 0);
	CTR_TEST_CHECK(!RenderLists_BoxPassesFrustum(&view, &box), "level box starts outside the view");
	CameraView_Rebuild(&view, 0, &left, &right, &game, FP_ONE / 2);
	CTR_TEST_CHECK(RenderLists_BoxPassesFrustum(&view, &box), "intermediate view finds geometry absent at both endpoints");
	CameraView_Rebuild(&view, 0, &left, &right, &game, FP_ONE);
	CTR_TEST_CHECK(!RenderLists_BoxPassesFrustum(&view, &box), "level box exits the moving view");
	if (g_config.renderer == RENDERER_NATIVE)
	{
		view.matrix_ViewProj = (MATRIX){.m = {{0}, {0}, {0, 0, FP_ONE}}, .t = {0, 0, 100}};
		const struct BoundingBox point = {.min = {0, 0, 37}, .max = {0, 0, 37}};
		CTR_TEST_CHECK_EQ(RenderLists_ProjectDistance(&view, &point), 137, "LOD uses the selected view");
		view.matrix_ViewProj.t[2] = -100;
		CTR_TEST_CHECK_EQ(RenderLists_ProjectDistance(&view, &point), 0, "LOD clamps negative depth");
	}
}

static void TestPreciseCamera(void)
{
	static struct GameTracker game;
	struct PushBuffer source = {0}, target = {0};
	PushBuffer_Init(&source, 0, 1);
	g_config.renderer = RENDERER_PGXP;
	const float start[] = {10.25f, 0, 0};
	const float end[] = {13.75f, 0, 0};
	source.pos.x = 10;
	NativePgxp_SetPosition(&source.pos, &source.pos.x, start);
	const struct CameraView from = CameraView_Capture(&source);
	source.pos.x = 13;
	NativePgxp_SetPosition(&source.pos, &source.pos.x, end);
	const struct CameraView to = CameraView_Capture(&source);
	NativePgxp_EndFrame();
	CameraView_Rebuild(&target, 0, &from, &to, &game, FP_ONE / 2);
	double rotation[9], translation[3];
	const MATRIX *vp = &target.matrix_ViewProj;
	NativePgxp_GetTransform(vp, &vp->m[0][0], vp->t, rotation, translation);
	CTR_TEST_CHECK_EQ(target.pos.x, 11, "integer interpolation keeps fixed-point rounding");
	CTR_TEST_CHECK(fabs(translation[0] + 12.0) < 0.0001, "PGXP retains precise endpoints across generations");
	NativePgxp_EndFrame();
	const struct CameraProjection *projection = CameraView_Projection(&target);
	CTR_TEST_CHECK(projection && !CameraView_Projection(&source) && fabs(projection->translation[0] + 12.0) < 0.0001,
	               "the sampled view retains its projection after the shadow generation ends");
}

static void TestNativeUIProjection(void)
{
	static struct GameTracker game;
	struct PushBuffer *ui = &game.pushBuffer_UI;
	game.numPlyrCurrGame = 1;
	PushBuffer_Init(ui, 0, 1);
	PushBuffer_Init(&game.pushBuffer[0], 0, 1);
	ui->rot.x = ANG_PI;
	g_config.renderer = RENDERER_NATIVE;
	g_config.aspectRatio = 0;
	PushBuffer_SetUIProjection(ui);
	const struct CameraProjection *projection = CameraView_UIProjection();
	CTR_TEST_CHECK(projection && projection->source == ui && projection->pose.rotation.x == ANG_PI,
	               "native HUD keeps its own inverted camera");
	const double scale = projection->rotation[0];
	NativePgxp_EndFrame();
	CameraView_PrepareTick(&game);
	CTR_TEST_CHECK(CameraView_UIProjection() == projection && projection->rotation[0] == scale &&
	               CameraView_Projection(&game.pushBuffer[0]) != projection,
	               "rebuilding the world camera preserves the HUD lens");
	g_config.aspectRatio = 1;
	PushBuffer_SetUIProjection(ui);
	CTR_TEST_CHECK(CameraView_UIProjection()->rotation[0] != scale, "aspect changes refresh the native HUD lens");
	g_config.renderer = RENDERER_CLASSIC;
	PushBuffer_SetUIProjection(ui);
	CTR_TEST_CHECK(!CameraView_UIProjection(), "classic UI retires the native projection");
	g_config.aspectRatio = 0;
}

static void TestNativeDriverTransition(void)
{
	static struct GameTracker game;
	struct PushBuffer *view = &game.pushBuffer[0], sample = {0};
	const SVec3 start = {.x = 10}, angles = {0};
	g_config.renderer = RENDERER_NATIVE;
	game.numPlyrCurrGame = 1;
	PushBuffer_Init(view, 0, 1);
	view->pos.x = 13;
	CameraView_TransitionDriver(&game, view, &start, &angles, FP_ONE / 2);
	NativePgxp_EndFrame();
	CameraView_PrepareTick(&game);
	const struct CameraView from = CameraView_Capture(view);
	CTR_TEST_CHECK(from.pose.position.x == 11 && from.pose.precisePosition[0] == 11.5f,
	               "native transition retains the fractional camera position without PGXP");
	CameraView_PrepareTick(&game);
	const struct CameraView to = CameraView_Capture(view);
	CTR_TEST_CHECK(to.pose.precisePosition[0] == 11, "transition precision expires after one tick");
	CameraView_Rebuild(&sample, 0, &from, &to, &game, FP_ONE / 2);
	CTR_TEST_CHECK(CameraView_Capture(&sample).pose.precisePosition[0] == 11.25f,
	               "native sampling uses the captured fractional endpoint");
}

static void TestSplitProjections(void)
{
	static struct GameTracker game;
	struct PushBuffer sample[len(game.pushBuffer)] = {0};
	g_config.renderer = RENDERER_NATIVE;
	for (int players = (int)len(game.pushBuffer); players > 0; players--)
	{
		game.numPlyrCurrGame = players;
		for (int i = 0; i < players; i++)
		{
			PushBuffer_Init(&game.pushBuffer[i], i, players);
			game.pushBuffer[i].pos.z = 100 * (i + 1);
		}
		CameraView_PrepareTick(&game);
		for (int i = 0; i < players; i++)
		{
			struct PushBuffer *view = &game.pushBuffer[i];
			const struct CameraProjection *projection = CameraView_Projection(view);
			CTR_TEST_CHECK(projection && projection->pose.precisePosition[2] == view->pos.z, "every confirmed camera retains its own position");
			CTR_TEST_CHECK(!CameraView_Projection(&sample[i]), "new tick retires sampled projections");
		}
		for (int i = 0; i < players; i++)
		{
			struct CameraView from = CameraView_Capture(&game.pushBuffer[i]);
			struct CameraView to = from;
			to.pose.position.z += 20;
			to.pose.precisePosition[2] += 20;
			CameraView_Rebuild(&sample[i], i, &from, &to, &game, FP_ONE / 2);
		}
		for (int i = 0; i < (int)len(sample); i++)
		{
			const struct CameraProjection *projection = CameraView_Projection(&sample[i]);
			CTR_TEST_CHECK(i < players ? projection && projection->pose.precisePosition[2] == game.pushBuffer[i].pos.z + 10 : !projection,
			               "only active interpolated cameras have a current projection");
			CTR_TEST_CHECK(!CameraView_Projection(&game.pushBuffer[i]), "sampling retires the confirmed camera set");
		}
	}
	NativePgxp_EndFrame();
}

int main(void)
{
	gCTRNativeScratchpadBase = s_scratchpad;
	g_config.aspectRatio = 0;
	InitTrigTable();
	TestCircleStaysRound();
	CTR_TEST_SECTION("camera samples and world visibility");
	TestCameraViews();
	g_config.renderer = RENDERER_CLASSIC;
	TestMovingFrustum();
	g_config.renderer = RENDERER_NATIVE;
	TestMovingFrustum();
	TestPreciseCamera();
	TestNativeUIProjection();
	TestNativeDriverTransition();
	TestSplitProjections();
	TestIntegerCameraParity();
	TestDistantRidge();
	return CtrTest_Summary();
}
