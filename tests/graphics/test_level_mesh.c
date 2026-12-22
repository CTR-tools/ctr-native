#include <shared/ctr_test.h>
#include <game/RenderLevel/LevelSectors.h>
#include <game/226/R226.c>

struct sData sdata_static;

int NativePgxp_GetPosition(const void *key, const s16 *vector, float *out)
{
	(void)key;
	out[0] = vector[0] + 0.5f;
	out[1] = vector[1];
	out[2] = vector[2];
	return 1;
}

static void TestGridTextureLod(void)
{
	const struct MainRenderLevelGeometryScratch lod = {
		.textureLodDepthThreshold0 = 2400, .textureLodDepthThreshold1 = 1200, .topLevelNearDepthThreshold = 700,
	};
	CTR_TEST_CHECK(LevelSurface_MidLod(&lod, 2400, true) == 0, "far boundary");
	CTR_TEST_CHECK(LevelSurface_MidLod(&lod, 1200, true) == 1, "middle boundary");
	CTR_TEST_CHECK(LevelSurface_MidLod(&lod, 700, true) == 2, "farthest corner on the detail boundary");
	CTR_TEST_CHECK(LevelSurface_MidLod(&lod, 699, true) == 3, "inline detail below the boundary");
	CTR_TEST_CHECK(LevelSurface_MidLod(&lod, 699, false) == 2, "never sample a mosaic pointer as UVs");

	struct QuadBlock panel = {.draw_order_low = 0x018c6300};
	const u16 depths[] = {8700, 9500, 8100, 9000, 9100, 8400, 8900, 9200, 8500};
	int nearest = 0;
	CTR_TEST_CHECK(LevelSurface_GridOrderDepth(&panel, 0x3e, depths, 9500, &nearest) == 8100 &&
	               LevelSurface_GridOrderDepth(&panel, 0x3f, depths, 9000, &nearest) == 8100,
	               "Tiny Arena LED tiles sort together ahead of a wall at depth 8800");
	CTR_TEST_CHECK(LevelSurface_GridOrderDepth(&panel, 0x7e, depths, 9500, &nearest) == 9500, "opaque walls retain farthest depth");
	panel.draw_order_high = 4;
	CTR_TEST_CHECK(LevelSurface_GridOrderDepth(&panel, 0x3e, depths, 9500, &nearest) == 9500, "explicit face orders retain their depth");
}

static void TestSurfaceUvSeams(void)
{
	struct TextureLayout low = {.u1 = 63, .v2 = 63, .u3 = 63, .v3 = 63};
	struct TextureLayout a = {.u1 = 32, .v2 = 32, .u3 = 32, .v3 = 32};
	struct TextureLayout b = {.u0 = 32, .u1 = 63, .u2 = 32, .v2 = 32, .u3 = 63, .v3 = 32};
	struct TextureLayout c = {.v0 = 32, .u1 = 32, .v1 = 32, .v2 = 63, .u3 = 32, .v3 = 63};
	struct TextureLayout d = {.u0 = 32, .v0 = 32, .u1 = 63, .v1 = 32, .u2 = 32, .v2 = 63, .u3 = 63, .v3 = 63};
	struct QuadBlock block = {.ptr_texture_low = &low, .ptr_texture_mid = {&a, &b, &c, &d}};
	CTR_TEST_CHECK(!LevelSurface_HasUvSeam(&block), "continuous quarters share a single low rectangle");
	c.u1++;
	CTR_TEST_CHECK(LevelSurface_HasUvSeam(&block), "a discontinuity at the centre needs independent UVs");
	c.u1--;
	d.v1++;
	CTR_TEST_CHECK(LevelSurface_HasUvSeam(&block), "a discontinuity at the perimeter needs independent UVs");
	d = (struct TextureLayout){0};
	CTR_TEST_CHECK(!LevelSurface_HasUvSeam(&block), "ignore collapsed triangle padding");

	// Each row spans the entire texture. The second row runs right to left.
	a.v2 = a.v3 = b.v2 = b.v3 = 63;
	c = (struct TextureLayout){.u0 = 63, .u1 = 32, .u2 = 63, .v2 = 63, .u3 = 32, .v3 = 63};
	d = (struct TextureLayout){.u0 = 32, .u2 = 32, .v2 = 63, .v3 = 63};
	CTR_TEST_CHECK(LevelSurface_HasUvSeam(&block), "mirrored rows with four distinct layouts preserve both repeats");
	low.tpage++;
	CTR_TEST_CHECK(!LevelSurface_HasUvSeam(&block), "separate low artwork uses unrelated coordinates");
}

