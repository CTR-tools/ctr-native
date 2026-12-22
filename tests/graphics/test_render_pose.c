#include <shared/ctr_test.h>
#include <game/RenderBucket/RenderPoseCache.h>
#include <game/RenderBucket/RenderFace.h>
#include <game/RenderBucket/RenderFaceOrder.h>
#include <game/MAIN/SceneRenderer.h>

#include <game/RenderBucket/RenderHistory.c>

struct CameraView CameraView_Capture(const struct PushBuffer *source)
{
	return (struct CameraView){.cameraID = source->cameraID, .pose.position = source->pos};
}

void AddPrim(void *slot, void *prim)
{
	*(u32 *)prim = *(u32 *)slot;
	*(u32 *)slot = (u32)prim;
}

static void TestFaceOrder(void)
{
	CTR_TEST_SECTION("Model faces sharing a depth slot");
	struct RenderFaceOrder order = {0};
	u32 slot = 1, other = 2, near, far, tie, adjacent;
	const u32 depth = 300 * (FP_ONE / 3);
	RenderFaceOrder_Queue(&order, &slot, &far, depth + FP_ONE / 3);
	RenderFaceOrder_Queue(&order, &other, &adjacent, depth + (1u << FACE_OT_SHIFT));
	RenderFaceOrder_Queue(&order, &slot, &near, depth);
	RenderFaceOrder_Queue(&order, &slot, &tie, depth + FP_ONE / 3);
	RenderFaceOrder_Flush(&order);
	CTR_TEST_CHECK(slot == (u32)&tie && tie == (u32)&far && far == (u32)&near && near == 1,
	               "far faces are drawn first and equal depths retain prepend order");
	CTR_TEST_CHECK(other == (u32)&adjacent && adjacent == 2, "independent slots keep their continuations");
	u32 faces[FACE_FINE_COUNT + 1];
	slot = 0;
	for (size_t i = 0; i < len(faces); i++)
	{
		RenderFaceOrder_Queue(&order, &slot, &faces[i], depth);
	}
	RenderFaceOrder_Flush(&order);
	CTR_TEST_CHECK(slot == (u32)&faces[FACE_FINE_COUNT] && faces[FACE_FINE_COUNT] == (u32)&faces[FACE_FINE_COUNT - 1] && !faces[0],
	               "reuse and growth preserve ties without linking the previous model");
	RenderFaceOrder_Release(&order);

	CTR_TEST_SECTION("Native depth-tested faces precede blended faces within one slot");
	SceneOrder_Begin(&slot, 1);
	const u32 step = FP_ONE / 3;
	RenderFaceOrder_Queue(&order, &slot, &near, depth);
	SceneOrder_PrependOpaque(&slot, &faces[0]);
	RenderFaceOrder_Queue(&order, &slot, &far, depth + step);
	SceneOrder_PrependOpaque(&slot, &faces[1]);
	RenderFaceOrder_Queue(&order, &slot, &tie, depth + step);
	RenderFaceOrder_Flush(&order);
	u32 *expected[] = {&faces[1], &faces[0], &tie, &far, &near};
	for (size_t i = 0; i < len(expected); i++)
	{
		CTR_TEST_CHECK(SceneOrder_Command(&slot) == expected[i], "opaque prepend, then far-to-near blends with stable OT ties");
		if (!slot)
		{
			break;
		}
		slot = sceneOrder.entries[slot - 1].previous;
	}
	CTR_TEST_CHECK(!slot, "all faces occur exactly once");
	CTR_TEST_SECTION("Close faces retain fine ordering at saturated GPU depth");
	CTR_TEST_CHECK(!RenderFaceOrder_CanUseDepth(5, 0.25f) && !RenderFaceOrder_CanUseDepth(8, 0.25f) &&
	               RenderFaceOrder_CanUseDepth(9, 0.25f), "scaled slot lower bound must exceed the shader clamp");
	RenderFaceOrder_Queue(&order, &slot, &far, 184 * FP_ONE);
	RenderFaceOrder_Queue(&order, &slot, &near, 168 * FP_ONE);
	RenderFaceOrder_Flush(&order);
	CTR_TEST_CHECK(SceneOrder_Command(&slot) == &far && SceneOrder_Command(&sceneOrder.entries[slot - 1].previous) == &near,
	               "world depths 46 and 42 share one slot but draw far first");

	CTR_TEST_SECTION("Dense mixed model slot with a late quad");
	SceneOrder_Begin(&slot, 1);
	u32 opaque[2 * FACE_FINE_COUNT], blends[2 * FACE_FINE_COUNT], wheel;
	for (size_t i = 0; i < len(opaque); i++)
	{
		SceneOrder_PrependOpaque(&slot, &opaque[i]);
		const unsigned bin = FACE_FINE_COUNT - 1 - i % FACE_FINE_COUNT;
		RenderFaceOrder_Queue(&order, &slot, &blends[i], bin << (FACE_OT_SHIFT - FACE_FINE_BITS));
	}
	RenderFaceOrder_Flush(&order);
	SceneOrder_InsertByDepth(&slot, &wheel, FACE_FINE_COUNT - 1);
	CTR_TEST_CHECK(sceneOrder.entries[slot - 1].depthOrTail == -1, "opaque head links directly to the tail");
	for (size_t i = len(opaque); i && slot; i--)
	{
		CTR_TEST_CHECK(SceneOrder_Command(&slot) == &opaque[i - 1], "opaque prefix stays intact");
		slot = sceneOrder.entries[slot - 1].previous;
	}
	CTR_TEST_CHECK(slot && SceneOrder_Command(&slot) == &wheel, "late quad precedes equal-depth blends");
	for (size_t i = 0; i < len(blends) && slot; i++)
	{
		slot = sceneOrder.entries[slot - 1].previous;
		const size_t index = i / 2 + (i % 2 ? 0 : FACE_FINE_COUNT);
		CTR_TEST_CHECK(slot && SceneOrder_Command(&slot) == &blends[index], "descending blend depth and prepend ties");
	}
	CTR_TEST_CHECK(slot && !sceneOrder.entries[slot - 1].previous, "dense chain ends exactly once");
	RenderFaceOrder_Release(&order);
	SceneOrder_Shutdown();
}

static void TestWaterMotion(void)
{
	struct LevVertex vertices[2] = {0};
	struct mesh_info mesh = {.numVertex = 2, .ptrVertexArray = vertices};
	struct WaterMotion motion = {0};
	WaterMotion_Begin(&motion, &mesh, 1);
	WaterMotion_Record(&motion, vertices + 2);
	WaterMotion_Record(&motion, vertices);
	vertices[0].pos.x = 20;
	vertices[0].color_hi[0] = 100;
	vertices[1].pos.y = 42;
	struct mesh_info view = WaterMotion_Sample(&motion, &mesh, FP_ONE / 2);
	CTR_TEST_CHECK(view.ptrVertexArray[0].pos.x == 10 && view.ptrVertexArray[0].color_hi[0] == 50, "waves and color share a phase");
	view = WaterMotion_Sample(&motion, &mesh, FP_ONE / 4);
	CTR_TEST_CHECK(view.ptrVertexArray[0].pos.x == 5 && view.ptrVertexArray[1].pos.y == 42, "sampling is independent of the last draw");
	CTR_TEST_CHECK(vertices[0].pos.x == 20 && vertices[0].color_hi[0] == 100, "collision mesh remains canonical");
	WaterMotion_Begin(&motion, &mesh, 1);
	WaterMotion_Record(&motion, vertices + 1);
	vertices[1].pos.y = 62;
	view = WaterMotion_Sample(&motion, &mesh, FP_ONE / 2);
	CTR_TEST_CHECK(view.ptrVertexArray[0].pos.x == 20 && view.ptrVertexArray[1].pos.y == 52,
	               "a vertex leaving visibility returns to its last confirmed position");
	struct LevVertex replacement[2] = {0};
	mesh.ptrVertexArray = replacement;
	WaterMotion_Begin(&motion, &mesh, 1);
	WaterMotion_Record(&motion, replacement + 1);
	view = WaterMotion_Sample(&motion, &mesh, FP_ONE / 2);
	CTR_TEST_CHECK(!view.ptrVertexArray[0].pos.x, "a replaced vertex array rebuilds the static snapshot");
	WaterMotion_Begin(&motion, &mesh, 0);
	CTR_TEST_CHECK(WaterMotion_Sample(&motion, &mesh, FP_ONE / 2).ptrVertexArray == replacement, "dry tracks reuse the mesh");
	WaterMotion_Reset(&motion);
}

