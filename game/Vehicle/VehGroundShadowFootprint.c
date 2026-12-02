#ifndef CTR_VEH_GROUND_SHADOW_FOOTPRINT_C
#define CTR_VEH_GROUND_SHADOW_FOOTPRINT_C

// Ground shadow shaped like the kart's own model for karts without wheels, instead of the
// retail shadow texture, which has wheels baked in. Included by VehGroundShadow.c, whose
// macros, GTE state and primitive buffer it shares.

enum
{
	VEH_GROUND_SHADOW_FOOTPRINT_FULL_HEIGHT = 0x100,
	VEH_GROUND_SHADOW_FOOTPRINT_MAX_HEIGHT = 0x10a,
	VEH_GROUND_SHADOW_FOOTPRINT_TRIANGLE_WORDS = 10,
	VEH_GROUND_SHADOW_FOOTPRINT_GPU_TAG_POLY_GT3 = 0x09000000u,
	VEH_GROUND_SHADOW_FOOTPRINT_CODE_GT3_SEMI = 0x36000000u,
	// Columns of each row: left edge, middle, right edge.
	VEH_GROUND_SHADOW_FOOTPRINT_COLUMNS = 3,
	VEH_GROUND_SHADOW_FOOTPRINT_MIDDLE = 1,
	// The outline is a little smaller than the model, its middle lighter than the
	// retail shadow, and it fades to this fraction of that at the edges.
	VEH_GROUND_SHADOW_FOOTPRINT_SIZE_PERCENT = 85,
	VEH_GROUND_SHADOW_FOOTPRINT_MIDDLE_PERCENT = 100,
	VEH_GROUND_SHADOW_FOOTPRINT_EDGE_PERCENT = 0,
	// The distance fade starts and ends 1 << this times as far as the retail shadow's.
	VEH_GROUND_SHADOW_FOOTPRINT_FADE_SHIFT = 1,
	VEH_GROUND_SHADOW_FOOTPRINT_MIN_DEPTH = 0x20,
	VEH_GROUND_SHADOW_FOOTPRINT_MAX_SPAN = 0x3ff,
	VEH_GROUND_SHADOW_FOOTPRINT_UV_CORNERS = 4,
};

// What one kart's footprint shadow needs from the shadow pass.
struct VehGroundShadowFootprint
{
	struct Driver *driver;
	// Ground point below the kart, relative to the camera, in the pass's units.
	int x, y, z;
	u32 color;
	int depthBias;
	// Shadow texture layout (word 0, word 1, u2v2, u3v3) and the pushbuffer's OT.
	const u32 *texture;
	u32 *ot;
	// The view rotation the pass keeps in the GTE, which axis-angle rotation overwrites.
	const MATRIX *view;
};

// Every quad of the retail shadow shares its second corner at the kart's centre, where
// the texture is darkest; the footprint samples there, pulled slightly into the image.
static u32 VehGroundShadow_FootprintTexel(const u32 *texture)
{
	const VehGroundShadowHalfword *halves = (const VehGroundShadowHalfword *)texture;
	u32 corners[VEH_GROUND_SHADOW_FOOTPRINT_UV_CORNERS] = {texture[0], texture[1], halves[4], halves[5]};
	u32 u = 0;
	u32 v = 0;
	for (int i = 0; i < VEH_GROUND_SHADOW_FOOTPRINT_UV_CORNERS; i++)
	{
		u += corners[i] & 0xff;
		v += (corners[i] >> 8) & 0xff;
	}
	u32 centerU = u / VEH_GROUND_SHADOW_FOOTPRINT_UV_CORNERS;
	u32 centerV = v / VEH_GROUND_SHADOW_FOOTPRINT_UV_CORNERS;
	u32 cornerU = texture[1] & 0xff;
	u32 cornerV = (texture[1] >> 8) & 0xff;
	return ((cornerU * 3 + centerU) / 4) | ((cornerV * 3 + centerV) / 4) << 8;
}

