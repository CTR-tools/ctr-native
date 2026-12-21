#include <common.h>
#include <platform/graphics/native_screen_draw.h>
#include <platform/native_gpu.h>
#include "WindowFade.h"
#include "CameraView.h"
#include "RenderLevel/ViewProjection.h"
#include <platform/graphics/native_draw_distance.h>
#include <platform/native_pgxp.h>


void PushBuffer_Init(struct PushBuffer *pb, int id, int total)
{
#define SIZEY_TOP 0x6a
#define SIZEY_1P  0xD8
#define STARTY_2P 0x6e

	pb->fade_step = 0x88;
	pb->matrix_Proj.m[0][0] = 0x1c71;
	*(u8 *)&pb->cameraID = (u8)id;

	pb->fadeFromBlack_currentValue = 0x1000;
	pb->fadeFromBlack_desiredResult = 0x1000;

	pb->matrix_Proj.m[0][1] = 0;
	pb->matrix_Proj.m[0][2] = 0;
	pb->matrix_Proj.m[1][0] = 0;
	pb->matrix_Proj.m[1][1] = 0x1000;
	pb->matrix_Proj.m[1][2] = 0;
	pb->matrix_Proj.m[2][0] = 0;
	pb->matrix_Proj.m[2][1] = 0;
	pb->matrix_Proj.m[2][2] = 0x1000;
	pb->matrix_Proj.t[0] = 0;
	pb->matrix_Proj.t[1] = 0;
	pb->matrix_Proj.t[2] = 0;

	if (total == 1)
	{
		pb->rect.w = 0x200;
		pb->rect.h = SIZEY_1P;

		pb->distanceToScreen_PREV = 0x100;
		pb->distanceToScreen_CURR = 0x100;

		pb->aspectX = 4;
		pb->rect.x = 0;
		pb->rect.y = 0;
		pb->aspectY = 3;
		return;
	}

	if (total == 2)
	{
		if (id == 0)
		{
			pb->rect.w = 0x200;
			pb->rect.h = SIZEY_TOP;

			pb->distanceToScreen_PREV = 0x100;
			pb->distanceToScreen_CURR = 0x100;

			pb->aspectX = 8;
			pb->rect.x = 0;
			pb->rect.y = 0;
			pb->aspectY = 3;
			return;
		}

		if (id == 1)
		{
			pb->rect.y = STARTY_2P;
			pb->rect.w = 0x200;
			pb->rect.h = SIZEY_TOP;

			pb->distanceToScreen_PREV = 0x100;
			pb->distanceToScreen_CURR = 0x100;

			pb->aspectX = 8;
			pb->rect.x = 0;
			pb->aspectY = 3;
		}

		return;
	}

	if ((total < 3) || (total > 4))
	{
		return;
	}

	if (id == 0)
	{
		pb->rect.w = 0xfd;
		pb->rect.h = SIZEY_TOP;

		pb->distanceToScreen_PREV = 0x80;
		pb->distanceToScreen_CURR = 0x80;

		pb->aspectX = 4;
		pb->rect.x = 0;
		pb->rect.y = 0;
		pb->aspectY = 3;
		return;
	}

	if (id == 1)
	{
		pb->rect.x = 0x103;
		pb->rect.w = 0xfd;
		pb->rect.h = SIZEY_TOP;

		pb->distanceToScreen_PREV = 0x80;
		pb->distanceToScreen_CURR = 0x80;

		pb->aspectX = 4;
		pb->rect.y = 0;
		pb->aspectY = 3;
		return;
	}

	if (id == 2)
	{
		pb->rect.y = STARTY_2P;
		pb->rect.w = 0xfd;
		pb->rect.h = SIZEY_TOP;

		pb->distanceToScreen_PREV = 0x80;
		pb->distanceToScreen_CURR = 0x80;

		pb->aspectX = 4;
		pb->rect.x = 0;
		pb->aspectY = 3;
		return;
	}

	if (id == 3)
	{
		pb->rect.x = 0x103;
		pb->rect.y = STARTY_2P;
		pb->rect.w = 0xfd;
		pb->rect.h = SIZEY_TOP;

		pb->distanceToScreen_PREV = 0x80;
		pb->distanceToScreen_CURR = 0x80;

		pb->aspectX = 4;
		pb->aspectY = 3;
	}

	return;
}


void PushBuffer_SetPsyqGeom(struct PushBuffer *pb)
{
	gte_SetGeomOffset(pb->rect.w / 2, pb->rect.h / 2);
	gte_SetGeomScreen(pb->distanceToScreen_PREV);
	return;
}


