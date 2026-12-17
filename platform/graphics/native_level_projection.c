#include <platform/graphics/native_projection_stats.h>
#include <platform/graphics/native_level_faces.h>
#include <platform/native_glad.h>
#include <platform/native_log.h>

// Diagnostic only. The extra pass uses the current streaming VAO and the
// resident level textures, without writing any color or depth attachments.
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

static bool NativeProjection_Capture(GLuint program, const GrVertex *vertices, int count, const struct NativeLevelFaces *faces)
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
	glUseProgram(program);
	glUniform4fv(glGetUniformLocation(program, "viewRows[0]"), 3, faces->viewRows[0]);
	glUniform3fv(glGetUniformLocation(program, "lens"), 1, faces->lens);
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

static void NativeProjection_Check(GLuint program, const GrVertex *vertices, int count, const struct NativeLevelFaces *faces)
{
	if (!projectionFeedback)
	{
		glGenBuffers(1, &projectionFeedback);
	}
	GLint previousProgram, previousBuffer, previousBase;
	glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
	glGetIntegerv(GL_TRANSFORM_FEEDBACK_BUFFER_BINDING, &previousBuffer);
	glGetIntegeri_v(GL_TRANSFORM_FEEDBACK_BUFFER_BINDING, 0, &previousBase);
	if (!projectionFeedback || !NativeProjection_Capture(program, vertices, count, faces))
	{
		projectionFailures++;
	}
	glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, previousBase);
	glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, previousBuffer);
	glUseProgram(previousProgram);
}
