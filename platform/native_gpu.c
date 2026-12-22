#include <platform/graphics/native_effects.h>
#include <platform/graphics/native_order.h>
#include <platform/graphics/native_screen_draw.h>
/*
 * Derived from REDRIVER2/PsyCross MIT source:
 * externals/PsyCross/src/gpu/PsyX_GPU.cpp
 * See THIRD_PARTY_NOTICES.md for copyright and license details.
 */

#include <macros.h>
#include <platform/config/native_config.h>
#include <platform/graphics/native_text_vertices.h>
#include <platform/graphics/native_level_faces.h>
#include <platform/graphics/native_model_stream.h>
#include <platform/graphics/native_projected_quad.h>
#include "platform/native_gpu.h"

#include <platform.h>

#include <SDL3/SDL.h>

#include "platform/native_log.h"
#include "platform/native_perf.h"
#include "platform/native_renderer.h"
#include "graphics/native_screen_motion.h"

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <emmintrin.h>
#include <string.h>

void Platform_PollHostEvents(void);
extern int g_cfg_bilinearFiltering;
extern int g_dbg_emulatorPaused;
extern int g_dbg_polygonSelected;

#define NATIVE_GPU_LOG(fmt, ...)   Platform_Log("[CTR GPU] " fmt, __VA_ARGS__)
#define NATIVE_GPU_ERROR(fmt, ...) Platform_LogError("[CTR GPU] [%s] - " fmt, __func__, __VA_ARGS__)

// NOTE(aalhendi): Little-endian tag `CTRG` = CTR native GPU snapshot.
#define NATIVE_GPU_STATE_MAGIC     0x47525443
#define NATIVE_GPU_STATE_VERSION   2

#define GET_TPAGE_BLEND(tpage)     ((BlendMode)(((tpage >> 5) & 3) + 1))

#define GET_TPAGE_DITHER(tpage)    ((tpage >> 9) & 0x1)

#define GET_CLUT_X(clut)           ((clut & 0x3F) << 4)
#define GET_CLUT_Y(clut)           (clut >> 6)

internal s16 NativeGpu_SignExtend11(u32 value)
{
	value &= 0x7ff;
	return (s16)((value ^ 0x400) - 0x400);
}

DISPENV activeDispEnv;
DRAWENV activeDrawEnv;
int g_GPUDisabledState = 0;
global_variable const void *s_uiBoundary;
global_variable bool s_timeStopPalette;

void NativeGpu_SetUiBoundary(const void *boundary, bool timeStop)
{
	s_uiBoundary = boundary;
	s_timeStopPalette = timeStop;
}

static struct
{
	struct NativeScreenStream fades;
	struct NativeScreenFrame current, previous;
	const struct NativeScreenLayers *layers;
	int phase;
} s_screenMotion;

void NativeGpu_PrepareScreenMotion(const struct NativeScreenLayers *layers)
{
	struct NativeScreenFrame old = s_screenMotion.previous;
	s_screenMotion.previous = s_screenMotion.current;
	s_screenMotion.current = old;
	NativeScreen_Index(&s_screenMotion.current, layers);
	if (s_screenMotion.current.context != s_screenMotion.previous.context)
	{
		s_screenMotion.fades.count = 0;
	}
}

void NativeGpu_BeginScreenMotion(const struct NativeScreenLayers *layers, int phase)
{
	s_screenMotion.layers = layers;
	s_screenMotion.phase = phase;
	s_screenMotion.fades.cursor = 0;
	if (phase == FP_ONE || !layers)
	{
		s_screenMotion.fades.count = 0;
	}
}

void NativeGpu_EndScreenMotion(void)
{
	s_screenMotion.layers = NULL;
}

void NativeGpu_ReleaseScreenMotion(void)
{
	NativeScreen_Clear(&s_screenMotion.current);
	NativeScreen_Clear(&s_screenMotion.previous);
	free(s_screenMotion.fades.vertices);
	memset(&s_screenMotion, 0, sizeof(s_screenMotion));
}

static bool NativeGpu_InScreenSpan(uintptr_t address, struct NativeScreenSpan span)
{
	return address >= span.first && address < span.end;
}

// Repeated glyphs and icons have no stable identity in the ordering table.
// Only move packets explicitly grouped by the owner of the animation.
static const struct NativeScreenGroup *NativeGpu_FindGroup(const struct NativeScreenGroup *groups, size_t count, uintptr_t address)
{
	if (count && address >= groups[0].packets.first && address < groups[count - 1].packets.end)
	{
		for (size_t i = 0; i < count; i++)
		{
			if (NativeGpu_InScreenSpan(address, groups[i].packets))
			{
				return &groups[i];
			}
		}
	}
	return NULL;
}

static void NativeGpu_ScreenPacket(uintptr_t address, GrVertex *vertices, size_t count)
{
	const struct NativeScreenLayers *layers = s_screenMotion.layers;
	if (NativeGpu_InScreenSpan(address, layers->fades))
	{
		if (s_screenMotion.phase == FP_ONE)
		{
			NativeScreen_Append(&s_screenMotion.fades, vertices, count);
		}
		else
		{
			NativeScreen_SampleFade(&s_screenMotion.fades, vertices, count, (float)s_screenMotion.phase / FP_ONE);
		}
		return;
	}
	const struct NativeScreenGroup *group = NativeGpu_FindGroup(layers->groups, layers->groupCount, address);
	if (!group)
	{
		group = NativeGpu_FindGroup(layers->panels, layers->panelCount, address);
	}
	if (!group)
	{
		NativeScreen_Transform(&s_screenMotion.current, &s_screenMotion.previous, layers, address, vertices, count, s_screenMotion.phase);
	}
	else if (s_screenMotion.phase != FP_ONE)
	{
		float back = 1.0f - (float)s_screenMotion.phase / FP_ONE;
		for (size_t j = 0; j < count; j++)
		{
			vertices[j].x -= group->dx * back;
			vertices[j].y -= group->dy * back;
		}
	}
}

#define NATIVE_GPU_MAX_VIEWS 4

typedef struct
{
	const void *firstEntry;
	struct NativeGpuViewStyle style;
} NativeGpuPendingView;

global_variable NativeGpuPendingView s_viewStyles[NATIVE_GPU_MAX_VIEWS];

void NativeGpu_SetViewStyle(int view, const void *firstEntry, struct NativeGpuViewStyle style)
{
	if (view >= 0 && view < NATIVE_GPU_MAX_VIEWS)
	{
		s_viewStyles[view] = (NativeGpuPendingView){firstEntry, style};
	}
}
enum NativeTextureSource
{
	TEXTURE_LIVE,
	TEXTURE_RESIDENT,
	TEXTURE_BASE_ONLY
};

typedef struct
{
	// Snapshot only the state consumed by DrawSplit. The packed PS1 draw
	// commands and offsets have already been applied during parsing.
	RECT16 clip;
	RECT16 display;
	s16 overrideWidth, overrideHeight;
	BlendMode blendMode;
	TexFormat texFormat;
	TextureID textureId;
	int drawPrimMode;
	struct NativeGpuViewStyle style;
	int startVertex;
	int numVerts;
	const char *debugText;
	bool drawOnScreen;
	bool interlaced;
	bool psxTexturedSemiTrans;
	bool psxTextureOutputSTP;
	bool psxDrawMaskSet;
	u8 textureSource;
	bool clearBeforeDraw;
	u8 geometry; // NativeGeometry
} GPUDrawSplit;

// Large enough that a heavy frame stays in one batch: a second vertex upload in
// the same frame stalls on the draws of the first.
#define MAX_DRAW_SPLITS 16384
// The longest supported line packet emits three quads after one AddSplit.
#define NATIVE_GPU_MAX_VERTICES_PER_PRIMITIVE 18

typedef struct
{
	const char *currentSplitDebugText;
	TextureID overrideTexture;
	int overrideTextureWidth;
	int overrideTextureHeight;

	int drawPrimMode;
	bool psxDrawMaskSet;
	bool framebufferFeedbackRunActive;
	bool uiPhase;
	bool spritePrimitive;
	struct NativeGpuViewStyle viewStyle;
	bool viewClearPending;

	GrVertex vertexBuffer[MAX_VERTEX_BUFFER_SIZE];
	GPUDrawSplit splits[MAX_DRAW_SPLITS];
	int vertexIndex;
	struct NativeLevelTriangle levelTriangles[MAX_VERTEX_BUFFER_SIZE / 3];
	int levelCount;
	int modelVertices;
	int splitIndex;
	// Vertices before this index already carry their texture format.
	int formatStampedVertex;
	TexFormat pendingFormat;
} NativeGpuState;

global_variable NativeGpuState s_gpu;

// Keep parsing the OT for VRAM transfers, state changes and offscreen work.
// Only the disposable screen raster is omitted on an overdue tick.
static bool s_skipScreenRaster;

static void NativeGpu_SkipScreenRaster(bool skip)
{
	s_skipScreenRaster = skip;
}

internal void NativeGpu_SetCurrentViewStyle(struct NativeGpuViewStyle style)
{
	s_gpu.viewStyle = style;
	s_gpu.viewClearPending = style.wireframe;
}

internal bool NativeGpu_EnterViewAt(const void *entry)
{
	bool changed = false;
	for (int view = 0; view < NATIVE_GPU_MAX_VIEWS; view++)
	{
		if (s_viewStyles[view].firstEntry == entry)
		{
			NativeGpu_SetCurrentViewStyle(s_viewStyles[view].style);
			s_viewStyles[view].firstEntry = NULL;
			changed = true;
		}
	}
	return changed;
}

struct NativeGpuSnapshot
{
	u32 magic;
	u32 version;
	u32 size;
	DRAWENV drawEnv;
	DISPENV dispEnv;
	s32 gpuDisabledState;
	s32 psxDrawMaskSet;
	u16 vram[VRAM_WIDTH * VRAM_HEIGHT];
};

int NativeGpu_HasPendingSplits(void)
{
	return s_gpu.splitIndex > 0;
}

void ClearSplits(void)
{
	s_gpu.currentSplitDebugText = NULL;
	s_gpu.vertexIndex = 0;
	s_gpu.levelCount = 0;
	s_gpu.modelVertices = 0;
	s_gpu.splitIndex = 0;
	s_gpu.formatStampedVertex = 0;
	s_gpu.splits[0].texFormat = (TexFormat)0xFFFF;
	s_gpu.splits[0].psxTexturedSemiTrans = false;
	s_gpu.splits[0].psxTextureOutputSTP = false;
	s_gpu.splits[0].psxDrawMaskSet = false;
	s_gpu.splits[0].style = (struct NativeGpuViewStyle){0};
	s_gpu.framebufferFeedbackRunActive = false;
}

int NativeGpu_GetStateSize(void)
{
	return (int)sizeof(struct NativeGpuSnapshot);
}

int NativeGpu_CaptureState(void *dst, int dstSize)
{
	struct NativeGpuSnapshot *snapshot = (struct NativeGpuSnapshot *)dst;

	if ((dst == NULL) || (dstSize < (int)sizeof(*snapshot)))
	{
		return 0;
	}
	if (NativeRenderer_GetVRAMStateSize() != (int)sizeof(snapshot->vram))
	{
		return 0;
	}

	memset(snapshot, 0, sizeof(*snapshot));
	snapshot->magic = NATIVE_GPU_STATE_MAGIC;
	snapshot->version = NATIVE_GPU_STATE_VERSION;
	snapshot->size = sizeof(*snapshot);
	snapshot->drawEnv = activeDrawEnv;
	snapshot->dispEnv = activeDispEnv;
	snapshot->gpuDisabledState = g_GPUDisabledState;
	snapshot->psxDrawMaskSet = s_gpu.psxDrawMaskSet;

	return NativeRenderer_CaptureVRAMState(snapshot->vram, sizeof(snapshot->vram));
}

int NativeGpu_RestoreState(const void *src, int srcSize)
{
	const struct NativeGpuSnapshot *snapshot = (const struct NativeGpuSnapshot *)src;

	if ((src == NULL) || (srcSize < (int)sizeof(*snapshot)))
	{
		return 0;
	}
	if ((snapshot->magic != NATIVE_GPU_STATE_MAGIC) || (snapshot->version != NATIVE_GPU_STATE_VERSION) || (snapshot->size != sizeof(*snapshot)))
	{
		return 0;
	}
	if ((snapshot->gpuDisabledState < 0) || (snapshot->gpuDisabledState > 1) || (snapshot->psxDrawMaskSet < 0) || (snapshot->psxDrawMaskSet > 1))
	{
		return 0;
	}
	if (NativeRenderer_GetVRAMStateSize() != (int)sizeof(snapshot->vram))
	{
		return 0;
	}
	if (!NativeRenderer_RestoreVRAMState(snapshot->vram, sizeof(snapshot->vram)))
	{
		return 0;
	}

	// A restored scene can have the same menu and level keys as the old one.
	NativeGpu_ReleaseScreenMotion();
	activeDrawEnv = snapshot->drawEnv;
	activeDispEnv = snapshot->dispEnv;
	g_GPUDisabledState = snapshot->gpuDisabledState;
	s_gpu.psxDrawMaskSet = snapshot->psxDrawMaskSet;
	ClearSplits();
	return 1;
}

internal void DrawEnvDimensionsInt(int *width, int *height)
{
	if (activeDrawEnv.dfe)
	{
		*width = activeDispEnv.disp.w;
		*height = activeDispEnv.disp.h;
	}
	else
	{
		*width = activeDrawEnv.clip.w;
		*height = activeDrawEnv.clip.h;
	}
}

void DrawEnvOffset(float *ofsX, float *ofsY)
{
	if (activeDrawEnv.dfe)
	{
		int w, h;
		DrawEnvDimensionsInt(&w, &h);

		if (w <= 0)
		{
			w = 1;
		}

		// NOTE(aalhendi): Convert PS1 VRAM-page draw offsets into display-relative host-screen offsets.
		// CTR alternates draw pages at y=0 and y=0x128; using raw modulo VRAM offsets shifts every other native frame vertically.
		*ofsX = activeDrawEnv.ofs[0] - activeDispEnv.disp.x;
		*ofsY = activeDrawEnv.ofs[1] - activeDispEnv.disp.y;
	}
	else
	{
		*ofsX = activeDrawEnv.ofs[0] - activeDrawEnv.clip.x;
		*ofsY = activeDrawEnv.ofs[1] - activeDrawEnv.clip.y;
	}
}

void LineSwapSourceVerts(VERTTYPE **p0, VERTTYPE **p1, u8 **c0, u8 **c1)
{
	// swap line coordinates for left-to-right and up-to-bottom direction
	if (((*p0)[0] > (*p1)[0]) || ((*p0)[1] > (*p1)[1] && (*p0)[0] == (*p1)[0]))
	{
		VERTTYPE *tmp = *p0;
		*p0 = *p1;
		*p1 = tmp;

		u8 *tmpCol = *c0;
		*c0 = *c1;
		*c1 = tmpCol;
	}
}

static void NativeGpu_LineCorners(GrVertex *vertex, float x0, float y0, float x1, float y1, bool horizontal)
{
	float x, y;
	DrawEnvOffset(&x, &y);
	const float w = horizontal ? 0 : 1;
	const float h = horizontal ? 1 : 0;
	vertex[0] = (GrVertex){.x = x0 + x, .y = y0 + y};
	vertex[1] = (GrVertex){.x = x1 + x + h, .y = y1 + y + w};
	vertex[2] = (GrVertex){.x = vertex[1].x + w, .y = vertex[1].y + h};
	vertex[3] = (GrVertex){.x = vertex[0].x + w, .y = vertex[0].y + h};
}

