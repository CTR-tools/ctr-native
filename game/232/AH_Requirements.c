#include <common.h>
#include <game/adventure-rules/AdventureSession.h>

// What a locked warp pad, door or boss garage asks for, shown as "item x amount" floating
// over the pad or in front of the opening. The owner keeps the instances and says where they go.

enum
{
	AH_REQUIREMENT_SCALE = 0x2000,
	AH_REQUIREMENT_MAX_AMOUNT = 99,
	AH_REQUIREMENT_SPIN_STEP = 0x40,
	AH_REQUIREMENT_GEM_COLOR_FRAMES = 60,
	// How far each part stands from the middle of its requirement.
	AH_REQUIREMENT_ITEM_OFFSET = 0x80,
	AH_REQUIREMENT_ONES_OFFSET = -0x80,
	AH_REQUIREMENT_ITEM_WITH_TENS_OFFSET = 0xc0,
	AH_REQUIREMENT_X_WITH_TENS_OFFSET = 0x40,
	AH_REQUIREMENT_TENS_OFFSET = -0x40,
	AH_REQUIREMENT_ONES_WITH_TENS_OFFSET = -0xa0,
	AH_REQUIREMENT_ROW_HEIGHT = 0x120,
	AH_REQUIREMENT_COLUMN_WIDTH = 0x240,
	AH_REQUIREMENT_PAD_COLUMNS = 1,
	// An opening is 0x600 wide and 0x300 high, which fits two rows of two.
	AH_REQUIREMENT_OPENING_COLUMNS = 2,
	AH_REQUIREMENT_OPENING_HEIGHT = 0x100,
	AH_REQUIREMENT_OPENING_FORWARD = 0x180,
	// The render queue sorts a whole instance by the depth of its origin, 0x40 units a step.
	AH_INSTANCE_DEPTH_SHIFT = 6,
	AH_INSTANCE_DEPTH_BIAS = -2,
	// Nothing can be sorted before step 0, so a leaf leaves it to its requirements.
	AH_LEAF_MIN_DEPTH_STEP = 1,
};

CTR_STATIC_ASSERT((int)AH_REQUIREMENT_MAX_COUNT == (int)ADV_RULES_MAX_CLAUSES);

// The specular light of a reward's item, NULL for one that has none.
static const SVec3 *AH_Reward_Light(int rewardKind)
{
	switch (AdventureSession_PrizeModel(rewardKind))
	{
	case STATIC_RELIC: return &AH_WARP_LIGHT_RELIC[0];
	case STATIC_KEY: return &AH_WARP_LIGHT_GEM[0];
	case STATIC_GEM: return &AH_WARP_LIGHT_GEM[AdventureRules_GemColor(rewardKind)];
	case STATIC_TOKEN: return &AH_WARP_LIGHT_TOKEN[AdventureRules_TokenColor(rewardKind)];
	default: return NULL;
	}
}

// Colors an item for the reward it shows; a gem takes the color of its cup.
static void AH_Reward_Style(struct Instance *item, int rewardKind)
{
	if (AH_Reward_Light(rewardKind) != NULL)
	{
		item->colorRGBA = UI_AdventurePrizeColor(rewardKind);
		item->flags |= USE_SPECULAR_LIGHT;
	}
}

static int AH_Requirements_RewardKind(const struct AdventureUnlockProgress *requirement)
{
	switch (requirement->counter)
	{
	case ADV_COUNTER_TROPHIES:
	case ADV_COUNTER_HUB_TROPHIES: return ADV_REWARD_KIND_TROPHY;
	case ADV_COUNTER_RELICS: return ADV_REWARD_KIND_RELIC_SAPPHIRE;
	case ADV_COUNTER_GOLD_RELICS: return ADV_REWARD_KIND_RELIC_GOLD;
	case ADV_COUNTER_PLATINUM_RELICS: return ADV_REWARD_KIND_RELIC_PLATINUM;
	case ADV_COUNTER_GEMS: return AdventureRules_GemKind(0);
	case ADV_COUNTER_TOKENS:
	case ADV_COUNTER_TOKEN_COLOR: return AdventureRules_TokenKind(requirement->color);
	default: return ADV_REWARD_KIND_KEY;
	}
}

