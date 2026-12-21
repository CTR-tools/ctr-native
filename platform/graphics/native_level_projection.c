#include <platform/graphics/native_level_faces.h>
#include <platform/native_glad.h>

static GLint projectionRowsLoc, projectionLensLoc;
static bool projectionPending;

static void NativeProjection_SetProgram(GLuint program)
{
	projectionRowsLoc = glGetUniformLocation(program, "viewRows[0]");
	projectionLensLoc = glGetUniformLocation(program, "lens[0]");
}

static void NativeProjection_Apply(const struct NativeLevelFaces *faces)
{
	projectionPending = false;
	glUniform4fv(projectionRowsLoc, 3 * faces->viewCount, faces->viewRows[0][0]);
	glUniform3fv(projectionLensLoc, faces->viewCount, faces->lens[0]);
}