static void TestSceneRenderer(void)
{
	CTR_TEST_SECTION("One renderer selection covers confirmed and sampled models");
	static struct GameTracker game;
	game.numPlyrCurrGame = 1;
	game.gameMode1 = ARCADE_MODE;
	struct SceneRenderer route = SceneRenderer_Select(&game, RENDERER_NATIVE);
	CTR_TEST_CHECK(route.nativeWorld && route.nativeModels && SceneRenderer_DepthModel(&route, &game, game.pushBuffer, 0),
	               "single-player world models share the native route");
	CTR_TEST_CHECK(!SceneRenderer_DepthModel(&route, &game, &game.pushBuffer_UI, 0) &&
	               !SceneRenderer_DepthModel(&route, &game, game.pushBuffer, SCREENSPACE_INSTANCE),
	               "HUD and screen instances keep their own projection");
	game.gameMode1 = MAIN_MENU;
	game.numPlyrCurrGame = 4;
	CTR_TEST_CHECK(route.nativeWorld, "a transition cannot change an existing sample");
	route = SceneRenderer_Select(&game, RENDERER_NATIVE);
	CTR_TEST_CHECK(route.nativeModels && !route.nativeWorld, "title trophy retains its title projection");
	CTR_TEST_CHECK(SceneRenderer_DepthModel(&route, &game, game.pushBuffer, 0), "projected menu models retain depth testing");
	game.gameMode1 = ADVENTURE_ARENA;
	game.numPlyrCurrGame = 1;
	route = SceneRenderer_Select(&game, RENDERER_NATIVE);
	CTR_TEST_CHECK(route.nativeModels && route.nativeWorld, "hub world models use native transforms");
	for (int players = 2; players <= 4; players++)
	{
		game.numPlyrCurrGame = players;
		route = SceneRenderer_Select(&game, RENDERER_NATIVE);
		CTR_TEST_CHECK(route.nativeModels && route.nativeWorld, "split models and tracks use the native world route");
		for (int i = 0; i < (int)len(game.pushBuffer); i++)
		{
			CTR_TEST_CHECK(SceneRenderer_DepthModel(&route, &game, &game.pushBuffer[i], 0) == (i < players),
			               "each active player owns a world view");
		}
		CTR_TEST_CHECK(!SceneRenderer_DepthModel(&route, &game, &game.pushBuffer_UI, 0) &&
		               !SceneRenderer_DepthModel(&route, &game, &game.pushBuffer[players - 1], SCREENSPACE_INSTANCE),
		               "split HUD retains its own projection");
		for (int mode = RENDERER_CLASSIC; mode <= RENDERER_PGXP; mode++)
		{
			route = SceneRenderer_Select(&game, mode);
			CTR_TEST_CHECK(!route.nativeModels && !route.nativeWorld, "compatibility split routes stay independent");
			CTR_TEST_CHECK(!SceneRenderer_DepthModel(&route, &game, game.pushBuffer, 0), "compatibility models retain their projection");
		}
	}
}