// STATIC_BIG1 holds the digits 1 to 8, one per header; 0 and 9 are separate models.
static b32 AH_Requirements_DigitHasHeader(s32 digit)
{
	return digit >= 1 && digit <= 8;
}

static s32 AH_Requirements_DigitModel(s32 digit)
{
	if (AH_Requirements_DigitHasHeader(digit))
	{
		return STATIC_BIG1;
	}
	return digit == 0 ? STATIC_BIG0 : STATIC_BIG9;
}

static void AH_Requirements_SelectDigit(struct Instance *inst, s32 digit)
{
	if (inst == NULL || !AH_Requirements_DigitHasHeader(digit))
	{
		return;
	}
	const struct ModelHeader *header = &inst->model->headers[digit - 1];
	struct InstDrawPerPlayer *idpp = INST_GETIDPP(inst);
	idpp->ptrCommandList = header->ptrCommandList;
	idpp->ptrColorLayout = (u32)header->ptrColors;
	idpp->ptrTexLayout = header->ptrTexLayout;
	idpp->ptrCurrFrame = header->ptrFrameData;
}

// The render queue picks a model's first header, so the digits are chosen again every frame.
static void AH_Requirements_SelectDigits(const struct AHRequirements *shown)
{
	for (int i = 0; i < shown->count; i++)
	{
		AH_Requirements_SelectDigit(shown->parts[i][AH_REQUIREMENT_ONES], shown->amounts[i] % 10);
		AH_Requirements_SelectDigit(shown->parts[i][AH_REQUIREMENT_TENS], shown->amounts[i] / 10);
	}
}

static struct Instance *AH_Requirements_BirthPart(int model, const char *name, struct Thread *t, const Vec3 *position)
{
	if (model == NOFUNC || GAME_TRACKER->modelPtr[model] == NULL)
	{
		return NULL;
	}
	struct Instance *part = INSTANCE_Birth3D(GAME_TRACKER->modelPtr[model], name, t);
	if (part == NULL)
	{
		return NULL;
	}
	memset(part->matrix.m, 0, sizeof(part->matrix.m));
	for (int axis = 0; axis < 3; axis++)
	{
		part->matrix.m[axis][axis] = FP_ONE;
	}
	part->matrix.t[0] = position->x;
	part->matrix.t[1] = position->y;
	part->matrix.t[2] = position->z;
	part->scale.x = AH_REQUIREMENT_SCALE;
	part->scale.y = AH_REQUIREMENT_SCALE;
	part->scale.z = AH_REQUIREMENT_SCALE;
	return part;
}

// The "x" and the digits, which always face the camera.
static struct Instance *AH_Requirements_BirthGlyph(int model, const char *name, struct Thread *t, const Vec3 *position)
{
	struct Instance *glyph = AH_Requirements_BirthPart(model, name, t, position);
	if (glyph != NULL)
	{
		for (int i = 0; i < glyph->model->numHeaders; i++)
		{
			glyph->model->headers[i].flags |= 1;
		}
	}
	return glyph;
}

static b32 AH_Requirements_IsMissingAny(const struct AdventureUnlockProgress *requirements, int count)
{
	for (int i = 0; i < count; i++)
	{
		if (requirements[i].owned < requirements[i].needed)
		{
			return true;
		}
	}
	return false;
}

// Where a requirement stands from the anchor: towards the viewer's left, and up.
struct AHRequirementCell
{
	s32 side;
	s32 height;
};

