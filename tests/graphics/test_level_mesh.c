#include <shared/ctr_test.h>
#include <game/RenderLevel/LevelMesh.h>

struct sData sdata_static;

int main(void)
{
	struct LevVertex vertices[10] = {0};
	struct QuadBlock blocks[] = {
	    {.index = {1, 0, 3, 2, 4, 5, 6, 7, 8}},
	    {.index = {9, 8, 7, 6, 5, 4, 3, 2, 1}},
	};
	struct mesh_info source = {.ptrVertexArray = vertices, .numVertex = len(vertices),
	                           .ptrQuadBlockArray = blocks, .numQuadBlock = len(blocks)};
	struct Level level = {0};
	struct LevelMesh mesh = {0};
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
