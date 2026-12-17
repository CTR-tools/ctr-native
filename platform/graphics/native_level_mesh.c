#include <platform/native_renderer.h>
#include <platform/native_glad.h>
#include <string.h>

static GLuint levelVertices;
static GLuint levelIndices;
static GLuint levelVertexTexture, levelIndexTexture;

// Units 0–1 hold VRAM and the LUT, 2–6 are the anisotropic texture arrays.
enum { LEVEL_VERTEX_UNIT = 7, LEVEL_INDEX_UNIT = 8, LEVEL_SLOT_CAPACITY = 1 << 24 };

void NativeRenderer_ReleaseLevelMesh(void)
{
	if (levelVertexTexture || levelIndexTexture)
	{
		glDeleteTextures(1, &levelVertexTexture);
		glDeleteTextures(1, &levelIndexTexture);
		levelVertexTexture = levelIndexTexture = 0;
	}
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

static bool NativeLevelMesh_Bind(GLuint *texture, int unit, GLenum format, GLuint buffer, int texels)
{
	glGenTextures(1, texture);
	if (!*texture)
	{
		return false;
	}
	glActiveTexture(GL_TEXTURE0 + unit);
	glBindTexture(GL_TEXTURE_BUFFER, *texture);
	glTexBuffer(GL_TEXTURE_BUFFER, format, buffer);
	GLint width = 0;
	glGetTexLevelParameteriv(GL_TEXTURE_BUFFER, 0, GL_TEXTURE_WIDTH, &width);
	return width == texels;
}

bool NativeRenderer_UploadLevelMesh(const void *vertices, int vertexBytes, const void *indices, int indexBytes)
{
	if (levelVertices || levelIndices || !vertices || !indices || vertexBytes <= 0 || indexBytes <= 0 ||
	    !glMapBufferRange || !glUnmapBuffer || !glTexBuffer)
	{
		return false;
	}
	GLint limit = 0;
	glGetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE, &limit);
	if (vertexBytes / 4 > limit || indexBytes / 2 > limit || indexBytes / 2 > LEVEL_SLOT_CAPACITY)
	{
		return false;
	}
	GLint previous = 0, active = 0;
	glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
	glGetIntegerv(GL_COPY_WRITE_BUFFER, &previous);
	bool ready = NativeLevelMesh_Upload(&levelVertices, vertices, vertexBytes) &&
	             NativeLevelMesh_Upload(&levelIndices, indices, indexBytes) &&
	             NativeLevelMesh_Bind(&levelVertexTexture, LEVEL_VERTEX_UNIT, GL_RGBA8, levelVertices, vertexBytes / 4) &&
	             NativeLevelMesh_Bind(&levelIndexTexture, LEVEL_INDEX_UNIT, GL_R16UI, levelIndices, indexBytes / 2);
	glActiveTexture(active);
	glBindBuffer(GL_COPY_WRITE_BUFFER, (GLuint)previous);
	if (!ready)
	{
		NativeRenderer_ReleaseLevelMesh();
	}
	return ready;
}