static void TestModelFace(void)
{
	const struct RenderBucketPackedVertex a = {CTR_PackS16Pair(-4, 2), 7};
	const struct RenderBucketPackedVertex b = {CTR_PackS16Pair(-1, 2), 8};
	const struct RenderBucketPackedVertex c = {CTR_PackS16Pair(-4, 7), 9};
	// (b-a) x (c-a) = (-5, -6, 15).
	const double eye[4] = {1, 3, 5, 2};
	CTR_TEST_CHECK(RenderFace_Area(eye, a, b, c) == 174, "homogeneous face orientation");
	CTR_TEST_CHECK(RenderFace_Area(eye, b, a, c) == -174, "reversed winding");
	CTR_TEST_CHECK(RenderFace_Area(eye, a, a, c) == 0, "degenerate triangle");
	const double onPlane[4] = {-4, 2, 7, 1};
	CTR_TEST_CHECK(RenderFace_Area(onPlane, a, b, c) == 0, "eye in triangle plane");

	const struct RenderBucketPackedVertex lo = {CTR_PackS16Pair(INT16_MIN, INT16_MIN), (u16)INT16_MIN};
	const struct RenderBucketPackedVertex right = {CTR_PackS16Pair(INT16_MAX, INT16_MIN), (u16)INT16_MIN};
	const struct RenderBucketPackedVertex top = {CTR_PackS16Pair(INT16_MIN, INT16_MAX), (u16)INT16_MIN};
	const double parallel[4] = {0, 0, -1, 0};
	CTR_TEST_CHECK(RenderFace_Area(parallel, lo, right, top) == 65535.0 * 65535.0, "wide edges retain their sign");

	// Cross the fast-path boundary on either side of the signed range.
	const struct RenderBucketPackedVertex origin = {0};
	CTR_TEST_CHECK(RenderFace_Area(parallel, origin, lo, top) == -2147450880.0, "largest negative signed edge determinant");
	const struct RenderBucketPackedVertex shift = {CTR_PackS16Pair(1, 0), 0};
	CTR_TEST_CHECK(RenderFace_Area(parallel, shift, lo, top) == -32769.0 * 65535.0, "edge below INT16_MIN");
	const struct RenderBucketPackedVertex negative = {CTR_PackS16Pair(-1, 0), 0};
	const struct RenderBucketPackedVertex upper = {CTR_PackS16Pair(INT16_MAX, INT16_MAX), 0};
	CTR_TEST_CHECK(RenderFace_Area(parallel, negative, right, upper) == 32768.0 * 65535.0, "edge above INT16_MAX");

	MATRIX matrix = {0};
	CTR_TEST_CHECK(RenderFace_BoundPixel(-1, 256, 256, 512) == 255, "negative fractional bounds round down");
	CTR_TEST_CHECK(RenderFace_BoundPixel(1, 256, 256, 0) == 257, "eye-plane bounds stay finite");
	CTR_TEST_CHECK(RenderFace_BoundPixel(INT32_MAX, 256, 256, 1) == INT16_MAX, "large bounds cannot wrap");
	CTR_TEST_CHECK(RenderFace_Fade(0x102030, 0x12345670, FP_ONE) == 0x674523, "instance fade uses packed target channels");
	CTR_TEST_CHECK(RenderFace_Fade(0x030507, 0, FP_ONE / 2) == 0x010203, "negative fade deltas round down");
	CTR_TEST_CHECK(RenderFace_Fade(0, 0x0ffffff0, 2 * FP_ONE) == 0xffffff, "overbright channels saturate");
	const NativeProjectionVertex left = {.x = 10, .y = 4, .w = 2};
	const NativeProjectionVertex rightEdge = {.x = 30, .y = 12, .w = 6};
	const NativeProjectionVertex crossing = RenderFace_Intersection(left, rightEdge, -1, 1);
	const NativeProjectionVertex backwards = RenderFace_Intersection(rightEdge, left, 1, -1);
	CTR_TEST_CHECK(crossing.x == 25 && crossing.y == 10 && crossing.w == 4, "split preserves perspective");
	CTR_TEST_CHECK(crossing.x == backwards.x && crossing.y == backwards.y && crossing.w == backwards.w,
	               "opposite edge traversal shares the same split point");
	CTR_TEST_CHECK(RenderFace_Intersection(left, rightEdge, 0, 3).x == left.x, "preserve a corner on the plane");
	struct RenderBucketPackedVertex corner = {CTR_PackS16Pair(-4, 7), 12};
	struct RenderBucketPackedVertex reflected = RenderFace_Reflect(corner, -2);
	CTR_TEST_CHECK((s16)(reflected.xy >> 16) == -11 && RenderFace_Reflect(reflected, -2).xy == corner.xy,
	               "reflection about an offset plane is reversible");
	const MATRIX rotation = {.m = {{0, -FP_ONE, 0}, {FP_ONE, 0, 0}, {0, 0, FP_ONE}}, .t = {100, 100, 100}};
	MATRIX scaled = {.t = {10, 20, 30}};
	RenderMatrix_Scale(&scaled, &rotation, FP_ONE / 2, -FP_ONE, 2 * FP_ONE);
	CTR_TEST_CHECK(scaled.m[0][1] == FP_ONE && scaled.m[1][0] == FP_ONE / 2 && scaled.m[2][2] == 2 * FP_ONE,
	               "model scale applies to columns");
	RenderMatrix_Compose(&scaled, &rotation, &scaled);
	CTR_TEST_CHECK(scaled.m[0][0] == -FP_ONE / 2 && scaled.m[1][1] == FP_ONE && scaled.m[2][2] == 2 * FP_ONE &&
	               scaled.t[0] == 10 && scaled.t[1] == 20 && scaled.t[2] == 30, "view composition preserves translation in place");
	const s16 row[3] = {INT16_MIN, INT16_MIN, INT16_MIN};
	CTR_TEST_CHECK(RenderMatrix_Dot(row, INT16_MIN, INT16_MIN, INT16_MIN) == INT16_MAX &&
	               RenderMatrix_Dot(row, INT16_MAX, INT16_MAX, INT16_MAX) == INT16_MIN, "matrix products saturate after accumulation");
	CTR_TEST_CHECK(RenderMatrix_Component(-1) == -1, "negative fractional components round down");
	for (int z = MODEL_FAR_DEPTH - MODEL_COORD_SCALE; z <= MODEL_FAR_DEPTH; z += MODEL_COORD_SCALE)
	{
		for (int huge = 0; huge <= 1; huge++)
		{
			const u32 flags = huge ? DRAW_HUGE : 0;
			const int modelZ = RenderMatrix_ModelTranslation(z, RenderMatrix_ModelShift(z), flags);
			CTR_TEST_CHECK(modelZ * RenderMatrix_DepthScale(z, flags) == z, "near and far models share track depth units");
		}
	}
	struct RenderBucketPackedVertex rotated = RenderFace_RotateSplit(&rotation, corner);
	CTR_TEST_CHECK(rotated.xy == CTR_PackS16Pair(-7, -4) && rotated.z == 12, "split rotation excludes camera translation");
	matrix.t[2] = 128;
	matrix.m[0][0] = FP_ONE;
	const struct RenderBucketPackedVertex point = {CTR_PackS16Pair(2, 0), 0};
	NativeProjectionVertex p = RenderFace_Project(&matrix, NULL, point, 512, 216, 256);
	CTR_TEST_CHECK(p.x == 260 && p.y == 108 && p.w == 128, "screen model uses its own viewport");
	struct NativeModelProjection view = {.active = true, .translation = {0.25, 0, 128}};
	p = RenderFace_Project(&matrix, &view, point, 512, 216, 256);
	CTR_TEST_CHECK(p.x == 256.5f && p.w == 128, "screen model preserves fractional translation");
	view.translation[2] = 0;
	CTR_TEST_CHECK(!RenderFace_Project(&matrix, &view, point, 512, 216, 256).w, "reject the eye plane");
	matrix.m[2][0] = 1;
	matrix.t[2] = 100;
	CTR_TEST_CHECK(RenderFace_Depth(&matrix, a) == 99, "negative fractional depth rounds down");
	matrix.m[2][0] = matrix.m[2][1] = matrix.m[2][2] = INT16_MIN;
	CTR_TEST_CHECK(RenderFace_Depth(&matrix, lo) == UINT16_MAX, "saturate a depth sum beyond INT32_MAX");
	matrix.t[2] = INT32_MIN;
	CTR_TEST_CHECK(RenderFace_Depth(&matrix, lo) == 0, "reject a point behind the camera");
}

static void TestPoseCache(void)
{
	CTR_TEST_SECTION("Decoded vertices belong to one tick and one animation pose");
	struct RenderPoseCache cache = {0};
	struct ModelFrame frames[2] = {0};
	struct RenderPoseKey key = {.current = &frames[0], .next = &frames[1], .commands = 4, .deltas = 8, .blend = FP_ONE / 2};
	struct RenderPoseSlot *slot = RenderPoseCache_Find(&cache, key);
	for (u32 i = 0; i < 130; i++)
	{
		CTR_TEST_CHECK(RenderPoseCache_Store(slot, i, (struct RenderBucketPackedVertex){i, i + 1}), "grow pose storage");
	}
	CTR_TEST_CHECK(!RenderPoseCache_Find(&cache, key)->ready, "an interrupted draw cannot publish a partial pose");
	slot->ready = true;
	struct RenderPoseSlot *same = RenderPoseCache_Find(&cache, key);
	CTR_TEST_CHECK(same->ready && same->vertices[0].z == 1 && same->vertices[129].xy == 129, "another instance reuses the full pose");
	const struct RenderPoseKey original = key;
	key.blend++;
	slot = RenderPoseCache_Find(&cache, key);
	CTR_TEST_CHECK(!slot->ready && slot != same, "a different animation fraction needs its own vertices");
	CTR_TEST_CHECK(RenderPoseCache_Store(slot, 0, (struct RenderBucketPackedVertex){7, 8}), "store a colliding pose");
	slot->ready = true;
	CTR_TEST_CHECK(RenderPoseCache_Find(&cache, original) == same && same->ready && same->vertices[0].z == 1,
	               "a second view can still find the original pose after a collision");
	CTR_TEST_CHECK(RenderPoseCache_Find(&cache, key) == slot && slot->ready && slot->vertices[0].z == 8,
	               "a colliding pose is reusable with its own vertices");
	key.next = NULL;
	slot = RenderPoseCache_Find(&cache, key);
	CTR_TEST_CHECK(!slot->ready, "a different frame pair needs new vertices");
	slot->ready = true;
	key.deltas++;
	slot = RenderPoseCache_Find(&cache, key);
	CTR_TEST_CHECK(!slot->ready, "a different compression table needs new vertices");
	slot->ready = true;
	key.blend++;
	struct RenderPoseSlot *replacement = RenderPoseCache_Find(&cache, key);
	CTR_TEST_CHECK(!replacement->ready && replacement == same, "a full probe range evicts the first entry without publishing stale vertices");
	replacement->ready = true;
	RenderPoseCache_BeginTick(&cache);
	CTR_TEST_CHECK(!same->ready && !slot->ready, "tick boundaries retire all colliding poses");
	CTR_TEST_CHECK(!RenderPoseCache_Find(&cache, key)->ready, "recycled model addresses cannot survive a tick boundary");
	RenderPoseCache_Release(&cache);
	CTR_TEST_CHECK(!same->vertices && !same->capacity, "release retires pose storage");
}