void MakeLineArray(GrVertex *vertex, VERTTYPE *p0, VERTTYPE *p1)
{
	const VERTTYPE dx = p1[0] - p0[0];
	const VERTTYPE dy = p1[1] - p0[1];
	NativeGpu_LineCorners(vertex, p0[0], p0[1], p1[0], p1[1], dx > abs((s16)dy));
}

// Native models and projected effects carry their own vertices. Remaining
// polygons in the UI table are affine, including tagless draw-mode payloads.
static inline bool NativeGpu_ScreenCoordinates(void)
{
	return s_gpu.uiPhase && g_config.renderer == RENDERER_NATIVE;
}

static inline void NativeGpu_MakePolygon(GrVertex *vertex, VERTTYPE *const *points, int count)
{
	float ofsX, ofsY;
	DrawEnvOffset(&ofsX, &ofsY);
	memset(vertex, 0, sizeof(*vertex) * count);

	if (!NATIVE_PGXP_ACTIVE())
	{
		for (int i = 0; i < count; i++)
		{
			vertex[i].x = points[i][0] + ofsX;
			vertex[i].y = points[i][1] + ofsY;
		}
		return;
	}

	bool perspective = true;
	float depth[4];
	for (int i = 0; i < count; i++)
	{
		const VERTTYPE *point = points[i];
		assert(point);
		NativePgxpVertex precise;
		const u32 sxy = (u16)point[0] | ((u32)(u16)point[1] << 16);
		if (NativePgxp_Lookup(point, sxy, &precise))
		{
			vertex[i].x = precise.x + ofsX;
			vertex[i].y = precise.y + ofsY;
			depth[i] = precise.w;
			perspective &= precise.w > 0.0f;
			continue;
		}
		vertex[i].x = point[0] + ofsX;
		vertex[i].y = point[1] + ofsY;
		perspective = false;
	}

	// Shared corners keep precise XY even when one missing depth makes the whole polygon affine.
	if (perspective)
	{
		for (int i = 0; i < count; i++)
		{
			vertex[i].w = depth[i];
		}
	}
}

void MakeVertexTriangle(GrVertex *vertex, VERTTYPE *p0, VERTTYPE *p1, VERTTYPE *p2)
{
	VERTTYPE *const points[] = {p0, p1, p2};
	NativeGpu_MakePolygon(vertex, points, len(points));
}

void MakeVertexQuad(GrVertex *vertex, VERTTYPE *p0, VERTTYPE *p1, VERTTYPE *p2, VERTTYPE *p3)
{
	VERTTYPE *const points[] = {p0, p1, p2, p3};
	NativeGpu_MakePolygon(vertex, points, len(points));
}

void MakeVertexRect(GrVertex *vertex, VERTTYPE *p0, s16 w, s16 h)
{
	assert(p0);

	float ofsX, ofsY;
	DrawEnvOffset(&ofsX, &ofsY);

	memset(vertex, 0, sizeof(GrVertex) * 4);

	vertex[0].x = p0[0] + ofsX;
	vertex[0].y = p0[1] + ofsY;

	vertex[1].x = vertex[0].x;
	vertex[1].y = vertex[0].y + h;

	vertex[2].x = vertex[0].x + w;
	vertex[2].y = vertex[0].y + h;

	vertex[3].x = vertex[0].x + w;
	vertex[3].y = vertex[0].y;
}

void MakeTexcoordQuad(GrVertex *vertex, const u8 *uv0, const u8 *uv1, const u8 *uv2, const u8 *uv3, s16 page, u16 clut, u8 dither)
{
	assert(uv0);
	assert(uv1);
	assert(uv2);
	assert(uv3);

	const u8 bright = 2;
	const short texPage = GetTPageBase(page);

	vertex[0].u = uv0[0];
	vertex[0].v = uv0[1];
	vertex[0].bright = bright;
	vertex[0].dither = dither;
	vertex[0].page = texPage;
	vertex[0].clut = clut;

	vertex[1].u = uv1[0];
	vertex[1].v = uv1[1];
	vertex[1].bright = bright;
	vertex[1].dither = dither;
	vertex[1].page = texPage;
	vertex[1].clut = clut;

	vertex[2].u = uv2[0];
	vertex[2].v = uv2[1];
	vertex[2].bright = bright;
	vertex[2].dither = dither;
	vertex[2].page = texPage;
	vertex[2].clut = clut;

	vertex[3].u = uv3[0];
	vertex[3].v = uv3[1];
	vertex[3].bright = bright;
	vertex[3].dither = dither;
	vertex[3].page = texPage;
	vertex[3].clut = clut;
	/*
	if (g_cfg_bilinearFiltering)
	{
	    vertex[0].tcx = -1;
	    vertex[0].tcy = -1;

	    vertex[1].tcx = -1;
	    vertex[1].tcy = -1;

	    vertex[2].tcx = -1;
	    vertex[2].tcy = -1;

	    vertex[3].tcx = -1;
	    vertex[3].tcy = -1;
	}*/
}

void MakeTexcoordTriangle(GrVertex *vertex, const u8 *uv0, const u8 *uv1, const u8 *uv2, s16 page, u16 clut, u8 dither)
{
	assert(uv0);
	assert(uv1);
	assert(uv2);

	const u8 bright = 2;
	const short texPage = GetTPageBase(page);

	vertex[0].u = uv0[0];
	vertex[0].v = uv0[1];
	vertex[0].bright = bright;
	vertex[0].dither = dither;
	vertex[0].page = texPage;
	vertex[0].clut = clut;

	vertex[1].u = uv1[0];
	vertex[1].v = uv1[1];
	vertex[1].bright = bright;
	vertex[1].dither = dither;
	vertex[1].page = texPage;
	vertex[1].clut = clut;

	vertex[2].u = uv2[0];
	vertex[2].v = uv2[1];
	vertex[2].bright = bright;
	vertex[2].dither = dither;
	vertex[2].page = texPage;
	vertex[2].clut = clut;
	/*
	if (g_cfg_bilinearFiltering)
	{
	    vertex[0].tcx = -1;
	    vertex[0].tcy = -1;

	    vertex[1].tcx = -1;
	    vertex[1].tcy = -1;

	    vertex[2].tcx = -1;
	    vertex[2].tcy = -1;

	    vertex[3].tcx = -1;
	    vertex[3].tcy = -1;
	}*/
}

void MakeTexcoordRect(GrVertex *vertex, u8 *uv, s16 page, u16 clut, s16 w, s16 h)
{
	assert(uv);

	// sim overflow
	if ((int)uv[0] + w > 255)
	{
		w = 255 - uv[0];
	}
	if ((int)uv[1] + h > 255)
	{
		h = 255 - uv[1];
	}

	const u8 bright = 2;
	const u8 dither = 0;
	const short texPage = GetTPageBase(page);

	vertex[0].u = uv[0];
	vertex[0].v = uv[1];
	vertex[0].bright = bright;
	vertex[0].dither = dither;
	vertex[0].page = texPage;
	vertex[0].clut = clut;

	vertex[1].u = uv[0];
	vertex[1].v = uv[1] + h;
	vertex[1].bright = bright;
	vertex[1].dither = dither;
	vertex[1].page = texPage;
	vertex[1].clut = clut;

	vertex[2].u = uv[0] + w;
	vertex[2].v = uv[1] + h;
	vertex[2].bright = bright;
	vertex[2].dither = dither;
	vertex[2].page = texPage;
	vertex[2].clut = clut;

	vertex[3].u = uv[0] + w;
	vertex[3].v = uv[1];
	vertex[3].bright = bright;
	vertex[3].dither = dither;
	vertex[3].page = texPage;
	vertex[3].clut = clut;

	if (g_cfg_bilinearFiltering)
	{
		vertex[0].tcx = -1;
		vertex[0].tcy = -1;

		vertex[1].tcx = -1;
		vertex[1].tcy = -1;

		vertex[2].tcx = -1;
		vertex[2].tcy = -1;

		vertex[3].tcx = -1;
		vertex[3].tcy = -1;
	}
}

void MakeTexcoordLineZero(GrVertex *vertex, u8 dither)
{
	const u8 bright = 1;

	vertex[0].u = 0;
	vertex[0].v = 0;
	vertex[0].bright = bright;
	vertex[0].dither = dither;
	vertex[0].page = 0;
	vertex[0].clut = 0;

	vertex[1].u = 0;
	vertex[1].v = 0;
	vertex[1].bright = bright;
	vertex[1].dither = dither;
	vertex[1].page = 0;
	vertex[1].clut = 0;

	vertex[2].u = 0;
	vertex[2].v = 0;
	vertex[2].bright = bright;
	vertex[2].dither = dither;
	vertex[2].page = 0;
	vertex[2].clut = 0;

	vertex[3].u = 0;
	vertex[3].v = 0;
	vertex[3].bright = bright;
	vertex[3].dither = dither;
	vertex[3].page = 0;
	vertex[3].clut = 0;
}

void MakeTexcoordTriangleZero(GrVertex *vertex, u8 dither)
{
	const u8 bright = 1;

	vertex[0].u = 0;
	vertex[0].v = 0;
	vertex[0].bright = bright;
	vertex[0].dither = dither;
	vertex[0].page = 0;
	vertex[0].clut = 0;

	vertex[1].u = 0;
	vertex[1].v = 0;
	vertex[1].bright = bright;
	vertex[1].dither = dither;
	vertex[1].page = 0;
	vertex[1].clut = 0;

	vertex[2].u = 0;
	vertex[2].v = 0;
	vertex[2].bright = bright;
	vertex[2].dither = dither;
	vertex[2].page = 0;
	vertex[2].clut = 0;
}

void MakeTexcoordQuadZero(GrVertex *vertex, u8 dither)
{
	const u8 bright = 1;

	vertex[0].u = 0;
	vertex[0].v = 0;
	vertex[0].bright = bright;
	vertex[0].dither = dither;
	vertex[0].page = 0;
	vertex[0].clut = 0;

	vertex[1].u = 0;
	vertex[1].v = 0;
	vertex[1].bright = bright;
	vertex[1].dither = dither;
	vertex[1].page = 0;
	vertex[1].clut = 0;

	vertex[2].u = 0;
	vertex[2].v = 0;
	vertex[2].bright = bright;
	vertex[2].dither = dither;
	vertex[2].page = 0;
	vertex[2].clut = 0;

	vertex[3].u = 0;
	vertex[3].v = 0;
	vertex[3].bright = bright;
	vertex[3].dither = dither;
	vertex[3].page = 0;
	vertex[3].clut = 0;
}

void MakeColourNoShade(GrVertex *vertex, int n)
{
	--n;
	while (n >= 0)
	{
		vertex[n].r = 128;
		vertex[n].g = 128;
		vertex[n].b = 128;
		vertex[n].a = 255;
		--n;
	}
}

void MakeColourLine(GrVertex *vertex, bool shadeTexOn, const u8 *col0, const u8 *col1)
{
	if (!shadeTexOn)
	{
		MakeColourNoShade(vertex, 4);
		return;
	}
	assert(col0);
	assert(col1);

	vertex[0].r = col0[0];
	vertex[0].g = col0[1];
	vertex[0].b = col0[2];
	vertex[0].a = 255;

	vertex[1].r = col1[0];
	vertex[1].g = col1[1];
	vertex[1].b = col1[2];
	vertex[1].a = 255;

	vertex[2].r = col1[0];
	vertex[2].g = col1[1];
	vertex[2].b = col1[2];
	vertex[2].a = 255;

	vertex[3].r = col0[0];
	vertex[3].g = col0[1];
	vertex[3].b = col0[2];
	vertex[3].a = 255;
}

void MakeColourTriangle(GrVertex *vertex, bool shadeTexOn, const u8 *col0, const u8 *col1, const u8 *col2)
{
	if (!shadeTexOn)
	{
		MakeColourNoShade(vertex, 3);
		return;
	}

	assert(col0);
	assert(col1);
	assert(col2);

	vertex[0].r = col0[0];
	vertex[0].g = col0[1];
	vertex[0].b = col0[2];
	vertex[0].a = 255;

	vertex[1].r = col1[0];
	vertex[1].g = col1[1];
	vertex[1].b = col1[2];
	vertex[1].a = 255;

	vertex[2].r = col2[0];
	vertex[2].g = col2[1];
	vertex[2].b = col2[2];
	vertex[2].a = 255;
}

void MakeColourQuad(GrVertex *vertex, bool shadeTexOn, const u8 *col0, const u8 *col1, const u8 *col2, const u8 *col3)
{
	if (!shadeTexOn)
	{
		MakeColourNoShade(vertex, 4);
		return;
	}

	assert(col0);
	assert(col1);
	assert(col2);
	assert(col3);

	vertex[0].r = col0[0];
	vertex[0].g = col0[1];
	vertex[0].b = col0[2];
	vertex[0].a = 255;

	vertex[1].r = col1[0];
	vertex[1].g = col1[1];
	vertex[1].b = col1[2];
	vertex[1].a = 255;

	vertex[2].r = col2[0];
	vertex[2].g = col2[1];
	vertex[2].b = col2[2];
	vertex[2].a = 255;

	vertex[3].r = col3[0];
	vertex[3].g = col3[1];
	vertex[3].b = col3[2];
	vertex[3].a = 255;
}

void TriangulateQuad()
{
	/*
	Triangulate like this:

	v0--v1
	|  / |
	| /  |
	v2--v3

	NOTE: v2 swapped with v3 during primitive parsing but it not shown here
	*/

	s_gpu.vertexBuffer[s_gpu.vertexIndex + 4] = s_gpu.vertexBuffer[s_gpu.vertexIndex + 3];

	s_gpu.vertexBuffer[s_gpu.vertexIndex + 5] = s_gpu.vertexBuffer[s_gpu.vertexIndex + 2];
	s_gpu.vertexBuffer[s_gpu.vertexIndex + 2] = s_gpu.vertexBuffer[s_gpu.vertexIndex + 3];
	s_gpu.vertexBuffer[s_gpu.vertexIndex + 3] = s_gpu.vertexBuffer[s_gpu.vertexIndex + 1];
}

//------------------------------------------------------------------------------------------------------------------------

internal bool NativeGpu_RectOverlaps(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh)
{
	return (aw > 0) && (ah > 0) && (bw > 0) && (bh > 0) && (ax < bx + bw) && (bx < ax + aw) && (ay < by + bh) && (by < ay + ah);
}

internal bool NativeGpu_TPageOverlapsActiveDrawPage(int tpage)
{
	if (s_gpu.overrideTexture != 0) { return false; }
	const int pageX = (tpage & 0xf) << 6;
	const int pageY = (tpage & 0x10) ? 0x100 : 0;
	const int pageW = 0x100;
	const int pageH = 0x100;

	if (!activeDrawEnv.dfe)
	{
		return false;
	}

	if (GetTPageFormat(tpage) != TF_16_BIT)
	{
		return false;
	}

	return NativeGpu_RectOverlaps(pageX, pageY, pageW, pageH, activeDrawEnv.clip.x, activeDrawEnv.clip.y, activeDrawEnv.clip.w, activeDrawEnv.clip.h);
}