// Upstream CTR-tools/ctr-native cd1a02c13: these arguments are RGB, dtd, isbg.
static void PushBuffer_WriteView(void *packet, DRAWENV *env)
{
	if (g_config.renderer != RENDERER_NATIVE)
	{
		SetDrawEnv(packet, env);
		return;
	}

	struct NativeViewCommand *view = packet;
	*view = (struct NativeViewCommand){
		.rgb = {env->r0, env->g0, env->b0}, .code = NATIVE_VIEW,
		.clip = env->clip, .offset = {env->ofs[0], env->ofs[1]},
		.window = {.x = (env->tw.x >> 3) & 31, .y = (env->tw.y >> 3) & 31,
		           .w = ((256 - env->tw.w) >> 3) & 31, .h = ((256 - env->tw.h) >> 3) & 31},
		.page = env->tpage & 0x1ff, .dither = env->dtd != 0, .display = env->dfe != 0, .clear = env->isbg != 0,
	};
	CTR_GPU_WriteTagWord(view, NativeCommand_Header(NATIVE_VIEW_WORDS));
}

void PushBuffer_SetDrawEnv_DecalMP(void *ot, struct DB *backBuffer, RECT *viewport, s16 offsetX, s16 offsetY, u8 r0, u8 g0, u8 b0, s32 dtd, s32 isbg)
{
	void *p;
	DRAWENV newDrawEnv;

	// NOTE(aalhendi): Retail receives PS1 RAM OT slots here. Native translates
	// 24-bit OT tokens back to host pointers, so stale DecalMP range metadata
	// must not splice a DR_ENV packet into unrelated current-frame memory.
	if (!CtrGpu_IsCurrentOTRange(backBuffer, ot, ot))
	{
		return;
	}

	// Copy DrawEnv from gGT->backBuffer
	for (u32 i = 0; i < sizeof(DRAWENV) / 4; i++)
	{
		CTR_WriteU32LE((u8 *)&newDrawEnv + i * 4, CTR_ReadU32LE((u8 *)&backBuffer->drawEnv + i * 4));
	}

	// Now modify DrawEnv...

	// RECT viewport (startX, startY, endX, endY)
	newDrawEnv.clip.x = viewport->x;
	newDrawEnv.clip.y = viewport->y;
	newDrawEnv.clip.w = viewport->w;
	newDrawEnv.clip.h = viewport->h;

	newDrawEnv.ofs[1] = offsetY;

	newDrawEnv.r0 = r0;
	newDrawEnv.g0 = g0;
	newDrawEnv.b0 = b0;

	// dtd (dithering)
	newDrawEnv.dtd = dtd;

	// The native renderer uses dfe to select the render target. Decals must
	// stay offscreen rather than inherit the main framebuffer's dfe=1.
	newDrawEnv.dfe = 0;
	newDrawEnv.isbg = isbg;

	p = backBuffer->primMem.cursor;
	void *prim = NULL;

	// cursor < guardEnd
	if (p <= backBuffer->primMem.guardEnd)
	{
		// advance curr
		backBuffer->primMem.cursor = (void *)((u32)backBuffer->primMem.cursor + 0x40);

		prim = p;
	}

	if (prim == NULL)
	{
		return;
	}

	// ofs[X]
	newDrawEnv.ofs[0] = offsetX;

	// DrawEnv just built
	PushBuffer_WriteView(prim, &newDrawEnv);

	// This doesn't really draw a primitive,
	// it links the ptrOT from the camera,
	// into the ptrOT of backBuffer DB, allowing
	// this camera's primitives to draw
	AddPrim(ot, prim);
}


void PushBuffer_SetDrawEnv_Normal(void *ot, struct PushBuffer *pb, struct DB *backBuffer, s16 *copyDrawEnvNULL, int isbg)
{
	DRAWENV newDrawEnv;

	for (u32 i = 0; i < sizeof(DRAWENV) / 4; i++)
	{
		CTR_WriteU32LE((u8 *)&newDrawEnv + i * 4, CTR_ReadU32LE((u8 *)&backBuffer->drawEnv + i * 4));
	}

	// always?
	if (copyDrawEnvNULL == 0)
	{
		newDrawEnv.clip.x += pb->rect.x;
		newDrawEnv.clip.y += pb->rect.y;
		newDrawEnv.clip.w = pb->rect.w;
		newDrawEnv.clip.h = pb->rect.h;
		newDrawEnv.ofs[0] += pb->rect.x;
		newDrawEnv.ofs[1] += pb->rect.y;
	}

	else
	{
		newDrawEnv.clip.x = copyDrawEnvNULL[0];
		newDrawEnv.clip.y = copyDrawEnvNULL[1];
		newDrawEnv.clip.w = copyDrawEnvNULL[2];
		newDrawEnv.clip.h = copyDrawEnvNULL[3];
		newDrawEnv.ofs[0] = copyDrawEnvNULL[0];
		newDrawEnv.ofs[1] = copyDrawEnvNULL[1];
	}

	newDrawEnv.isbg = isbg;

	void *p = backBuffer->primMem.cursor;
	if (p <= backBuffer->primMem.guardEnd)
	{
		backBuffer->primMem.cursor = (void *)((u32)backBuffer->primMem.cursor + 0x40);

		PushBuffer_WriteView(p, &newDrawEnv);

		// This doesn't really draw a primitive,
		// it links the ptrOT from the camera,
		// into the ptrOT of backBuffer DB, allowing
		// this camera's primitives to draw
		AddPrim(ot, p);
	}
}

// Confirmed and sampled scenes each build their active views in slot order.
static struct CameraProjection worldProjections[len(((struct GameTracker *)0)->pushBuffer)];
static int worldProjectionCount;

