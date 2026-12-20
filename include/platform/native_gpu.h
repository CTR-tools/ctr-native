/*
 * Derived from REDRIVER2/PsyCross MIT source:
 * externals/PsyCross/src/gpu/PsyX_GPU.h
 * See THIRD_PARTY_NOTICES.md for copyright and license details.
 */

#ifndef NATIVE_GPU_H
#define NATIVE_GPU_H

#include <macros.h>
#include <psx/libgte.h>
#include <psx/libgpu.h>

extern DISPENV activeDispEnv;
extern DRAWENV activeDrawEnv;
extern int g_GPUDisabledState;

struct NativeViewCommand
{
	u32 link;
	u8 rgb[3], code;
	RECT16 clip, window;
	s16 offset[2];
	u16 page;
	u8 dither, display, clear, reserved[3];
};

enum
{
	NATIVE_VIEW = 0xfa,
	NATIVE_VIEW_WORDS = sizeof(struct NativeViewCommand) / sizeof(u32) - 1
};
_Static_assert(sizeof(struct NativeViewCommand) <= sizeof(DR_ENV), "view must fit the draw environment slot");

int NativeGpu_HasPendingSplits(void);
void NativeGpu_Flush(void);
void NativeGpu_ClearPage(RECT16 rect, u8 r, u8 g, u8 b);
void NativeGpu_ClearDisplayPages(void);
void NativeGpu_CopyIntroPages(void);
void NativeGpu_SetFrameEnvironments(const DRAWENV *draw, const DISPENV *display);
void NativeGpu_SubmitScene(void);
void NativeGpu_DecodeScene(void);
void NativeGpu_SetUiBoundary(const void *boundary, bool timeStop);
// NULL packets replay the prepared OT exactly. A merged stream keeps its
// original slot markers while substituting reprojected world packets.
bool NativeGpu_DrawSample(u32 *root, u32 *const *packets, size_t count);

struct NativeScreenSpan
{
	uintptr_t first, end;
};

struct NativeScreenGroup
{
	struct NativeScreenSpan packets;
	int dx, dy;
};

struct NativeScreenElement
{
	uintptr_t address;
	uint64_t key;
};

struct NativeScreenLayers
{
	const struct NativeScreenElement *elements;
	size_t elementCount;
	uint64_t context;
	const struct NativeScreenGroup *groups;
	size_t groupCount;
	const struct NativeScreenGroup *panels;
	size_t panelCount;
	struct NativeScreenSpan fades;
};

void NativeGpu_PrepareScreenMotion(const struct NativeScreenLayers *layers);
void NativeGpu_BeginScreenMotion(const struct NativeScreenLayers *layers, int phase);
void NativeGpu_EndScreenMotion(void);
void NativeGpu_ReleaseScreenMotion(void);
// Styles one world viewport from its first ordering-table entry until the next
// viewport or the UI. A NULL entry forgets the slot.
struct NativeGpuViewStyle
{
	bool wireframe;
	bool textureless;
	// NATIVE_VIEW_TONE_COLORS PS1 color words, or NULL.
	const u16 *tonePalette;
};
void NativeGpu_SetViewStyle(int view, const void *firstEntry, struct NativeGpuViewStyle style);
void NativeGpu_SetTextX(POLY_GT4 *poly, float left, float right);
void ClearSplits(void);
void DrawAllSplits(void);
void ParsePrimitivesLinkedList(u32 *p, int singlePrimitive);
int NativeGpu_GetStateSize(void);
int NativeGpu_CaptureState(void *dst, int dstSize);
int NativeGpu_RestoreState(const void *src, int srcSize);

#endif
