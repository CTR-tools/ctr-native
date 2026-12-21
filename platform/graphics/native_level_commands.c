// Positions and normalized RGB share the same 16-byte point record.
CTR_STATIC_ASSERT(sizeof(struct NativeLevelPoint) == 16);
enum { COMMAND_UNIT = MODEL_TRANSFORM_UNIT + 1, POINT_UNIT, COLOR_UNIT };
static GLuint commandArray;
struct NativeCommandStream
{
	GLuint buffers[2], textures[3];
	size_t points;
};
static struct NativeCommandStream commandStreams[2];
static unsigned commandStreamIndex;
static bool commandBound;

static void NativeCommands_Bind(struct NativeCommandStream *stream, int unit, GLenum format, GLuint buffer)
{
	glActiveTexture(GL_TEXTURE0 + unit);
	glBindTexture(GL_TEXTURE_BUFFER, stream->textures[unit - COMMAND_UNIT]);
	glTexBuffer(GL_TEXTURE_BUFFER, format, buffer);
}

static void NativeCommands_Upload(const struct NativeLevelTriangle *commands, int count)
{
	if (!count)
	{
		return;
	}
	const u64 start = NativePerf_DetailStart();
	if (!commandArray)
	{
		glGenVertexArrays(1, &commandArray);
	}
	struct NativeCommandStream *stream = &commandStreams[commandStreamIndex];
	commandStreamIndex = (commandStreamIndex + 1) % len(commandStreams);
	if (!stream->buffers[0])
	{
		glGenBuffers(len(stream->buffers), stream->buffers);
		glGenTextures(len(stream->textures), stream->textures);
		glBindBuffer(GL_COPY_WRITE_BUFFER, stream->buffers[0]);
		glBufferData(GL_COPY_WRITE_BUFFER, MAX_VERTEX_BUFFER_SIZE / 3 * sizeof(*commands), NULL, GL_DYNAMIC_DRAW);
		// Two 24-byte commands span three RGBA32UI texels. Each reads two adjacent texels.
		NativeCommands_Bind(stream, COMMAND_UNIT, GL_RGBA32UI, stream->buffers[0]);
	}
	glBindBuffer(GL_COPY_WRITE_BUFFER, stream->buffers[0]);
	glBufferSubData(GL_COPY_WRITE_BUFFER, 0, count * sizeof(*commands), commands);
	if (nativeLevelFaces.pointCount)
	{
		glBindBuffer(GL_COPY_WRITE_BUFFER, stream->buffers[1]);
		if (nativeLevelFaces.pointCount > stream->points)
		{
			stream->points = nativeLevelFaces.pointCapacity;
			glBufferData(GL_COPY_WRITE_BUFFER, stream->points * sizeof(struct NativeLevelPoint), NULL, GL_DYNAMIC_DRAW);
			NativeCommands_Bind(stream, POINT_UNIT, GL_RGBA32F, stream->buffers[1]);
			NativeCommands_Bind(stream, COLOR_UNIT, GL_RGBA8, stream->buffers[1]);
		}
		glBufferSubData(GL_COPY_WRITE_BUFFER, 0, nativeLevelFaces.pointCount * sizeof(struct NativeLevelPoint),
		                nativeLevelFaces.points);
	}
	for (int i = 0; i < (nativeLevelFaces.pointCount ? 3 : 1); i++)
	{
		glActiveTexture(GL_TEXTURE0 + COMMAND_UNIT + i);
		glBindTexture(GL_TEXTURE_BUFFER, stream->textures[i]);
	}
	glBindBuffer(GL_COPY_WRITE_BUFFER, 0);
	glActiveTexture(GL_TEXTURE0);
	NativePerf_DetailEnd(NATIVE_DETAIL_GL_VERTICES, start);
}

static void NativeCommands_Shutdown(void)
{
	if (commandArray)
	{
		glDeleteVertexArrays(1, &commandArray);
		for (int i = 0; i < (int)len(commandStreams); i++)
		{
			struct NativeCommandStream *stream = &commandStreams[i];
			glDeleteBuffers(len(stream->buffers), stream->buffers);
			glDeleteTextures(len(stream->textures), stream->textures);
			*stream = (struct NativeCommandStream){0};
		}
		commandArray = 0;
		commandBound = false;
	}
}