static void TestSurfaceRepeat(void)
{
	struct TextureLayout low = {.u0 = 31, .v0 = 31, .u1 = 31, .v1 = 0, .u2 = 0, .v2 = 31, .u3 = 0, .v3 = 0};
	struct TextureLayout a = low, b = low;
	a.v1 = a.v3 = 16;
	b.v0 = b.v2 = 15;
	struct QuadBlock block = {.ptr_texture_low = &low, .ptr_texture_mid = {&a, &b, &a, &b}};
	CTR_TEST_CHECK(LevelSurface_Repeat(&block) == LEVEL_REPEAT_ROWS, "two rows share one rotated UV rectangle");
	b.clut++;
	CTR_TEST_CHECK(LevelSurface_Repeat(&block) == LEVEL_REPEAT_NONE, "different palette");
	b.clut--;
	block.ptr_texture_mid[2] = &b;
	CTR_TEST_CHECK(LevelSurface_Repeat(&block) == LEVEL_REPEAT_NONE, "unpaired layouts");
	block.ptr_texture_mid[1] = &a;
	a = b = low;
	a.u2 = a.u3 = 16;
	b.u0 = b.u1 = 15;
	CTR_TEST_CHECK(LevelSurface_Repeat(&block) == LEVEL_REPEAT_COLUMNS, "two columns share one UV rectangle");
	for (u32 mask = 0; mask <= 0x3c; mask += 4)
	{
		CTR_TEST_CHECK(LevelSurface_TransitionMask(LEVEL_REPEAT_ROWS, mask) == 0x3c, "preserve row seam throughout transition");
		CTR_TEST_CHECK(LevelSurface_TransitionMask(LEVEL_REPEAT_COLUMNS, mask) == 0x3c, "preserve column seam throughout transition");
		CTR_TEST_CHECK(LevelSurface_TransitionMask(LEVEL_REPEAT_GRID, mask) == 0x3c, "resolve all animated slots even beyond the near range");
		CTR_TEST_CHECK(LevelSurface_TransitionMask(LEVEL_REPEAT_NONE, mask) == mask, "retain single layout transition");
	}
	low.u3++;
	CTR_TEST_CHECK(LevelSurface_Repeat(&block) == LEVEL_REPEAT_NONE, "distinct distant artwork");
	CTR_TEST_CHECK(!LevelSurface_NeedsGrid(&block), "separate low artwork can use a single rectangle");
	for (size_t i = 0; i < len(block.ptr_texture_mid); i++)
	{
		void *saved = block.ptr_texture_mid[i];
		block.ptr_texture_mid[i] = (void *)((uintptr_t)saved | 1);
		CTR_TEST_CHECK(LevelSurface_NeedsGrid(&block), "any animated slot requires live texture selection");
		block.ptr_texture_mid[i] = saved;
	}
	block = (struct QuadBlock){.ptr_texture_low = &low, .ptr_texture_mid = {&low, &low, &low, &low}};
	CTR_TEST_CHECK(LevelSurface_NeedsGrid(&block), "four identical tiles must not stretch across the whole block");
	block.ptr_texture_mid[3] = NULL;
	CTR_TEST_CHECK(!LevelSurface_NeedsGrid(&block), "an incomplete grid cannot replace the low layout");
}

