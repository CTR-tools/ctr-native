#include <platform/native_renderer.h>
#include <platform/native_glad.h>
#include <string.h>

static GLuint levelVertices;
static GLuint levelIndices;

void NativeRenderer_ReleaseLevelMesh(void)
{
	if (levelVertices)
	{
		glDeleteBuffers(1, &levelVertices);
		levelVertices = 0;
	}
	if (levelIndices)
	{
		glDeleteBuffers(1, &levelIndices);
		levelIndices = 0;
	}
}

static bool NativeLevelMesh_Upload(GLuint *buffer, const void *data, int bytes)
{
	glGenBuffers(1, buffer);
	if (!*buffer)
	{
		return false;
	}
	// COPY_WRITE leaves the streaming VBO and the VAO's index binding intact.
	glBindBuffer(GL_COPY_WRITE_BUFFER, *buffer);
	glBufferData(GL_COPY_WRITE_BUFFER, bytes, data, GL_STATIC_DRAW);
	GLint size = 0;
	glGetBufferParameteriv(GL_COPY_WRITE_BUFFER, GL_BUFFER_SIZE, &size);
	if (size != bytes)
	{
		return false;
	}

	// Benchmark preflight only. Never map these buffers during a draw.
	const void *stored = glMapBufferRange(GL_COPY_WRITE_BUFFER, 0, bytes, GL_MAP_READ_BIT);
	if (!stored)
	{
		return false;
	}
	bool identical = memcmp(stored, data, bytes) == 0;
	return glUnmapBuffer(GL_COPY_WRITE_BUFFER) && identical;
}

bool NativeRenderer_UploadLevelMesh(const void *vertices, int vertexBytes, const void *indices, int indexBytes)
{
	if (levelVertices || levelIndices || !vertices || !indices || vertexBytes <= 0 || indexBytes <= 0 ||
	    !glMapBufferRange || !glUnmapBuffer)
	{
		return false;
	}
	GLint previous = 0;
	glGetIntegerv(GL_COPY_WRITE_BUFFER, &previous);
	bool ready = NativeLevelMesh_Upload(&levelVertices, vertices, vertexBytes) &&
	             NativeLevelMesh_Upload(&levelIndices, indices, indexBytes);
	glBindBuffer(GL_COPY_WRITE_BUFFER, (GLuint)previous);
	if (!ready)
	{
		NativeRenderer_ReleaseLevelMesh();
	}
	return ready;
}