internal void NativeGpu_PrepareFramebufferFeedback(int tpage)
{
	if (!NativeGpu_TPageOverlapsActiveDrawPage(tpage))
	{
		return;
	}

	if (s_skipScreenRaster || s_gpu.framebufferFeedbackRunActive)
	{
		return;
	}

	// NOTE(aalhendi): PS1 can draw into VRAM and immediately texture from that
	// same draw page. Native batches primitives, so screen-feedback effects
	// like heat warp need an explicit barrier before their framebuffer-sampling
	// polygons consume the VRAM texture.
	if (NativeGpu_HasPendingSplits())
	{
		DrawAllSplits();
	}

	NativeRenderer_StoreFrameBuffer(activeDrawEnv.clip.x, activeDrawEnv.clip.y, activeDrawEnv.clip.w, activeDrawEnv.clip.h);
	s_gpu.framebufferFeedbackRunActive = true;
}

static inline int NativeGpu_StreamEnd(const GPUDrawSplit *split)
{
	return split->geometry == NATIVE_GEOMETRY_LEVEL ? s_gpu.levelCount * 3 : s_gpu.vertexIndex;
}

// Based on CTR Archipelago's split-table flush: preserve parser state which
// ClearSplits resets but which belongs to the current primitive stream.
internal void NativeGpu_FlushFullBatch(void)
{
	const char *debugText = s_gpu.currentSplitDebugText;
	bool feedbackRunActive = s_gpu.framebufferFeedbackRunActive;
	GPUDrawSplit *current = &s_gpu.splits[s_gpu.splitIndex];
	current->numVerts = NativeGpu_StreamEnd(current) - current->startVertex;
	DrawAllSplits();
	s_gpu.currentSplitDebugText = debugText;
	s_gpu.framebufferFeedbackRunActive = feedbackRunActive;
}

// The PSX shader reads each vertex's format, so primitives of different formats
// can share a split. A primitive's vertices are written after its AddSplit call,
// so they are stamped when the next primitive (or the draw) starts.
internal void NativeGpu_StampVertexFormats(void)
{
	for (int i = s_gpu.formatStampedVertex; i < s_gpu.vertexIndex; i++)
	{
		s_gpu.vertexBuffer[i].format = (s8)s_gpu.pendingFormat;
	}
	s_gpu.formatStampedVertex = s_gpu.vertexIndex;
}

// Only the RGBA override texture has its own shader; the indexed formats share one.
internal bool NativeGpu_SameShader(TexFormat a, TexFormat b)
{
	return (a == TF_32_BIT_RGBA) == (b == TF_32_BIT_RGBA);
}

// Only mixed palettes need separate opaque and blended passes.
internal enum NativeClutBlend NativeGpu_TextureBlend(TexFormat format, int clut)
{
	if (clut < 0 || s_gpu.overrideTexture != 0 || (format != TF_4_BIT && format != TF_8_BIT))
	{
		return NATIVE_CLUT_MIXED;
	}
	return NativeRenderer_ClutBlend((u16)clut, format == TF_8_BIT);
}

// Only single-pass primitives can share a draw without reordering STP texels.
static inline bool NativeGpu_CanAppend(const GPUDrawSplit *a, const GPUDrawSplit *b)
{
	return a->geometry == b->geometry && !a->psxTexturedSemiTrans && !b->psxTexturedSemiTrans && !b->clearBeforeDraw &&
	       (a->blendMode == b->blendMode ||
	        (a->blendMode == BM_NONE && b->blendMode == BM_AVERAGE_STP) ||
	        (a->blendMode == BM_AVERAGE_STP && b->blendMode == BM_NONE)) &&
	       a->textureId == b->textureId && NativeGpu_SameShader(a->texFormat, b->texFormat) &&
	       (a->texFormat != TF_32_BIT_RGBA || (a->overrideWidth == b->overrideWidth && a->overrideHeight == b->overrideHeight)) &&
	       a->drawPrimMode == b->drawPrimMode && a->psxTextureOutputSTP == b->psxTextureOutputSTP &&
	       a->psxDrawMaskSet == b->psxDrawMaskSet && a->textureSource == b->textureSource &&
	       a->style.wireframe == b->style.wireframe && a->style.textureless == b->style.textureless &&
	       a->style.tonePalette == b->style.tonePalette && a->debugText == b->debugText &&
	       a->drawOnScreen == b->drawOnScreen && a->interlaced == b->interlaced &&
	       !memcmp(&a->clip, &b->clip, sizeof(RECT16)) &&
	       !memcmp(&a->display, &b->display, sizeof(RECT16));
}

static inline bool NativeGpu_HasPrimitiveSpace(void)
{
	return s_gpu.vertexIndex <= (int)MAX_VERTEX_BUFFER_SIZE - NATIVE_GPU_MAX_VERTICES_PER_PRIMITIVE &&
	       s_gpu.levelCount + 2 <= (int)len(s_gpu.levelTriangles);
}

internal void NativeGpu_AddSplit(bool semiTrans, bool textured, bool framebufferFeedback, int clut, enum NativeGeometry geometry)
{
	int tpage = activeDrawEnv.tpage;

	NativeGpu_StampVertexFormats();

	if (framebufferFeedback)
	{
		NativeGpu_PrepareFramebufferFeedback(tpage);
	}
	else
	{
		s_gpu.framebufferFeedbackRunActive = false;
	}

	// Finish the batch before the vertex buffer can overflow.
	if (!NativeGpu_HasPrimitiveSpace())
	{
		NativeGpu_FlushFullBatch();
	}

	GPUDrawSplit *curSplit = &s_gpu.splits[s_gpu.splitIndex];

	TexFormat texFormat = GetTPageFormat(tpage);
	bool psxTexturedSemiTrans = false;
	if (semiTrans && textured)
	{
		enum NativeClutBlend blend = NativeGpu_TextureBlend(texFormat, clut);
		semiTrans = blend != NATIVE_CLUT_OPAQUE;
		psxTexturedSemiTrans = blend == NATIVE_CLUT_MIXED;
	}
	BlendMode blendMode = semiTrans ? GET_TPAGE_BLEND(tpage) : BM_NONE;
	s_gpu.pendingFormat = (textured && s_gpu.overrideTexture != 0) ? TF_32_BIT_RGBA : texFormat;
	TextureID textureId = textured ? NativeRenderer_GetVRAMTexture() : NativeRenderer_GetWhiteTexture();
	// NOTE(aalhendi): PS1 framebuffer bit 15 follows sampled texture STP for
	// textured draws unless E6 forces it. Recursive screen-copy effects depend
	// on this bit surviving after the blended textured pass.
	bool psxTextureOutputSTP = textured && s_gpu.overrideTexture == 0;
	const bool baseOnly = s_gpu.uiPhase || s_gpu.spritePrimitive || !activeDrawEnv.dfe;
	const bool resident = textured && !framebufferFeedback && !s_gpu.viewStyle.textureless &&
	                      !s_gpu.overrideTexture && (!baseOnly || g_config.renderer == RENDERER_NATIVE);

	if (textured && s_gpu.overrideTexture != 0)
	{
		// override texture format, zero tpage
		texFormat = TF_32_BIT_RGBA;
		textureId = s_gpu.overrideTexture;
	}

	// Offscreen targets keep the normal look: they are textures, not the view.
	const struct NativeGpuViewStyle style = activeDrawEnv.dfe ? s_gpu.viewStyle : (struct NativeGpuViewStyle){0};
	const bool clearBeforeDraw = style.wireframe && s_gpu.viewClearPending;

	GPUDrawSplit next;
	next.clip = activeDrawEnv.clip;
	next.drawOnScreen = activeDrawEnv.dfe;
	next.overrideWidth = s_gpu.overrideTextureWidth;
	next.overrideHeight = s_gpu.overrideTextureHeight;
	next.display = activeDispEnv.disp;
	next.interlaced = activeDispEnv.isinter;
	next.blendMode = blendMode;
	next.texFormat = texFormat;
	next.textureId = textureId;
	next.drawPrimMode = s_gpu.drawPrimMode;
	next.psxTexturedSemiTrans = psxTexturedSemiTrans;
	next.psxTextureOutputSTP = psxTextureOutputSTP;
	next.psxDrawMaskSet = s_gpu.psxDrawMaskSet;
	next.textureSource = !resident ? TEXTURE_LIVE : (baseOnly ? TEXTURE_BASE_ONLY : TEXTURE_RESIDENT);
	next.style = style;
	next.clearBeforeDraw = clearBeforeDraw;
	next.geometry = geometry;
	next.debugText = s_gpu.currentSplitDebugText;
	if (s_gpu.splitIndex && NativeGpu_CanAppend(curSplit, &next))
	{
		return;
	}

	curSplit->numVerts = NativeGpu_StreamEnd(curSplit) - curSplit->startVertex;

	if (s_gpu.splitIndex + 1 >= MAX_DRAW_SPLITS)
	{
		NativeGpu_FlushFullBatch();
	}

	if (clearBeforeDraw)
	{
		s_gpu.viewClearPending = false;
	}
	next.numVerts = 0;
	next.startVertex = NativeGpu_StreamEnd(&next);
	s_gpu.splits[++s_gpu.splitIndex] = next;
}

internal void AddSplit(bool semiTrans, bool textured, bool framebufferFeedback, int clut)
{
	NativeGpu_AddSplit(semiTrans, textured, framebufferFeedback, clut, NATIVE_GEOMETRY_FLAT);
}

internal void AddSpriteSplit(bool semiTrans, bool framebufferFeedback)
{
	s_gpu.spritePrimitive = true;
	AddSplit(semiTrans, true, framebufferFeedback, -1);
	s_gpu.spritePrimitive = false;
}

void DrawSplit(const GPUDrawSplit *split)
{
	if (split->debugText)
	{
		NativeRenderer_PushDebugLabel(split->debugText);
	}

	const bool drawOnScreen = split->drawOnScreen;
	const DISPENV display = {.disp = split->display, .isinter = split->interlaced};
	if ((split->clip.w <= 0) || (split->clip.h <= 0))
	{
		// NOTE(aalhendi): VS/Battle end previews can shrink a losing viewport
		// into an empty retail draw area. Empty clips should consume no pixels,
		// and must not leak stale native offscreen/scissor state.
		NativeRenderer_SetupClipMode(&split->clip, &display, drawOnScreen);
		NativeRenderer_SetOffscreenState(&split->clip, 0);
		if (split->debugText)
		{
			NativeRenderer_PopDebugLabel();
		}
		return;
	}

	NativeRenderer_SetStencilMode(split->drawPrimMode); // draw with mask 0x16

	NativeRenderer_SetupClipMode(&split->clip, &display, drawOnScreen);
	// Resizing the offscreen target invalidates the sampler binding. Select
	// the target before the texture used to draw its background and models.
	NativeRenderer_SetOffscreenState(&split->clip, !drawOnScreen);
	const TextureID texture = split->style.textureless ? NativeRenderer_GetWhiteTexture() : split->textureId;
	NativeRenderer_SetTexture(texture, split->texFormat);

	if (split->texFormat == TF_32_BIT_RGBA)
	{
		NativeRenderer_SetOverrideTextureSize(split->overrideWidth, split->overrideHeight);
	}

	if (split->clearBeforeDraw)
	{
		NativeRenderer_ClearWireframeBackground();
	}
	NativeRenderer_SetViewWireframe(split->style.wireframe);
	NativeRenderer_SetViewTone(split->style.tonePalette);

	NativeRenderer_SetPSXDrawMaskSet(split->psxDrawMaskSet);
	NativeRenderer_SetPSXTextureOutputSTP(split->psxTextureOutputSTP);

	NativeRenderer_SetProjection(&split->clip, &display, !drawOnScreen);

	// A merged depth-tested batch can contain fully opaque triangles as well as
	// mixed textures. Only the opaque texels may populate the depth buffer.
	const bool mixedDepth = split->geometry != NATIVE_GEOMETRY_FLAT && split->drawOnScreen && split->blendMode == BM_AVERAGE_STP;
	if (split->psxTexturedSemiTrans || mixedDepth)
	{
		NativeRenderer_SetBlendMode(BM_NONE);
		NativeRenderer_SetPSXTextureSemiTransPass(mixedDepth ? NATIVE_STP_LEVEL_OPAQUE : NATIVE_STP_OPAQUE);
		NativeRenderer_DrawTriangles(split->startVertex, split->numVerts / 3, split->geometry);

		NativeRenderer_SetBlendMode(mixedDepth ? BM_AVERAGE : split->blendMode);
		NativeRenderer_SetPSXTextureSemiTransPass(mixedDepth ? NATIVE_STP_LEVEL_BLENDED : NATIVE_STP_BLENDED);
		NativeRenderer_DrawTriangles(split->startVertex, split->numVerts / 3, split->geometry);

		NativeRenderer_SetPSXTextureSemiTransPass(NATIVE_STP_ALL);
	}
	else
	{
		NativeRenderer_SetBlendMode(split->blendMode);
		NativeRenderer_SetPSXTextureSemiTransPass(split->blendMode == BM_AVERAGE_STP ? NATIVE_STP_COMBINED : NATIVE_STP_ALL);
		NativeRenderer_DrawTriangles(split->startVertex, split->numVerts / 3, split->geometry);
	}

	// Presentation and effect passes expect filled triangles.
	NativeRenderer_SetViewWireframe(false);

	if (split->debugText)
	{
		NativeRenderer_PopDebugLabel();
	}
}

internal void SetPSXMaskState(u32 code)
{
	s_gpu.psxDrawMaskSet = (code & 1) != 0;
}

// Compact after palette resolution. Splits keep their original element ranges,
// including repeated STP passes. A collision only loses a reuse opportunity.
CTR_SSE_MATH static int NativeGpu_IndexModels(GrVertex *vertices, int count, u16 *indices)
{
	enum { SLOTS = 2048 };
	u16 recent[SLOTS] = {0};
	int used = 0;
	for (int i = 0; i < count; i++)
	{
		const GrVertex *v = &vertices[i];
		if (v->a && v->a != 255)
		{
			// Mix the position bits directly, without three float-to-int conversions.
			u32 xyz[3];
			memcpy(xyz, v, sizeof(xyz));
			const u32 key = xyz[0] * 31u + xyz[1] * 239u + xyz[2];
			u16 *slot = &recent[((key >> 12) ^ (key >> 21) ^ (u8)v->_p1) & (SLOTS - 1)];
			const u16 candidate = *slot;
			// Compare both halves byte-for-byte, including packed attributes
			// and the exact floating-point representation of the position.
			const __m128i *src = (const __m128i *)v;
			const __m128i *prev = (const __m128i *)&vertices[candidate];
			const __m128i lo = _mm_cmpeq_epi8(_mm_loadu_si128(src), _mm_loadu_si128(prev));
			const __m128i hi = _mm_cmpeq_epi8(_mm_loadu_si128(src + 1), _mm_loadu_si128(prev + 1));
			if (candidate < used && _mm_movemask_epi8(_mm_and_si128(lo, hi)) == 0xffff)
			{
				indices[i] = candidate;
				continue;
			}
			*slot = (u16)used;
		}
		indices[i] = (u16)used;
		vertices[used++] = *v;
	}
	return used;
}

void DrawAllSplits()
{
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_DRAW_ALL_SPLITS);
	// CPU-originated LoadImage, MoveImage, and fill commands are GPU-visible
	// before the next draw batch, matching PS1 command ordering.
	NativeRenderer_UpdateVRAM();
