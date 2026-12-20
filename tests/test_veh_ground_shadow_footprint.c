#include <shared/ctr_test.h>
#include <common.h>
#include "game/Vehicle/VehCommon.h"
#include <model_footprint.h>

NativeConfig g_config;
struct sData sdata_static;

#include "platform/native_pgxp.c"
#include "platform/native_gte_core.c"
#include "platform/native_inline_c.c"

// What VehGroundShadow.c provides to the footprint code it includes.
enum { VEH_GROUND_SHADOW_OT_MAX = 0x3ff };
typedef u16 VehGroundShadowHalfword CTR_MAY_ALIAS;
#define VehGroundShadow_LoadTransMatrix(vector) gte_SetTransVector(vector)
#define VehGroundShadow_LoadRotMatrix(matrix)   gte_SetRotMatrix(matrix)

enum
{
	TEST_PROJECTION_DISTANCE = 1000,
	TEST_OT_SIZE = 0x400,
	TEST_PRIM_WORDS = 2048,
	TEST_FOOTPRINT_ROWS = MODEL_FOOTPRINT_MAX_ROWS,
	TEST_TRIANGLES = 4 * (TEST_FOOTPRINT_ROWS - 1),
	TEST_TRIANGLE_WORDS = 10,
	// Height above the ground, in 1/256 units, from which no shadow is cast.
	TEST_TOO_HIGH = 0x10000,
};

static bool s_hasFootprint;
static int s_links;

bool LOAD_GetModelFootprint(const struct Model *model, struct ModelFootprint *out)
{
	(void)model;
	if (!s_hasFootprint) { return false; }
	out->count = TEST_FOOTPRINT_ROWS;
	for (int row = 0; row < TEST_FOOTPRINT_ROWS; row++)
	{
		out->left[row] = -20;
		out->right[row] = 20;
		out->forward[row] = (s16)(row * 4 - 50);
	}
	return true;
}

int VehPhysForce_ScaleValue(const struct Driver *driver, int value)
{
	(void)driver;
	return value;
}

static void VehPhysForce_BuildAxisAngle(MATRIX *m, s16 *normVec, s32 angle, bool direct)
{
	(void)direct;
	(void)normVec;
	(void)angle;
	memset(m, 0, sizeof(*m));
	m->m[0][0] = m->m[1][1] = m->m[2][2] = 0x1000;
}

u32 NativeGpuLinks_FromHostPointerAt(const void *pointer, const char *file, int line, const char *function)
{
	(void)pointer;
	(void)file;
	(void)line;
	(void)function;
	return (u32)++s_links;
}

#include "game/Vehicle/VehGroundShadowFootprint.c"

static struct GameTracker s_tracker;
static struct DB s_back;
static struct Driver s_driver;
static struct Instance s_inst;
static struct Model s_model;
static u32 s_prims[TEST_PRIM_WORDS];
static u32 s_ot[TEST_OT_SIZE];

static struct VehGroundShadowFootprint Setup(int distance)
{
	memset(&s_driver, 0, sizeof(s_driver));
	memset(s_prims, 0, sizeof(s_prims));
	memset(s_ot, 0, sizeof(s_ot));
	s_driver.instSelf = &s_inst;
	s_inst.model = &s_model;
	s_driver.posCurr.y = 0;
	s_driver.quadBlockHeight = 0;
	s_back.primMem.guardEnd = s_prims + TEST_PRIM_WORDS;
	s_tracker.backBuffer = &s_back;
	sdata->gGT = &s_tracker;
	s_links = 0;
	s_hasFootprint = true;
	MATRIX view = {0};
	view.m[0][0] = view.m[1][1] = view.m[2][2] = 0x1000;
	static const struct PushBuffer pb = {.distanceToScreen_PREV = TEST_PROJECTION_DISTANCE};
	static MATRIX storedView;
	storedView = view;
	gte_SetGeomScreen(TEST_PROJECTION_DISTANCE);
	gte_SetGeomOffset(0, 0);
	static const u32 texture[4] = {0x00001020, 0x00402030, 0x00004050, 0x00006070};
	return (struct VehGroundShadowFootprint){.driver = &s_driver, .x = 0, .y = 0, .z = (s16)distance, .color = 0x00404040,
	                                         .depthBias = 0, .texture = texture, .ot = s_ot, .view = &storedView, .memory = &s_back.primMem, .pb = &pb};
}

