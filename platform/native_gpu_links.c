#include <platform/native_gpu_links.h>
#include <platform/native_log.h>

#include <macros.h>

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define NATIVE_GPU_LINK_MAX_RANGES          64
#define NATIVE_GPU_LINK_FIRST_DYNAMIC_TOKEN 0x00f00000u

struct NativeGpuLinkRange
{
	char label[48];
	uintptr_t hostStart;
	uintptr_t hostEnd;
	uint32_t tokenStart;
	uint32_t tokenEnd;
};

global_variable struct NativeGpuLinkRange s_nativeGpuLinkRanges[NATIVE_GPU_LINK_MAX_RANGES];
global_variable int s_nativeGpuLinkRangeCount;
global_variable uint32_t s_nativeGpuLinkNextToken = NATIVE_GPU_LINK_FIRST_DYNAMIC_TOKEN;
// NOTE(penta3): Last-hit cache. DrawOTag validates every linked node's pointer
// through here, and consecutive OT nodes almost always live in the same arena, so
// remembering the previous range turns the per-node linear scan into one compare
// in the common case. Pure hint - falls back to the full scan, so behaviour is
// unchanged. Index (not pointer) so it stays valid if the range array is reset.
global_variable int s_lastHostRangeHit = 0;
// Token decoding walks the OT independently of host-side packet construction.
global_variable int s_lastTokenRangeHit;

static void NativeGpuLinks_WriteDiagnostics(FILE *stream, const void *hostPtr, const char *file, int line, const char *function)
{
	fprintf(stream, "\nGPU link failure time=%lld pointer=%p caller=%s:%d (%s) ranges=%d\n",
	        (long long)time(NULL), hostPtr, file, line, function, s_nativeGpuLinkRangeCount);
	for (int i = 0; i < s_nativeGpuLinkRangeCount; i++)
	{
		const struct NativeGpuLinkRange *range = &s_nativeGpuLinkRanges[i];
		const uintptr_t host = (uintptr_t)hostPtr;
		fprintf(stream, "  range[%d] %s host=[%p,%p) tokens=[%06x,%06x) ", i, range->label,
		        (void *)range->hostStart, (void *)range->hostEnd, range->tokenStart, range->tokenEnd);
		if (host < range->hostStart)
		{
			fprintf(stream, "before-start=%llu bytes\n", (unsigned long long)(range->hostStart - host));
		}
		else if (host >= range->hostEnd)
		{
			fprintf(stream, "past-end=%llu bytes\n", (unsigned long long)(host - range->hostEnd));
		}
		else
		{
			fprintf(stream, "inside offset=%llu bytes\n", (unsigned long long)(host - range->hostStart));
		}
	}
	fflush(stream);
}

static int NativeGpuLinks_AlignTokenSize(size_t size, uint32_t *tokenSizeOut)
{
	if ((size == 0) || (size > NATIVE_GPU_LINK_FIRST_DYNAMIC_TOKEN) || (size > (SIZE_MAX - 3u)))
	{
		return 0;
	}

	size_t alignedSize = (size + 3u) & ~(size_t)3u;
	if (alignedSize > NATIVE_GPU_LINK_FIRST_DYNAMIC_TOKEN)
	{
		return 0;
	}

	*tokenSizeOut = (uint32_t)alignedSize;
	return 1;
}

void NativeGpuLinks_Reset(void)
{
	s_nativeGpuLinkRangeCount = 0;
	s_nativeGpuLinkNextToken = NATIVE_GPU_LINK_FIRST_DYNAMIC_TOKEN;
	s_lastHostRangeHit = 0;
	s_lastTokenRangeHit = 0;
}

int NativeGpuLinks_IsTerminator(uint32_t token)
{
	return (token & 0x00ffffffu) == NATIVE_GPU_LINK_TERMINATOR;
}

int NativeGpuLinks_RegisterRange(const void *hostStart, size_t size, uint32_t *tokenStartOut)
{
	uint32_t tokenSize;

	if ((hostStart == NULL) || (size == 0))
	{
		return 0;
	}

	if (s_nativeGpuLinkRangeCount >= NATIVE_GPU_LINK_MAX_RANGES)
	{
		return 0;
	}

	if (!NativeGpuLinks_AlignTokenSize(size, &tokenSize) || (tokenSize > s_nativeGpuLinkNextToken))
	{
		return 0;
	}

	uintptr_t start = (uintptr_t)hostStart;
	uintptr_t end = start + (uintptr_t)size;
	if (end < start)
	{
		return 0;
	}

	s_nativeGpuLinkNextToken -= tokenSize;

	struct NativeGpuLinkRange *range = &s_nativeGpuLinkRanges[s_nativeGpuLinkRangeCount++];
	snprintf(range->label, sizeof(range->label), "%s", "unlabelled");
	range->hostStart = start;
	range->hostEnd = end;
	range->tokenStart = s_nativeGpuLinkNextToken;
	// Reserve whole words, but never decode the alignment padding as host memory.
	range->tokenEnd = s_nativeGpuLinkNextToken + (uint32_t)size;

	if (tokenStartOut != NULL)
	{
		*tokenStartOut = range->tokenStart;
	}

	return 1;
}