#ifdef CTR_INTERNAL
	if (g_dbg_emulatorPaused)
	{
		for (int i = 0; i < 3; i++)
		{
			GrVertex *vert = &s_gpu.vertexBuffer[g_dbg_polygonSelected + i];
			vert->r = 255;
			vert->g = 0;
			vert->b = 0;

			NATIVE_GPU_LOG("%s\n", "==========================================");
			NATIVE_GPU_LOG("POLYGON: %d\n", g_dbg_polygonSelected);
			NATIVE_GPU_LOG("X: %.2f Y: %.2f\n", (double)vert->x, (double)vert->y);
			NATIVE_GPU_LOG("U: %d V: %d\n", vert->u, vert->v);
			NATIVE_GPU_LOG("TP: %d CLT: %d\n", vert->page, vert->clut);

			NATIVE_GPU_LOG("%s\n", "==========================================");
		}

		Platform_PollHostEvents();
	}
#endif

	if (s_skipScreenRaster)
	{
		int i = 1;
		while (i <= s_gpu.splitIndex && s_gpu.splits[i].drawOnScreen)
		{
			i++;
		}
		if (i > s_gpu.splitIndex)
		{
			ClearSplits();
			NativePerf_EndScope(NATIVE_PERF_BUCKET_DRAW_ALL_SPLITS);
			return;
		}
	}

	NativePerf_BeginScope(NATIVE_PERF_BUCKET_VERTEX_FORMATS);
	NativeGpu_StampVertexFormats();
	NativePerf_EndScope(NATIVE_PERF_BUCKET_VERTEX_FORMATS);

	u32 emptyPasses = 0;
	bool combinedPasses = false;

	NativePerf_BeginScope(NATIVE_PERF_BUCKET_ANISOTROPY);
	// Resolve palette colors before upload. The prepared vertices are consumed
	// by both STP passes and discarded with the batch.
	for (int i = 1; i <= s_gpu.splitIndex; i++)
	{
		GPUDrawSplit *split = &s_gpu.splits[i];
		if (split->textureSource != TEXTURE_LIVE)
		{
			struct NativeLevelTriangle *commands = split->geometry == NATIVE_GEOMETRY_LEVEL ? s_gpu.levelTriangles + split->startVertex / 3 : NULL;
			const enum NativeClutBlend blend = commands
			    ? NativeRenderer_PrepareLevelAnisotropy(commands, split->numVerts / 3)
			    : NativeRenderer_PrepareTextures(s_gpu.vertexBuffer + split->startVertex, split->numVerts, split->textureSource == TEXTURE_BASE_ONLY);
			if (split->psxTexturedSemiTrans && blend == NATIVE_CLUT_MIXED &&
			    split->blendMode == BM_AVERAGE && NativeRenderer_SupportsStpAverage())
			{
				split->psxTexturedSemiTrans = false;
				split->blendMode = BM_AVERAGE_STP;
				// Tag the final format after anisotropy and before vertex deduplication.
				if (commands)
				{
					for (int j = 0; j < split->numVerts / 3; j++)
					{
						commands[j].format += NATIVE_STP_FORMAT_OFFSET;
					}
				}
				else
				{
					for (int j = 0; j < split->numVerts; j++)
					{
						s_gpu.vertexBuffer[split->startVertex + j].format += NATIVE_STP_FORMAT_OFFSET;
					}
				}
				combinedPasses = true;
			}
			else if (split->psxTexturedSemiTrans && blend != NATIVE_CLUT_MIXED)
			{
				split->psxTexturedSemiTrans = false;
				emptyPasses++;
				if (blend == NATIVE_CLUT_OPAQUE)
				{
					split->blendMode = BM_NONE;
				}
			}
		}
	}

	NativePerf_EndScope(NATIVE_PERF_BUCKET_ANISOTROPY);
	static u16 indices[UINT16_MAX + 1];
	int uploaded = s_gpu.vertexIndex;
	if (s_gpu.modelVertices > 0 && s_gpu.vertexIndex <= (int)len(indices))
	{
		const u64 detailStart = NativePerf_DetailStart();
		uploaded = NativeGpu_IndexModels(s_gpu.vertexBuffer, s_gpu.vertexIndex, indices);
		NativePerf_DetailEnd(NATIVE_DETAIL_MODEL_INDEX, detailStart);
	}
	NativePerf_CountBatch((u32)uploaded, (u32)s_gpu.splitIndex, emptyPasses);
	NativeRenderer_UpdateVertexBuffer(s_gpu.vertexBuffer, uploaded, indices, uploaded < s_gpu.vertexIndex ? s_gpu.vertexIndex : 0,
	                                  s_gpu.levelTriangles, s_gpu.levelCount);

	NativePerf_BeginScope(NATIVE_PERF_BUCKET_SUBMIT_SPLITS);
	for (int i = 1; i <= s_gpu.splitIndex; i++)
	{
		if (!s_skipScreenRaster || !s_gpu.splits[i].drawOnScreen)
		{
			GPUDrawSplit *split = &s_gpu.splits[i];
			if ((emptyPasses || combinedPasses) && split->textureSource != TEXTURE_LIVE)
			{
				while (i < s_gpu.splitIndex)
				{
					const GPUDrawSplit *next = &s_gpu.splits[i + 1];
					if (split->startVertex + split->numVerts != next->startVertex || !NativeGpu_CanAppend(split, next))
					{
						break;
					}
					if (next->blendMode == BM_AVERAGE_STP)
					{
						split->blendMode = BM_AVERAGE_STP;
					}
					split->numVerts += next->numVerts;
					i++;
				}
			}
			DrawSplit(split);
		}
	}

	NativeRenderer_EndSubmission();
	NativePerf_EndScope(NATIVE_PERF_BUCKET_SUBMIT_SPLITS);

	// Sampled before the counters are rewound: this frame has now submitted
	// everything it was going to. Both arrays here are fixed size and silently
	// drop work when exhausted, so their peaks are what say whether they are
	// large enough (see platform/native_memtrack.h).
	NativeMemTrack_Observe(NATIVE_MEMTRACK_FRAME_VERTICES, (u32)s_gpu.vertexIndex, MAX_VERTEX_BUFFER_SIZE);
	NativeMemTrack_Observe(NATIVE_MEMTRACK_DRAW_SPLITS, (u32)(s_gpu.splitIndex + 1), MAX_DRAW_SPLITS);

	ClearSplits();
	NativePerf_EndScope(NATIVE_PERF_BUCKET_DRAW_ALL_SPLITS);
}

// forward declarations
static int NativeGpu_ParseLegacyPrimitive(P_TAG *polyTag);
int ParseTaglessPrimitive(u32 *command);

internal u32 NativeGpu_ReadPacketWordForLog(uintptr_t packet, int wordIndex)
{
	const struct PlatformMempackArena *arena = Platform_GetMempackArena();
	const uintptr_t word = packet + (uintptr_t)wordIndex * sizeof(u32);
	const uintptr_t end = word + sizeof(u32);

	if ((NativeGpuLinks_IsRegisteredHostRange((const void *)word, sizeof(u32))) && ((word & (sizeof(u32) - 1)) == 0))
	{
		return *(const u32 *)word;
	}

	if ((word < (uintptr_t)arena->base) || (end > (uintptr_t)arena->endOfMemory) || ((word & (sizeof(u32) - 1)) != 0))
	{
		return 0xffffffffu;
	}

	return *(const u32 *)word;
}

internal void NativeGpu_FormatPointerRegion(char *dst, size_t dstSize, uintptr_t ptr)
{
	if ((sdata == NULL) || (sdata->gGT == NULL))
	{
		snprintf(dst, dstSize, "no-gGT");
		return;
	}

	struct GameTracker *gGT = sdata->gGT;

	for (int playerIndex = 0; playerIndex < 4; playerIndex++)
	{
		struct PushBuffer *pb = &gGT->pushBuffer[playerIndex];
		const uintptr_t start = (uintptr_t)pb->ptrOT;
		const uintptr_t end = (uintptr_t)pb->renderBucketOTRangeEnd;
		if ((start != 0) && (end != 0) && (ptr >= start) && (ptr <= end))
		{
			snprintf(dst, dstSize, "pb%d.ot+0x%zx", playerIndex, (size_t)(ptr - start));
			return;
		}
	}

	struct PushBuffer *uiPB = &gGT->pushBuffer_UI;
	const uintptr_t uiStart = (uintptr_t)uiPB->ptrOT;
	const uintptr_t uiEnd = (uintptr_t)uiPB->renderBucketOTRangeEnd;
	if ((uiStart != 0) && (uiEnd != 0) && (ptr >= uiStart) && (ptr <= uiEnd))
	{
		snprintf(dst, dstSize, "ui.ot+0x%zx", (size_t)(ptr - uiStart));
		return;
	}

	for (int dbIndex = 0; dbIndex < 2; dbIndex++)
	{
		struct DB *db = &gGT->db[dbIndex];
		const uintptr_t primStart = (uintptr_t)db->primMem.start;
		const uintptr_t primEnd = (uintptr_t)db->primMem.end;
		if ((primStart != 0) && (ptr >= primStart) && (ptr < primEnd))
		{
			snprintf(dst, dstSize, "db%d.prim+0x%zx", dbIndex, (size_t)(ptr - primStart));
			return;
		}

		const uintptr_t otStart = (uintptr_t)db->otMem.start;
		const uintptr_t otEnd = (uintptr_t)db->otMem.end;
		if ((otStart != 0) && (ptr >= otStart) && (ptr < otEnd))
		{
			snprintf(dst, dstSize, "db%d.ot+0x%zx", dbIndex, (size_t)(ptr - otStart));
			return;
		}
	}

	snprintf(dst, dstSize, "unknown");
}

// Only legacy flat and Gouraud polygons look up projected vertices. An
// empty ordering-table link has no opcode, so check the payload size first.
static inline bool NativeGpu_HasPolygonShadow(const u8 *packet, unsigned words)
{
	enum { MIN_POLYGON_WORDS = sizeof(POLY_F3) / sizeof(u32) - P_LEN, FAMILY_MASK = 0xe0, POLYGON = 0x20 };
	return words >= MIN_POLYGON_WORDS && (getcode(packet) & FAMILY_MASK) == POLYGON;
}

internal void NativeGpu_PrefetchPacket(const u8 *packet)
{
	enum { PACKET_CACHE_LINE = 64 };
	_mm_prefetch((const char *)packet, _MM_HINT_T0);
	_mm_prefetch((const char *)packet + PACKET_CACHE_LINE, _MM_HINT_T0);
	if (NATIVE_PGXP_ACTIVE())
	{
		const unsigned words = getlen(packet);
		if (NativeGpu_HasPolygonShadow(packet, words))
		{
			NativePgxp_PrefetchShadow(packet, words + P_LEN);
		}
	}
}

internal void NativeGpu_BeginUi(void)
{
	s_uiBoundary = NULL;
	s_gpu.uiPhase = true;
	NativeGpu_SetCurrentViewStyle((struct NativeGpuViewStyle){0});

	// All viewports precede the UI table. A feedback barrier may already
	// have flushed the geometry, but the scene still needs its effects.
	if (!s_skipScreenRaster && (s_timeStopPalette || g_config.fxaa))
	{
		if (NativeGpu_HasPendingSplits())
		{
			NativeGpu_FlushFullBatch();
		}
		NativeRenderer_ApplyWorldEffects(s_timeStopPalette, g_config.fxaa);
	}
}

static bool NativeGpu_DrawModelCommand(const struct NativeModelCommand *cmd, bool ghost, bool append);
static bool NativeGpu_DrawLevelCommand(const struct NativeLevelCommand *cmd, bool append);

static void NativeGpu_DrawProjectedFace(const struct NativeProjectedQuad *cmd, const u8 (*colors)[4])
{
	activeDrawEnv.tpage = cmd->page;
	const struct NativeQuadPoint *p = cmd->points;
	const bool triangle = colors && (cmd->code & NATIVE_CLIPPED_TRIANGLE);
	const bool perspective = p[0].w > 0 && p[1].w > 0 && p[2].w > 0 && (triangle || p[3].w > 0);
	const bool depth = !colors && perspective && (cmd->code & NATIVE_QUAD_DEPTH);
	NativeGpu_AddSplit(cmd->code & NATIVE_QUAD_BLEND, true, NativeGpu_TPageOverlapsActiveDrawPage(cmd->page), cmd->clut,
	                   depth ? NATIVE_GEOMETRY_MODEL : NATIVE_GEOMETRY_FLAT);
	GrVertex *vertices = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
	float x, y;
	DrawEnvOffset(&x, &y);
	const unsigned count = triangle ? 3 : 4;
	for (unsigned i = 0; i < count; i++)
	{
		vertices[i] = (GrVertex){.x = p[i].x + x, .y = p[i].y + y, .w = perspective ? p[i].w : 0};
	}
	const bool dither = GET_TPAGE_DITHER(cmd->page) || activeDrawEnv.dtd;
	if (triangle)
	{
		MakeTexcoordTriangle(vertices, cmd->uv[0], cmd->uv[1], cmd->uv[2], cmd->page, cmd->clut, dither);
		MakeColourTriangle(vertices, true, cmd->rgb, colors[0], colors[1]);
		s_gpu.vertexIndex += 3;
		return;
	}
	MakeTexcoordQuad(vertices, cmd->uv[0], cmd->uv[1], cmd->uv[2], cmd->uv[3], cmd->page, cmd->clut, dither);
	MakeColourQuad(vertices, !(cmd->code & NATIVE_QUAD_RAW), cmd->rgb, colors ? colors[0] : cmd->rgb,
	               colors ? colors[1] : cmd->rgb, colors ? colors[2] : cmd->rgb);
	TriangulateQuad();
	s_gpu.vertexIndex += 6;
}

static void NativeGpu_DrawSky(const struct NativeSkyFace *face)
{
	const bool quad = face->code & NATIVE_SKY_QUAD;
	const bool dither = face->code & NATIVE_SKY_GRADIENT;
	AddSplit(face->code & NATIVE_SKY_BLEND, false, false, -1);
	GrVertex *v = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
	float x, y;
	DrawEnvOffset(&x, &y);
	const int order[] = {0, 1, 3, 2};
	for (int i = 0; i < (quad ? 4 : 3); i++)
	{
		struct NativeEffectPoint p = face->points[quad ? order[i] : i];
		v[i] = (GrVertex){.x = x + p.x, .y = y + p.y};
	}
	const u8 *second = (const u8 *)&face->colors[0], *third = (const u8 *)&face->colors[1];
	if (quad)
	{
		MakeTexcoordQuadZero(v, dither);
		MakeColourQuad(v, true, face->rgb, second, (const u8 *)&face->colors[2], third);
		TriangulateQuad();
		s_gpu.vertexIndex += 6;
	}
	else
	{
		MakeTexcoordTriangleZero(v, dither);
		MakeColourTriangle(v, true, face->rgb, second, third);
		s_gpu.vertexIndex += 3;
	}
}

static void NativeGpu_Fill(RECT16 rect, const u8 *rgb)
{
	if (NativeGpu_HasPendingSplits())
	{
		DrawAllSplits();
	}
	ClearImage(&rect, rgb[0], rgb[1], rgb[2]);
}

