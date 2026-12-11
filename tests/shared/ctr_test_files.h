#ifndef CTR_TEST_FILES_H
#define CTR_TEST_FILES_H

// Binary fixture writers shared by the file-format suites.
#include <stdint.h>
#include <stdio.h>

#include "ctr_test.h"

static inline void CtrTest_WriteFile(const char *path, const void *data, size_t size)
{
	FILE *file = fopen(path, "wb");
	if (file == NULL || fwrite(data, 1, size, file) != size || fclose(file) != 0)
	{
		CtrTest_Bail("cannot write test fixture");
	}
}

static inline void CtrTest_PutLE32(unsigned char *out, uint32_t value)
{
	for (int i = 0; i < 4; i++)
	{
		out[i] = (unsigned char)(value >> (8 * i));
	}
}

#endif