static void TestHelpers(void)
{
	CTR_TEST_SECTION("footprint colours and texels");
	CTR_TEST_CHECK_EQ(VehGroundShadow_ScaleColor(0x00806040, 50), 0x00403020u, "each channel is scaled by the percentage");
	CTR_TEST_CHECK_EQ(VehGroundShadow_ScaleColor(0x00ffffff, 0), 0u, "zero percent is black, as at the shadow's edges");
	CTR_TEST_CHECK_EQ(VehGroundShadow_ScaleColor(0x00123456, 100), 0x00123456u, "a hundred percent keeps the colour");
	const u32 texture[4] = {0x00001020, 0x00402030, 0x00004050, 0x00006070};
	// Corners (0x20,0x10), (0x30,0x20), (0x50,0x40), (0,0): the centre is (0x28,0x1c), the shared corner (0x30,0x20).
	CTR_TEST_CHECK_EQ(VehGroundShadow_FootprintTexel(texture), 0x00001f2eu, "the texel sits between the shared corner and the texture's centre");
}

static void TestDraw(void)
{
	CTR_TEST_SECTION("the footprint shadow draws from the model's outline");
	struct VehGroundShadowFootprint draw = Setup(TEST_PROJECTION_DISTANCE);
	u32 *cursor = s_prims;
	CTR_TEST_CHECK(VehGroundShadow_DrawFootprint(&draw, &cursor) && cursor == s_prims + TEST_TRIANGLES * TEST_TRIANGLE_WORDS,
	               "a kart on the ground gets four triangles for each strip between the outline's rows");
	CTR_TEST_CHECK(s_links == TEST_TRIANGLES && (s_prims[0] & 0xff000000u) != 0 &&
	                   (s_prims[1] & 0xff000000u) == VEH_GROUND_SHADOW_FOOTPRINT_CODE_GT3_SEMI,
	               "every triangle is a semi-transparent Gouraud primitive linked into the ordering table");

	g_config.renderer = RENDERER_NATIVE;
	draw = Setup(TEST_PROJECTION_DISTANCE);
	cursor = s_prims;
	CTR_TEST_CHECK(VehGroundShadow_DrawFootprint(&draw, &cursor) && cursor == s_prims + TEST_TRIANGLES * (NATIVE_CLIPPED_WORDS + 1),
	               "native footprint reserves a full command per triangle");
	struct NativeClippedFace face;
	memcpy(&face, s_prims, sizeof(face));
	CTR_TEST_CHECK(face.geometry.points[0].w > 0 && face.geometry.code == (NATIVE_CLIPPED_FACE | NATIVE_CLIPPED_TRIANGLE | NATIVE_QUAD_BLEND),
	               "native footprint preserves depth and subtractive blending");
	g_config.renderer = RENDERER_CLASSIC;
	draw = Setup(TEST_PROJECTION_DISTANCE);
	s_hasFootprint = false;
	cursor = s_prims;
	CTR_TEST_CHECK(!VehGroundShadow_DrawFootprint(&draw, &cursor) && cursor == s_prims,
	               "a model without an outline draws nothing and asks for the retail shadow");

	draw = Setup(TEST_PROJECTION_DISTANCE);
	s_driver.posCurr.y = TEST_TOO_HIGH;
	cursor = s_prims;
	CTR_TEST_CHECK(VehGroundShadow_DrawFootprint(&draw, &cursor) && cursor == s_prims,
	               "a kart too high above the ground casts no shadow, and no retail one either");

	draw = Setup(0);
	cursor = s_prims;
	CTR_TEST_CHECK(VehGroundShadow_DrawFootprint(&draw, &cursor) && cursor == s_prims,
	               "a kart behind the camera draws nothing");

	draw = Setup(TEST_PROJECTION_DISTANCE);
	s_back.primMem.guardEnd = s_prims + TEST_TRIANGLES * TEST_TRIANGLE_WORDS - 1;
	cursor = s_prims;
	CTR_TEST_CHECK(VehGroundShadow_DrawFootprint(&draw, &cursor) && cursor == s_prims && s_links == 0,
	               "a full primitive buffer stops the shadow before it is linked");
}

int main(void)
{
	TestHelpers();
	TestDraw();
	return CtrTest_Summary();
}

#include <platform/native_prim.c>