static void NativeGpu_DrawEffectLine(const struct NativeEffectLine *line)
{
	if (line->drawMode)
	{
		activeDrawEnv.tpage = line->drawMode & 0x1ff;
		activeDrawEnv.dtd = (line->drawMode >> 9) & 1;
	}
	AddSplit(line->code & NATIVE_EFFECT_BLEND, false, false, -1);
	GrVertex *vertices = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
	const struct NativeEffectPoint *p = line->points;
	const bool reverse = p[0].x > p[1].x || (p[0].x == p[1].x && p[0].y > p[1].y);
	const struct NativeEffectPoint a = p[reverse], b = p[!reverse];
	const u8 *end = (const u8 *)&line->endColor;
	NativeGpu_LineCorners(vertices, a.x, a.y, b.x, b.y, b.x - a.x > fabsf(b.y - a.y));
	MakeTexcoordLineZero(vertices, 0);
	MakeColourLine(vertices, true, reverse ? end : line->rgb, reverse ? line->rgb : end);
	TriangulateQuad();
	s_gpu.vertexIndex += 6;
}

static void NativeGpu_DrawEffectQuad(const struct NativeEffectQuad *face)
{
	AddSplit(face->code & NATIVE_EFFECT_BLEND, false, false, -1);
	GrVertex *vertices = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
	float x, y;
	DrawEnvOffset(&x, &y);
	for (int i = 0; i < 4; i++)
	{
		vertices[i] = (GrVertex){.x = face->points[i].x + x, .y = face->points[i].y + y};
	}
	MakeTexcoordQuadZero(vertices, 0);
	MakeColourQuad(vertices, true, face->rgb, face->rgb, face->rgb, face->rgb);
	TriangulateQuad();
	s_gpu.vertexIndex += 6;
}

static void NativeGpu_ScreenSegment(Point a, Point b, const u8 *rgb)
{
	if (a.x > b.x || (a.x == b.x && a.y > b.y))
	{
		const Point swap = a;
		a = b;
		b = swap;
	}
	GrVertex *v = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
	NativeGpu_LineCorners(v, a.x, a.y, b.x, b.y, b.x - a.x > abs(b.y - a.y));
	MakeTexcoordLineZero(v, 0);
	MakeColourLine(v, true, rgb, rgb);
	TriangulateQuad();
	s_gpu.vertexIndex += 6;
}

static void NativeGpu_DrawScreenBox(const struct NativeScreenBox *box)
{
	const bool mask = box->code == NATIVE_SCREEN_MASK;
	const bool clear = box->code == NATIVE_SCREEN_CLEAR || mask;
	if (mask)
	{
		SetPSXMaskState(1);
	}
	if (clear)
	{
		activeDrawEnv.tpage = (box->blend & 3) << 5;
		activeDrawEnv.dtd = 1;
	}
	AddSplit(clear, false, false, -1);
	const Point a = box->from, b = box->to;
	if (box->code == NATIVE_SCREEN_LINE)
	{
		NativeGpu_ScreenSegment(a, b, box->rgb);
		return;
	}
	if (box->code == NATIVE_SCREEN_CORNER)
	{
		NativeGpu_ScreenSegment(a, box->corner, box->rgb);
		NativeGpu_ScreenSegment(box->corner, b, box->rgb);
		return;
	}
	GrVertex *v = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
	float x, y;
	DrawEnvOffset(&x, &y);
	v[0] = (GrVertex){.x = x + a.x, .y = y + a.y};
	v[1] = (GrVertex){.x = x + b.x, .y = y + a.y};
	v[2] = (GrVertex){.x = x + b.x, .y = y + b.y};
	v[3] = (GrVertex){.x = x + a.x, .y = y + b.y};
	const u8 *bottom = box->code == NATIVE_SCREEN_GRADIENT ? box->bottom : box->rgb;
	MakeTexcoordQuadZero(v, 0);
	MakeColourQuad(v, true, box->rgb, box->rgb, bottom, bottom);
	TriangulateQuad();
	s_gpu.vertexIndex += 6;
	if (mask)
	{
		activeDrawEnv.tpage = 0;
		SetPSXMaskState(0);
	}
}

static void NativeGpu_DrawScreenImage(const struct NativeScreenImage *image)
{
	activeDrawEnv.tpage = image->page;
	AddSplit(image->blend, true, NativeGpu_TPageOverlapsActiveDrawPage(image->page), image->clut);
	GrVertex *v = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
	float x, y;
	DrawEnvOffset(&x, &y);
	if (image->code == NATIVE_SCREEN_FLAT_TRIANGLE)
	{
		const struct NativeScreenFlat *flat = (const void *)image;
		const u8 *rgb = (const u8 *)&flat->color;
		for (int i = 0; i < 3; i++)
		{
			v[i] = (GrVertex){.x = x + image->points[i].x, .y = y + image->points[i].y};
		}
		MakeTexcoordTriangle(v, image->uv[0], image->uv[1], image->uv[2], image->page, image->clut,
		                     GET_TPAGE_DITHER(image->page) || activeDrawEnv.dtd);
		MakeColourTriangle(v, true, rgb, rgb, rgb);
		s_gpu.vertexIndex += 3;
		return;
	}
	const bool glyph = image->code == NATIVE_SCREEN_GLYPH;
	const int order[] = {0, 1, 3, 2};
	for (int i = 0; i < 4; i++)
	{
		const int j = order[i];
		const float px = glyph ? ((j & 1) ? image->glyph.right : image->glyph.left) : image->points[j].x;
		const float py = glyph ? (j >= 2 ? image->glyph.bottom : image->glyph.top) : image->points[j].y;
		v[i] = (GrVertex){.x = x + px, .y = y + py};
	}
	MakeTexcoordQuad(v, image->uv[0], image->uv[1], image->uv[3], image->uv[2], image->page, image->clut,
	                 GET_TPAGE_DITHER(image->page) || activeDrawEnv.dtd);
	if (image->code == NATIVE_SCREEN_IMAGE)
	{
		MakeColourQuad(v, false, NULL, NULL, NULL, NULL);
	}
	else if (image->code == NATIVE_SCREEN_FLAT)
	{
		const struct NativeScreenFlat *flat = (const void *)image;
		const u8 *rgb = (const u8 *)&flat->color;
		MakeColourQuad(v, true, rgb, rgb, rgb, rgb);
	}
	else
	{
		const struct NativeScreenTinted *tinted = (const void *)image;
		const u8 (*colors)[4] = tinted->colors;
		MakeColourQuad(v, true, colors[0], colors[1], colors[3], colors[2]);
	}
	TriangulateQuad();
	s_gpu.vertexIndex += 6;
}

// Native commands always occupy the entire tag. Only legacy packets can
// contain additional untagged commands after the first primitive.
static void NativeGpu_ApplyView(const struct NativeViewCommand *view)
{
	activeDrawEnv.clip = view->clip;
	activeDrawEnv.ofs[0] = view->offset[0];
	activeDrawEnv.ofs[1] = view->offset[1];
	activeDrawEnv.tw = view->window;
	activeDrawEnv.tpage = view->page;
	activeDrawEnv.dtd = view->dither;
	activeDrawEnv.dfe = view->display;
	s_gpu.psxDrawMaskSet = false;
	if (view->clear)
	{
		VERTTYPE origin[] = {view->clip.x - view->offset[0], view->clip.y - view->offset[1]};
		AddSplit(false, false, false, -1);
		GrVertex *vertices = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		MakeVertexRect(vertices, origin, view->clip.w, view->clip.h);
		MakeTexcoordQuadZero(vertices, 0);
		MakeColourQuad(vertices, true, view->rgb, view->rgb, view->rgb, view->rgb);
		TriangulateQuad();
		s_gpu.vertexIndex += 6;
	}
}

static void NativeGpu_BindScreenTexture(const DR_PSYX_TEX *command)
{
	s_gpu.overrideTexture = command->code[0] & 0xffffff;
	s_gpu.overrideTextureWidth = command->code[1] & 0xfff;
	s_gpu.overrideTextureHeight = (command->code[1] >> 16) & 0xfff;
}

static inline bool NativeGpu_TryPacket(const void *tag, int words, bool *opaqueRun)
{
	// Native streams share an eight-byte prefix. The first three bytes
	// are opaque here, including when a compatibility link occupies them.
	const u8 code = ((const u8 *)tag)[offsetof(struct NativeLevelCommand, code)];
	const bool append = *opaqueRun;
	*opaqueRun = false;
	if ((words == NATIVE_MODEL_WORDS || (words == NATIVE_GHOST_WORDS && (code & NATIVE_MODEL_BLEND))) &&
	    (code & ~(NATIVE_MODEL_TEXTURE | NATIVE_MODEL_BLEND)) == NATIVE_MODEL_TRI)
	{
		*opaqueRun = NativeGpu_DrawModelCommand(tag, words == NATIVE_GHOST_WORDS, append);
		return true;
	}
	if (words == NATIVE_SCREEN_TEXTURE_WORDS && code == NATIVE_SCREEN_TEXTURE)
	{
		NativeGpu_BindScreenTexture(tag);
		return true;
	}
	if (words == NATIVE_SCREEN_TRIANGLE_WORDS && code >= NATIVE_SCREEN_TRIANGLE && code <= NATIVE_SCREEN_ARROW)
	{
		const struct NativeScreenTriangle *triangle = tag;
		if (triangle->code != NATIVE_SCREEN_TRIANGLE)
		{
			activeDrawEnv.tpage = triangle->code == NATIVE_SCREEN_ARROW ? 0x20 : 0;
			activeDrawEnv.dtd = 1;
		}
		AddSplit(triangle->code == NATIVE_SCREEN_DIAL, false, false, -1);
		GrVertex *v = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		float x, y;
		DrawEnvOffset(&x, &y);
		for (int i = 0; i < 3; i++)
		{
			v[i] = (GrVertex){.x = x + triangle->points[i].x, .y = y + triangle->points[i].y};
		}
		MakeTexcoordTriangleZero(v, 0);
		MakeColourTriangle(v, true, triangle->rgb, (const u8 *)&triangle->colors[0], (const u8 *)&triangle->colors[1]);
		s_gpu.vertexIndex += 3;
		return true;
	}
	if (words == NATIVE_SCREEN_PANEL_WORDS && (code == NATIVE_SCREEN_PANEL || code == NATIVE_SCREEN_ADDITIVE_PANEL))
	{
		const struct NativeScreenPanel *panel = tag;
		const bool additive = panel->code == NATIVE_SCREEN_ADDITIVE_PANEL;
		if (additive)
		{
			activeDrawEnv.tpage = 0x20;
			activeDrawEnv.dtd = 1;
		}
		AddSplit(additive, false, false, -1);
		GrVertex *v = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		float x, y;
		DrawEnvOffset(&x, &y);
		const int order[] = {0, 1, 3, 2};
		for (int i = 0; i < 4; i++)
		{
			const Point p = panel->points[order[i]];
			v[i] = (GrVertex){.x = x + p.x, .y = y + p.y};
		}
		MakeTexcoordQuadZero(v, additive);
		MakeColourQuad(v, true, panel->rgb, (const u8 *)&panel->colors[0], (const u8 *)&panel->colors[2],
		               (const u8 *)&panel->colors[1]);
		TriangulateQuad();
		s_gpu.vertexIndex += 6;
		return true;
	}
	if ((words == NATIVE_SCREEN_LINE_WORDS && code == NATIVE_SCREEN_LINE) ||
	    (words == NATIVE_SCREEN_BOX_WORDS && code >= NATIVE_SCREEN_MASK && code <= NATIVE_SCREEN_CORNER &&
	     code != NATIVE_SCREEN_LINE))
	{
		NativeGpu_DrawScreenBox(tag);
		return true;
	}
	if ((words == NATIVE_SCREEN_FLAT_WORDS && (code == NATIVE_SCREEN_FLAT || code == NATIVE_SCREEN_FLAT_TRIANGLE)) ||
	    (words == NATIVE_SCREEN_IMAGE_WORDS && code == NATIVE_SCREEN_IMAGE) ||
	    (words == NATIVE_SCREEN_TINTED_WORDS && (code == NATIVE_SCREEN_TINTED || code == NATIVE_SCREEN_GLYPH)))
	{
		NativeGpu_DrawScreenImage(tag);
		return true;
	}
	if (words == NATIVE_QUAD_WORDS && (code & ~(NATIVE_QUAD_BLEND | NATIVE_QUAD_RAW | NATIVE_QUAD_DEPTH)) == NATIVE_PROJECTED_QUAD)
	{
		NativeGpu_DrawProjectedFace((const struct NativeProjectedQuad *)tag, NULL);
		return true;
	}
	if (words == NATIVE_CLIPPED_WORDS && (code & ~(NATIVE_QUAD_BLEND | NATIVE_CLIPPED_TRIANGLE)) == NATIVE_CLIPPED_FACE)
	{
		const struct NativeClippedFace *face = (const struct NativeClippedFace *)tag;
		NativeGpu_DrawProjectedFace(&face->geometry, face->colors);
		return true;
	}
	if ((code & ~(NATIVE_SKY_QUAD | NATIVE_SKY_BLEND | NATIVE_SKY_GRADIENT)) == NATIVE_SKY_FACE &&
	    words == ((code & NATIVE_SKY_QUAD) ? NATIVE_SKY_QUAD_WORDS : NATIVE_SKY_TRI_WORDS))
	{
		NativeGpu_DrawSky(tag);
		return true;
	}
	if (code == NATIVE_VIEW && words == NATIVE_VIEW_WORDS)
	{
		NativeGpu_ApplyView(tag);
		return true;
	}
	if (code == NATIVE_EFFECT_MODE && words == NATIVE_EFFECT_MODE_WORDS)
	{
		const struct NativeEffectMode *state = tag;
		activeDrawEnv.tpage = state->page;
		activeDrawEnv.dtd = state->dither;
		return true;
	}
	if (code == NATIVE_SKY_CLEAR && words == NATIVE_SKY_CLEAR_WORDS)
	{
		const struct NativeSkyClear *clear = tag;
		NativeGpu_Fill(clear->rect, clear->rgb);
		return true;
	}
	if (words == NATIVE_EFFECT_LINE_WORDS && (code & ~NATIVE_EFFECT_BLEND) == NATIVE_EFFECT_LINE)
	{
		NativeGpu_DrawEffectLine((const struct NativeEffectLine *)tag);
		return true;
	}
	if (words == NATIVE_EFFECT_QUAD_WORDS && (code & ~NATIVE_EFFECT_BLEND) == NATIVE_EFFECT_QUAD)
	{
		NativeGpu_DrawEffectQuad((const struct NativeEffectQuad *)tag);
		return true;
	}
	if (words == NATIVE_LEVEL_WORDS && nativeLevelFaces.viewCount)
	{
		const int shape = code & ~(NATIVE_LEVEL_BLEND | NATIVE_LEVEL_VIEW_MASK);
		if (shape == NATIVE_LEVEL_TRI || shape == NATIVE_LEVEL_QUAD)
		{
			*opaqueRun = NativeGpu_DrawLevelCommand(tag, append);
			return true;
		}
	}
	return false;
}