static void TestHistory(void)
{
	static struct GameTracker game;
	struct Model models[2] = {0};
	struct
	{
		struct Instance inst;
		struct InstDrawPerPlayer view[2];
	} pool[2] = {0};
	struct Instance *inst = &pool[1].inst;
	inst->model = models;
	game.JitPools.instance = (struct JitPool){.maxItems = 2, .itemSize = sizeof(pool[0]), .ptrPoolData = pool};
	game.numPlyrCurrGame = 2;
	struct Instance *effect = &pool[0].inst;
	effect->idpp[0].instFlags = DRAW_SUCCESSFUL | DRAW_BILLBOARD;
	effect->idpp[1].instFlags = DRAW_SUCCESSFUL;
	inst->idpp[0].instFlags = DRAW_SUCCESSFUL;
	inst->idpp[0].otRangeNormal = 123;
	inst->idpp[0].depthOffset[0] = 4;
	inst->idpp[0].depthOffset[1] = 12;
	inst->idpp[1].otRangeNormal = 456;
	RenderHistory_CopyRange(effect, inst, game.numPlyrCurrGame);
	CTR_TEST_CHECK(effect->idpp[0].instFlags == (DRAW_SUCCESSFUL | DRAW_BILLBOARD) &&
	               effect->idpp[0].otRangeNormal == 123 && effect->idpp[0].depthOffset[0] == 4 &&
	               effect->idpp[0].depthOffset[1] == 12, "an explosion inherits its shockwave depth without losing its draw mode");
	CTR_TEST_CHECK(!(effect->idpp[1].instFlags & DRAW_SUCCESSFUL) && effect->idpp[1].otRangeNormal == 456,
	               "a culled shockwave suppresses only its own view");
	inst->idpp[1].instFlags = DRAW_SUCCESSFUL;
	RenderHistory_CopyRange(effect, inst, game.numPlyrCurrGame);
	CTR_TEST_CHECK(!(effect->idpp[1].instFlags & DRAW_SUCCESSFUL), "a visible owner cannot revive a culled explosion");
	game.pushBuffer[1].pos.x = 40;
	RenderHistory_Begin(&game);
	CTR_TEST_CHECK(!RenderHistory_Find((struct Instance *)pool[0].view), "reject interior addresses");
	CTR_TEST_CHECK(!RenderHistory_Find((struct Instance *)(pool + 2)), "reject one past the pool");
	struct RenderPose pose = RenderPose_Capture(inst), result;
	RenderHistory_Record(inst, &pose);
	pose.matrix.t[0] = 100;
	RenderHistory_Record(inst, &pose);
	CTR_TEST_CHECK(RenderHistory_Sample(&game, inst, 0, &result) && result.matrix.t[0] == 0, "secondary views reuse the first capture");
	game.frameTimer_MainFrame_ResetDB++;
	game.pushBuffer[1].pos.x = 90;
	RenderHistory_Begin(&game);
	CTR_TEST_CHECK(!RenderHistory_Sample(&game, inst, 0, &result), "no stale draw before capture");
	RenderHistory_Record(inst, &pose);
	CTR_TEST_CHECK(renderHistory.previous[1].pose.position.x == 40 && renderHistory.current[1].pose.position.x == 90, "camera samples stay per view");
	for (int i = 0; i <= 4; i++)
	{
		CTR_TEST_CHECK(RenderHistory_Sample(&game, inst, i * FP_ONE / 4, &result) && result.matrix.t[0] == i * 25, "repeatable pose samples");
	}
	CTR_TEST_CHECK_EQ(inst->matrix.t[0], 0, "sampling leaves live instance unchanged");
	RenderHistory_Forget(inst);
	CTR_TEST_CHECK(!RenderHistory_Sample(&game, inst, 0, &result), "death immediately invalidates a slot");
	pose.matrix.t[0] = 200;
	RenderHistory_Record(inst, &pose);
	CTR_TEST_CHECK(RenderHistory_Sample(&game, inst, 0, &result) && result.matrix.t[0] == 200, "same model and slot can respawn in the same tick");
	game.frameTimer_MainFrame_ResetDB += 2;
	RenderHistory_Begin(&game);
	pose.matrix.t[0] = 300;
	RenderHistory_Record(inst, &pose);
	CTR_TEST_CHECK(RenderHistory_Sample(&game, inst, 0, &result) && result.matrix.t[0] == 300, "missed tick breaks continuity");
	inst->model++;
	CTR_TEST_CHECK(!RenderHistory_Sample(&game, inst, 0, &result), "changed model rejects old pose");
	for (int i = 0; i < 2; i++)
	{
		game.cameraDC[1].flags ^= CAMERA_FLAG_REVERSE;
		game.cameraDC[1].flags |= CAMERA_FLAG_DIRECTION_CHANGED;
		RenderHistory_ObserveCamera(&game.cameraDC[1]);
		game.cameraDC[1].flags &= ~CAMERA_FLAG_DIRECTION_CHANGED;
		RenderHistory_ObserveCamera(&game.cameraDC[0]);
		game.frameTimer_MainFrame_ResetDB++;
		RenderHistory_Begin(&game);
		CTR_TEST_CHECK(!renderHistory.consecutive, "rear view switch cuts the camera");
		game.frameTimer_MainFrame_ResetDB++;
		RenderHistory_Begin(&game);
		CTR_TEST_CHECK(renderHistory.consecutive, "stable camera resumes interpolation");
	}
	game.cameraDC[0].flags = CAMERA_FLAG_DIRECTION_CHANGED;
	RenderHistory_ObserveCamera(&game.cameraDC[0]);
	game.frameTimer_MainFrame_ResetDB++;
	RenderHistory_Begin(&game);
	CTR_TEST_CHECK(!renderHistory.consecutive, "camera cut without reversing also breaks continuity");
	game.gameMode1 = GAME_CUTSCENE;
	game.frameTimer_MainFrame_ResetDB++;
	RenderHistory_Begin(&game);
	CTR_TEST_CHECK(!renderHistory.consecutive, "cutscene never inherits a gameplay pose");
	game.frameTimer_MainFrame_ResetDB++;
	RenderHistory_Begin(&game);
	CTR_TEST_CHECK(renderHistory.consecutive, "stable cutscene resumes interpolation");
	RenderHistory_Record(inst, &pose);
	RenderHistory_CameraCut();
	game.frameTimer_MainFrame_ResetDB++;
	RenderHistory_Begin(&game);
	pose.matrix.t[0] = 900;
	RenderHistory_Record(inst, &pose);
	CTR_TEST_CHECK(!renderHistory.consecutive && RenderHistory_Sample(&game, inst, FP_ONE / 2, &result) && result.matrix.t[0] == 900,
	               "skipping an animation cuts directly to the new pose without changing camera flags");
	game.frameTimer_MainFrame_ResetDB++;
	RenderHistory_Begin(&game);
	pose.matrix.t[0] = 1000;
	RenderHistory_Record(inst, &pose);
	CTR_TEST_CHECK(renderHistory.consecutive && RenderHistory_Sample(&game, inst, FP_ONE / 2, &result) && result.matrix.t[0] == 950,
	               "interpolation resumes from the post-skip pose on the next tick");
	game.levelID++;
	game.frameTimer_MainFrame_ResetDB++;
	RenderHistory_Begin(&game);
	CTR_TEST_CHECK(!renderHistory.consecutive, "a new level may reuse the same pool");
	game.gameMode1 = PAUSE_ALL;
	game.frameTimer_MainFrame_ResetDB++;
	RenderHistory_Begin(&game);
	CTR_TEST_CHECK(!renderHistory.consecutive, "pause cuts world history");
	inst->model->id = STATIC_BIG1;
	pose.flags = SCREENSPACE_INSTANCE;
	pose.matrix.t[0] = 10;
	pose.matrix.t[2] = 501;
	RenderHistory_Record(inst, &pose);
	game.frameTimer_MainFrame_ResetDB++;
	RenderHistory_Begin(&game);
	pose.matrix.t[0] = 21;
	pose.matrix.t[2] = 508;
	RenderHistory_Record(inst, &pose);
	CTR_TEST_CHECK(RenderHistory_Sample(&game, inst, FP_ONE / 2, &result) && result.matrix.t[0] == 15 &&
	               result.translationFraction[0] == FP_ONE / 2 && result.matrix.t[2] == 508 && !result.translationFraction[2],
	               "paused UI moves at subpixel precision without changing the rank glyph");
	pose.flags |= HIDE_MODEL;
	game.frameTimer_MainFrame_ResetDB++;
	RenderHistory_Begin(&game);
	RenderHistory_Record(inst, &pose);
	CTR_TEST_CHECK(RenderHistory_Sample(&game, inst, 0, &result) && (result.flags & HIDE_MODEL),
	               "a hidden profile icon disappears on every sample");
	game.gameMode1 = 0;
	game.frameTimer_MainFrame_ResetDB++;
	RenderHistory_Begin(&game);
	CTR_TEST_CHECK(!renderHistory.consecutive, "unpause starts fresh world history");
	CTR_TEST_SECTION("exhaust animation follows the kart across a model change");
	models[0].id = STATIC_TURBO_EFFECT7;
	models[1].id = STATIC_TURBO_EFFECT;
	effect->model = &models[0];
	effect->idpp[0].otRangeSecondary = 10;
	inst->idpp[0].otRangeSecondary = 20;
	inst->idpp[1].instFlags = PUSHBUFFER_EXISTS;
	effect->idpp[1].instFlags = DRAW_SUCCESSFUL;
	effect->idpp[1].otRangeNormal = 789;
	RenderHistory_CopyRange(effect, inst, 2);
	CTR_TEST_CHECK_EQ(effect->idpp[0].otRangeSecondary, 20, "flame inherits the second kart range");
	CTR_TEST_CHECK(effect->idpp[1].otRangeNormal == 789 && (effect->idpp[1].instFlags & DRAW_SUCCESSFUL),
	               "a detached kart view leaves the flame range and visibility alone");
	pose = RenderPose_Capture(effect);
	RenderHistory_Record(effect, &pose);
	game.frameTimer_MainFrame_ResetDB++;
	RenderHistory_Begin(&game);
	effect->model = &models[1];
	pose.matrix.t[0] = 80;
	pose.animFrame = 1;
	RenderHistory_Record(effect, &pose);
	CTR_TEST_CHECK(RenderHistory_Sample(&game, effect, FP_ONE / 2, &result) && result.matrix.t[0] == 40 &&
	               result.animFrame == 1 && !result.animPhase, "wrap from flame seven to zero interpolates position on the new mesh");
	game.frameTimer_MainFrame_ResetDB++;
	RenderHistory_Begin(&game);
	models[0].id = STATIC_BIG1;
	effect->model = &models[0];
	pose.matrix.t[0] = 120;
	RenderHistory_Record(effect, &pose);
	CTR_TEST_CHECK(RenderHistory_Sample(&game, effect, FP_ONE / 2, &result) && result.matrix.t[0] == 120,
	               "unrelated replacement models cannot inherit an exhaust pose");
	struct InstDrawPerPlayer views[2] = {{.instFlags = DRAW_SUCCESSFUL}, {0}};
	CTR_TEST_CHECK(!RenderHistory_Suppressed(true, &views[0]) && RenderHistory_Suppressed(true, &views[1]),
	               "invisible kart or follower stays visible only to its owner");
	CTR_TEST_CHECK(!RenderHistory_Suppressed(false, &views[1]), "camera culling is evaluated again for the sampled view");
	views[0].instFlags = 0;
	CTR_TEST_CHECK(RenderHistory_Suppressed(true, &views[0]), "flicker suppresses even the owner's view");
	RenderHistory_Reset();
}