// Projects the point at a local offset from the ground point; false behind the camera.
static bool VehGroundShadow_ProjectFootprintPoint(const struct VehGroundShadowFootprint *draw, const MATRIX *axes, int lateral, int forward,
                                                  u32 *screen, int *depth)
{
	int scaledLateral = VehPhysForce_ScaleValue(draw->driver, lateral);
	int scaledForward = VehPhysForce_ScaleValue(draw->driver, forward);
	SVECTOR point;
	point.vx = (s16)(draw->x + ((axes->m[0][0] * scaledLateral + axes->m[0][2] * scaledForward) >> 12));
	point.vy = (s16)(draw->y + ((axes->m[1][0] * scaledLateral + axes->m[1][2] * scaledForward) >> 12));
	point.vz = (s16)(draw->z + ((axes->m[2][0] * scaledLateral + axes->m[2][2] * scaledForward) >> 12));
	VehGteLoadV0(&point);
	CTR_PSX_GTE_PIPELINE_DELAY();
	gte_rtps_b();
	*screen = MFC2(14);
	*depth = (s32)MFC2(19);
	return *depth >= VEH_GROUND_SHADOW_FOOTPRINT_MIN_DEPTH;
}

// A shadow vertex: screen position and subtractive colour (the darker, the lighter the shadow).
struct VehGroundShadowFootprintVertex
{
	u32 screen;
	u32 color;
};

// Scales each colour channel of 0x00bbggrr by a percentage.
static u32 VehGroundShadow_ScaleColor(u32 color, int percent)
{
	u32 scaled = 0;
	for (int shift = 0; shift < 24; shift += 8)
	{
		scaled |= ((((color >> shift) & 0xff) * (u32)percent) / 100) << shift;
	}
	return scaled;
}

// Emits one triangle of the footprint into the kart's depth slot.
static u32 *VehGroundShadow_EmitFootprintTriangle(u32 *prim, u32 *ot, u32 texel, const u32 *texture,
                                                  const struct VehGroundShadowFootprintVertex *corners)
{
	prim[1] = corners[0].color | VEH_GROUND_SHADOW_FOOTPRINT_CODE_GT3_SEMI;
	prim[2] = corners[0].screen;
	prim[3] = texel | (texture[0] & 0xffff0000u);
	prim[4] = corners[1].color;
	prim[5] = corners[1].screen;
	prim[6] = texel | (texture[1] & 0xffff0000u);
	prim[7] = corners[2].color;
	prim[8] = corners[2].screen;
	prim[9] = texel;
	prim[0] = *ot | VEH_GROUND_SHADOW_FOOTPRINT_GPU_TAG_POLY_GT3;
	*ot = (u32)CtrGpu_PrimToOTLink24(prim);
	return prim + VEH_GROUND_SHADOW_FOOTPRINT_TRIANGLE_WORDS;
}