const struct CameraProjection *CameraView_Projection(const struct PushBuffer *source)
{
	for (int i = 0; i < worldProjectionCount; i++)
	{
		if (worldProjections[i].source == source && source)
		{
			return &worldProjections[i];
		}
	}
	return NULL;
}

static void PushBuffer_BuildMatrixVP(struct PushBuffer *pb, struct CameraProjection *out, const struct CameraPose *pose)
{
	// CameraMatrix
	u32 uVar3;
	u32 uVar4;
	u32 uVar5;
	u32 uVar6;
	s16 sVar7;

	u32 view0;
	u32 view4;
	u32 view8;
	u32 viewC;

	// originally used 556 bytes
	struct PushBufferSetMatrixVPScratch *scratch = CTR_SCRATCHPAD_PTR(struct PushBufferSetMatrixVPScratch, 0);
	MATRIX *matrixDST = &scratch->matrixVP.cameraMatrix;

	scratch->matrixVP.rot = pb->rot;
	if (g_config.renderer == RENDERER_NATIVE)
	{
		CameraView_Rotation(matrixDST, &scratch->matrixVP.rot);
	}
	else
	{
		ConvertRotToMatrix(matrixDST, &scratch->matrixVP.rot);
	}

	SVec3 negPos;

	pb->matrix_Camera.t[0] = pb->pos.x;
	pb->matrix_Camera.t[1] = pb->pos.y;
	pb->matrix_Camera.t[2] = pb->pos.z;

	negPos.x = -pb->pos.x;
	negPos.y = -pb->pos.y;
	negPos.z = -pb->pos.z;

	// CameraMatrix
	uVar3 = CTR_ReadU32LE(&matrixDST->m[0][0]);
	uVar4 = CTR_ReadU32LE(&matrixDST->m[0][2]);
	uVar5 = CTR_ReadU32LE(&matrixDST->m[1][1]);
	uVar6 = CTR_ReadU32LE(&matrixDST->m[2][0]);
	sVar7 = matrixDST->m[2][2];

	// CameraMatrix, for shadows, particles, and audio
	CTR_WriteU32LE(&pb->matrix_Camera.m[0][0], uVar3);
	CTR_WriteU32LE(&pb->matrix_Camera.m[0][2], uVar4);
	CTR_WriteU32LE(&pb->matrix_Camera.m[1][1], uVar5);
	CTR_WriteU32LE(&pb->matrix_Camera.m[2][0], uVar6);
	pb->matrix_Camera.m[2][2] = sVar7;

	// transpose the camera matrix
	view0 = (uVar3 & 0xffff) | (uVar4 & 0xffff0000);
	view4 = (uVar6 & 0xffff) | (uVar3 & 0xffff0000);
	view8 = (uVar5 & 0xffff) | (uVar6 & 0xffff0000);
	viewC = (uVar4 & 0xffff) | (uVar5 & 0xffff0000);

	// CameraTranspose, for lightning during Driver Warping effect
	CTR_WriteU32LE(&pb->matrix_CameraTranspose.m[0][0], view0);
	CTR_WriteU32LE(&pb->matrix_CameraTranspose.m[0][2], view4);
	CTR_WriteU32LE(&pb->matrix_CameraTranspose.m[1][1], view8);
	CTR_WriteU32LE(&pb->matrix_CameraTranspose.m[2][0], viewC);
	pb->matrix_CameraTranspose.m[2][2] = sVar7;

	if (g_config.renderer == RENDERER_NATIVE)
	{
		ViewProjection_Rotate(pb->matrix_CameraTranspose.m, negPos.x, negPos.y, negPos.z, pb->matrix_CameraTranspose.t);
		memcpy(pb->matrix_ViewProj.t, pb->matrix_CameraTranspose.t, sizeof(pb->matrix_ViewProj.t));
	}
	else
	{
		CTR_GteLoadSVec3V0(&negPos);
		gte_SetLightMatrix(&pb->matrix_CameraTranspose);
		gte_llv0();
		CTR_GteStoreMAC(&pb->matrix_CameraTranspose.t[0]);
		CTR_GteStoreMAC(&pb->matrix_ViewProj.t[0]);
	}

	// start with transpose camera matrix
	CTR_WriteU32LE(&pb->matrix_ViewProj.m[0][0], view0);
	CTR_WriteU32LE(&pb->matrix_ViewProj.m[0][2], view4);
	CTR_WriteU32LE(&pb->matrix_ViewProj.m[1][1], view8);
	CTR_WriteU32LE(&pb->matrix_ViewProj.m[2][0], viewC);
	pb->matrix_ViewProj.m[2][2] = sVar7;

	// 0x360/0x600 = 9/16 aspect,
	// 9/16 * 512/216 = 4/3

	// Do NOT set to 0x480
	// to change 4/3 to 16/9,
	// it will zoom "in" instead of "out"
	// because of stretching Y instead of X

#define r360 0x360

// constant denomenator
#define r600 0x600

	// scale position
	pb->matrix_ViewProj.t[1] = CTR_MipsMulLo(pb->matrix_ViewProj.t[1], r360) / r600;

	// scale Y axis (1)
	pb->matrix_ViewProj.m[1][0] = pb->matrix_ViewProj.m[1][0] * r360 / r600;

	// scale Y axis (2)
	pb->matrix_ViewProj.m[1][1] = pb->matrix_ViewProj.m[1][1] * r360 / r600;

	// scale Y axis (3)
	pb->matrix_ViewProj.m[1][2] = pb->matrix_ViewProj.m[1][2] * r360 / r600;

	// widescreen: scale X by ws/r800 to widen horizontal FOV
	if (g_config.aspectRatio != 0)
	{
		int ws = Widescreen_GetFactor() * 0x800 / 1000;
#define r800 0x800
		pb->matrix_ViewProj.t[0] = pb->matrix_ViewProj.t[0] * ws / r800;
		pb->matrix_ViewProj.m[0][0] = pb->matrix_ViewProj.m[0][0] * ws / r800;
		pb->matrix_ViewProj.m[0][1] = pb->matrix_ViewProj.m[0][1] * ws / r800;
		pb->matrix_ViewProj.m[0][2] = pb->matrix_ViewProj.m[0][2] * ws / r800;
#undef r800
	}

	// store camera matrix,
	// otherwise oxide intro cutscene bugs out,
	// when crash is sleeping on the grassy hill

	if (g_config.renderer != RENDERER_NATIVE)
	{
		gte_SetLightMatrix(matrixDST);
	}

	if (NativeProjection_Enabled())
	{
		// Mirror of the retail matrix setup above, in double and without the Q12
		// rounding ConvertRotToMatrix and the view-projection scaling apply. The
		// GTE transforms every level vertex through these matrices, so keeping
		// the unrounded values is what lets a sub-pixel position and a retail
		// integer describe the same edge.
		const bool native = g_config.renderer == RENDERER_NATIVE && pose;
		float legacyPos[3], legacyRot[3];
		if (!native)
		{
			NativePgxp_GetPosition(&pb->pos, &pb->pos.x, legacyPos);
			NativePgxp_GetPosition(&pb->rot, &pb->rot.x, legacyRot);
		}
		const float *pos = native ? pose->precisePosition : legacyPos;
		const float *rot = native ? pose->preciseRotation : legacyRot;
		double camera[9];
		NativeProjection_CameraRotation(rot, camera);
		double view[9], translation[3];
		const double cameraPos[3] = {pos[0], pos[1], pos[2]};

		for (int row = 0; row < 3; row++)
		{
			translation[row] = 0.0;
			for (int col = 0; col < 3; col++)
			{
				view[row * 3 + col] = camera[col * 3 + row] * 4096.0;
				translation[row] -= camera[col * 3 + row] * pos[col];
			}
		}
		if (!native)
		{
			for (int i = 0; i < 9; i++)
			{
				camera[i] *= 4096.0;
			}
			NativePgxp_SetTransform(&pb->matrix_Camera, &pb->matrix_Camera.m[0][0], pb->matrix_Camera.t, camera, cameraPos);
			NativePgxp_SetTransform(&pb->matrix_CameraTranspose, &pb->matrix_CameraTranspose.m[0][0], pb->matrix_CameraTranspose.t, view,
			                        translation);
		}

		// The retail code above scales the same axes; mirror those factors.
		for (int col = 0; col < 3; col++)
		{
			view[3 + col] *= (double)r360 / r600;
		}
		translation[1] *= (double)r360 / r600;
		if (g_config.aspectRatio != 0)
		{
			const int ws = Widescreen_GetFactor() * 0x800 / 1000;
#define r800 0x800
			for (int col = 0; col < 3; col++)
			{
				view[col] *= (double)ws / r800;
			}
			translation[0] *= (double)ws / r800;
#undef r800
		}
		if (out)
		{
			out->source = pb;
			memcpy(out->rotation, view, sizeof(view));
			memcpy(out->translation, translation, sizeof(translation));
			out->pose = *pose;
		}
		if (!native)
		{
			NativePgxp_SetTransform(&pb->matrix_ViewProj, &pb->matrix_ViewProj.m[0][0], pb->matrix_ViewProj.t, view, translation);
		}
	}

	return;
}