static void TestFrameSelection(void)
{
	struct
	{
		struct ModelAnim anim;
		struct ModelFrame frames[4];
	} clip = {0};
	u32 delta = 0;
	clip.anim.ptrDeltaArray = &delta;
	clip.anim.frameSize = sizeof(struct ModelFrame);
	clip.anim.numFrames = 4;
	struct ModelAnim *clips[] = {NULL, &clip.anim};
	struct ModelHeader header = {.ptrAnimations = clips, .numAnimations = len(clips)};
	struct Instance inst = {.animIndex = 1, .animFrame = 2, .vertSplit = 73, .flags = ANIM_LOOP};
	struct RenderPose pose = RenderPose_Capture(&inst);
	struct RenderPoseFrames frames = RenderPose_Resolve(&pose, &header);
	CTR_TEST_CHECK(frames.current == &clip.frames[2] && !frames.next, "ordinary clip selects a single frame");
	CTR_TEST_CHECK(frames.deltaArray == (int)&delta && frames.lastTick == 3, "compression data and logical duration follow the selected clip");
	u32 flags = pose.flags;
	RenderPose_Advance(&inst, &pose, frames.lastTick, 0, 0, &flags);
	CTR_TEST_CHECK(inst.animFrame == 3 && !inst.vertSplit && !pose.vertSplit, "word update also clears the water split");
	CTR_TEST_CHECK(RenderPose_Resolve(&pose, &header).current == frames.current, "repeated selection retains the pre-step frame");
	CTR_TEST_CHECK_EQ(inst.animFrame, 3, "sampling does not advance the instance");
	clip.anim.numFrames = RENDER_POSE_HALF_STEPS | 7;
	pose = RenderPose_Capture(&inst);
	frames = RenderPose_Resolve(&pose, &header);
	CTR_TEST_CHECK(frames.current == &clip.frames[1] && frames.next == &clip.frames[2], "odd tick selects adjacent frames");
	CTR_TEST_CHECK_EQ(frames.lastTick, 6, "half steps use the logical last tick");
	pose.animFrame = 6;
	frames = RenderPose_Resolve(&pose, &header);
	CTR_TEST_CHECK(frames.current == &clip.frames[3] && !frames.next, "last even tick has no following blend");
	pose.animFrame = 10;
	CTR_TEST_CHECK(RenderPose_Resolve(&pose, &header).current == &clip.frames[3], "frame selection clamps at the last stored frame");
	clip.anim.numFrames = RENDER_POSE_HALF_STEPS;
	CTR_TEST_CHECK(!RenderPose_Resolve(&pose, &header).current, "empty half-step animation has no frame");
	pose.animIndex = 0;
	CTR_TEST_CHECK(!RenderPose_Resolve(&pose, &header).current, "sparse animation table");
	pose.animIndex = 2;
	CTR_TEST_CHECK(!RenderPose_Resolve(&pose, &header).current, "missing animation index");
	header.ptrAnimations = NULL;
	header.ptrFrameData = &clip.frames[0];
	header.unk3 = 42;
	frames = RenderPose_Resolve(&pose, &header);
	CTR_TEST_CHECK(frames.current == header.ptrFrameData && frames.deltaArray == 42 && frames.lastTick < 0, "static LOD ignores clip index");
}

