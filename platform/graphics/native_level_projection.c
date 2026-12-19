#include <platform/graphics/native_projection_stats.h>
#include <platform/graphics/native_level_faces.h>
#include <platform/native_glad.h>
#include <platform/native_log.h>

static GLint projectionRowsLoc, projectionLensLoc, projectionOffsetLoc;

static void NativeProjection_SetProgram(GLuint program)
{
	if (NativeBench_LevelRaster())
	{
		Platform_Log("[Projection] raster=GPU fp32\n");
	}
	projectionRowsLoc = glGetUniformLocation(program, "viewRows[0]");
	projectionLensLoc = glGetUniformLocation(program, "lens[0]");
	projectionOffsetLoc = glGetUniformLocation(program, "levelOffset");
}

// Only the diagnostic pass uses transform feedback and synchronous readback.
static GLuint projectionFeedback;
static int projectionCapacity;
static struct NativeProjectionStats projectionStats;
static unsigned projectionFailures;

static void NativeProjection_Shutdown(void)
{
	if (projectionFeedback)
	{
		glDeleteBuffers(1, &projectionFeedback);
		projectionFeedback = 0;
		projectionCapacity = 0;
	}
	if (NativeBench_LevelProjection())
	{
		const struct NativeProjectionStats *s = &projectionStats;
		Platform_Log("[Projection] measured=%u exact=%u affine=%u invalid=%u over1/256=%u meanXY=%.8f maxXY=%.8f maxDepth=%.8f failures=%u\n",
		             s->measured, s->exact, s->affine, s->invalid, s->overThreshold, s->measured ? s->totalXY / s->measured : 0,
		             s->maxXY, s->maxDepth, projectionFailures);
	}
}

static bool NativeProjection_Capture(const GrVertex *vertices, int count, const struct NativeLevelFaces *faces)
{
	enum { COMPONENTS = 3 };
	const int bytes = count * COMPONENTS * sizeof(float);
	glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, projectionFeedback);
	if (count > projectionCapacity)
	{
		glBufferData(GL_TRANSFORM_FEEDBACK_BUFFER, bytes, NULL, GL_STREAM_READ);
		GLint size = 0;
		glGetBufferParameteriv(GL_TRANSFORM_FEEDBACK_BUFFER, GL_BUFFER_SIZE, &size);
		if (size != bytes)
		{
			return false;
		}
		projectionCapacity = count;
	}
	glEnable(GL_RASTERIZER_DISCARD);
	glBeginTransformFeedback(GL_POINTS);
	glDrawArrays(GL_POINTS, 0, count);
	glEndTransformFeedback();
	glDisable(GL_RASTERIZER_DISCARD);

	const float *points = glMapBufferRange(GL_TRANSFORM_FEEDBACK_BUFFER, 0, bytes, GL_MAP_READ_BIT);
	if (!points)
	{
		return false;
	}
	for (int i = 0; i < count; i++)
	{
		if (vertices[i].a == 0)
		{
			const float *p = points + COMPONENTS * i;
			const float screen[] = {p[0] + faces->offset[0], p[1] + faces->offset[1], p[2]};
			NativeProjectionStats_Add(&projectionStats, &vertices[i], screen);
		}
	}
	return glUnmapBuffer(GL_TRANSFORM_FEEDBACK_BUFFER) == GL_TRUE;
}

static void NativeProjection_Check(const GrVertex *vertices, int count, const struct NativeLevelFaces *faces)
{
	if (!projectionFeedback)
	{
		glGenBuffers(1, &projectionFeedback);
	}
	GLint previousBuffer, previousBase;
	glGetIntegerv(GL_TRANSFORM_FEEDBACK_BUFFER_BINDING, &previousBuffer);
	glGetIntegeri_v(GL_TRANSFORM_FEEDBACK_BUFFER_BINDING, 0, &previousBase);
	if (!projectionFeedback || !NativeProjection_Capture(vertices, count, faces))
	{
		projectionFailures++;
	}
	glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, previousBase);
	glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, previousBuffer);
}

static bool projectionPending;

static void NativeProjection_Apply(const struct NativeLevelFaces *faces)
{
	projectionPending = false;
	if (faces->hasProjection)
	{
		glUniform4fv(projectionRowsLoc, 3 * faces->viewCount, faces->viewRows[0][0]);
		glUniform3fv(projectionLensLoc, faces->viewCount, faces->lens[0]);
		glUniform2fv(projectionOffsetLoc, 1, faces->offset);
	}
	else
	{
		// Mixed draw offsets cannot share one projection.
		glUniform3f(projectionLensLoc, 0, 0, 0);
	}
}

static void NativeProjection_Prepare(GLuint program, const GrVertex *vertices, int count, const struct NativeLevelFaces *faces)
{
	// Normal draws upload uniforms on the first PSX shader bind for this batch.
	projectionPending = faces->hasOffset && (faces->direct || count > 0);
	if (projectionPending && faces->hasProjection && NativeBench_LevelProjection())
	{
		GLint previousProgram;
		glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
		glUseProgram(program);
		NativeProjection_Apply(faces);
		NativeProjection_Check(vertices, count, faces);
		glUseProgram(previousProgram);
	}
}