// The HUD, its offscreen fruit and their redraw copies share one lens.
// Unlike world views it survives successive frames and camera rebuilds.
static struct CameraProjection uiProjection;

const struct CameraProjection *CameraView_UIProjection(void)
{
	return uiProjection.source ? &uiProjection : NULL;
}

void PushBuffer_SetUIProjection(struct PushBuffer *pb)
{
	uiProjection.source = NULL;
	if (g_config.renderer == RENDERER_NATIVE)
	{
		const struct CameraPose pose = CameraPose_FromVectors(&pb->pos, &pb->rot);
		PushBuffer_BuildMatrixVP(pb, &uiProjection, &pose);
	}
	else
	{
		PushBuffer_BuildMatrixVP(pb, NULL, NULL);
	}
}

static void PushBuffer_SetFrustumPlane_LoadAxisVector(int x, int y, int z)
{
	CTC2((u32)(s32)x, 0);
	CTC2((u32)(s32)y, 2);
	CTC2((u32)(s32)z, 4);
}

static void PushBuffer_SetFrustumPlane_LoadIRVector(int x, int y, int z)
{
	MTC2_S(x, 9);
	MTC2_S(y, 10);
	MTC2_S(z, 11);
}

static int PushBuffer_SetFrustumPlane_ReadLeadingZeroes(u32 value)
{
	if (g_config.renderer == RENDERER_NATIVE)
	{
		int count = 32;
		while (value)
		{
			value >>= 1;
			count--;
		}
		return count;
	}
	MTC2(value, 30);
	return MFC2_S(31);
}