static void TestVertexSampling(void)
{
	static struct GameTracker game;
	struct
	{
		struct ModelAnim anim;
		struct ModelFrame frames[3];
	} clip = {0};
	clip.anim.frameSize = sizeof(struct ModelFrame);
	clip.anim.numFrames = 3;
	struct ModelAnim *clips[] = {&clip.anim};
	struct ModelHeader header = {.ptrAnimations = clips, .numAnimations = 1};
	struct RenderPose a = {0}, b = {.animFrame = 1}, c = {.animFrame = 2};
	struct RenderPose sample = RenderPose_Sample(&game, &a, &b, FP_ONE / 4);
	struct RenderPoseFrames frames = RenderPose_Resolve(&sample, &header);
	CTR_TEST_CHECK(frames.current == clip.frames && frames.next == clip.frames + 1, "ordinary adjacent samples share a vertex pair");
	CTR_TEST_CHECK_EQ(frames.vertexBlend, FP_ONE / 4, "ordinary forward interpolation");
	sample = RenderPose_Sample(&game, &b, &a, FP_ONE / 4);
	frames = RenderPose_Resolve(&sample, &header);
	CTR_TEST_CHECK(frames.current == clip.frames && frames.vertexBlend == FP_ONE * 3 / 4, "reverse chooses the preceding pair");
	CTR_TEST_CHECK_EQ(RenderPose_Sample(&game, &c, &a, FP_ONE / 2).animPhase, 0, "discontinuous frame jump");
	c.flags = ANIM_LOOP;
	sample = RenderPose_Sample(&game, &c, &a, FP_ONE / 4);
	frames = RenderPose_Resolve(&sample, &header);
	CTR_TEST_CHECK(frames.current == clip.frames + 2 && frames.next == clip.frames && frames.vertexBlend == FP_ONE / 4,
	               "a looping clip blends the final pose into the first");
	clip.anim.numFrames = 4;
	CTR_TEST_CHECK(!RenderPose_Resolve(&sample, &header).next, "a reset before the last LOD frame is discrete");
	clip.anim.numFrames = 3;
	c.flags = 0;
	game.gameMode1 = PAUSE_ALL;
	CTR_TEST_CHECK_EQ(RenderPose_Sample(&game, &a, &b, FP_ONE / 2).animPhase, 0, "pause holds vertex positions");
	game.gameMode1 = 0;
	clip.anim.numFrames |= RENDER_POSE_HALF_STEPS;
	sample = RenderPose_Sample(&game, &a, &b, FP_ONE / 2);
	frames = RenderPose_Resolve(&sample, &header);
	CTR_TEST_CHECK_EQ(frames.vertexBlend, FP_ONE / 4, "first half step");
	sample = RenderPose_Sample(&game, &b, &c, FP_ONE / 2);
	CTR_TEST_CHECK_EQ(RenderPose_Resolve(&sample, &header).vertexBlend, FP_ONE * 3 / 4, "second half step");
	CTR_TEST_CHECK_EQ(RenderPose_Resolve(&b, &header).vertexBlend, FP_ONE / 2, "original odd step");
	b.animIndex = 1;
	CTR_TEST_CHECK_EQ(RenderPose_Sample(&game, &a, &b, FP_ONE / 2).animPhase, 0, "clip change holds the earlier frame");

	struct ModelFrame *first = frames.current, *last = frames.next;
	first->pos = (SVec3){-10, -5, -12};
	last->pos = (SVec3){6, 9, 4};
	SVec3 origin = RenderVertex_Origin(&frames);
	CTR_TEST_CHECK(origin.x == -6 && origin.y == -1 && origin.z == -8, "bounds follow the quarter step");
	RenderBucketVertex v = {2, 4, 1, 0}, w = {10, 12, 3, 0};
	for (int i = 0; i <= 4; i++)
	{
		struct RenderBucketPackedVertex packed = RenderVertex_Blend(first, last, &v, &w, i * FP_ONE / 4);
		CTR_TEST_CHECK_EQ((s16)packed.xy, -32 + 24 * i, "signed X");
		CTR_TEST_CHECK_EQ((s16)(packed.xy >> 16), -16 + 16 * i, "packed Y");
		CTR_TEST_CHECK_EQ((s32)packed.z, -32 + 24 * i, "vertical byte");
	}
	last->pos.y = 7;
	struct RenderBucketPackedVertex mid = RenderVertex_Blend(first, last, &v, &w, FP_ONE / 2);
	CTR_TEST_CHECK_EQ(mid.xy, CTR_PackS16Pair(16, 8), "retail midpoint masks the low three Y bits");
}

static void TestAdvance(void)
{
	struct Instance inst = {.animFrame = 3, .vertSplit = 17};
	struct RenderPose pose = RenderPose_Capture(&inst);
	u32 flags = ANIM_LOOP;
	RenderPose_Advance(&inst, &pose, 3, PAUSE_ALL, 0, &flags);
	RenderPose_Advance(&inst, &pose, 3, 0, 1, &flags);
	RenderPose_Advance(&inst, &pose, -1, 0, 0, &flags);
	CTR_TEST_CHECK(inst.animFrame == 3 && inst.vertSplit == 17, "pause, secondary views and static models preserve both halfwords");
	RenderPose_Advance(&inst, &pose, 3, 0, 0, &flags);
	CTR_TEST_CHECK_EQ(inst.animFrame, 0, "loop wraps");
	flags = ANIM_STOP_AT_END;
	const int expected[] = {1, 2, 3, 2, 1, 0, 1};
	for (int i = 0; i < (int)len(expected); i++)
	{
		pose = RenderPose_Capture(&inst);
		RenderPose_Advance(&inst, &pose, 3, 0, 0, &flags);
		CTR_TEST_CHECK_EQ(inst.animFrame, expected[i], "direction reverses at clip endpoints");
	}
}