// Rows hold up to `columns` requirements, in order from the top. The top row takes what does
// not fill one, and every row is centered.
static struct AHRequirementCell AH_Requirements_Cell(int index, int count, int columns)
{
	const int rows = (count + columns - 1) / columns;
	const int topCount = count - (rows - 1) * columns;
	const b32 onTop = index < topCount;
	const int row = onTop ? 0 : 1 + (index - topCount) / columns;
	const int column = onTop ? index : (index - topCount) % columns;
	const int rowCount = onTop ? topCount : columns;
	return (struct AHRequirementCell){
		.side = (rowCount - 1 - 2 * column) * AH_REQUIREMENT_COLUMN_WIDTH / 2,
		.height = (rows - 1 - row) * AH_REQUIREMENT_ROW_HEIGHT,
	};
}

// Shows every requirement while any is missing. Initializes `shown` either way.
static void AH_Requirements_Show(struct AHRequirements *shown, struct Thread *t, const Vec3 *anchor, int columns,
                                 const struct AdventureUnlockProgress *requirements, int count)
{
	memset(shown, 0, sizeof(*shown));
	if (!AH_Requirements_IsMissingAny(requirements, count))
	{
		return;
	}
	shown->count = count;
	for (int i = 0; i < count; i++)
	{
		const Vec3 position = {.x = anchor->x, .y = anchor->y + AH_Requirements_Cell(i, count, columns).height, .z = anchor->z};
		const int kind = AH_Requirements_RewardKind(&requirements[i]);
		const int amount = requirements[i].needed < AH_REQUIREMENT_MAX_AMOUNT ? requirements[i].needed : AH_REQUIREMENT_MAX_AMOUNT;
		struct Instance **parts = shown->parts[i];
		shown->rewardKinds[i] = (u8)kind;
		shown->amounts[i] = (u8)amount;

		parts[AH_REQUIREMENT_ITEM] = AH_Requirements_BirthPart(AdventureSession_PrizeModel(kind), "reqObj", t, &position);
		if (parts[AH_REQUIREMENT_ITEM] != NULL)
		{
			AH_Reward_Style(parts[AH_REQUIREMENT_ITEM], kind);
		}
		parts[AH_REQUIREMENT_X] = AH_Requirements_BirthGlyph(STATIC_BIGX, "x", t, &position);
		if (amount >= 10)
		{
			parts[AH_REQUIREMENT_TENS] = AH_Requirements_BirthGlyph(AH_Requirements_DigitModel(amount / 10), "warpnum", t, &position);
		}
		parts[AH_REQUIREMENT_ONES] = AH_Requirements_BirthGlyph(AH_Requirements_DigitModel(amount % 10), "warpnum", t, &position);
	}
}

static void AH_Requirements_PlacePart(struct Instance *part, const Vec3 *anchor, s32 dx, s32 dz, s32 offset)
{
	if (part != NULL)
	{
		part->matrix.t[0] = anchor->x + (dx * offset >> 0xc);
		part->matrix.t[2] = anchor->z + (dz * offset >> 0xc);
	}
}

// Turns the item of a reward, and cycles the color of a gem, which stands for any of them.
static void AH_Reward_Spin(struct Instance *item, const SVec3 *rotation, int rewardKind)
{
	ConvertRotToMatrix(&item->matrix, rotation);
	if (item->model->id == STATIC_GEM)
	{
		const int cup = ((u32)GAME_TRACKER->timer / AH_REQUIREMENT_GEM_COLOR_FRAMES) % ADV_REWARD_GEM_COUNT;
		item->colorRGBA = UI_AdventurePrizeColor(AdventureRules_GemKind(cup));
	}
	const SVec3 *light = AH_Reward_Light(rewardKind);
	if (light != NULL)
	{
		Vector_SpecLightSpin3D(item, rotation, light);
	}
}

