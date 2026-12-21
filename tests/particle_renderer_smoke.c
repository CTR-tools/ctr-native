// Adapted from aalhendi's upstream particle renderer smoke test (9da9c1183).
#include <shared/ctr_test.h>
#include "../game/Particle.c"
#include <game/LIST.c>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct Data data;
struct sData sdata_static;
u8 *gCTRNativeScratchpadBase;

static u8 scratchpad[0x400];
static u32 gteData[32];
NativeConfig g_config;
NativeProjectionVertex NativeProjection_Read(int slot)
{
	const u32 xy = gteData[12 + slot];
	return (NativeProjectionVertex){(s16)xy + 0.25f, (s16)(xy >> 16) + 0.5f, 1024, xy};
}
static u32 gteControl[32];
static int corners;
static int lightTransforms;
static int quadCorners;
static int lineTransforms;
static bool freezeParticle;

s32 MixRNG_Scramble(void) { return 0; }
u32 MixRNG_GetValue(s32 seed) { return (u32)seed; }
s32 MixRNG_Particles(s32 range) { (void)range; return 0; }
int MATH_Sin(u32 angle) { (void)angle; return 0; }
bool Chaos_ShouldFreezeParticle(const struct Particle *particle) { (void)particle; return freezeParticle; }
void Chaos_ClearParticleOwner(struct Particle *particle) { (void)particle; }
void NativePgxp_BindWrittenXY(const void *dst, u32 value) { (void)dst; (void)value; }

// NOTE(aalhendi): Deterministic COP2 outputs isolate packet construction and
// OT linking from GTE arithmetic. The GPU link bridge is the real one.
void PushBuffer_SetPsyqGeom(struct PushBuffer *pb)
{
	(void)pb;
}

void MTC2(u32 value, int reg)
{
	gteData[reg] = value;
}

void CTC2(u32 value, int reg)
{
	gteControl[reg] = value;
}

u32 MFC2(int reg)
{
	return gteData[reg];
}

int MFC2_S(int reg)
{
	return (s32)gteData[reg];
}

int doCOP2(int op)
{
	if (op == 0x04a6012)
	{
		lightTransforms++;
		gteData[25] = 0;
		gteData[26] = 0;
		gteData[27] = 1024;
	}
	else if (op == 0x0180001)
	{
		quadCorners++;
		gteData[14] = (u32)(100 + corners) | ((u32)(200 + corners) << 16);
		gteData[19] = 1024;
		corners++;
	}
	else if (op == 0x0280030)
	{
		lineTransforms++;
		gteData[12] = 10 | (20u << 16);
		gteData[13] = 30 | (40u << 16);
		gteData[17] = 1024;
	}
	else
	{
		fprintf(stderr, "unexpected GTE op %x\n", op);
		abort();
	}
	return 0;
}

#define CHECK(condition) CTR_TEST_CHECK(condition, #condition)

static struct
{
	struct Instance inst;
	struct InstDrawPerPlayer views[len(((struct GameTracker *)0)->pushBuffer)];
} sampledKart, retainedKart;

static struct Instance *ResolveKart(struct Instance *inst)
{
	return inst && inst != &retainedKart.inst ? &sampledKart.inst : NULL;
}

