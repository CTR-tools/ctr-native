#ifndef CTR_NATIVE_BYTES_H
#define CTR_NATIVE_BYTES_H

#include <stdint.h>

/* Little-endian reads from PS1 disc and file data. */
static inline unsigned int NativeBytes_ReadLE16(const unsigned char *p)
{
	return p[0] | (unsigned int)p[1] << 8;
}

static inline uint32_t NativeBytes_ReadLE32(const unsigned char *p)
{
	return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static inline void NativeBytes_WriteLE16(unsigned char *p, unsigned int value)
{
	p[0] = (unsigned char)value;
	p[1] = (unsigned char)(value >> 8);
}

static inline void NativeBytes_WriteLE32(unsigned char *p, uint32_t value)
{
	NativeBytes_WriteLE16(p, value & 0xffff);
	NativeBytes_WriteLE16(p + 2, value >> 16);
}

#endif