static s32 PushBuffer_SetFrustumPlane_Abs(s32 value)
{
	return (value < 0) ? -value : value;
}

int PushBuffer_SetFrustumPlane(struct PushBufferFrustumPlane *frustumPlane, struct FrustumCornerOUT *fc1, const SVec3 *camPos, struct FrustumCornerOUT *fc2)
{
	int leadingZeroBits;
	int temp;
	s32 normalX;
	s32 normalY;
	s32 normalZ;
	int cameraPosX = camPos->x;
	int cameraPosY = camPos->y;
	int cameraPosZ = camPos->z;

	if (g_config.renderer == RENDERER_NATIVE)
	{
		const s16 ax = fc2->pos.x - cameraPosX, ay = fc2->pos.y - cameraPosY, az = fc2->pos.z - cameraPosZ;
		const s16 bx = fc1->pos.x - cameraPosX, by = fc1->pos.y - cameraPosY, bz = fc1->pos.z - cameraPosZ;
		normalX = ay * bz - az * by;
		normalY = az * bx - ax * bz;
		normalZ = ax * by - ay * bx;
	}
	else
	{
		PushBuffer_SetFrustumPlane_LoadAxisVector(fc2->pos.x - cameraPosX, fc2->pos.y - cameraPosY, fc2->pos.z - cameraPosZ);
		PushBuffer_SetFrustumPlane_LoadIRVector(fc1->pos.x - cameraPosX, fc1->pos.y - cameraPosY, fc1->pos.z - cameraPosZ);

		gte_op0();

		normalX = MFC2_S(25);
		normalY = MFC2_S(26);
		normalZ = MFC2_S(27);
	}

	leadingZeroBits = PushBuffer_SetFrustumPlane_ReadLeadingZeroes((u32)PushBuffer_SetFrustumPlane_Abs(normalX));

	temp = PushBuffer_SetFrustumPlane_ReadLeadingZeroes((u32)PushBuffer_SetFrustumPlane_Abs(normalY));
	if (temp < leadingZeroBits)
	{
		leadingZeroBits = temp;
	}

	temp = PushBuffer_SetFrustumPlane_ReadLeadingZeroes((u32)PushBuffer_SetFrustumPlane_Abs(normalZ));
	if (temp < leadingZeroBits)
	{
		leadingZeroBits = temp;
	}

	if (leadingZeroBits < 0x12)
	{
		int vecBitShift = 0x12 - leadingZeroBits;
		normalX >>= vecBitShift & 0x1f;
		normalY >>= vecBitShift & 0x1f;
		normalZ >>= vecBitShift & 0x1f;
	}

	int length = SquareRoot0_stub(normalX * normalX + normalY * normalY + normalZ * normalZ);
	if (length != 0)
	{
		normalX = (normalX << 12) / length;
		normalY = (normalY << 12) / length;
		normalZ = (normalZ << 12) / length;
	}

	int planeD = (normalX * cameraPosX + normalY * cameraPosY + normalZ * cameraPosZ) >> 13;

	frustumPlane->normal.x = (s16)normalX;
	frustumPlane->normal.y = (s16)normalY;
	frustumPlane->normal.z = (s16)normalZ;
	frustumPlane->halfDistance = (s16)planeD;

	u32 planeType = (u32)normalX >> 31;
	if (normalY < 0)
	{
		planeType |= 2;
	}
	if (normalZ < 0)
	{
		planeType |= 4;
	}

	return planeType;
}


static void PushBuffer_FrustumDirection(const struct PushBuffer *pb, s16 vx, s16 vy, s16 vz, s32 *x, s32 *y, s32 *z)
{
	if (g_config.renderer == RENDERER_NATIVE)
	{
		int out[3];
		ViewProjection_Rotate(pb->matrix_Camera.m, vx, vy, vz, out);
		*x = out[0];
		*y = out[1];
		*z = out[2];
		return;
	}
	MTC2(CTR_PackS16Pair(vx, vy), 0);
	MTC2((u32)(s32)vz, 1);
	gte_llv0();
	*x = MFC2_S(25);
	*y = MFC2_S(26);
	*z = MFC2_S(27);
}