// Opening rows are fixed at birth; only pad rows turn to face the camera.
static void AH_Requirements_Layout(struct AHRequirements *shown, const Vec3 *anchor, s16 angle, int columns)
{
	const s32 dx = MATH_Cos(angle);
	const s32 dz = MATH_Sin(angle);
	for (int i = 0; i < shown->count; i++)
	{
		struct Instance **parts = shown->parts[i];
		const b32 hasTens = shown->amounts[i] >= 10;
		const s32 middle = AH_Requirements_Cell(i, shown->count, columns).side;
		const s32 item = hasTens ? AH_REQUIREMENT_ITEM_WITH_TENS_OFFSET : AH_REQUIREMENT_ITEM_OFFSET;
		const s32 ones = hasTens ? AH_REQUIREMENT_ONES_WITH_TENS_OFFSET : AH_REQUIREMENT_ONES_OFFSET;
		AH_Requirements_PlacePart(parts[AH_REQUIREMENT_ITEM], anchor, dx, dz, middle + item);
		AH_Requirements_PlacePart(parts[AH_REQUIREMENT_X], anchor, dx, dz, middle + (hasTens ? AH_REQUIREMENT_X_WITH_TENS_OFFSET : 0));
		AH_Requirements_PlacePart(parts[AH_REQUIREMENT_TENS], anchor, dx, dz, middle + AH_REQUIREMENT_TENS_OFFSET);
		AH_Requirements_PlacePart(parts[AH_REQUIREMENT_ONES], anchor, dx, dz, middle + ones);
	}
}

// Whether the camera's part of the hub includes a level instance.
static b32 AH_Instances_InView(const struct Instance *inst)
{
	struct Instance **visible = GAME_TRACKER->cameraDC[0].visInstSrc;
	// NOTE(aalhendi): Retail can read PS1 low RAM when the hub-swap frame
	// leaves this list null; native treats that as an empty visible-instance list.
	for (; visible != NULL && *visible != NULL; visible++)
	{
		if (*visible == inst)
		{
			return true;
		}
	}
	return false;
}

static void AH_Instances_SetVisible(struct Instance **instances, int count, b32 visible)
{
	for (int i = 0; i < count; i++)
	{
		if (instances[i] == NULL)
		{
			continue;
		}
		if (visible)
		{
			instances[i]->flags &= ~HIDE_MODEL;
		}
		else
		{
			instances[i]->flags |= HIDE_MODEL;
		}
	}
}

static void AH_Instances_Destroy(struct Instance **instances, int count)
{
	for (int i = 0; i < count; i++)
	{
		if (instances[i] != NULL)
		{
			INSTANCE_Death(instances[i]);
			instances[i] = NULL;
		}
	}
}

static void AH_Requirements_TickItems(struct AHRequirements *shown, b32 visible)
{
	shown->spin.y += AH_REQUIREMENT_SPIN_STEP;
	for (int i = 0; i < shown->count; i++)
	{
		AH_Instances_SetVisible(shown->parts[i], AH_REQUIREMENT_PART_COUNT, visible);
		struct Instance *item = shown->parts[i][AH_REQUIREMENT_ITEM];
		if (visible && item != NULL)
		{
			AH_Reward_Spin(item, &shown->spin, shown->rewardKinds[i]);
		}
	}
}

static void AH_Requirements_Destroy(struct AHRequirements *shown)
{
	for (int i = 0; i < shown->count; i++)
	{
		AH_Instances_Destroy(shown->parts[i], AH_REQUIREMENT_PART_COUNT);
	}
	shown->count = 0;
}

// Where requirements float before an opening whose front looks along `facing`, an angle from
// the X axis.
static void AH_Requirements_ShowOpening(struct AHRequirements *shown, struct Thread *t, const Vec3 *threshold, s32 facing,
                                        const struct AdventureUnlockProgress *requirements, int count)
{
	const Vec3 anchor = {
		.x = threshold->x + (MATH_Cos(facing) * AH_REQUIREMENT_OPENING_FORWARD >> 0xc),
		.y = threshold->y + AH_REQUIREMENT_OPENING_HEIGHT,
		.z = threshold->z + (MATH_Sin(facing) * AH_REQUIREMENT_OPENING_FORWARD >> 0xc),
	};
	AH_Requirements_Show(shown, t, &anchor, AH_REQUIREMENT_OPENING_COLUMNS, requirements, count);
	if (shown->count > 0)
	{
		AH_Requirements_Layout(shown, &anchor, (s16)(facing + FP_ONE / 4), AH_REQUIREMENT_OPENING_COLUMNS);
	}
}