// Draws the shadow as the model's own outline on the ground, so a kart without
// wheels casts none. False when the model has no outline: the caller draws the
// retail shadow instead. True also when nothing is drawn because the kart is
// too high, behind the camera or off screen.
static bool VehGroundShadow_DrawFootprint(const struct VehGroundShadowFootprint *draw, u32 **primCursor)
{
	struct Driver *driver = draw->driver;
	struct ModelFootprint footprint;
	if (!LOAD_GetModelFootprint(driver->instSelf->model, &footprint)) { return false; }
	int height = VEH_GROUND_SHADOW_FOOTPRINT_FULL_HEIGHT - ((driver->posCurr.y - driver->quadBlockHeight) >> 8);
	if (height < 1 || height >= VEH_GROUND_SHADOW_FOOTPRINT_MAX_HEIGHT) { return true; }
	if (height > VEH_GROUND_SHADOW_FOOTPRINT_FULL_HEIGHT) { height = VEH_GROUND_SHADOW_FOOTPRINT_FULL_HEIGHT; }

	MATRIX axes;
	VehPhysForce_RotAxisAngle(&axes, CTR_VECTOR_DATA(&driver->AxisAngle3_normalVec), driver->rotCurr.y);
	VECTOR origin = {0};
	VehGroundShadow_LoadTransMatrix(&origin);
	VehGroundShadow_LoadRotMatrix(draw->view);
	u32 center;
	int depth;
	if (!VehGroundShadow_ProjectFootprintPoint(draw, &axes, 0, 0, &center, &depth)) { return true; }
	int depthIndex = (depth >> 8) + draw->depthBias;
	depthIndex = depthIndex < 0 ? 0 : depthIndex > VEH_GROUND_SHADOW_OT_MAX ? VEH_GROUND_SHADOW_OT_MAX : depthIndex;

	// The ends fade out completely; between them only the sides do.
	const u32 middleColor = VehGroundShadow_ScaleColor(draw->color & 0x00ffffffu, VEH_GROUND_SHADOW_FOOTPRINT_MIDDLE_PERCENT);
	const u32 edgeColor = VehGroundShadow_ScaleColor(middleColor, VEH_GROUND_SHADOW_FOOTPRINT_EDGE_PERCENT);
	const int sizeScale = height * VEH_GROUND_SHADOW_FOOTPRINT_SIZE_PERCENT;
	const int sizeDivisor = VEH_GROUND_SHADOW_FOOTPRINT_FULL_HEIGHT * 100;
	struct VehGroundShadowFootprintVertex vertices[MODEL_FOOTPRINT_MAX_ROWS][VEH_GROUND_SHADOW_FOOTPRINT_COLUMNS];
	int minX = INT_MAX;
	int maxX = INT_MIN;
	int minY = INT_MAX;
	int maxY = INT_MIN;
	for (int row = 0; row < footprint.count; row++)
	{
		const bool end = row == 0 || row == footprint.count - 1;
		const int lateral[VEH_GROUND_SHADOW_FOOTPRINT_COLUMNS] = {footprint.left[row], (footprint.left[row] + footprint.right[row]) / 2, footprint.right[row]};
		for (int column = 0; column < VEH_GROUND_SHADOW_FOOTPRINT_COLUMNS; column++)
		{
			struct VehGroundShadowFootprintVertex *vertex = &vertices[row][column];
			int pointDepth;
			if (!VehGroundShadow_ProjectFootprintPoint(draw, &axes, lateral[column] * sizeScale / sizeDivisor,
			                                           footprint.forward[row] * sizeScale / sizeDivisor, &vertex->screen, &pointDepth))
			{
				return true;
			}
			vertex->color = end || column != VEH_GROUND_SHADOW_FOOTPRINT_MIDDLE ? edgeColor : middleColor;
			int sx = (s16)(vertex->screen & 0xffff);
			int sy = (s16)(vertex->screen >> 16);
			minX = sx < minX ? sx : minX;
			maxX = sx > maxX ? sx : maxX;
			minY = sy < minY ? sy : minY;
			maxY = sy > maxY ? sy : maxY;
		}
	}
	if (maxX - minX > VEH_GROUND_SHADOW_FOOTPRINT_MAX_SPAN || maxY - minY > VEH_GROUND_SHADOW_FOOTPRINT_MAX_SPAN) { return true; }

	u32 *prim = *primCursor;
	// Each strip has a quad on either side of the middle, two triangles each.
	int triangles = 4 * (footprint.count - 1);
	if (prim + triangles * VEH_GROUND_SHADOW_FOOTPRINT_TRIANGLE_WORDS >= (u32 *)GAME_TRACKER->backBuffer->primMem.guardEnd) { return true; }
	u32 texel = VehGroundShadow_FootprintTexel(draw->texture);
	u32 *ot = draw->ot + depthIndex;
	for (int row = 0; row + 1 < footprint.count; row++)
	{
		for (int side = 0; side < 2; side++)
		{
			// Neighbouring triangles share edges, so no pixel is darkened twice.
			const int outer = side * 2;
			const struct VehGroundShadowFootprintVertex first[3] = {vertices[row][outer], vertices[row][VEH_GROUND_SHADOW_FOOTPRINT_MIDDLE],
			                                                      vertices[row + 1][outer]};
			const struct VehGroundShadowFootprintVertex second[3] = {vertices[row][VEH_GROUND_SHADOW_FOOTPRINT_MIDDLE],
			                                                       vertices[row + 1][VEH_GROUND_SHADOW_FOOTPRINT_MIDDLE], vertices[row + 1][outer]};
			prim = VehGroundShadow_EmitFootprintTriangle(prim, ot, texel, draw->texture, first);
			prim = VehGroundShadow_EmitFootprintTriangle(prim, ot, texel, draw->texture, second);
		}
	}
	*primCursor = prim;
	return true;
}

#endif