void PushBuffer_UpdateFrustum(struct PushBuffer *pb, int viewIndex, const struct CameraPose *pose)
{
	int cameraPosX;
	int cameraPosY;
	int cameraPosZ;

	int val_X;
	int val_Y;

	// Retail packs screen-space corner x/y into a single GTE VXY word.
	struct FrustumCornerIN frustumCorner[4];

	int iVar19;

	int tx;
	int ty;
	int tz;

	int posX;
	int posY;
	int posZ;

	int min_X;
	int min_Y;
	int min_Z;
	int max_X;
	int max_Y;
	int max_Z;

	struct ScratchpadFrustum *spf = CTR_SCRATCHPAD_PTR(struct ScratchpadFrustum, 0);
	worldProjectionCount = viewIndex + 1;
	struct CameraProjection *projection = &worldProjections[viewIndex];
	projection->source = NULL;
	PushBuffer_BuildMatrixVP(pb, projection, pose);

	cameraPosX = pb->pos.x;
	cameraPosY = pb->pos.y;
	cameraPosZ = pb->pos.z;

	val_X = pb->rect.w;
	val_X = val_X / 2;

	if (g_config.aspectRatio != 0)
	{
		int ws = Widescreen_GetFactor() * 0x800 / 1000;
		val_X = val_X * 0x800 / ws;
	}

	val_Y = ((pb->rect.h * 0x600) / 0x360);
	val_Y = val_Y / 2;

	frustumCorner[0].x = val_X;
	frustumCorner[0].y = val_Y;

	frustumCorner[1].x = -val_X;
	frustumCorner[1].y = val_Y;

	frustumCorner[2].x = val_X;
	frustumCorner[2].y = -val_Y;

	frustumCorner[3].x = -val_X;
	frustumCorner[3].y = -val_Y;

	min_X = cameraPosX;
	min_Y = cameraPosY;
	min_Z = cameraPosZ;

	max_X = cameraPosX;
	max_Y = cameraPosY;
	max_Z = cameraPosZ;

	int farClip = NativeDrawDistance_FarClip(g_config.increaseDrawDistance);

	for (int i = 0; i < 4; i++)
	{
		struct FrustumCornerOUT *fcOUT = &spf->fc[3 - i];
		// multiply corner of screen,
		// by view-projection matrix,
		// to get frustum plane world-pos
		PushBuffer_FrustumDirection(pb, frustumCorner[i].x, frustumCorner[i].y, pb->distanceToScreen_PREV, &tx, &ty, &tz);

		// far clip: pos + dir*farClip
		posX = CTR_MipsAddLo(CTR_MipsMulLo(tx, farClip), cameraPosX);
		posY = CTR_MipsAddLo(CTR_MipsMulLo(ty, farClip), cameraPosY);
		posZ = CTR_MipsAddLo(CTR_MipsMulLo(tz, farClip), cameraPosZ);

		fcOUT->pos.x = tx + cameraPosX;
		fcOUT->pos.y = ty + cameraPosY;
		fcOUT->pos.z = tz + cameraPosZ;

		if (g_config.renderer == RENDERER_NATIVE)
		{
			ViewProjection_IncludeFarAxis(posX, &min_X, &max_X);
			ViewProjection_IncludeFarAxis(posY, &min_Y, &max_Y);
			ViewProjection_IncludeFarAxis(posZ, &min_Z, &max_Z);
			continue;
		}

		iVar19 = 0x1000;
		spf->clippedFarPos.x = posX;
		spf->clippedFarPos.y = posY;
		spf->clippedFarPos.z = posZ;

		// === X Axis ===
		if (((cameraPosX < -0x8000) && (-0x8000 < posX)) || ((-0x8000 < cameraPosX && (posX < -0x8000))))
		{
			ty = (-0x8000 - cameraPosX) * 0x1000;
			tx = posX - cameraPosX;
			tz = ty / tx;

			if (tz < 0x1000)
			{
				spf->clippedFarPos.x = -0x8000;
				spf->clippedFarPos.y = cameraPosY + CTR_MipsSra(CTR_MipsMulLo(tz, CTR_MipsSubLo(posY, cameraPosY)), 12);
				spf->clippedFarPos.z = cameraPosZ + CTR_MipsSra(CTR_MipsMulLo(tz, CTR_MipsSubLo(posZ, cameraPosZ)), 12);
				iVar19 = tz;
			}
		}

		// === Y Axis ===
		if (((cameraPosY < -0x8000) && (-0x8000 < posY)) || ((-0x8000 < cameraPosY && (posY < -0x8000))))
		{
			ty = (-0x8000 - cameraPosY) * 0x1000;
			tx = posY - cameraPosY;
			tz = ty / tx;

			if (tz < iVar19)
			{
				spf->clippedFarPos.y = -0x8000;
				spf->clippedFarPos.x = cameraPosX + CTR_MipsSra(CTR_MipsMulLo(tz, CTR_MipsSubLo(posX, cameraPosX)), 12);
				spf->clippedFarPos.z = cameraPosZ + CTR_MipsSra(CTR_MipsMulLo(tz, CTR_MipsSubLo(posZ, cameraPosZ)), 12);
				iVar19 = tz;
			}
		}

		// === Z Axis ===
		if (((cameraPosZ < -0x8000) && (-0x8000 < posZ)) || ((-0x8000 < cameraPosZ && (posZ < -0x8000))))
		{
			ty = (-0x8000 - cameraPosZ) * 0x1000;
			tx = posZ - cameraPosZ;
			tz = ty / tx;

			if (tz < iVar19)
			{
				spf->clippedFarPos.z = -0x8000;
				spf->clippedFarPos.x = cameraPosX + CTR_MipsSra(CTR_MipsMulLo(tz, CTR_MipsSubLo(posX, cameraPosX)), 12);
				spf->clippedFarPos.y = cameraPosY + CTR_MipsSra(CTR_MipsMulLo(tz, CTR_MipsSubLo(posY, cameraPosY)), 12);
				iVar19 = tz;
			}
		}

		// === X Axis ===
		if (((cameraPosX < 0x7fff) && (0x7fff < posX)) || ((0x7fff < cameraPosX && (posX < 0x7fff))))
		{
			ty = (0x7fff - cameraPosX) * 0x1000;
			tx = posX - cameraPosX;
			tz = ty / tx;

			if (tz < iVar19)
			{
				spf->clippedFarPos.x = 0x7fff;
				spf->clippedFarPos.y = cameraPosY + CTR_MipsSra(CTR_MipsMulLo(tz, CTR_MipsSubLo(posY, cameraPosY)), 12);
				spf->clippedFarPos.z = cameraPosZ + CTR_MipsSra(CTR_MipsMulLo(tz, CTR_MipsSubLo(posZ, cameraPosZ)), 12);
				iVar19 = tz;
			}
		}

		// === Y Axis ===
		if (((cameraPosY < 0x7fff) && (0x7fff < posY)) || ((0x7fff < cameraPosY && (posY < 0x7fff))))
		{
			ty = (0x7fff - cameraPosY) * 0x1000;
			tx = posY - cameraPosY;
			tz = ty / tx;

			if (tz < iVar19)
			{
				spf->clippedFarPos.y = 0x7fff;
				spf->clippedFarPos.x = cameraPosX + CTR_MipsSra(CTR_MipsMulLo(tz, CTR_MipsSubLo(posX, cameraPosX)), 12);
				spf->clippedFarPos.z = cameraPosZ + CTR_MipsSra(CTR_MipsMulLo(tz, CTR_MipsSubLo(posZ, cameraPosZ)), 12);
				iVar19 = tz;
			}
		}

		// === Z Axis ===
		if (((cameraPosZ < 0x7fff) && (0x7fff < posZ)) || ((0x7fff < cameraPosZ && (posZ < 0x7fff))))
		{
			tx = (0x7fff - cameraPosZ) * 0x1000;
			posZ = posZ - cameraPosZ;
			ty = tx / posZ;

			if (ty < iVar19)
			{
				spf->clippedFarPos.z = 0x7fff;
				spf->clippedFarPos.x = cameraPosX + CTR_MipsSra(CTR_MipsMulLo(ty, CTR_MipsSubLo(posX, cameraPosX)), 12);
				spf->clippedFarPos.y = cameraPosY + CTR_MipsSra(CTR_MipsMulLo(ty, CTR_MipsSubLo(posY, cameraPosY)), 12);
			}
		}

		// === Set 6 Min/Max X,Y,Z variables ===

		if (min_X > spf->clippedFarPos.x)
		{
			min_X = spf->clippedFarPos.x;
		}
		if (min_Y > spf->clippedFarPos.y)
		{
			min_Y = spf->clippedFarPos.y;
		}
		if (min_Z > spf->clippedFarPos.z)
		{
			min_Z = spf->clippedFarPos.z;
		}

		if (max_X < spf->clippedFarPos.x)
		{
			max_X = spf->clippedFarPos.x;
		}
		if (max_Y < spf->clippedFarPos.y)
		{
			max_Y = spf->clippedFarPos.y;
		}
		if (max_Z < spf->clippedFarPos.z)
		{
			max_Z = spf->clippedFarPos.z;
		}

	}

	pb->bbox.min.x = (s16)min_X;
	pb->bbox.min.y = (s16)min_Y;
	pb->bbox.min.z = (s16)min_Z;

	pb->bbox.max.x = (s16)max_X;
	pb->bbox.max.y = (s16)max_Y;
	pb->bbox.max.z = (s16)max_Z;

	// cameraPos (x,y,z)
	spf->camPos.x = cameraPosX;
	spf->camPos.y = cameraPosY;
	spf->camPos.z = cameraPosZ;

	// PushBuffer_SetFrustumPlane (x4)
	val_Y = PushBuffer_SetFrustumPlane(&pb->frustumPlanes[0], &spf->fc[0], &spf->camPos, &spf->fc[1]);
	pb->RenderListJmpIndex[0] = ~val_Y & 7;

	val_Y = PushBuffer_SetFrustumPlane(&pb->frustumPlanes[1], &spf->fc[1], &spf->camPos, &spf->fc[3]);
	pb->RenderListJmpIndex[1] = ~val_Y & 7;

	val_Y = PushBuffer_SetFrustumPlane(&pb->frustumPlanes[2], &spf->fc[3], &spf->camPos, &spf->fc[2]);
	pb->RenderListJmpIndex[2] = ~val_Y & 7;

	val_Y = PushBuffer_SetFrustumPlane(&pb->frustumPlanes[3], &spf->fc[2], &spf->camPos, &spf->fc[0]);
	pb->RenderListJmpIndex[3] = ~val_Y & 7;

	int retX, retY, retZ;
	PushBuffer_FrustumDirection(pb, 0, 0, FP_ONE, &retX, &retY, &retZ);

	pb->frustumPlanes[4].normal.x = -retX;
	pb->frustumPlanes[4].normal.y = -retY;
	pb->frustumPlanes[4].normal.z = -retZ;


	int distToScreen = pb->distanceToScreen_PREV;

	int iVar9 = distToScreen;
	if (distToScreen < 0)
	{
		iVar9 = distToScreen + 3;
	}

	u32 planeDot = (u32)cameraPosX * (u32)retX + (u32)cameraPosY * (u32)retY + (u32)cameraPosZ * (u32)retZ;
	pb->frustumPlanes[4].halfDistance = CTR_MipsSra((s32)(0u - planeDot), 13) - (iVar9 >> 2);

	// Negation Flags
	int flags = (u32)retX >> 0x1f;
	if (retY < 0)
	{
		flags = flags | 2;
	}
	if (retZ < 0)
	{
		flags = flags | 4;
	}

	// 0xE0, 0xE4
	pb->RenderListJmpIndex[4] = ~flags & 7;
	pb->RenderListJmpIndex[5] = flags;

	PushBuffer_FrustumDirection(pb, 0, 0, distToScreen / 2, &retX, &retY, &retZ);

	pb->frustumReferencePoint.x = retX + cameraPosX;
	pb->frustumReferencePoint.y = retY + cameraPosY;
	pb->frustumReferencePoint.z = retZ + cameraPosZ;
	return;
}