int main(void)
{
	static struct GameTracker game;
	static struct DB backBuffer;
	static struct PushBuffer pushBuffer;
	static struct Particle particle;
	static struct IconGroup iconGroup;
	static struct Icon icon;
	static union
	{
		u32 words[128];
		POLY_FT4 quad;
		struct NativeProjectedQuad nativeQuad;
		struct NativeEffectLine nativeLine;
		struct ParticleSpecialPacket line;
	} packets;
	u32 *prim = packets.words;
	static u32 ot[0x400];
	struct ParticleSpecialPacket *line;
	POLY_FT4 *quad;
	int i;

	gCTRNativeScratchpadBase = scratchpad;
	sdata_static.gGT = &game;
	game.backBuffer = &backBuffer;
	game.numParticles = 1;
	backBuffer.primMem.cursor = prim;
	backBuffer.primMem.guardEnd = prim + 128;
	pushBuffer.ptrOT = ot;
	pushBuffer.matrix_ViewProj.m[0][0] = 0x111;
	pushBuffer.matrix_ViewProj.m[0][1] = 0x222;
	for (i = 0; i < 0x400; i++)
	{
		ot[i] = 0x00ffffff;
	}
	NativeGpuLinks_Reset();
	CHECK(NativeGpuLinks_RegisterRange(prim, sizeof(packets), NULL));

	particle.driverID = -1;
	particle.renderDepthLimit = 0x400;
	particle.ptrIconGroup = &iconGroup;
	particle.ptrIconArray = &icon;
	iconGroup.numIcons = 1;
	icon.texLayout.u0 = 2;
	icon.texLayout.u1 = 17;
	icon.texLayout.u2 = 2;
	icon.texLayout.u3 = 17;
	icon.texLayout.v0 = 4;
	icon.texLayout.v2 = 20;
	Particle_RenderList(&pushBuffer, &particle);
	quad = &packets.quad;
	CHECK(backBuffer.primMem.cursor == prim + 10);
	CHECK(quad->tag == 0x09ffffff);
	CHECK(quad->code == 0x2d);
	CHECK(quad->x0 == 100 && quad->y0 == 200);
	CHECK(quad->x3 == 103 && quad->y3 == 203);
	CHECK(quad->u0 == 2 && quad->u1 == 17);
	CHECK(gteControl[8] == (0x111u | (0x222u << 16)));
	CHECK(gteControl[0] == 0x2000);
	CHECK(ot[4] == NativeGpuLinks_FromHostPointer(prim));
	CHECK(NativeGpuLinks_ToHostPointer(ot[4]) == prim);
	CHECK(lightTransforms == 1 && quadCorners == 4 && lineTransforms == 0);

	memset(&packets, 0, sizeof(packets));
	backBuffer.primMem.cursor = prim;
	particle.flagsSetColor = PARTICLE_SET_COLOR_FLAG_SPECIAL_LINE;
	particle.axis[PARTICLE_AXIS_ICON_FRAME_OR_LINE_COLOR].startVal = 0x11223344;
	ot[4] = 0x00ffffff;
	Particle_RenderList(&pushBuffer, &particle);
	line = &packets.line;
	CHECK(backBuffer.primMem.cursor == prim + 7);
	CHECK(line->tag == 0x06ffffff);
	CHECK(line->drawMode == PARTICLE_GPU_DRAWMODE_BASE);
	CHECK(line->line.color0AndCode == 0x51000000);
	CHECK(line->line.color1 == 0x11223344);
	CHECK(line->line.xy0 == (10u | (20u << 16)));
	CHECK(line->line.xy1 == (30u | (40u << 16)));
	CHECK(ot[4] == NativeGpuLinks_FromHostPointer(prim));
	CHECK(lightTransforms == 2 && quadCorners == 4 && lineTransforms == 1);

	memset(&packets, 0, sizeof(packets));
	backBuffer.primMem.cursor = prim;
	backBuffer.primMem.guardEnd = prim + 10;
	ot[4] = 0x00ffffff;
	Particle_RenderList(&pushBuffer, &particle);
	CHECK(backBuffer.primMem.cursor == prim);
	CHECK(prim[0] == 0);
	CHECK(ot[4] == 0x00ffffff);
	CHECK(lightTransforms == 2 && quadCorners == 4 && lineTransforms == 1);

	CTR_TEST_SECTION("sampled exhaust belongs to the sampled kart");
	struct Instance original = {0};
	struct Particle exhaust = particle;
	exhaust.flagsSetColor = PARTICLE_SET_COLOR_FLAG_DRIVER_LOCAL;
	exhaust.owner.driverInst = &original;
	struct Particle saved = exhaust;
	u32 privateOT[2] = {0x00ffffff, 0x00ffffff};
	sampledKart.views[0].instFlags = DRAW_SUCCESSFUL;
	sampledKart.views[0].depthOffset[1] = 1;
	sampledKart.views[0].otRangeNormal = (int)(uintptr_t)privateOT;
	backBuffer.primMem.guardEnd = prim + 128;
	Particle_RenderView(&game, &pushBuffer, &exhaust, ResolveKart);
	CHECK(privateOT[1] == NativeGpuLinks_FromHostPointer(prim));
	CHECK(ot[4] == 0x00ffffff);
	CHECK(memcmp(&saved, &exhaust, sizeof(saved)) == 0);

	CTR_TEST_SECTION("retained multiplayer karts keep their exhaust in sampled views");
	retainedKart.inst.flags = PUSHBUFFER_EXISTS | PIXEL_LOD;
	retainedKart.views[0].instFlags = DRAW_SUCCESSFUL;
	retainedKart.views[0].otRangeNormal = (int)(uintptr_t)privateOT;
	privateOT[0] = privateOT[1] = 0x00ffffff;
	exhaust.owner.driverInst = &retainedKart.inst;
	game.JitPools.particle = (struct JitPool){.ptrPoolData = &exhaust, .maxItems = 1, .itemSize = sizeof(exhaust)};
	game.particleList_ordinary = &exhaust;
	ParticleMotion_Begin(&game);
	backBuffer.primMem.cursor = prim;
	Particle_RenderList(&pushBuffer, &exhaust);
	CHECK(privateOT[0] == NativeGpuLinks_FromHostPointer(prim));
	uintptr_t end = (uintptr_t)backBuffer.primMem.cursor;
	CHECK(ParticleMotion_PrepareReplay((uintptr_t)prim, end));
	struct Particle *sample = ParticleMotion_Sample(&exhaust, FP_ONE / 2);
	u32 *replacement = backBuffer.primMem.cursor;
	Particle_RenderView(&game, &pushBuffer, sample, ResolveKart);
	CHECK(particleMotion.words && particleMotion.replacements[0] == replacement);
	CHECK(getlen(replacement) == getlen(prim) && ot[4] == 0x00ffffff);
	CHECK(privateOT[0] == NativeGpuLinks_FromHostPointer(prim));
	CHECK(ParticleMotion_PrepareReplay((uintptr_t)prim, end) && !particleMotion.replacements[0]);
	ParticleMotion_Reset();

	// The other camera uses a flat kart image, without a private depth range.
	retainedKart.views[0].instFlags |= PUSHBUFFER_EXISTS;
	privateOT[0] = 0x00ffffff;
	backBuffer.primMem.cursor = prim;
	Particle_RenderView(&game, &pushBuffer, &exhaust, ResolveKart);
	CHECK(ot[4] == NativeGpuLinks_FromHostPointer(prim));
	CHECK(privateOT[0] == 0x00ffffff && privateOT[1] == 0x00ffffff);
	ot[4] = 0x00ffffff;
	retainedKart.views[0].instFlags = 0;
	backBuffer.primMem.cursor = prim;
	Particle_RenderView(&game, &pushBuffer, &exhaust, ResolveKart);
	CHECK(backBuffer.primMem.cursor == prim);
	exhaust = saved;

	CTR_TEST_SECTION("native particles retain precise corners and line colours");
	g_config.renderer = RENDERER_NATIVE;
	backBuffer.primMem.cursor = prim;
	particle.flagsSetColor = 0;
	corners = 0;
	pushBuffer.rect.w = 512;
	pushBuffer.rect.h = 240;
	pushBuffer.distanceToScreen_PREV = 256;
	pushBuffer.matrix_ViewProj.m[0][1] = 0;
	for (int axis = 0; axis < 3; axis++)
	{
		pushBuffer.matrix_ViewProj.m[axis][axis] = FP_ONE;
	}
	pushBuffer.matrix_Camera.t[2] = -256;
	particle.axis[PARTICLE_AXIS_POS_X].startVal = 64;
	particle.axis[PARTICLE_AXIS_SCALE_Y_OR_LINE_PREV_Y].startVal = 128;
	icon.texLayout.v3 = 20;
	Particle_RenderList(&pushBuffer, &particle);
	CHECK(backBuffer.primMem.cursor == prim + NATIVE_QUAD_WORDS + 1);
	CHECK(packets.nativeQuad.points[0].x == 240.25f && packets.nativeQuad.points[2].x == 272.25f);
	CHECK(packets.nativeQuad.points[3].w == 1024);
	CTR_TEST_SECTION("rotated smoke matches general projection at extended depth");
	{
		const s16 rotation[3][3] = {{7141, -4012, 0}, {2006, 3570, 0}, {0, 0, FP_ONE}};
		struct ParticleRenderListMatrix matrix = {0};
		memcpy(&matrix, rotation, sizeof(rotation));
		const int origin[] = {-153, 89, 11357};
		s32 depth;
		Particle_RenderList_WriteNormalPrimitive(&packets.quad, &icon, 0, 0, 0, &matrix, &depth, &pushBuffer, origin);
		CHECK(depth == origin[2]);
		const int dx = 2 * (icon.texLayout.u1 - icon.texLayout.u0 + 1);
		const int dy = 2 * (icon.texLayout.v3 - icon.texLayout.v0 + 1);
		const int order[] = {0, 1, 3, 2};
		for (int i = 0; i < 4; i++)
		{
			const u32 xy = Particle_RenderList_PackXY(i & 1 ? dx : -dx, i & 2 ? dy : -dy);
			const NativeProjectionVertex expected = ViewProjection_Local(&pushBuffer, rotation, origin, xy, 0).screen;
			const struct NativeQuadPoint point = packets.nativeQuad.points[order[i]];
			CHECK(point.x == expected.x && point.y == expected.y && point.w == expected.w);
		}
	}
	backBuffer.primMem.cursor = prim;
	particle.flagsSetColor = PARTICLE_SET_COLOR_FLAG_SPECIAL_LINE;
	particle.axis[PARTICLE_AXIS_ICON_FRAME_OR_LINE_COLOR].startVal = 0x11223344;
	Particle_RenderList(&pushBuffer, &particle);
	CHECK(backBuffer.primMem.cursor == prim + NATIVE_EFFECT_LINE_WORDS + 1);
	CHECK(packets.nativeLine.points[0].x == 256.25f && packets.nativeLine.points[1].y == 120.5f);
	CHECK(corners == 0);
	particle.axis[PARTICLE_AXIS_POS_X].startVal = 0;
	particle.axis[PARTICLE_AXIS_SCALE_Y_OR_LINE_PREV_Y].startVal = 0;
	pushBuffer.matrix_Camera.t[2] = 0;
	CHECK(packets.nativeLine.endColor == 0x11223344 && packets.nativeLine.drawMode == PARTICLE_GPU_DRAWMODE_BASE);
	backBuffer.primMem.cursor = prim;
	backBuffer.primMem.guardEnd = prim + NATIVE_EFFECT_LINE_WORDS;
	Particle_RenderList(&pushBuffer, &particle);
	CHECK(backBuffer.primMem.cursor == prim);
	backBuffer.primMem.guardEnd = prim + len(packets.words);
	g_config.renderer = RENDERER_CLASSIC;
	ot[4] = 0x00ffffff;

	CTR_TEST_SECTION("each camera links exhaust only into its own sampled kart range");
	for (size_t camera = 1; camera < len(sampledKart.views); camera++)
	{
		struct InstDrawPerPlayer *view = &sampledKart.views[camera];
		u32 otherOT[2] = {0x00ffffff, 0x00ffffff};
		view->instFlags = DRAW_SUCCESSFUL;
		view->otRangeNormal = (int)(uintptr_t)otherOT;
		view->depthOffset[0] = view->depthOffset[1] = 0;
		pushBuffer.cameraID = (u16)camera;
		privateOT[1] = 0x00ffffff;
		backBuffer.primMem.cursor = prim;
		Particle_RenderView(&game, &pushBuffer, &exhaust, ResolveKart);
		CHECK(otherOT[0] == NativeGpuLinks_FromHostPointer(prim));
		CHECK(privateOT[1] == 0x00ffffff && ot[4] == 0x00ffffff);
		view->instFlags = 0;
		backBuffer.primMem.cursor = prim;
		Particle_RenderView(&game, &pushBuffer, &exhaust, ResolveKart);
		CHECK(backBuffer.primMem.cursor == prim && memcmp(&saved, &exhaust, sizeof(saved)) == 0);
	}
	pushBuffer.cameraID = 0;

	CTR_TEST_SECTION("oscillator configuration and fork particle update guards");
	struct ParticleEmitter emitter = {0};
	emitter.tail.oscillator.flags = PARTICLE_OSC_MODE_TIMER;
	emitter.tail.oscillator.range.scale = 0x1000;
	emitter.tail.oscillator.range.min = -100;
	emitter.tail.oscillator.range.max = 100;
	struct ParticleOscillator oscillator = {0};
	ParticleEmitter_CopyOscillator(&oscillator, &emitter);
	CHECK(memcmp(&oscillator.config, &emitter.tail.oscillator, sizeof(oscillator.config)) == 0);
	game.frameTimer_Confetti = 25;
	CHECK(Particle_OscillatorValue(&oscillator.config) == 25);
	struct ParticleAxis axis = {.startVal = 100};
	oscillator.config.previousValue = 10;
	Particle_ApplyOscillator(&axis, &oscillator.config);
	CHECK(axis.startVal == 115 && oscillator.config.previousValue == 25);
	particle = (struct Particle){.framesLeftInLife = 10, .flagsAxis = PARTICLE_AXIS_FLAG_HUMAN_EFFECT | (1u << PARTICLE_AXIS_POS_X)};
	particle.axis[PARTICLE_AXIS_POS_X].velocity = 2;
	struct Particle *head = &particle;
	freezeParticle = true;
	Particle_UpdateList(&head, &particle);
	CHECK(particle.framesLeftInLife == 10 && particle.axis[PARTICLE_AXIS_POS_X].startVal == 0);
	freezeParticle = false;
	Particle_UpdateList(&head, &particle);
	CHECK(particle.framesLeftInLife == 9 && particle.axis[PARTICLE_AXIS_POS_X].startVal == 2 && head == &particle);

	return CtrTest_Summary();
}

#include <platform/native_prim.c>