static void TestSurfaceVisibility(void)
{
	struct LevVertex vertices[] = {
	    {.pos = {-20, -10, 100}}, {.pos = {20, -10, 100}},
	    {.pos = {-20, 10, 100}}, {.pos = {20, 10, 100}},
	};
	LevelBlockIndices indices = {0, 1, 2, 3};
	struct LevelSurface surface = {0};
	LevelSurface_Build(&surface, vertices, indices);
	struct LevelSurfaceView view;
	float rows[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
	const float lens[] = {50, 25, 100};
	LevelSurface_Begin(&view, rows, lens);
	bool animated[] = {false, true};
	struct LevelMesh mesh = {.indices = &indices, .animated = animated, .surfaces = &surface, .surfaceView = view};
	struct LevelSectorResult results[2] = {0};
	struct LevelSectorJob job = {.view = view, .count = len(animated), .mesh = &mesh,
	                             .vertices = vertices, .threshold = 100, .results = results};
	surface.directGrid = true;
	job.matrix.m[2][2] = FP_ONE;
	CTR_TEST_CHECK(LevelSectors_Matches(&job, &view, &job.matrix, 100), "same camera and LOD");
	MATRIX moved = job.matrix;
	moved.t[2]++;
	CTR_TEST_CHECK(!LevelSectors_Matches(&job, &view, &moved, 100), "changed depth translation");
	CTR_TEST_CHECK(!LevelSectors_Matches(&job, &view, &job.matrix, 101), "changed LOD");
	struct LevelSurfaceView rotated = view;
	rotated.sides[0][0] += 1;
	CTR_TEST_CHECK(!LevelSectors_Matches(&job, &rotated, &job.matrix, 100), "changed projection");
	results[1].surface.farthest = 42;
	LevelSectors_Prepare(&job);
	CTR_TEST_CHECK(results[0].surface.farthest == 100 && results[0].surface.first && results[0].surface.second, "static sector at LOD boundary");
	CTR_TEST_CHECK(results[1].surface.farthest == 42, "animated block left to main thread");
	job.view.sides[0][3] = -100000;
	LevelSectors_Prepare(&job);
	CTR_TEST_CHECK(results[0].surface.outside, "worker marks a rejected surface for either draw list");
	job.view = view;
	job.threshold++;
	LevelSectors_Prepare(&job);
	CTR_TEST_CHECK(!results[0].surface.farthest, "refresh near transition on the next view");
	CTR_TEST_CHECK(results[0].minimum == 100 && results[0].depth[8] == 100, "near grids keep all nine depths");
	job.matrix.t[2] = UINT16_MAX;
	LevelSectors_Prepare(&job);
	CTR_TEST_CHECK(results[0].surface.farthest == UINT16_MAX, "saturated ordering depth");
	CTR_TEST_CHECK(!results[0].minimum, "overflow requires clipping checks");
	const SVec3 *anchor = &vertices[1].pos;
	CTR_TEST_CHECK(!LevelSurface_Outside(&surface, &view), "centered surface");
	CTR_TEST_CHECK(LevelSurface_Front(surface.normal[0], view.eye, anchor) &&
	               LevelSurface_Front(surface.normal[1], view.eye, anchor), "shared diagonal has consistent winding");
	for (int axis = 0; axis < 2; axis++)
	{
		for (int sign = -1; sign <= 1; sign += 2)
		{
			rows[axis][3] = sign * (lens[axis] + surface.bounds[1][axis]);
			LevelSurface_Begin(&view, rows, lens);
			CTR_TEST_CHECK(!LevelSurface_Outside(&surface, &view), "keep a boundary intersection");
			rows[axis][3] += sign;
			LevelSurface_Begin(&view, rows, lens);
			CTR_TEST_CHECK(LevelSurface_Outside(&surface, &view), "reject a wholly outside block");
			rows[axis][3] = 0;
		}
	}
	indices[8] = 4;
	struct LevVertex curved[5] = {0};
	memcpy(curved, vertices, sizeof(vertices));
	curved[4].pos.z = 200;
	LevelSurface_Build(&surface, curved, indices);
	rows[0][3] = 80;
	LevelSurface_Begin(&view, rows, lens);
	CTR_TEST_CHECK(!LevelSurface_Outside(&surface, &view), "visible center keeps an offscreen grid");
	indices[8] = 0;
	rows[0][3] = 0;
	rows[0][0] = -1;
	LevelSurface_Begin(&view, rows, lens);
	CTR_TEST_CHECK(!LevelSurface_Front(surface.normal[0], view.eye, anchor), "reflected winding");
	rows[0][0] = 1;
	rows[2][3] = -110;
	LevelSurface_Begin(&view, rows, lens);
	CTR_TEST_CHECK(!LevelSurface_Front(surface.normal[1], view.eye, anchor), "camera crossed the plane");
	vertices[3].pos = vertices[0].pos;
	LevelSurface_Build(&surface, vertices, indices);
	CTR_TEST_CHECK(LevelSurface_Front(surface.normal[1], view.eye, anchor), "folded quad selects the opposite triangle");
}

static void TestDetailedGrid(void)
{
	struct LevVertex vertices[] = {
	    {.pos = {-20, -10, 100}}, {.pos = {20, -10, 100}}, {.pos = {-20, 10, 100}}, {.pos = {20, 10, 100}},
	    {.pos = {0, -10, 100}}, {.pos = {-20, 0, 100}}, {.pos = {0, 0, 100}}, {.pos = {20, 0, 100}}, {.pos = {0, 10, 100}},
	};
	LevelBlockIndices indices = {0, 1, 2, 3, 4, 5, 6, 7, 8};
	struct LevelSurface surface = {0};
	LevelSurface_Build(&surface, vertices, indices);
	const double eye[] = {0, 0, 0, 1};
	for (int face = 0; face < 4; face++)
	{
		const int *corners = sDrawLevelOvr1PGridFaceIndices[face];
		const SVec3 *anchor = &vertices[corners[1]].pos;
		CTR_TEST_CHECK(LevelSurface_Front(surface.gridNormal[face][0], eye, anchor) &&
		               LevelSurface_Front(surface.gridNormal[face][1], eye, anchor), "both grid triangles face the viewer");
	}
	vertices[6].pos.x = -30;
	LevelSurface_Build(&surface, vertices, indices);
	CTR_TEST_CHECK(LevelSurface_Front(surface.gridNormal[0][0], eye, &vertices[4].pos) &&
	               !LevelSurface_Front(surface.gridNormal[0][1], eye, &vertices[4].pos), "a folded center reverses only the second triangle");
}

static void TestGridOrientation(void)
{
	const struct TextureLayout texture = {.u0 = 1, .u1 = 2, .u2 = 3, .u3 = 4, .clut = 77, .tpage = 99};
	const int *corners = sDrawLevelOvr1PGridFaceIndices[0];
	for (int mode = 0; mode < 8; mode++)
	{
		const u32 word = R226.scratchInitTable[mode];
		int ordered[4];
		bool first = true, second = false;
		LevelFaces_OrientGrid(word, corners, ordered, &first, &second);
		const bool exchange = mode == 1 || mode == 2 || mode == 5 || mode == 6;
		CTR_TEST_CHECK(first != exchange && second == exchange, "orientation keeps the same visible half");
		for (int i = 0; i < 4; i++)
		{
			const int shift = (word >> (8 * (3 - i))) & 31;
			const int offset = (0x00506478 >> shift) & 255;
			CTR_TEST_CHECK_EQ(ordered[i], (int)(offset / sizeof(struct DrawLevelOvr1PScratchVertex)), "overlay selector order");
		}
		struct NativeLevelCommand cmd;
		const bool mirror = (word & (1u << 23)) != 0;
		LevelFaces_GridCommand(&cmd, 27, ordered, &texture, true, true, mirror, NATIVE_LEVEL_BLEND);
		CTR_TEST_CHECK(cmd.corners[0] == ordered[0] && cmd.corners[1] == ordered[1] &&
		               cmd.corners[2] == ordered[3] && cmd.corners[3] == ordered[2], "quad uses perimeter order");
		CTR_TEST_CHECK((cmd.uv[0] >> 16) == texture.clut && (cmd.uv[1] >> 16) == texture.tpage, "UV swaps preserve palette and page");
		CTR_TEST_CHECK((u16)cmd.uv[0] == (mirror ? 2 : 1) && (u16)cmd.uv[1] == (mirror ? 1 : 2) &&
		               (u16)cmd.uv[2] == (mirror ? 4 : 3) && (cmd.uv[2] >> 16) == (mirror ? 3 : 4), "both UV rows reflect together");
		LevelFaces_GridCommand(&cmd, 27, ordered, &texture, false, true, mirror, 0);
		CTR_TEST_CHECK(cmd.code == NATIVE_LEVEL_TRI && cmd.corners[0] == ordered[1] && cmd.corners[1] == ordered[3] &&
		               cmd.corners[2] == ordered[2] && (u16)cmd.uv[0] == (mirror ? 1 : 2) && (u16)cmd.uv[1] == (mirror ? 3 : 4),
		               "secondary triangle follows the reflected UVs");
	}
}

static void TestAnimatedGrid(void)
{
	struct LevVertex vertices[9] = {0};
	LevelBlockIndices indices = {8, 7, 6, 5, 4, 3, 2, 1, 0};
	vertices[8].pos.x = -123;
	vertices[2].color_hi[0] = 77;
	NativeLevelFaces_Begin(&nativeLevelFaces);
	CTR_TEST_CHECK(LevelFaces_GridPoints(vertices, indices) != NULL, "allocate the confirmed pose");
	vertices[8].pos.x = -456;
	vertices[2].color_hi[0] = 42;
	CTR_TEST_CHECK(LevelFaces_GridPoints(vertices, indices) != NULL, "allocate another pose");
	CTR_TEST_CHECK_EQ(nativeLevelFaces.pointCount, 18, "two poses share nine points each");
	CTR_TEST_CHECK(nativeLevelFaces.points[0].pos[0] == -123 && nativeLevelFaces.points[6].rgb[0] == 77 &&
	               nativeLevelFaces.points[9].pos[0] == -456 && nativeLevelFaces.points[15].rgb[0] == 42,
	               "later poses preserve the earlier position and color");
	NativeLevelFaces_Release(&nativeLevelFaces);
}

static void TestTileLattice(void)
{
	struct DrawLevelOvr1PScratchVertex grid[4] = {0};
	const int indices[] = {0, 1, 2, 3};
	struct NativeLevelPoint points[LEVEL_TILE_POINTS];
	for (int i = 0; i < 4; i++)
	{
		grid[i].pos[0] = (i & 1) * 8;
		grid[i].pos[1] = (i >> 1) * 12;
		grid[i].color_hi[0] = i * 40;
	}
	grid[3].pos[2] = 16;
	for (int wide = 0; wide <= 1; wide++)
	{
		LevelFaces_BuildTiles(points, grid, indices, wide);
		for (int y = 0; y < LEVEL_TILE_STRIDE; y++)
		{
			for (int x = 0; x < LEVEL_TILE_STRIDE; x++)
			{
				struct NativeLevelPoint *p = points + y * LEVEL_TILE_STRIDE + x;
				CTR_TEST_CHECK(p->pos[0] == 2 * x + 0.5f && p->pos[1] == 3 * y && p->rgb[0] == 10 * x + 20 * y,
				               "tile coordinates preserve fractional edges and vertex shading");
			}
		}
		CTR_TEST_CHECK(points[LEVEL_TILE_POINTS / 2].pos[2] == (wide ? 4 : 0), "wide and diagonal centers respect the surface shape");
	}
}

static void TestOpaqueFaces(struct mesh_info *source)
{
	struct Level level = {0};
	CTR_TEST_CHECK(LevelMesh_Build(&residentMesh, &level, source), "prepare indexed faces");
	residentVertices = source->ptrVertexArray;
	drawingMesh = source;
	struct DrawLevelOvr1PScratchVertex grid[9] = {0};
	const int corners[] = {1, 0, 3, 2};
	const struct QuadBlock *block = source->ptrQuadBlockArray;
	NativeLevelFaces_Begin(&nativeLevelFaces);
	struct NativeLevelCommand cmd = {0};
	CTR_TEST_CHECK(!LevelFaces_Record(&cmd, block, grid, corners, 4, 0x3c, false), "near-plane vertices require clipping");
	for (int i = 0; i < 4; i++)
	{
		grid[i].depth = 100;
	}
	CTR_TEST_CHECK(LevelFaces_CanDrawUnsplit(block, grid, corners, false), "perspective faces skip affine subdivision");
	CTR_TEST_CHECK(!LevelFaces_CanDrawUnsplit(block, grid, corners, true), "tiled materials keep their child UVs");
	const int crossing[] = {0, 1, 2, 8};
	CTR_TEST_CHECK(!LevelFaces_CanDrawUnsplit(block, grid, crossing, false), "one clipped corner keeps the near-plane path");
	residentMesh.animated[0] = true;
	CTR_TEST_CHECK(!LevelFaces_CanDrawUnsplit(block, grid, corners, false), "animated blocks retain subdivision");
	residentMesh.animated[0] = false;
	drawingMesh = NULL;
	CTR_TEST_CHECK(!LevelFaces_CanDrawUnsplit(block, grid, corners, false), "non-native views retain subdivision");
	drawingMesh = source;
	CTR_TEST_CHECK(LevelFaces_Record(&cmd, block, grid, corners, 4, 0x3e, false) && (cmd.code & NATIVE_LEVEL_BLEND),
	               "palette-dependent blend handling survives direct emission");
	for (int i = 3; i >= 0; i--)
	{
		nativeLevelFaces.lens[i][2] = 100 + i;
		nativeLevelFaces.viewRows[i][0][0] = 1;
		LevelFaces_SelectView(i);
		CTR_TEST_CHECK(residentMesh.surfaceView.sides[0][0] == 100 + i, "visibility follows the active camera");
		CTR_TEST_CHECK(LevelFaces_Record(&cmd, block + 1, grid, corners, 4, 0x3c, false) &&
		               NativeLevel_ViewIndex(cmd.code) == (unsigned)i, "resident quad retains its camera across bucket switches");
	}
	CTR_TEST_CHECK(cmd.code == NATIVE_LEVEL_QUAD && cmd.base[0] == 9 && cmd.corners[2] == 2 && cmd.corners[3] == 3,
	               "direct quad uses strip order and the resident block base");
	CTR_TEST_CHECK(LevelFaces_Record(&cmd, block, grid, corners, 3, 0x34, false) && cmd.code == NATIVE_LEVEL_TRI &&
	               cmd.corners[2] == 3, "direct triangles preserve corner order");
	grid[2].pos[0] = -12;
	grid[2].color_hi[0] = 123;
	CTR_TEST_CHECK(LevelFaces_Record(&cmd, block, grid, corners, 4, 0x3e, true) &&
	               cmd.corners[0] == NATIVE_LEVEL_GENERATED && nativeLevelFaces.pointCount == 4, "generated quad uses a strip snapshot");
	grid[2].pos[0] = 0;
	grid[2].color_hi[0] = 0;
	NativeLevelFaces_SwapSample(false);
	CTR_TEST_CHECK(nativeLevelFaces.pointCount == 4 &&
	               nativeLevelFaces.points[2].pos[0] == -11.5f, "pause UI replays confirmed native geometry");
	NativeLevelFaces_SwapSample(false);
	NativeLevelFaces_SwapSample(true);
	NativeLevelFaces_Begin(&nativeLevelFaces);
	NativeLevelFaces_SwapSample(true);
	CTR_TEST_CHECK(nativeLevelFaces.points[2].pos[0] == -11.5f && nativeLevelFaces.points[2].rgb[0] == 123,
	               "fractional coordinates and colors survive scratch reuse and redraw");
	CTR_TEST_CHECK(LevelFaces_Record(&cmd, block, grid, corners, 3, 0x34, true) && cmd.base[0] == 0 &&
	               nativeLevelFaces.pointCount == 4 && cmd.corners[2] == 3, "adjacent faces reuse grid points in strip order");
	const int adjacent[] = {3, 0, 8};
	grid[8].depth = 1;
	grid[8].pos[0] = 15;
	CTR_TEST_CHECK(LevelFaces_Record(&cmd, block, grid, adjacent, 3, 0x34, true) &&
	               cmd.corners[0] == (NATIVE_LEVEL_GENERATED | 3) && cmd.corners[1] == 1 && cmd.corners[2] == 4 &&
	               nativeLevelFaces.pointCount == 5 && nativeLevelFaces.points[4].pos[0] == 15.5f,
	               "a shared edge adds only the new corner");
	subdivision.grid = NULL;
	CTR_TEST_CHECK(LevelFaces_Record(&cmd, block, grid, corners, 4, 0x3c, true) && cmd.base[0] == 5 &&
	               nativeLevelFaces.pointCount == 9 && nativeLevelFaces.points[7].pos[0] == 0.5f &&
	               nativeLevelFaces.points[2].pos[0] == -11.5f, "a rebuilt grid preserves the previous snapshot");
	NativeLevelFaces_Begin(&nativeLevelFaces);
	CTR_TEST_CHECK(!nativeLevelFaces.pointCount, "next view drops generated references");
	grid[2].pos[2] = 1;
	CTR_TEST_CHECK(LevelFaces_Record(&cmd, block, grid, corners, 4, 0x3e, false) &&
	               cmd.code == (NATIVE_LEVEL_QUAD | NATIVE_LEVEL_BLEND) && cmd.corners[0] == NATIVE_LEVEL_GENERATED &&
	               nativeLevelFaces.points[2].pos[2] == 1, "displaced top-level quad preserves its position and blend");
	grid[2].pos[2] = 0;
	grid[2].color_hi[1] = 93;
	CTR_TEST_CHECK(LevelFaces_Record(&cmd, block + 1, grid, corners, 4, 0x3c, false) &&
	               cmd.base[0] == 4 && nativeLevelFaces.points[6].rgb[1] == 93 && nativeLevelFaces.points[2].pos[2] == 1,
	               "reused top-level scratch captures fresh colors without changing an earlier face");
	grid[3].depth = 0;
	CTR_TEST_CHECK(!LevelFaces_Record(&cmd, block, grid, corners, 4, 0x3c, false) && nativeLevelFaces.pointCount == 8,
	               "a later clipped corner rejects the entire displaced face before allocating points");
	struct NativeClippedFace projected;
	struct PrimMem mem = {.cursor = &projected, .end = &projected + 1};
	CTR_TEST_CHECK(LevelFaces_PrepareDirect(&mem, block, grid, corners, 4, 0x3c, 0, 0, 0, false) == NATIVE_CLIPPED_WORDS &&
	               projected.geometry.code == NATIVE_CLIPPED_FACE && nativeLevelFaces.pointCount == 8,
	               "zero depth uses a projected native face without allocating grid points");
	grid[3].depth = 100;
	grid[2].color_hi[1] = 0;
	residentMesh.animated[0] = true;
	CTR_TEST_CHECK(LevelFaces_Record(&cmd, block, grid, corners, 4, 0x3e, false) &&
	               cmd.corners[0] == NATIVE_LEVEL_GENERATED && cmd.code == (NATIVE_LEVEL_QUAD | NATIVE_LEVEL_BLEND),
	               "animated water uses generated points even when it matches the resident pose");
	grid[1].color_hi[0] = 91;
	CTR_TEST_CHECK(LevelFaces_Record(&cmd, block, grid, corners, 3, 0x36, false) &&
	               cmd.base[0] == 12 && nativeLevelFaces.points[12].rgb[0] == 91 && nativeLevelFaces.points[8].rgb[0] != 91,
	               "water triangles capture the new fade without overwriting the earlier quad");
	NativeLevelFaces_Release(&nativeLevelFaces);
	NativeLevelFaces_Release(&nativeSampleFaces);
	LevelMesh_Free(&residentMesh);
	residentVertices = NULL;
	drawingMesh = NULL;
}

u8 *gCTRNativeScratchpadBase;

static void TestProjectedFaces(void)
{
	struct DrawLevelOvr1PScratchVertex grid[4] = {0};
	const int indices[] = {2, 0, 3, 1};
	struct NativeClippedFace cmd;
	struct PrimMem mem = {.cursor = &cmd, .end = &cmd + 1};
	gCTRNativeScratchpadBase = (u8 *)grid;
	for (int i = 0; i < 4; i++)
	{
		grid[i].posScreen[0] = i;
		grid[i].flags = 0x1000 + i;
		grid[i].color_hi[0] = 50 + i;
		*LevelScreen_Slot(grid[i].posScreen) = (NativeProjectionVertex){i + 0.25f, 0, 100 + i, i};
	}
	CTR_TEST_CHECK_EQ(LevelFaces_PrepareDirect(&mem, NULL, grid, indices, 4, 0x3e, 0x12341002, 0x56781000, 0x10011003, false),
	                  NATIVE_CLIPPED_WORDS, "a view without a resident mesh retains a native quad");
	CTR_TEST_CHECK(cmd.geometry.code == (NATIVE_CLIPPED_FACE | NATIVE_QUAD_BLEND) &&
	               cmd.geometry.clut == 0x1234 && cmd.geometry.page == 0x5678, "texture and blend survive");
	const int order[] = {2, 0, 1, 3};
	for (int i = 0; i < 4; i++)
	{
		int source = order[i];
		const u8 *rgb = i ? cmd.colors[i - 1] : cmd.geometry.rgb;
		CTR_TEST_CHECK(cmd.geometry.points[i].x == source + 0.25f && cmd.geometry.points[i].w == 100 + source &&
		               rgb[0] == 50 + source && cmd.geometry.uv[i][0] == source && cmd.geometry.uv[i][1] == 16,
		               "quad strip preserves subpixel positions, depth, shading and UVs together");
	}
	CTR_TEST_CHECK_EQ(LevelFaces_PrepareDirect(&mem, NULL, grid, indices, 3, 0x34, 0x1002, 0x1000, 0x1003, true),
	                  NATIVE_CLIPPED_WORDS, "unregistered triangle stays native");
	CTR_TEST_CHECK(cmd.geometry.code == (NATIVE_CLIPPED_FACE | NATIVE_CLIPPED_TRIANGLE) &&
	               cmd.geometry.points[2].x == 3.25f, "triangle keeps its third corner");
	mem.end = (u8 *)(&cmd + 1) - 1;
	CTR_TEST_CHECK(!LevelFaces_PrepareDirect(&mem, NULL, grid, indices, 4, 0x3c, 0, 0, 0, false) &&
	               cmd.geometry.code == (NATIVE_CLIPPED_FACE | NATIVE_CLIPPED_TRIANGLE), "short buffer rejects the entire face");
	gCTRNativeScratchpadBase = NULL;
}

static void TestPadOverlay(void)
{
	CTR_TEST_SECTION("Turbo overlays change depth only");
	static struct GameTracker game;
	sdata->gGT = &game;
	struct QuadBlock blocks[] = {
	    {.index = {0, 1, 2, 3, 4, 5, 6, 7, 8}},
	    {.index = {9, 10, 11, 12, 13, 14, 15, 16, 17}, .quadFlags = QUADBLOCK_FLAG_TRIGGER,
	     .terrain_type = COLL_STEP_TRIGGER_TURBO_PAD},
	    {.index = {0, 1, 2, 3, 4, 5, 6, 7, 8}, .draw_order_low = 12, .draw_order_high = 0x000c0c0c},
	};
	struct LevVertex original[18] = {0}, copy[18];
	for (int i = 0; i < 9; i++)
	{
		original[i].pos = (SVec3){i, i, i};
		original[i + 9].pos = (SVec3){i, i + 12, i};
	}
	struct mesh_info source = {.ptrQuadBlockArray = blocks, .numQuadBlock = len(blocks),
	                           .ptrVertexArray = original, .numVertex = len(original)};
	struct Level level = {0};
	memcpy(copy, original, sizeof(copy));
	original[17].pos.z++;
	CTR_TEST_CHECK(!LevelMesh_IsPadOverlay(original, blocks[0].index, blocks[1].index), "reject a partial grid match");
	original[17] = copy[17];
	CTR_TEST_CHECK(LevelMesh_Build(&residentMesh, &level, &source), "build pad fixture");
	drawingMesh = &source;
	CTR_TEST_CHECK(!memcmp(original, copy, sizeof(copy)) && residentMesh.surfaces[0].bounds[0][1] == 0,
	               "pad vertices and culling bounds retain the authored height");
	struct NativeLevelCommand direct = {.corners = {0, 4}};
	struct NativeLevelCommand generated = {.corners = {NATIVE_LEVEL_GENERATED, 4}};
	LevelFaces_ApplyPriority(&direct, blocks + 2);
	LevelFaces_ApplyPriority(&generated, blocks + 2);
	CTR_TEST_CHECK(direct.corners[1] == (4 | (1 << NATIVE_LEVEL_PRIORITY_SHIFT)) &&
	               generated.corners[1] == direct.corners[1] && direct.corners[0] == NATIVE_LEVEL_BACKGROUND &&
	               generated.corners[0] == (NATIVE_LEVEL_GENERATED | NATIVE_LEVEL_BACKGROUND),
	               "resident and subdivided road faces get identical background priority");
	struct NativeLevelCommand other = {0};
	LevelFaces_ApplyPriority(&other, blocks + 1);
	LevelFaces_ApplyPriority(&other, blocks);
	CTR_TEST_CHECK(!other.corners[1], "the trigger and pad retain their own depth");
	blocks[2].draw_order_low = 0;
	blocks[2].draw_order_high = 0xfefefefeu;
	LevelFaces_ApplyPriority(&other, blocks + 2);
	CTR_TEST_CHECK(other.corners[1] == (2 << NATIVE_LEVEL_PRIORITY_SHIFT), "explicit road priority wins");
	drawingMesh = NULL;
	LevelMesh_Free(&residentMesh);
}

static void TestWallOverlays(void)
{
	CTR_TEST_SECTION("Neutral signs on positively ordered walls");
	struct QuadBlock blocks[] = {
	    {.draw_order_low = 0x039c0005, .draw_order_high = 0x05050505},
	    {.draw_order_low = 0x01082000},
	};
	struct mesh_info source = {.ptrQuadBlockArray = blocks, .numQuadBlock = len(blocks)};
	struct LevelSurface surfaces[] = {
	    {.bounds = {{0, 0, 50}, {100, 100, 50}}},
	    {.bounds = {{10, 20, 50}, {80, 90, 50}}},
	};
	bool animated[] = {false, false};
	struct LevelMesh mesh = {.surfaces = surfaces, .animated = animated};
	LevelMesh_FindWallOverlays(&mesh, &source);
	CTR_TEST_CHECK(surfaces[0].behindOverlay && !surfaces[1].behindOverlay, "only the wall yields depth to the sign");
	surfaces[0].behindOverlay = false;
	surfaces[1].bounds[1][2]++;
	LevelMesh_FindWallOverlays(&mesh, &source);
	CTR_TEST_CHECK(!surfaces[0].behindOverlay, "a protruding panel retains geometric depth");
	surfaces[1].bounds[1][2]--;
	surfaces[1].bounds[0][0] = 0;
	LevelMesh_FindWallOverlays(&mesh, &source);
	CTR_TEST_CHECK(!surfaces[0].behindOverlay, "a shared edge is not an inset sign");
	surfaces[1].bounds[0][0] = 10;
	animated[1] = true;
	LevelMesh_FindWallOverlays(&mesh, &source);
	CTR_TEST_CHECK(!surfaces[0].behindOverlay, "animated geometry cannot mark a permanent backdrop");
	animated[1] = false;
	blocks[0].draw_order_high = 0x05050005;
	LevelMesh_FindWallOverlays(&mesh, &source);
	CTR_TEST_CHECK(!surfaces[0].behindOverlay, "mixed wall orders retain geometric depth");
}

int main(void)
{
	TestWallOverlays();
	TestPadOverlay();
	CTR_TEST_SECTION("Foreground signs keep their authored priority across LODs");
	struct QuadBlock sign = {.draw_order_low = 0xfc, .draw_order_high = 0xfcfcfcfc};
	struct NativeLevelCommand panel = {.corners = {0, 24, 2, 3}};
	LevelFaces_ApplyPriority(&panel, &sign);
	CTR_TEST_CHECK(panel.corners[1] == (24 | (4 << NATIVE_LEVEL_PRIORITY_SHIFT)), "Tiny Arena sign retains its tile corner and four-slot priority");
	panel.corners[1] = 24;
	sign.draw_order_high = 0xfcfcfc00;
	LevelFaces_ApplyPriority(&panel, &sign);
	CTR_TEST_CHECK(panel.corners[1] == 24, "mixed face orders do not shift an entire wall");
	struct QuadBlock window = {.draw_order_high = 0xffffffffu};
	LevelFaces_ApplyPriority(&panel, &window);
	CTR_TEST_CHECK(panel.corners[1] == (24 | (1 << NATIVE_LEVEL_PRIORITY_SHIFT)), "a neutral low LOD preserves the common foreground order of window panes");
	panel.corners[1] = 24;
	window.draw_order_high = 0x00ffffff;
	LevelFaces_ApplyPriority(&panel, &window);
	CTR_TEST_CHECK(panel.corners[1] == 24, "a partial overlay does not move the whole block");
	window.draw_order_high = 0x04040404;
	LevelFaces_ApplyPriority(&panel, &window);
	CTR_TEST_CHECK(panel.corners[1] == 24, "a neutral low LOD does not push the supporting wall back");
	CTR_TEST_SECTION("Hub tunnel backdrops stay behind the masonry");
	static struct GameTracker game;
	sdata->gGT = &game;
	struct QuadBlock tunnel = {.draw_order_low = 0x839ca50f, .draw_order_high = 0x0f0f0a0a};
	struct NativeLevelCommand roof = {.corners = {NATIVE_LEVEL_GENERATED | 2, 24}};
	LevelFaces_ApplyPriority(&roof, &tunnel);
	CTR_TEST_CHECK(roof.corners[0] == (NATIVE_LEVEL_GENERATED | NATIVE_LEVEL_BACKGROUND | 2) &&
	               roof.corners[1] == (24 | (7 << NATIVE_LEVEL_PRIORITY_SHIFT)), "Lost Ruins ceiling uses a capped backward bias");
	struct NativeLevelCommand wall = {0};
	tunnel.draw_order_high = 0x0f0f000a;
	LevelFaces_ApplyPriority(&wall, &tunnel);
	CTR_TEST_CHECK(!wall.corners[0] && !wall.corners[1], "one neutral face keeps the wall at its original depth");
	tunnel.draw_order_low &= ~QUADBLOCK_DRAW_ORDER_LOW_DOUBLE_SIDED;
	tunnel.draw_order_high = 0x0f0f0f0f;
	LevelFaces_ApplyPriority(&wall, &tunnel);
	CTR_TEST_CHECK(!wall.corners[0] && !wall.corners[1], "one-sided track surfaces keep their geometric depth");
	game.gameMode1 = ADVENTURE_MODE | ADVENTURE_ARENA;
	tunnel.draw_order_low = 0x0180410a;
	tunnel.draw_order_high = 0x0a0a0a0a;
	LevelFaces_ApplyPriority(&wall, &tunnel);
	CTR_TEST_CHECK(wall.corners[0] == NATIVE_LEVEL_BACKGROUND && wall.corners[1] == (7 << NATIVE_LEVEL_PRIORITY_SHIFT),
	               "Gem Stone Valley's one-sided ceiling stays behind the five-slot transition surface");
	wall = (struct NativeLevelCommand){0};
	tunnel.draw_order_high = 0;
	LevelFaces_ApplyPriority(&wall, &tunnel);
	CTR_TEST_CHECK(!wall.corners[0] && !wall.corners[1], "a low-detail order alone does not move the hub wall");
	sdata->gGT = NULL;
	TestProjectedFaces();
	TestGridTextureLod();
	TestSurfaceUvSeams();
	TestSurfaceRepeat();
	TestSurfaceVisibility();
	TestDetailedGrid();
	TestGridOrientation();
	TestAnimatedGrid();
	TestTileLattice();
	struct LevVertex vertices[10] = {0};
	struct QuadBlock blocks[] = {
	    {.index = {1, 0, 3, 2, 4, 5, 6, 7, 8}},
	    {.index = {9, 8, 7, 6, 5, 4, 3, 2, 1}},
	};
	struct mesh_info source = {.ptrVertexArray = vertices, .numVertex = len(vertices),
	                           .ptrQuadBlockArray = blocks, .numQuadBlock = len(blocks)};
	struct Level level = {0};
	struct LevelMesh mesh = {0};
	TestOpaqueFaces(&source);
	CTR_TEST_CHECK(LevelMesh_Build(&mesh, &level, &source), "static geometry");
	CTR_TEST_CHECK(mesh.animatedBlocks == 0, "no animation");
	for (size_t i = 0; i < len(blocks); i++)
	{
		CTR_TEST_CHECK(!memcmp(mesh.indices[i], blocks[i].index, sizeof(blocks[i].index)), "source block and vertex order");
	}
	LevelMesh_Free(&mesh);

	struct WaterVert water[] = {{.v = vertices + 9}, {.v = vertices + 9}};
	level.numWaterVertices = len(water);
	level.ptr_water = water;
	CTR_TEST_CHECK(LevelMesh_Build(&mesh, &level, &source), "water geometry");
	CTR_TEST_CHECK(mesh.animatedBlocks == 1 && !mesh.animated[0] && mesh.animated[1], "repeated animation counted once");
	LevelMesh_Free(&mesh);

	struct SCVert scenery = {.v = vertices + 1};
	level.configFlags = 4;
	level.numSCVert = 1;
	level.ptrSCVert = &scenery;
	CTR_TEST_CHECK(LevelMesh_Build(&mesh, &level, &source), "scenery geometry");
	CTR_TEST_CHECK(mesh.animatedBlocks == 2, "shared animated vertex marks both blocks");
	LevelMesh_Free(&mesh);

	scenery.v = vertices + len(vertices);
	CTR_TEST_CHECK(!LevelMesh_Build(&mesh, &level, &source), "one past the vertex array");
	scenery.v = (struct LevVertex *)((u8 *)vertices + 1);
	CTR_TEST_CHECK(!LevelMesh_Build(&mesh, &level, &source), "misaligned animation reference");
	level.ptrSCVert = NULL;
	CTR_TEST_CHECK(!LevelMesh_Build(&mesh, &level, &source), "missing animation data");
	level.numSCVert = 0;
	blocks[1].index[8] = len(vertices);
	CTR_TEST_CHECK(!LevelMesh_Build(&mesh, &level, &source) && !mesh.indices && !mesh.animated, "bad final index leaves no partial result");
	source.numQuadBlock = INT_MAX;
	CTR_TEST_CHECK(!LevelMesh_Build(&mesh, &level, &source), "reject oversized block array before traversal");
	LevelMesh_Free(&mesh);
	return CtrTest_Summary();
}