void NativeGpuLinks_RegisterRangeChecked(const char *label, const void *hostStart, size_t size)
{
	if (NativeGpuLinks_RegisterRange(hostStart, size, NULL))
	{
		snprintf(s_nativeGpuLinkRanges[s_nativeGpuLinkRangeCount - 1].label,
		         sizeof(s_nativeGpuLinkRanges[0].label), "%s", label);
		return;
	}

	fprintf(stderr, NATIVE_LOG_PREFIX "GPU link bridge failed to register %s range start=%p size=%zu\n", label, hostStart, size);
	abort();
}

static const struct NativeGpuLinkRange *NativeGpuLinks_FindHostRange(uintptr_t hostPtr)
{
	if (s_lastHostRangeHit < s_nativeGpuLinkRangeCount)
	{
		const struct NativeGpuLinkRange *cached = &s_nativeGpuLinkRanges[s_lastHostRangeHit];
		if ((hostPtr >= cached->hostStart) && (hostPtr < cached->hostEnd))
		{
			return cached;
		}
	}

	for (int i = 0; i < s_nativeGpuLinkRangeCount; i++)
	{
		const struct NativeGpuLinkRange *range = &s_nativeGpuLinkRanges[i];
		if ((hostPtr >= range->hostStart) && (hostPtr < range->hostEnd))
		{
			s_lastHostRangeHit = i;
			return range;
		}
	}

	return NULL;
}

static const struct NativeGpuLinkRange *NativeGpuLinks_FindTokenRange(uint32_t token)
{
	if (s_lastTokenRangeHit < s_nativeGpuLinkRangeCount)
	{
		const struct NativeGpuLinkRange *cached = &s_nativeGpuLinkRanges[s_lastTokenRangeHit];
		if (token >= cached->tokenStart && token < cached->tokenEnd)
		{
			return cached;
		}
	}

	for (int i = 0; i < s_nativeGpuLinkRangeCount; i++)
	{
		const struct NativeGpuLinkRange *range = &s_nativeGpuLinkRanges[i];
		if ((token >= range->tokenStart) && (token < range->tokenEnd))
		{
			s_lastTokenRangeHit = i;
			return range;
		}
	}

	return NULL;
}

uint32_t NativeGpuLinks_FromHostPointer(const void *hostPtr)
{
	return NativeGpuLinks_FromHostPointerAt(hostPtr, "unknown", 0, "NativeGpuLinks_FromHostPointer");
}

uint32_t NativeGpuLinks_FromHostPointerAt(const void *hostPtr, const char *file, int line, const char *function)
{
	uintptr_t host = (uintptr_t)hostPtr;
	const struct NativeGpuLinkRange *range = NativeGpuLinks_FindHostRange(host);

	if (range != NULL)
	{
		return range->tokenStart + (uint32_t)(host - range->hostStart);
	}

	fprintf(stderr, NATIVE_LOG_PREFIX "GPU link bridge has no token for host pointer %p\n", hostPtr);
	FILE *report = fopen("gpu-link-crash.log", "a");
	if (report != NULL)
	{
		NativeGpuLinks_WriteDiagnostics(report, hostPtr, file, line, function);
		fclose(report);
		fprintf(stderr, NATIVE_LOG_PREFIX "GPU diagnostics appended to gpu-link-crash.log\n");
	}
	NativeGpuLinks_WriteDiagnostics(stderr, hostPtr, file, line, function);
	abort();
}

void *NativeGpuLinks_ToHostPointer(uint32_t token)
{
	token &= 0x00ffffffu;
	if (NativeGpuLinks_IsTerminator(token))
	{
		return NULL;
	}

	const struct NativeGpuLinkRange *range = NativeGpuLinks_FindTokenRange(token);
	if (range != NULL)
	{
		return (void *)(range->hostStart + (uintptr_t)(token - range->tokenStart));
	}

	return NULL;
}

int NativeGpuLinks_IsRegisteredHostPointer(const void *hostPtr)
{
	return NativeGpuLinks_FindHostRange((uintptr_t)hostPtr) != NULL;
}

int NativeGpuLinks_IsRegisteredHostRange(const void *hostPtr, size_t size)
{
	if ((hostPtr == NULL) || (size == 0))
	{
		return 0;
	}

	uintptr_t start = (uintptr_t)hostPtr;
	uintptr_t end = start + (uintptr_t)size;
	if (end < start)
	{
		return 0;
	}

	for (int i = 0; i < s_nativeGpuLinkRangeCount; i++)
	{
		const struct NativeGpuLinkRange *range = &s_nativeGpuLinkRanges[i];
		if ((start >= range->hostStart) && (end <= range->hostEnd))
		{
			return 1;
		}
	}

	return 0;
}