static void TestPoseSampling(void)
{
	static struct GameTracker game;
	struct Instance inst = {.scale = {100, 200, 300}, .animFrame = 1};
	inst.matrix.t[0] = -100;
	inst.matrix.t[2] = 1000;
	struct RenderPose from = RenderPose_Capture(&inst);
	inst.matrix.t[0] = 200;
	inst.matrix.t[2] = 3000;
	inst.scale.y = 400;
	inst.animFrame = 2;
	struct RenderPose to = RenderPose_Capture(&inst);
	struct RenderPose mid = RenderPose_Sample(&game, &from, &to, FP_ONE / 2);
	CTR_TEST_CHECK(mid.matrix.t[0] == 50 && mid.matrix.t[2] == 2000, "world translation interpolates before projection");
	CTR_TEST_CHECK(mid.scale.y == 300 && mid.animFrame == 1, "interpolated scale keeps the selected animation");
	CTR_TEST_CHECK_EQ(RenderPose_Sample(&game, &from, &to, FP_ONE).animFrame, 2, "endpoint selects the new clip sample");
	from.matrix.t[1] = 4;
	to.matrix.t[1] = 1;
	mid = RenderPose_Sample(&game, &from, &to, FP_ONE / 4);
	CTR_TEST_CHECK_EQ(mid.matrix.t[1] * FP_ONE + mid.translationFraction[1], 13 * FP_ONE / 4, "preserve negative sub-unit motion");
	mid = RenderPose_Sample(&game, &to, &from, 3 * FP_ONE / 4);
	CTR_TEST_CHECK_EQ(mid.matrix.t[1] * FP_ONE + mid.translationFraction[1], 13 * FP_ONE / 4, "same precise position in reverse");
	game.gameMode1 = PAUSE_ALL;
	CTR_TEST_CHECK_EQ(RenderPose_Sample(&game, &from, &to, FP_ONE).matrix.t[0], -100, "pause freezes the pose");
	game.gameMode1 = 0;
	CTR_TEST_CHECK_EQ(RenderPose_Sample(&game, NULL, &to, 0).matrix.t[0], 200, "new instance has no earlier pose");
	to.uiProjection = true;
	CTR_TEST_CHECK_EQ(RenderPose_Sample(&game, &from, &to, FP_ONE / 2).matrix.t[0], 200, "a podium prize snaps to the UI projection");
	from.uiProjection = true;
	CTR_TEST_CHECK_EQ(RenderPose_Sample(&game, &from, &to, FP_ONE / 2).matrix.t[0], 50, "the prize then moves smoothly toward the counter");
	to.flags |= SCREENSPACE_INSTANCE;
	CTR_TEST_CHECK_EQ(RenderPose_Sample(&game, &from, &to, FP_ONE / 2).matrix.t[0], 200, "world and screen coordinates never mix");
}

static struct RenderPose AxisPose(int axis, double degrees, int scaleX)
{
	struct RenderPose pose = {0};
	const double angle = degrees * 3.141592653589793 / 180;
	const int j = (axis + 1) % 3;
	const int k = (axis + 2) % 3;
	pose.matrix.m[axis][axis] = FP_ONE;
	pose.matrix.m[j][j] = pose.matrix.m[k][k] = (s16)lround(cos(angle) * FP_ONE);
	pose.matrix.m[k][j] = (s16)lround(sin(angle) * FP_ONE);
	pose.matrix.m[j][k] = -pose.matrix.m[k][j];
	for (int row = 0; row < 3; row++)
	{
		pose.matrix.m[row][0] = pose.matrix.m[row][0] * scaleX / FP_ONE;
	}
	return pose;
}

static void CheckOrientation(const struct RenderPose *actual, const struct RenderPose *expected)
{
	for (int row = 0; row < 3; row++)
	{
		for (int col = 0; col < 3; col++)
		{
			const int error = actual->matrix.m[row][col] - expected->matrix.m[row][col];
			CTR_TEST_CHECK(error >= -2 && error <= 2, "orientation within fixed-point rounding tolerance");
		}
	}
}

static void TestRotations(void)
{
	static struct GameTracker game;
	for (int axis = 0; axis < 3; axis++)
	{
		const struct RenderPose start = AxisPose(axis, 0, FP_ONE);
		const struct RenderPose end = AxisPose(axis, 180, FP_ONE);
		for (int step = 0; step <= 16; step++)
		{
			const struct RenderPose sample = RenderPose_Sample(&game, &start, &end, step * FP_ONE / 16);
			const struct RenderPose expected = AxisPose(axis, 180.0 * step / 16, FP_ONE);
			CheckOrientation(&sample, &expected);
		}
		const struct RenderPose before = AxisPose(axis, 170, FP_ONE);
		const struct RenderPose after = AxisPose(axis, -170, FP_ONE);
		const struct RenderPose half = RenderPose_Sample(&game, &before, &after, FP_ONE / 2);
		CheckOrientation(&half, &end);
		const struct RenderPose positive = AxisPose(axis, 110, FP_ONE);
		const struct RenderPose negative = AxisPose(axis, -110, FP_ONE);
		const struct RenderPose shortest = RenderPose_Sample(&game, &positive, &negative, FP_ONE / 2);
		CheckOrientation(&shortest, &end);
		const struct RenderPose small = AxisPose(axis, 1, FP_ONE);
		const struct RenderPose smallHalf = RenderPose_Sample(&game, &start, &small, FP_ONE / 2);
		const struct RenderPose expected = AxisPose(axis, 0.5, FP_ONE);
		CheckOrientation(&smallHalf, &expected);
	}

	// Halfway between +90 degrees about X and Y, q = (1, 1, 0, 2) / sqrt(6).
	const struct RenderPose pitch = AxisPose(0, 90, FP_ONE);
	const struct RenderPose yaw = AxisPose(1, 90, FP_ONE);
	const struct RenderPose combined = RenderPose_Sample(&game, &pitch, &yaw, FP_ONE / 2);
	const int third = FP_ONE / 3;
	const struct RenderPose diagonal = {.matrix.m = {
		{2 * third, third, 2 * third},
		{third, 2 * third, -2 * third},
		{-2 * third, 2 * third, third},
	}};
	CheckOrientation(&combined, &diagonal);
	const struct RenderPose reverse = RenderPose_Sample(&game, &yaw, &pitch, FP_ONE / 2);
	CheckOrientation(&reverse, &combined);

	const struct RenderPose left = AxisPose(1, 0, -FP_ONE);
	const struct RenderPose right = AxisPose(1, 90, -FP_ONE / 2);
	const struct RenderPose mirrored = RenderPose_Sample(&game, &left, &right, FP_ONE / 2);
	const struct RenderPose expected = AxisPose(1, 45, -3 * FP_ONE / 4);
	CheckOrientation(&mirrored, &expected);

	struct RenderPose special = AxisPose(1, 90, FP_ONE);
	struct RenderPose held = RenderPose_Sample(&game, &left, &special, FP_ONE / 2);
	CheckOrientation(&held, &left);
	special.matrix.m[0][1] = FP_ONE / 2;
	const struct RenderPose identity = AxisPose(0, 0, FP_ONE);
	held = RenderPose_Sample(&game, &identity, &special, FP_ONE / 2);
	CheckOrientation(&held, &identity);
	special = AxisPose(1, 90, 0);
	held = RenderPose_Sample(&game, &identity, &special, FP_ONE / 2);
	CheckOrientation(&held, &identity);
	game.gameMode1 = LOADING;
	held = RenderPose_Sample(&game, &left, &right, FP_ONE);
	CheckOrientation(&held, &left);
}