static void NativeGpu_ParseLegacyPacket(u8 *basePacket, int tagLength)
{
	const int firstWords = NativeGpu_ParseLegacyPrimitive((P_TAG *)basePacket);
	u8 *currentPacket = basePacket + (firstWords + P_LEN) * sizeof(u32);
	u8 *endPacket = basePacket + (tagLength + P_LEN) * sizeof(u32);
	while (currentPacket < endPacket)
	{
		currentPacket += ParseTaglessPrimitive((u32 *)currentPacket) * sizeof(u32);
	}
	if (currentPacket != endPacket)
	{
		char packetRegion[64];
		NativeGpu_FormatPointerRegion(packetRegion, sizeof(packetRegion), (uintptr_t)basePacket);
		NATIVE_GPU_ERROR("did not output valid primitive or ptag length is not valid (diff=%d packet=%p region=%s words=%08x %08x %08x %08x)\n",
		                 endPacket - currentPacket, (void *)basePacket, packetRegion, NativeGpu_ReadPacketWordForLog((uintptr_t)basePacket, 0),
		                 NativeGpu_ReadPacketWordForLog((uintptr_t)basePacket, 1), NativeGpu_ReadPacketWordForLog((uintptr_t)basePacket, 2),
		                 NativeGpu_ReadPacketWordForLog((uintptr_t)basePacket, 3));
	}
}

static inline bool NativeGpu_TryNativePacket(const void *tag, int words)
{
	bool opaqueRun = false;
	return NativeGpu_TryPacket(tag, words, &opaqueRun);
}

static bool NativeGpu_DecodeCommand(u8 *basePacket, int tagLength, bool native, bool *opaqueRun)
{
	if (basePacket == s_uiBoundary)
	{
		NativeGpu_BeginUi();
		*opaqueRun = false;
	}
	if (NativeGpu_EnterViewAt(basePacket) || !tagLength)
	{
		*opaqueRun = false;
	}
	if (tagLength > 0)
	{
		if (!native && tagLength > 32)
		{
			char packetRegion[64];
			NativeGpu_FormatPointerRegion(packetRegion, sizeof(packetRegion), (uintptr_t)basePacket);
			NATIVE_GPU_ERROR("got invalid tag length %d, code %d packet=%p region=%s words=%08x %08x %08x %08x\n", tagLength,
			                 ((P_TAG *)basePacket)->code, (void *)basePacket, packetRegion, NativeGpu_ReadPacketWordForLog((uintptr_t)basePacket, 0),
			                 NativeGpu_ReadPacketWordForLog((uintptr_t)basePacket, 1), NativeGpu_ReadPacketWordForLog((uintptr_t)basePacket, 2),
			                 NativeGpu_ReadPacketWordForLog((uintptr_t)basePacket, 3));
			return false;
		}

		const int firstVertex = s_gpu.vertexIndex;
		if (!NativeGpu_TryPacket(basePacket, tagLength, opaqueRun))
		{
			if (native)
			{
				NATIVE_GPU_ERROR("invalid native command at %p (%d words)\n", (void *)basePacket, tagLength);
				return false;
			}
			NativeGpu_ParseLegacyPacket(basePacket, tagLength);
		}

		if (s_screenMotion.layers && s_gpu.vertexIndex > firstVertex)
		{
			NativeGpu_ScreenPacket((uintptr_t)basePacket, s_gpu.vertexBuffer + firstVertex,
			                       s_gpu.vertexIndex - firstVertex);
		}
	}

	GPUDrawSplit *lastSplit = &s_gpu.splits[s_gpu.splitIndex];
	lastSplit->numVerts = NativeGpu_StreamEnd(lastSplit) - lastSplit->startVertex;

	return true;
}

static void NativeGpu_BeginCommands(int singlePrimitive)
{
	// setup single primitive flag (needed for AddSplits)
	s_gpu.drawPrimMode = singlePrimitive;
	s_gpu.uiPhase = false;
	NativeGpu_SetCurrentViewStyle((struct NativeGpuViewStyle){0});
}

static void NativeGpu_EndCommands(void)
{
	s_uiBoundary = NULL;
	s_gpu.uiPhase = false;
	NativePerf_EndScope(NATIVE_PERF_BUCKET_DRAW_OTAG_PARSE);
}

static bool NativeGpu_DecodeList(u32 *const *items, size_t count)
{
	enum { PACKET_LOOKAHEAD = 16 };
	const bool strict = g_config.renderer == RENDERER_NATIVE;
	bool opaqueRun = false;
	bool valid = true;
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_DRAW_OTAG_PARSE);
	NativeGpu_BeginCommands(0);
	for (size_t i = 0; i < count; i++)
	{
		// The list is contiguous, but depth sorting scatters the packet reads.
		if (i + PACKET_LOOKAHEAD < count)
		{
			_mm_prefetch((const char *)items[i + PACKET_LOOKAHEAD], _MM_HINT_T0);
		}
		u32 *item = items[i];
		// View and UI boundaries point at ordering slots. Their indices are
		// not headers, even when the scene contains millions of entries.
		const bool boundary = sceneOrder.root &&
		    (uintptr_t)item - (uintptr_t)sceneOrder.root < sceneOrder.words * sizeof(u32);
		const u32 header = boundary ? 0 : CTR_GPU_ReadTagWord(item);
		const bool native = NativeCommand_IsHeader(header);
		if (strict && !boundary && (!native || !NativeCommand_Words(header)))
		{
			NATIVE_GPU_ERROR("invalid native header %08x at list index %u\n", header, (unsigned)i);
			valid = false;
			break;
		}
		const int words = native ? NativeCommand_Words(header) : header >> 24;
		if (!NativeGpu_DecodeCommand((u8 *)item, words, native, &opaqueRun))
		{
			valid = false;
			break;
		}
	}
	NativeGpu_EndCommands();
	return valid;
}

void NativeGpu_DecodeScene(void)
{
	NativeGpu_DecodeList(sceneOrder.confirmed.items, sceneOrder.confirmed.count);
}

void ParsePrimitivesLinkedList(u32 *p, int singlePrimitive)
{
	if (!p)
	{
		return;
	}
	if (g_config.renderer == RENDERER_NATIVE)
	{
		NATIVE_GPU_ERROR("legacy ordering list rejected in Native at %p\n", (void *)p);
		return;
	}
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_DRAW_OTAG_PARSE);
	if (!singlePrimitive && !NativeGpuLinks_IsRegisteredHostPointer(p) && !isendprim(p))
	{
		char packetRegion[64];
		NativeGpu_FormatPointerRegion(packetRegion, sizeof(packetRegion), (uintptr_t)p);
		NATIVE_GPU_ERROR("unregistered linked DrawOTag packet: packet=%p region=%s addr=%06x len=%d code=%02x words=%08x %08x %08x %08x\n", (void *)p,
		                 packetRegion, getaddr(p), getlen(p), getcode(p), NativeGpu_ReadPacketWordForLog((uintptr_t)p, 0),
		                 NativeGpu_ReadPacketWordForLog((uintptr_t)p, 1), NativeGpu_ReadPacketWordForLog((uintptr_t)p, 2),
		                 NativeGpu_ReadPacketWordForLog((uintptr_t)p, 3));
		NativePerf_EndScope(NATIVE_PERF_BUCKET_DRAW_OTAG_PARSE);
		return;
	}

	NativeGpu_BeginCommands(singlePrimitive);
	if (singlePrimitive)
	{
		P_TAG *polyTag = (P_TAG *)p;
		if (!NativeGpu_TryNativePacket(polyTag, polyTag->len))
		{
			NativeGpu_ParseLegacyPrimitive(polyTag);
		}

		GPUDrawSplit *lastSplit = &s_gpu.splits[s_gpu.splitIndex];
		lastSplit->numVerts = NativeGpu_StreamEnd(lastSplit) - lastSplit->startVertex;
	}
	else
	{
		u8 *basePacket = (u8 *)p;
		while (true)
		{
			u8 *nextPacket = NULL;
			bool validNext = false;
			const bool endOfList = isendprim(basePacket);
			if (!endOfList)
			{
				nextPacket = nextPrim(basePacket);
				// The link bridge already checked the registered range.
				validNext = nextPacket && ((uintptr_t)nextPacket & (sizeof(u32) - 1)) == 0;
				if (validNext)
				{
					NativeGpu_PrefetchPacket(nextPacket);
				}
			}
			bool opaqueRun = false;
			if (!NativeGpu_DecodeCommand(basePacket, getlen(basePacket), false, &opaqueRun))
			{
				break;
			}
			if (endOfList)
			{
				break;
			}

			if (!validNext)
			{
				char packetRegion[64];
				char nextRegion[64];
				NativeGpu_FormatPointerRegion(packetRegion, sizeof(packetRegion), (uintptr_t)basePacket);
				NativeGpu_FormatPointerRegion(nextRegion, sizeof(nextRegion), (uintptr_t)nextPacket);
				NATIVE_GPU_ERROR("invalid OT link: packet=%p region=%s addr=%06x next=%p nextRegion=%s len=%d code=%02x words=%08x %08x %08x %08x\n",
				                 (void *)basePacket, packetRegion, getaddr(basePacket), (void *)nextPacket, nextRegion, getlen(basePacket), getcode(basePacket),
				                 NativeGpu_ReadPacketWordForLog((uintptr_t)basePacket, 0), NativeGpu_ReadPacketWordForLog((uintptr_t)basePacket, 1),
				                 NativeGpu_ReadPacketWordForLog((uintptr_t)basePacket, 2), NativeGpu_ReadPacketWordForLog((uintptr_t)basePacket, 3));
				break;
			}

			basePacket = nextPacket;
		}
	}

	NativeGpu_EndCommands();
}

bool NativeGpu_DrawSample(u32 *root, u32 *const *packets, size_t count)
{
	if ((g_config.renderer == RENDERER_NATIVE ? !sceneOrder.root : !root) || (packets && !count) ||
	    g_GPUDisabledState || NativeGpu_HasPendingSplits() || !NativeRenderer_BeginSample())
	{
		return false;
	}
	DRAWENV draw = activeDrawEnv;
	DISPENV display = activeDispEnv;
	const void *ui = s_uiBoundary;
	NativeGpuPendingView views[NATIVE_GPU_MAX_VIEWS];
	memcpy(views, s_viewStyles, sizeof(views));
	// Batch arrays are empty at this boundary. Preserve the parser controls.
	u8 controls[offsetof(NativeGpuState, vertexBuffer)];
	memcpy(controls, &s_gpu, sizeof(controls));
	ClearSplits();
	// With no replacement packets a sample replays the confirmed scene.
	bool valid = true;
#if defined(CTR_DIAGNOSTICS)
	nativeLevelFaces.replay = !packets;
#endif
	if (packets)
	{
		valid = NativeGpu_DecodeList(packets, count);
	}
	else if (sceneOrder.root)
	{
		valid = NativeGpu_DecodeList(sceneOrder.confirmed.items, sceneOrder.confirmed.count);
	}
	else
	{
		ParsePrimitivesLinkedList(root, 0);
	}
#if defined(CTR_DIAGNOSTICS)
	nativeLevelFaces.replay = false;
#endif
	if (valid)
	{
		DrawAllSplits();
	}
	NativeRenderer_EndSample();
	ClearSplits();
	memcpy(&s_gpu, controls, sizeof(controls));
	memcpy(s_viewStyles, views, sizeof(views));
	activeDrawEnv = draw;
	activeDispEnv = display;
	s_uiBoundary = ui;
	return valid;
}

internal inline int IsNull(POLY_FT3 *poly)
{
	return poly->x0 == -1 && poly->y0 == -1 && poly->x1 == -1 && poly->y1 == -1 && poly->x2 == -1 && poly->y2 == -1;
}

internal int ProcessFlatLines(P_TAG *polyTag)
{
	const bool shadeTexOn = true;
	const bool semiTrans = (polyTag->code & 2);
	const int primSubType = polyTag->code & 0x0C;

	switch (primSubType)
	{
	case 0x0:
	{
		LINE_F2 *poly = (LINE_F2 *)polyTag;

		AddSplit(semiTrans, false, false, -1);

		VERTTYPE *p0 = &poly->x0;
		VERTTYPE *p1 = &poly->x1;
		u8 *c0 = &poly->r0;
		u8 *c1 = c0;

		GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		LineSwapSourceVerts(&p0, &p1, &c0, &c1);
		MakeLineArray(firstVertex, p0, p1);
		MakeTexcoordLineZero(firstVertex, 0);
		MakeColourLine(firstVertex, shadeTexOn, c0, c1);

		TriangulateQuad();

		s_gpu.vertexIndex += 6;

		return 3;
	}
	case 0x8: // TODO (unused)
	{
		LINE_F3 *poly = (LINE_F3 *)polyTag;

		AddSplit(semiTrans, false, false, -1);

		{
			VERTTYPE *p0 = &poly->x0;
			VERTTYPE *p1 = &poly->x1;
			u8 *c0 = &poly->r0;
			u8 *c1 = c0;

			GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
			LineSwapSourceVerts(&p0, &p1, &c0, &c1);
			MakeLineArray(firstVertex, p0, p1);
			MakeTexcoordLineZero(firstVertex, 0);
			MakeColourLine(firstVertex, shadeTexOn, c0, c1);

			TriangulateQuad();

			s_gpu.vertexIndex += 6;
		}

		{
			VERTTYPE *p0 = &poly->x1;
			VERTTYPE *p1 = &poly->x2;
			u8 *c0 = &poly->r0;
			u8 *c1 = c0;

			GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
			LineSwapSourceVerts(&p0, &p1, &c0, &c1);
			MakeLineArray(firstVertex, p0, p1);
			MakeTexcoordLineZero(firstVertex, 0);
			MakeColourLine(firstVertex, shadeTexOn, c0, c1);

			TriangulateQuad();

			s_gpu.vertexIndex += 6;
		}

		return 5;
	}
	case 0xc:
	{
		LINE_F4 *poly = (LINE_F4 *)polyTag;

		AddSplit(semiTrans, false, false, -1);

		{
			VERTTYPE *p0 = &poly->x0;
			VERTTYPE *p1 = &poly->x1;
			u8 *c0 = &poly->r0;
			u8 *c1 = c0;

			GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
			LineSwapSourceVerts(&p0, &p1, &c0, &c1);
			MakeLineArray(firstVertex, p0, p1);
			MakeTexcoordLineZero(firstVertex, 0);
			MakeColourLine(firstVertex, shadeTexOn, c0, c1);

			TriangulateQuad();

			s_gpu.vertexIndex += 6;
		}

		{
			VERTTYPE *p0 = &poly->x1;
			VERTTYPE *p1 = &poly->x2;
			u8 *c0 = &poly->r0;
			u8 *c1 = c0;

			GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
			LineSwapSourceVerts(&p0, &p1, &c0, &c1);
			MakeLineArray(firstVertex, p0, p1);
			MakeTexcoordLineZero(firstVertex, 0);
			MakeColourLine(firstVertex, shadeTexOn, c0, c1);

			TriangulateQuad();

			s_gpu.vertexIndex += 6;
		}

		{
			VERTTYPE *p0 = &poly->x2;
			VERTTYPE *p1 = &poly->x3;
			u8 *c0 = &poly->r0;
			u8 *c1 = c0;

			GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
			LineSwapSourceVerts(&p0, &p1, &c0, &c1);
			MakeLineArray(firstVertex, p0, p1);
			MakeTexcoordLineZero(firstVertex, 0);
			MakeColourLine(firstVertex, shadeTexOn, c0, c1);

			TriangulateQuad();

			s_gpu.vertexIndex += 6;
		}

		return 6;
	}
	}
	return 0;
}

