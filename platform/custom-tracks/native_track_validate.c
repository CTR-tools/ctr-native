#include <platform/custom-tracks/native_track_validate.h>
#include <platform/native_bytes.h>
#include <platform/native_dram_validate.h>

#include <stdint.h>

enum
{
	NATIVE_TRACK_WORD_BYTES = 4,
	NATIVE_TRACK_VRAM_HEADER_BYTES = 20,
	NATIVE_TRACK_VRAM_MULTI = 0x20,
	NATIVE_TRACK_VRAM_WIDTH = 1024,
	NATIVE_TRACK_VRAM_HEIGHT = 512,
};

static uint32_t NativeTrackValidate_Read32(const unsigned char *bytes)
{
	return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}

static uint16_t NativeTrackValidate_Read16(const unsigned char *bytes)
{
	return (uint16_t)((uint16_t)bytes[0] | (uint16_t)bytes[1] << 8);
}

int NativeTrackValidate_Lev(const void *data, size_t size)
{
	return NativeDramValidate_PointerMap(data, size, NATIVE_TRACK_LEV_HEADER_MIN_BYTES);
}

const unsigned char *NativeTrackValidate_LevPayload(const void *data, size_t size, size_t *payloadSize)
{
	if (!NativeTrackValidate_Lev(data, size))
	{
		return NULL;
	}
	size_t payload = NativeBytes_ReadLE32(data);
	if (payload > size - NATIVE_TRACK_WORD_BYTES || payload < NATIVE_TRACK_LEV_HEADER_MIN_BYTES)
	{
		return NULL;
	}
	*payloadSize = payload;
	return (const unsigned char *)data + NATIVE_TRACK_WORD_BYTES;
}

int NativeTrackValidate_Range(size_t size, size_t at, size_t count, size_t stride)
{
	return at <= size && count <= (size - at) / stride;
}

static int NativeTrackValidate_VramImage(const unsigned char *bytes, size_t size, NativeTrackVramImageVisitor visit, void *context)
{
	if (size < NATIVE_TRACK_VRAM_HEADER_BYTES)
	{
		return 0;
	}
	unsigned int x = NativeTrackValidate_Read16(bytes + 12);
	unsigned int y = NativeTrackValidate_Read16(bytes + 14);
	unsigned int width = NativeTrackValidate_Read16(bytes + 16);
	unsigned int height = NativeTrackValidate_Read16(bytes + 18);
	if (width == 0 || height == 0 || x >= NATIVE_TRACK_VRAM_WIDTH || y >= NATIVE_TRACK_VRAM_HEIGHT ||
	    width > NATIVE_TRACK_VRAM_WIDTH - x || height > NATIVE_TRACK_VRAM_HEIGHT - y ||
	    (size_t)width * height * 2 > size - NATIVE_TRACK_VRAM_HEADER_BYTES)
	{
		return 0;
	}
	if (visit != NULL)
	{
		visit(context, (int)x, (int)y, (int)width, (int)height, bytes + NATIVE_TRACK_VRAM_HEADER_BYTES);
	}
	return 1;
}

int NativeTrackValidate_VrmImages(const void *data, size_t size, NativeTrackVramImageVisitor visit, void *context)
{
	if (data == NULL || size < NATIVE_TRACK_WORD_BYTES)
	{
		return 0;
	}
	const unsigned char *bytes = data;
	if (NativeTrackValidate_Read32(bytes) != NATIVE_TRACK_VRAM_MULTI)
	{
		return NativeTrackValidate_VramImage(bytes, size, visit, context);
	}
	size_t position = NATIVE_TRACK_WORD_BYTES;
	while (position <= size && size - position >= NATIVE_TRACK_WORD_BYTES)
	{
		uint32_t rawSize = NativeTrackValidate_Read32(bytes + position);
		position += NATIVE_TRACK_WORD_BYTES;
		if (rawSize == 0)
		{
			return 1;
		}
		size_t imageSize = rawSize & ~UINT32_C(3);
		if (imageSize > size - position || !NativeTrackValidate_VramImage(bytes + position, imageSize, visit, context))
		{
			return 0;
		}
		position += imageSize;
	}
	return 0;
}

int NativeTrackValidate_Vrm(const void *data, size_t size)
{
	return NativeTrackValidate_VrmImages(data, size, NULL, NULL);
}