// The step an instance is sorted at before its bias; a nearer one is smaller.
static s32 AH_Instance_DepthStep(const struct PushBuffer *view, const struct Instance *inst)
{
	const s16 *forward = view->matrix_ViewProj.m[2];
	const s32 depth = forward[0] * (inst->matrix.t[0] - view->pos.x) + forward[1] * (inst->matrix.t[1] - view->pos.y) +
	                  forward[2] * (inst->matrix.t[2] - view->pos.z);
	return depth >> 12 >> AH_INSTANCE_DEPTH_SHIFT;
}

// `leaves` are the instances that close the opening; the second can be NULL.
static void AH_Requirements_KeepLeafBiases(struct AHRequirements *shown, struct Instance *const leaves[AH_REQUIREMENT_LEAF_COUNT])
{
	for (int i = 0; i < AH_REQUIREMENT_LEAF_COUNT; i++)
	{
		shown->leafBiases[i] = leaves[i] != NULL ? (s8)leaves[i]->depthBiasNormal : 0;
	}
}

// Keeps a leaf whose origin is beside or behind the camera out of the first step. Returns
// the step it is sorted at.
static s32 AH_Leaf_Sort(struct Instance *leaf, const struct PushBuffer *view, s8 usualBias)
{
	const s32 step = AH_Instance_DepthStep(view, leaf);
	const s32 sorted = step + usualBias > AH_LEAF_MIN_DEPTH_STEP ? step + usualBias : AH_LEAF_MIN_DEPTH_STEP;
	const s32 change = sorted - step - (s8)leaf->depthBiasNormal;
	leaf->depthBiasNormal += change;
	leaf->depthBiasSecondary += change;
	return sorted;
}

// Seen from the side, the origin of a leaf can be nearer than requirements standing before it.
// Brings forward only the parts that would be drawn behind one, and no more than needed, so
// that they do not cover a kart passing in front.
static void AH_Requirements_SortBeforeLeaves(struct AHRequirements *shown, const struct PushBuffer *view, s32 nearest)
{
	for (int i = 0; i < shown->count; i++)
	{
		for (int j = 0; j < AH_REQUIREMENT_PART_COUNT; j++)
		{
			struct Instance *part = shown->parts[i][j];
			if (part != NULL)
			{
				const s32 bias = nearest - 1 - AH_Instance_DepthStep(view, part);
				part->depthBiasNormal = (u8)(bias < AH_INSTANCE_DEPTH_BIAS ? bias : AH_INSTANCE_DEPTH_BIAS);
			}
		}
	}
}

static b32 AH_Opening_IsSeenFromFront(const struct PushBuffer *view, const Vec3 *threshold, s32 facing)
{
	return MATH_Cos(facing) * (view->pos.x - threshold->x) + MATH_Sin(facing) * (view->pos.z - threshold->z) > 0;
}

static void AH_Requirements_TickOpening(struct AHRequirements *shown, struct Instance *const leaves[AH_REQUIREMENT_LEAF_COUNT],
                                        const Vec3 *threshold, s32 facing)
{
	if (shown->count == 0)
	{
		return;
	}
	const struct PushBuffer *view = &GAME_TRACKER->pushBuffer[0];
	const b32 visible = AH_Instances_InView(leaves[0]) && AH_Opening_IsSeenFromFront(view, threshold, facing);
	AH_Requirements_TickItems(shown, visible);
	// The leaves still need their depth correction when seen from behind.
	s32 nearest = AH_Leaf_Sort(leaves[0], view, shown->leafBiases[0]);
	if (leaves[1] != NULL)
	{
		const s32 other = AH_Leaf_Sort(leaves[1], view, shown->leafBiases[1]);
		nearest = other < nearest ? other : nearest;
	}
	if (visible)
	{
		AH_Requirements_SortBeforeLeaves(shown, view, nearest);
	}
}