internal int ProcessGouraudLines(P_TAG *polyTag)
{
	const bool shadeTexOn = true;
	const bool semiTrans = (polyTag->code & 2);
	const int primSubType = polyTag->code & 0x0C;

	switch (primSubType)
	{
	case 0x0:
	{
		LINE_G2 *poly = (LINE_G2 *)polyTag;

		AddSplit(semiTrans, false, false, -1);

		VERTTYPE *p0 = &poly->x0;
		VERTTYPE *p1 = &poly->x1;
		u8 *c0 = &poly->r0;
		u8 *c1 = &poly->r1;

		GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		LineSwapSourceVerts(&p0, &p1, &c0, &c1);
		MakeLineArray(firstVertex, p0, p1);
		MakeTexcoordLineZero(firstVertex, 0);
		MakeColourLine(firstVertex, shadeTexOn, c0, c1);

		TriangulateQuad();

		s_gpu.vertexIndex += 6;

		return 4;
	}
	case 0x8:
	{
		// TODO: LINE_G3
		return 7;
	}
	case 0xC:
	{
		// TODO: LINE_G4
		return 9;
	}
	}
	return 0;
}

internal int ProcessFlatPoly(P_TAG *polyTag)
{
	const bool shadeTexOn = (polyTag->code & 1) == 0;
	const bool semiTrans = (polyTag->code & 2);
	const int primSubType = polyTag->code & 0x0C;

	switch (primSubType)
	{
	case 0x0:
	{
		POLY_F3 *poly = (POLY_F3 *)polyTag;

		AddSplit(semiTrans, false, false, -1);

		GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		MakeVertexTriangle(firstVertex, &poly->x0, &poly->x1, &poly->x2);
		MakeTexcoordTriangleZero(firstVertex, 0);
		MakeColourTriangle(firstVertex, shadeTexOn, &poly->r0, &poly->r0, &poly->r0);

		s_gpu.vertexIndex += 3;

		return 4;
	}
	case 0x4:
	{
		POLY_FT3 *poly = (POLY_FT3 *)polyTag;
		activeDrawEnv.tpage = poly->tpage;

		// It is an official hack from SCE devs to not use DR_TPAGE and instead use null polygon
		if (!IsNull(poly))
		{
			AddSplit(semiTrans, true, NativeGpu_TPageOverlapsActiveDrawPage(poly->tpage), poly->clut);

			GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
			MakeVertexTriangle(firstVertex, &poly->x0, &poly->x1, &poly->x2);
			MakeTexcoordTriangle(firstVertex, &poly->u0, &poly->u1, &poly->u2, poly->tpage, poly->clut,
			                     GET_TPAGE_DITHER(activeDrawEnv.tpage) || activeDrawEnv.dtd);
			MakeColourTriangle(firstVertex, shadeTexOn, &poly->r0, &poly->r0, &poly->r0);

			s_gpu.vertexIndex += 3;
		}
		return 7;
	}
	case 0x8:
	{
		POLY_F4 *poly = (POLY_F4 *)polyTag;

		AddSplit(semiTrans, false, false, -1);

		GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		MakeVertexQuad(firstVertex, &poly->x0, &poly->x1, &poly->x3, &poly->x2);
		MakeTexcoordQuadZero(firstVertex, 0);
		MakeColourQuad(firstVertex, shadeTexOn, &poly->r0, &poly->r0, &poly->r0, &poly->r0);

		TriangulateQuad();

		s_gpu.vertexIndex += 6;
		return 5;
	}
	case 0xC:
	{
		POLY_FT4 *poly = (POLY_FT4 *)polyTag;
		activeDrawEnv.tpage = poly->tpage;

		AddSplit(semiTrans, true, NativeGpu_TPageOverlapsActiveDrawPage(poly->tpage), poly->clut);

		GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		MakeVertexQuad(firstVertex, &poly->x0, &poly->x1, &poly->x3, &poly->x2);
		MakeTexcoordQuad(firstVertex, &poly->u0, &poly->u1, &poly->u3, &poly->u2, poly->tpage, poly->clut,
		                 GET_TPAGE_DITHER(activeDrawEnv.tpage) || activeDrawEnv.dtd);
		MakeColourQuad(firstVertex, shadeTexOn, &poly->r0, &poly->r0, &poly->r0, &poly->r0);

		TriangulateQuad();

		s_gpu.vertexIndex += 6;

		return 9;
	}
	}
	return 0;
}

// Opaque world faces share a sampler within each vertex stream. The format,
// page and CLUT remain per vertex, including solid model faces.
static inline bool NativeGpu_WorldSplit(bool append, enum NativeGeometry geometry, bool blended, bool textured, int clut)
{
	const bool feedback = textured && NativeGpu_TPageOverlapsActiveDrawPage(activeDrawEnv.tpage);
	const bool opaque = !blended && !feedback && !s_gpu.overrideTexture && !s_gpu.viewStyle.textureless && activeDrawEnv.dfe;
	if (append && opaque && s_gpu.splits[s_gpu.splitIndex].geometry == geometry && NativeGpu_HasPrimitiveSpace())
	{
		s_gpu.pendingFormat = GetTPageFormat(activeDrawEnv.tpage);
	}
	else
	{
		NativeGpu_AddSplit(blended, textured || opaque, feedback, clut, geometry);
	}
	return opaque;
}

static bool NativeGpu_DrawModelCommand(const struct NativeModelCommand *cmd, bool ghost, bool append)
{
	struct NativeModelTriangle *triangle = NativeModels_Get(cmd);
	if (!triangle)
	{
		return false;
	}
	float x, y;
	DrawEnvOffset(&x, &y);
	if (ghost)
	{
		// Subtract the fade mask before adding the ghost body.
		activeDrawEnv.tpage = 0x40;
		activeDrawEnv.dtd = 1;
		AddSplit(true, false, false, -1);
		GrVertex *mask = s_gpu.vertexBuffer + s_gpu.vertexIndex;
		for (int i = 0; i < 3; i++)
		{
			mask[i] = (GrVertex){.x = triangle->position[i].x + x, .y = triangle->position[i].y + y,
			                     .a = 255, .format = (s8)s_gpu.pendingFormat};
		}
		const u8 *rgb = (const u8 *)&((const struct NativeGhostCommand *)cmd)->mask;
		MakeTexcoordTriangleZero(mask, 0);
		MakeColourTriangle(mask, true, rgb, rgb, rgb);
		s_gpu.vertexIndex += 3;
		activeDrawEnv.tpage = 0x20;
	}
	const bool textured = (cmd->code & NATIVE_MODEL_TEXTURE) != 0;
	if (textured)
	{
		activeDrawEnv.tpage = triangle->uv[1] >> 16;
	}
	const int clut = textured ? (int)(triangle->uv[0] >> 16) : -1;
	const enum NativeGeometry geometry = triangle->transform || triangle->projectedDepth ? NATIVE_GEOMETRY_MODEL : NATIVE_GEOMETRY_FLAT;
	const bool opaque = NativeGpu_WorldSplit(append, geometry, cmd->code & NATIVE_MODEL_BLEND, textured, clut);
	const bool solid = opaque && !textured;

	GrVertex *vertices = s_gpu.vertexBuffer + s_gpu.vertexIndex;
	const NativePgxpVertex *p = triangle->position;
	if (triangle->transform)
	{
		s_gpu.modelVertices += 3;
	}
	GrVertex attrs = {.a = 255, .format = solid ? NATIVE_SOLID_FORMAT : (s8)s_gpu.pendingFormat};
	if (triangle->transform)
	{
		// Alpha 0 selects track geometry and 255 selects projected coordinates.
		// Store the matrix index in the remaining alpha values and the spare byte.
		u32 index = triangle->transform - 1;
		if (cmd->index[2] & (NATIVE_MODEL_SAMPLE >> 16))
		{
			index += nativeModels[0].transformCount;
		}
		attrs.a = 1 + (index >> 8);
		attrs._p1 = (s8)index;
		attrs.levelOffset[0] = (s16)x;
		attrs.levelOffset[1] = (s16)y;
		x = y = 0;
	}
	const bool perspective = triangle->transform || (p[0].w > 0 && p[1].w > 0 && p[2].w > 0);
	for (int i = 0; i < 3; i++)
	{
		vertices[i] = attrs;
		vertices[i].x = p[i].x + x;
		vertices[i].y = p[i].y + y;
		vertices[i].w = perspective ? p[i].w : 0;
		memcpy(&vertices[i].r, &triangle->color[i], 3);
	}
	if (textured)
	{
		MakeTexcoordTriangle(vertices, (u8 *)&triangle->uv[0], (u8 *)&triangle->uv[1], (u8 *)&triangle->uv[2],
		                     activeDrawEnv.tpage, triangle->uv[0] >> 16, GET_TPAGE_DITHER(activeDrawEnv.tpage) || activeDrawEnv.dtd);
	}
	else
	{
		MakeTexcoordTriangleZero(vertices, 1);
	}
	s_gpu.formatStampedVertex = s_gpu.vertexIndex + 3;
	s_gpu.vertexIndex += 3;
	return opaque;
}

static bool NativeGpu_DrawLevelCommand(const struct NativeLevelCommand *cmd, bool append)
{
	const u16 page = cmd->uv[1] >> 16;
	const u16 clut = cmd->uv[0] >> 16;
	activeDrawEnv.tpage = page;
	const bool quad = (cmd->code & ~(NATIVE_LEVEL_BLEND | NATIVE_LEVEL_VIEW_MASK)) == NATIVE_LEVEL_QUAD;
	const u32 base = cmd->base[0] | (cmd->base[1] << 8) | (cmd->base[2] << 16);
	const bool generated = (cmd->corners[0] & NATIVE_LEVEL_GENERATED) != 0;
	const u8 priority = cmd->corners[1] >> NATIVE_LEVEL_PRIORITY_SHIFT;
	const u8 background = cmd->corners[0] & NATIVE_LEVEL_BACKGROUND;
	const u8 corner1 = cmd->corners[1] & NATIVE_LEVEL_CORNER_MASK;
	if (generated)
	{
		for (int i = 0; i < (quad ? 4 : 3); i++)
		{
			const u32 index = base + (i < 2 ? cmd->corners[i] & NATIVE_LEVEL_CORNER_MASK : cmd->corners[i]);
			if (index >= nativeLevelFaces.pointCount)
			{
				return false;
			}
		}
	}
	const bool opaque = NativeGpu_WorldSplit(append, NATIVE_GEOMETRY_LEVEL, cmd->code & NATIVE_LEVEL_BLEND, true, clut);
	float x, y;
	DrawEnvOffset(&x, &y);
	struct NativeLevelTriangle *first = &s_gpu.levelTriangles[s_gpu.levelCount++];
	*first = (struct NativeLevelTriangle){
		.base = base, .source = background | (priority << 3) | (NativeLevel_ViewIndex(cmd->code) << 1) | generated,
		.corners = {cmd->corners[0] & NATIVE_LEVEL_CORNER_MASK, corner1, cmd->corners[quad ? 3 : 2]},
		.page = GetTPageBase(page), .clut = clut, .format = (s8)s_gpu.pendingFormat,
		.offsetX = (s16)x, .offsetY = (s16)y, .dither = GET_TPAGE_DITHER(page) || activeDrawEnv.dtd,
		.uv = {(u16)cmd->uv[0], (u16)cmd->uv[1], (u16)cmd->uv[2]},
	};
	if (quad)
	{
		struct NativeLevelTriangle *second = &s_gpu.levelTriangles[s_gpu.levelCount++];
		*second = *first;
		second->corners[0] = first->corners[1];
		second->corners[1] = first->corners[2];
		second->corners[2] = cmd->corners[2];
		second->uv[0] = first->uv[1];
		second->uv[1] = first->uv[2];
		second->uv[2] = cmd->uv[2] >> 16;
	}
#if defined(CTR_DIAGNOSTICS)
	NativeLevelFaces_CountDraw(&nativeLevelFaces);
#endif
	return opaque;
}

internal int ProcessGouraudPoly(P_TAG *polyTag)
{
	const bool shadeTexOn = true;
	const bool semiTrans = (polyTag->code & 2);
	const int primSubType = polyTag->code & 0x0C;

	switch (primSubType)
	{
	case 0x0:
	{
		POLY_G3 *poly = (POLY_G3 *)polyTag;

		AddSplit(semiTrans, false, false, -1);

		GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		MakeVertexTriangle(firstVertex, &poly->x0, &poly->x1, &poly->x2);
		MakeTexcoordTriangleZero(firstVertex, 1);
		MakeColourTriangle(firstVertex, shadeTexOn, &poly->r0, &poly->r1, &poly->r2);

		s_gpu.vertexIndex += 3;

		return 6;
	}
	case 0x4:
	{
		POLY_GT3 *poly = (POLY_GT3 *)polyTag;
		activeDrawEnv.tpage = poly->tpage;

		AddSplit(semiTrans, true, NativeGpu_TPageOverlapsActiveDrawPage(poly->tpage), poly->clut);

		GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		MakeVertexTriangle(firstVertex, &poly->x0, &poly->x1, &poly->x2);
		MakeTexcoordTriangle(firstVertex, &poly->u0, &poly->u1, &poly->u2, poly->tpage, poly->clut, GET_TPAGE_DITHER(activeDrawEnv.tpage) || activeDrawEnv.dtd);
		MakeColourTriangle(firstVertex, shadeTexOn, &poly->r0, &poly->r1, &poly->r2);

		s_gpu.vertexIndex += 3;

		return 9;
	}
	case 0x8:
	{
		POLY_G4 *poly = (POLY_G4 *)polyTag;

		AddSplit(semiTrans, false, false, -1);

		GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		MakeVertexQuad(firstVertex, &poly->x0, &poly->x1, &poly->x3, &poly->x2);
		MakeTexcoordQuadZero(firstVertex, 1);
		MakeColourQuad(firstVertex, shadeTexOn, &poly->r0, &poly->r1, &poly->r3, &poly->r2);

		TriangulateQuad();

		s_gpu.vertexIndex += 6;

		return 8;
	}
	case 0xC:
	{
		POLY_GT4 *poly = (POLY_GT4 *)polyTag;
		activeDrawEnv.tpage = poly->tpage;

		AddSplit(semiTrans, true, NativeGpu_TPageOverlapsActiveDrawPage(poly->tpage), poly->clut);

		GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		MakeVertexQuad(firstVertex, &poly->x0, &poly->x1, &poly->x3, &poly->x2);
		MakeTexcoordQuad(firstVertex, &poly->u0, &poly->u1, &poly->u3, &poly->u2, poly->tpage, poly->clut,
		                 GET_TPAGE_DITHER(activeDrawEnv.tpage) || activeDrawEnv.dtd);
		MakeColourQuad(firstVertex, shadeTexOn, &poly->r0, &poly->r1, &poly->r3, &poly->r2);

		TriangulateQuad();

		s_gpu.vertexIndex += 6;

		return 12;
	}
	}
	return 0;
}