static s16 PushBuffer_AdvanceWindowFade(struct PushBuffer *pb)
{
	const s16 from = pb->fadeFromBlack_currentValue;
	const s16 target = pb->fadeFromBlack_desiredResult;
	s16 to = from + pb->fade_step;
	if (pb->fade_step <= 0 ? to < target : to > target)
	{
		to = target;
	}
	pb->fadeFromBlack_currentValue = to;
	return from;
}

struct WindowFadeFrame PushBuffer_AdvanceFades(struct GameTracker *game)
{
	struct WindowFadeFrame frame = {.playerCount = game->numPlyrCurrGame};
	for (int i = 0; i < frame.playerCount; i++)
	{
		frame.players[i] = PushBuffer_AdvanceWindowFade(&game->pushBuffer[i]);
	}
	frame.ui = PushBuffer_AdvanceWindowFade(&game->pushBuffer_UI);
	return frame;
}

struct WindowFadePacket
{
	u32 tag;
	u32 tpage;
	POLY_F4 f4;
};

static void PushBuffer_DrawWindowFade(const struct PushBuffer *pb, struct PrimMem *mem, s16 currValue)
{
	if (currValue != FP_ONE)
	{
		const bool black = currValue < FP_ONE;
		const u8 fadeStrength = (black ? FP_ONE - 1 - currValue : currValue - FP_ONE) >> 4;
		struct WindowFadePacket *p = mem->cursor;
		if (g_config.renderer == RENDERER_NATIVE)
		{
			struct NativeScreenBox *fade = mem->cursor;
			*fade = (struct NativeScreenBox){.code = NATIVE_SCREEN_CLEAR, .blend = black ? 2 : 1,
			                                 .rgb = {fadeStrength, fadeStrength, fadeStrength}, .to = {pb->rect.w, pb->rect.h}};
			CTR_GPU_WriteTagWord(fade, NativeCommand_Header(NATIVE_SCREEN_BOX_WORDS));
			AddPrim(pb->ptrOT, fade);
			mem->cursor = fade + 1;
			return;
		}
		setlen(p, 7);
		p->f4.tag = 0;
		p->f4.code = 0x2a;
		p->f4.x0 = 0;
		p->f4.y0 = 0;
		p->tpage = black ? 0xe1000e40 : 0xe1000e20;
		p->f4.r0 = (u8)fadeStrength;
		p->f4.g0 = (u8)fadeStrength;
		p->f4.b0 = (u8)fadeStrength;
		p->f4.x1 = pb->rect.w;
		p->f4.y1 = 0;
		p->f4.x2 = 0;
		p->f4.y2 = pb->rect.h;
		p->f4.x3 = pb->rect.w;
		p->f4.y3 = pb->rect.h;
		AddPrim(pb->ptrOT, p);

		// move pointer after writing polygons
		mem->cursor = p + 1;
	}
}

void PushBuffer_DrawFades(struct GameTracker *game, const struct WindowFadeFrame *frame)
{
	struct PrimMem *mem = &game->backBuffer->primMem;
	for (int i = 0; i < frame->playerCount; i++)
	{
		PushBuffer_DrawWindowFade(&game->pushBuffer[i], mem, frame->players[i]);
	}
	PushBuffer_DrawWindowFade(&game->pushBuffer_UI, mem, frame->ui);
}