static void TestParticleMotion(void)
{
	static struct GameTracker game;
	struct Particle pool[2] = {0};
	game.JitPools.particle = (struct JitPool){.ptrPoolData = pool, .maxItems = 2, .itemSize = sizeof(*pool)};
	game.particleList_ordinary = pool;
	game.particleList_heatWarp = pool + 1;
	pool->flagsSetColor = PARTICLE_SET_COLOR_FLAG_SPECIAL_LINE;
	ParticleMotion_Begin(&game);
	game.frameTimer_MainFrame_ResetDB++;
	pool->axis[PARTICLE_AXIS_POS_X].startVal = 100;
	pool->axis[PARTICLE_AXIS_ROT_X_OR_LINE_PREV_X].startVal = -40;
	pool->axis[PARTICLE_AXIS_COLOR_R].startVal = 80;
	ParticleMotion_Forget(pool + 1);
	pool[1].axis[PARTICLE_AXIS_POS_X].startVal = 200;
	ParticleMotion_Begin(&game);
	struct Particle *sample = ParticleMotion_Sample(pool, FP_ONE / 2);
	CTR_TEST_CHECK(sample != pool && sample->axis[PARTICLE_AXIS_POS_X].startVal == 50 &&
	               sample->axis[PARTICLE_AXIS_ROT_X_OR_LINE_PREV_X].startVal == -20 &&
	               sample->axis[PARTICLE_AXIS_COLOR_R].startVal == 80, "trail endpoints move together, color stays discrete");
	sample = ParticleMotion_Sample(pool + 1, FP_ONE / 2);
	CTR_TEST_CHECK(sample->axis[PARTICLE_AXIS_POS_X].startVal == 200, "reused heat slot starts at its own position");
	sample = ParticleMotion_Sample(pool, FP_ONE / 4);
	CTR_TEST_CHECK(sample->axis[PARTICLE_AXIS_POS_X].startVal == 25 &&
	               pool->axis[PARTICLE_AXIS_POS_X].startVal == 100 && !pool->next, "extra draws preserve live particles");
	ParticleMotion_Reset();
}

static int preparations, releases, classicDraws, alternateDraws;

static bool PrepareSingleView(const struct LevelView *view)
{
	preparations++;
	return view->players == 1;
}

static void ReleaseTestMesh(void)
{
	releases++;
}

static void DrawSingleView(const struct LevelView *view)
{
	CTR_TEST_CHECK(view->players == 1, "unsupported views never reach the alternate renderer");
	alternateDraws++;
}

static void DrawClassic(const struct LevelView *view)
{
	classicDraws += view->players;
}

static void TestLevelRoute(void)
{
	const struct LevelRenderer classic = {.draw = DrawClassic};
	const struct LevelRenderer alternate = {PrepareSingleView, DrawSingleView, ReleaseTestMesh};
	struct mesh_info meshes[2] = {0};
	struct Level level = {0};
	struct LevelView view = {.level = &level, .mesh = meshes, .players = 1, .highDetail = true};
	struct LevelRenderRoute *route = &levelRenderRoute;
	LevelRenderRoute_Begin(route, &view, NULL, &classic);
	route->active->draw(&view);
	CTR_TEST_CHECK(classicDraws == 1 && !preparations, "default path needs no preparation");
	LevelRenderRoute_Begin(route, &view, &alternate, &classic);
	route->active->draw(&view);
	struct LevelView sample = view;
	sample.mesh = &meshes[1];
	CTR_TEST_CHECK(LevelRenderRoute_CanSample(route, &level, meshes, 1), "sample uses the original mesh identity");
	route->active->draw(&sample);
	LevelRenderRoute_Begin(route, &view, &alternate, &classic);
	CTR_TEST_CHECK(preparations == 1 && alternateDraws == 2 && !releases, "samples and subsequent ticks reuse preparation");
	CTR_TEST_CHECK(!LevelRenderRoute_CanSample(route, &level, sample.mesh, 1) &&
	               !LevelRenderRoute_CanSample(route, &level, meshes, 2), "changed source or view count invalidates samples");
	view.players = 2;
	LevelRenderRoute_Begin(route, &view, &alternate, &classic);
	LevelRenderRoute_Begin(route, &view, &alternate, &classic);
	route->active->draw(&view);
	CTR_TEST_CHECK(preparations == 2 && releases == 1 && classicDraws == 3, "one failed preparation falls back for all views");
	view.players = 1;
	LevelRenderRoute_Begin(route, &view, &alternate, &classic);
	LevelRenderRoute_Begin(route, &sample, &alternate, &classic);
	CTR_TEST_CHECK(preparations == 4 && releases == 2, "replacement mesh releases the previous scene");
	LevelRenderRoute_Begin(route, &sample, NULL, &classic);
	CTR_TEST_CHECK(route->active == &classic && releases == 3, "changing preference releases the alternate backend");
	LevelRenderRoute_Begin(route, &view, &alternate, &classic);
	RenderHistory_Reset();
	RenderHistory_Reset();
	CTR_TEST_CHECK(releases == 4 && !LevelRenderRoute_CanSample(route, &level, meshes, 1), "history reset releases exactly once");
}

static void TestViewTransitions(void)
{
	const struct LevelRenderer classic = {.draw = DrawClassic};
	const struct LevelRenderer native = {.release = ReleaseTestMesh};
	struct LevelRenderRoute route = {0};
	struct Level levels[2] = {0};
	struct mesh_info meshes[2] = {0};
	struct LevelView view = {.level = levels, .mesh = meshes, .highDetail = true};
	const int counts[] = {1, 4, 2, 3, 1};
	const int initial = releases;
	for (int i = 0; i < (int)len(counts); i++)
	{
		view.players = counts[i];
		LevelRenderRoute_Begin(&route, &view, &native, &classic);
		LevelRenderRoute_Begin(&route, &view, &native, &classic);
		CTR_TEST_CHECK(releases == initial + i && route.active == &native, "release once per changed camera set");
		for (int players = 1; players <= 4; players++)
		{
			CTR_TEST_CHECK(LevelRenderRoute_CanSample(&route, levels, meshes, players) == (players == view.players),
			               "a redraw cannot reuse a different viewport count");
		}
	}
	view.level = &levels[1];
	view.mesh = &meshes[1];
	LevelRenderRoute_Begin(&route, &view, &native, &classic);
	CTR_TEST_CHECK(!LevelRenderRoute_CanSample(&route, levels, meshes, 1), "track switch retires old samples");
	LevelRenderRoute_Begin(&route, &view, NULL, &classic);
	CTR_TEST_CHECK(route.active == &classic && releases == initial + (int)len(counts) + 1, "renderer switch releases the new mesh");
	LevelRenderRoute_Reset(&route);
}

int main(void)
{
	TestLevelRoute();
	TestViewTransitions();
	TestParticleMotion();
	TestWaterMotion();
	TestHistory();
	struct Driver shadow = {0};
	struct RenderGroundPose start = {.instance = 1, .ground = -64, .yaw = ANG_TWO_PI - 10};
	struct RenderGroundPose end = {.instance = 1, .ground = 64, .yaw = 10, .position.z = 100};
	RenderHistory_SampleGround(&shadow, &start, &end, FP_ONE / 2);
	CTR_TEST_CHECK(shadow.quadBlockHeight == 0 && shadow.posCurr.z == 50 && shadow.rotCurr.y == 0, "shadow follows ground and short yaw arc");
	end.instance++;
	RenderHistory_SampleGround(&shadow, &start, &end, FP_ONE / 2);
	CTR_TEST_CHECK(shadow.posCurr.z == 100 && shadow.rotCurr.y == 10, "new kart never inherits a shadow");
	TestFrameSelection();
	TestVertexSampling();
	TestSceneRenderer();
	TestPoseCache();
	TestModelFace();
	TestFaceOrder();
	TestAdvance();
	TestPoseSampling();
	TestRotations();
	return CtrTest_Summary();
}