internal int ProcessTileAndSprt(P_TAG *polyTag)
{
	// NOTE: TILE does not support switching shadeTex on real PSX
	const bool shadeTexOn = (polyTag->code & 1) == 0;
	const bool semiTrans = (polyTag->code & 2);

	switch (polyTag->code & 0xFD)
	{
	case 0x60:
	{
		TILE *poly = (TILE *)polyTag;

		AddSplit(semiTrans, false, false, -1);

		GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		MakeVertexRect(firstVertex, &poly->x0, poly->w, poly->h);
		MakeTexcoordQuadZero(firstVertex, 0);
		MakeColourQuad(firstVertex, shadeTexOn, &poly->r0, &poly->r0, &poly->r0, &poly->r0);

		TriangulateQuad();

		s_gpu.vertexIndex += 6;

		return 3;
	}
	case 0x64:
	{
		SPRT *poly = (SPRT *)polyTag;

		AddSpriteSplit(semiTrans, NativeGpu_TPageOverlapsActiveDrawPage(activeDrawEnv.tpage));

		GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		MakeVertexRect(firstVertex, &poly->x0, poly->w, poly->h);
		MakeTexcoordRect(firstVertex, &poly->u0, activeDrawEnv.tpage, poly->clut, poly->w, poly->h);
		MakeColourQuad(firstVertex, shadeTexOn, &poly->r0, &poly->r0, &poly->r0, &poly->r0);

		TriangulateQuad();

		s_gpu.vertexIndex += 6;

		return 4;
	}
	case 0x68:
	{
		TILE_1 *poly = (TILE_1 *)polyTag;

		AddSplit(semiTrans, false, false, -1);

		GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		MakeVertexRect(firstVertex, &poly->x0, 1, 1);
		MakeTexcoordQuadZero(firstVertex, 0);
		MakeColourQuad(firstVertex, true, &poly->r0, &poly->r0, &poly->r0, &poly->r0);

		TriangulateQuad();

		s_gpu.vertexIndex += 6;

		return 2;
	}
	case 0x70:
	{
		TILE_8 *poly = (TILE_8 *)polyTag;

		AddSplit(semiTrans, false, false, -1);

		GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		MakeVertexRect(firstVertex, &poly->x0, 8, 8);
		MakeTexcoordQuadZero(firstVertex, 0);
		MakeColourQuad(firstVertex, true, &poly->r0, &poly->r0, &poly->r0, &poly->r0);

		TriangulateQuad();

		s_gpu.vertexIndex += 6;

		return 2;
	}
	case 0x74:
	{
		SPRT_8 *poly = (SPRT_8 *)polyTag;

		AddSpriteSplit(semiTrans, NativeGpu_TPageOverlapsActiveDrawPage(activeDrawEnv.tpage));

		GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		MakeVertexRect(firstVertex, &poly->x0, 8, 8);
		MakeTexcoordRect(firstVertex, &poly->u0, activeDrawEnv.tpage, poly->clut, 8, 8);
		MakeColourQuad(firstVertex, shadeTexOn, &poly->r0, &poly->r0, &poly->r0, &poly->r0);

		TriangulateQuad();

		s_gpu.vertexIndex += 6;

		return 3;
	}
	case 0x78:
	{
		TILE_16 *poly = (TILE_16 *)polyTag;

		AddSplit(semiTrans, false, false, -1);

		GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		MakeVertexRect(firstVertex, &poly->x0, 16, 16);
		MakeTexcoordQuadZero(firstVertex, 0);
		MakeColourQuad(firstVertex, true, &poly->r0, &poly->r0, &poly->r0, &poly->r0);

		TriangulateQuad();

		s_gpu.vertexIndex += 6;

		return 2;
	}
	case 0x7C:
	{
		SPRT_16 *poly = (SPRT_16 *)polyTag;

		AddSpriteSplit(semiTrans, NativeGpu_TPageOverlapsActiveDrawPage(activeDrawEnv.tpage));

		GrVertex *firstVertex = &s_gpu.vertexBuffer[s_gpu.vertexIndex];
		MakeVertexRect(firstVertex, &poly->x0, 16, 16);
		MakeTexcoordRect(firstVertex, &poly->u0, activeDrawEnv.tpage, poly->clut, 16, 16);
		MakeColourQuad(firstVertex, shadeTexOn, &poly->r0, &poly->r0, &poly->r0, &poly->r0);

		TriangulateQuad();

		s_gpu.vertexIndex += 6;

		return 3;
	}
	}
	return 0;
}

internal int ProcessDrawEnv(P_TAG *polyTag)
{
	const u32 *codePtr = (u32 *)&polyTag->pad0;
	int processedLongs = 0;
	bool fullDrawEnvPacket = false;
	for (int i = 0; i < polyTag->len; ++i)
	{
		const u32 code = codePtr[i];
		const int primType = code >> 24 & 0xF0;
		const int primSubType = code >> 24 & 0x0F;

		// NOTE(aalhendi): CTR can pack draw-env commands, tagless geometry,
		// and more draw-env commands into one OT entry. Stop at the first
		// non-E command so ParseTaglessPrimitive owns the geometry payload.
		if (primType != 0xE0)
		{
			return processedLongs;
		}

		switch (primSubType)
		{
		case 0x1:
		{
			// DR_TPAGE
			activeDrawEnv.tpage = (code & 0x1FF);
			activeDrawEnv.dtd = (code >> 9) & 1;
			// NOTE(aalhendi): Standalone DR_TPAGE packets use the same E1 word
			// for blend changes; only full DRAWENV packets retarget native
			// on-screen/offscreen rendering.
			if (fullDrawEnvPacket)
			{
				activeDrawEnv.dfe = (code >> 10) & 1;
			}
			break;
		}
		case 0x2:
		{
			// DR_TWIN
			activeDrawEnv.tw.w = (code & 0x1F);
			activeDrawEnv.tw.h = ((code >> 5) & 0x1F);
			activeDrawEnv.tw.x = ((code >> 10) & 0x1F);
			activeDrawEnv.tw.y = ((code >> 15) & 0x1F);
			break;
		}
		case 0x3:
		{
			// DR_AREA
			activeDrawEnv.clip.x = code & 1023;
			activeDrawEnv.clip.y = (code >> 10) & 1023;
			fullDrawEnvPacket = true;
			break;
		}
		case 0x4:
		{
			// DR_AREA (second part)
			activeDrawEnv.clip.w = code & 1023;
			activeDrawEnv.clip.h = (code >> 10) & 1023;

			activeDrawEnv.clip.w = activeDrawEnv.clip.w - activeDrawEnv.clip.x + 1;
			activeDrawEnv.clip.h = activeDrawEnv.clip.h - activeDrawEnv.clip.y + 1;
			fullDrawEnvPacket = true;
			break;
		}
		case 0x5:
		{
			// DR_OFFSET
			activeDrawEnv.ofs[0] = NativeGpu_SignExtend11(code);
			activeDrawEnv.ofs[1] = NativeGpu_SignExtend11(code >> 11);
			fullDrawEnvPacket = true;
			break;
		}
		case 0x6:
		{
			SetPSXMaskState(code);
			break;
		}
		case 0:
			// NOTE(aalhendi): ctr-native local divergence for CTR OTs. A zero
			// word can be terminal draw-env padding, or the tag word for the
			// next primitive packed into the same OT entry.
			// return processedLongs;
			if (i + 1 != polyTag->len)
			{
				return processedLongs;
			}
			break;
		}
		++processedLongs;
	}

	return processedLongs;
}

internal void ProcessDrawEnvCommand(u32 code)
{
	const int primSubType = code >> 24 & 0x0F;

	switch (primSubType)
	{
	case 0x1:
		activeDrawEnv.tpage = (code & 0x1FF);
		activeDrawEnv.dtd = (code >> 9) & 1;
		break;
	case 0x2:
		activeDrawEnv.tw.w = (code & 0x1F);
		activeDrawEnv.tw.h = ((code >> 5) & 0x1F);
		activeDrawEnv.tw.x = ((code >> 10) & 0x1F);
		activeDrawEnv.tw.y = ((code >> 15) & 0x1F);
		break;
	case 0x3:
		activeDrawEnv.clip.x = code & 1023;
		activeDrawEnv.clip.y = (code >> 10) & 1023;
		break;
	case 0x4:
		activeDrawEnv.clip.w = code & 1023;
		activeDrawEnv.clip.h = (code >> 10) & 1023;
		activeDrawEnv.clip.w = activeDrawEnv.clip.w - activeDrawEnv.clip.x + 1;
		activeDrawEnv.clip.h = activeDrawEnv.clip.h - activeDrawEnv.clip.y + 1;
		break;
	case 0x5:
		activeDrawEnv.ofs[0] = NativeGpu_SignExtend11(code);
		activeDrawEnv.ofs[1] = NativeGpu_SignExtend11(code >> 11);
		break;
	case 0x6:
		SetPSXMaskState(code);
		break;
	}
}

enum
{
	NATIVE_GPU_TEXT_COMMAND = 0xb3,
	NATIVE_GPU_GOURAUD_TEXTURED_QUAD_COMMAND = 0x3c,
	NATIVE_GPU_TEXT_SUBTYPE = 0x03,
};

void NativeGpu_SetTextX(POLY_GT4 *poly, float left, float right)
{
	if (NativeTextVertices_Set(poly, left, right))
	{
		poly->code = NATIVE_GPU_TEXT_COMMAND;
	}
}

internal int ProcessPsyXPrims(P_TAG *polyTag)
{
	const int primSubType = polyTag->code & 0x0F;

	switch (primSubType)
	{
	case 0x01:
	{
		NativeGpu_BindScreenTexture((const DR_PSYX_TEX *)polyTag);
		return NATIVE_SCREEN_TEXTURE_WORDS;
	}
	case 0x02:
	{
		// [A] Psy-X custom debug marker packet
		DR_PSYX_DBGMARKER *psydbg = (DR_PSYX_DBGMARKER *)polyTag;
		s_gpu.currentSplitDebugText = psydbg->text;
		return 2;
	}
	case NATIVE_GPU_TEXT_SUBTYPE:
	{
		POLY_GT4 *poly = (POLY_GT4 *)polyTag;
		float left, right;
		b32 hasPreciseVertices = NativeTextVertices_Get(poly, &left, &right);
		int first = s_gpu.vertexIndex;
		poly->code = NATIVE_GPU_GOURAUD_TEXTURED_QUAD_COMMAND;
		ProcessGouraudPoly(polyTag);
		poly->code = NATIVE_GPU_TEXT_COMMAND;
		float offsetX, offsetY;
		DrawEnvOffset(&offsetX, &offsetY);
		(void)offsetY;
		if (hasPreciseVertices)
		{
			s_gpu.vertexBuffer[first].x = s_gpu.vertexBuffer[first + 2].x = s_gpu.vertexBuffer[first + 4].x = left + offsetX;
			s_gpu.vertexBuffer[first + 1].x = s_gpu.vertexBuffer[first + 3].x = s_gpu.vertexBuffer[first + 5].x = right + offsetX;
		}
		return 12;
	}
	}

	return 0;
}

// Processes primitive
// returns processed primitive primLength in longs
static int NativeGpu_ParseLegacyPrimitive(P_TAG *polyTag)
{
	const int primType = polyTag->code & 0xF0;

	int primLength = 0;
	bool handledZeroLength = false;

	switch (primType)
	{
	case 0x00:
	{
		const int primSubType = polyTag->code & 0x0F;
		const u32 *codePtr = (u32 *)&polyTag->pad0;
		// NOTE(aalhendi): ctr-native local divergence. CTR RenderWeather can
		// emit a retail length-2 zero packet when weather is enabled but the
		// level has no fill-mode payload. The PSX consumes it by tag length;
		// the native parser must advance past it too.
		if (polyTag->len == 2 && codePtr[0] == 0 && codePtr[1] == 0)
		{
			primLength = 2;
		}
		else if (polyTag->len == 0 && *(u32 *)polyTag == 0)
		{
			// CTR ghost transparency packets include raw GPU NOP words between
			// draw-mode changes and triangle commands. They consume exactly one
			// command word; ParsePrimitivesLinkedList adds P_LEN to the return.
			handledZeroLength = true;
		}
		else if (primSubType == 0x0)
		{
			primLength = 3;
		}
		else if (primSubType == 0x1)
		{
			DR_MOVE *drmove = (DR_MOVE *)polyTag;
			const u32 rectPos = drmove->code[2];
			const u32 rectSize = drmove->code[4];

			const int y = drmove->code[3] >> 0x10 & 0xFFFF;
			const int x = drmove->code[3] & 0xFFFF;

			RECT16 rect;
			rect.x = (s16)(rectPos & 0xffff);
			rect.y = (s16)(rectPos >> 16);
			rect.w = (s16)(rectSize & 0xffff);
			rect.h = (s16)(rectSize >> 16);

			if (NativeGpu_HasPendingSplits())
			{
				DrawAllSplits();
			}
			MoveImage(&rect, x, y);
			primLength = 5;
		}
		else if (primSubType == 0x2)
		{
			// NOTE(aalhendi): ctr-native local divergence. CTR emits retail
			// FILL packets in OTs; the old PsyCross parser did not consume them, which caused
			// zero-length primitive spam.
			const TILE *fill = (const void *)polyTag;
			NativeGpu_Fill((RECT16){fill->x0, fill->y0, fill->w, fill->h}, &fill->r0);
			primLength = 3;
		}
		break;
	}
	case 0x20:
		// Flat polygons
		primLength = ProcessFlatPoly(polyTag);
		break;
	case 0x30:
		// Gouraud shaded polygons
		primLength = ProcessGouraudPoly(polyTag);
		break;
	case 0x40:
		// Flat (single colour) Lines
		primLength = ProcessFlatLines(polyTag);
		break;
	case 0x50:
		// Gouraud lines
		primLength = ProcessGouraudLines(polyTag);
		break;
	case 0x60:
	case 0x70:
		// TILE and SPRT
		primLength = ProcessTileAndSprt(polyTag);
		break;
	case 0xA0:
		// DR_LOAD
		{
			DR_LOAD *drload = (DR_LOAD *)polyTag;
			const u32 rectPos = drload->code[1];
			const u32 rectSize = drload->code[2];

			RECT16 rect;
			rect.x = (s16)(rectPos & 0xffff);
			rect.y = (s16)(rectPos >> 16);
			rect.w = (s16)(rectSize & 0xffff);
			rect.h = (s16)(rectSize >> 16);

			LoadImage(&rect, (uint32_t *)drload->p);

			// TODO(aalhendi): Audit whether CTR ever appends additional GPU
			// commands after a DR_LOAD payload in the same packet.
		}
		primLength = getlen(polyTag);
		break;
	case 0xB0:
		// [A] Psy-X custom primitives
		primLength = ProcessPsyXPrims(polyTag);
		break;
	case 0xE0:
		// Draw Env setup
		primLength = ProcessDrawEnv(polyTag);
		break;
		// default:
		//	NATIVE_GPU_ERROR("got %0x primitive\n", primType);
	}

	if (primLength == 0 && !handledZeroLength)
	{
		NATIVE_GPU_ERROR("Unhandled zero length %0x primitive\n", primType);
	}

	return primLength;
}

int ParseTaglessPrimitive(u32 *command)
{
	const u32 code = *command;
	const int primType = (code >> 24) & 0xF0;

	if (code == 0)
	{
		return 1;
	}

	if (primType == 0xE0)
	{
		ProcessDrawEnvCommand(code);
		return 1;
	}

	P_TAG *polyTag = (P_TAG *)(command - P_LEN);
	int primLength = NativeGpu_ParseLegacyPrimitive(polyTag);

	if (primLength == 0)
	{
		NATIVE_GPU_ERROR("Unhandled tagless primitive %08x\n", code);
		return 1;
	}

	return primLength;
}
