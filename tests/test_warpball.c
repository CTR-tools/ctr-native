#include <shared/ctr_test.h>
#include <common.h>

struct sData sdata_static;
struct Data data;
struct rData rdata;
NativeConfig g_config;
static struct GameTracker s_tracker;
static struct Driver s_defaultDrivers[2];
struct OverlayRDATA_231 R231;
u8 *gCTRNativeScratchpadBase;
static struct Instance *s_spawnedOrb;
static struct Particle *s_particle;
static bool s_dropTest;
static bool s_dropHitsCrate;
static int s_dropModel;
static int s_dropProbeCount;
static u32 s_dropSearchFlags[2];
static SVec3 s_dropNormal;
static bool s_failureTest;
static struct Instance *s_shieldParts[2];
static int s_partBirths;
static int s_partDeaths;
static int s_threadDeaths;

void Chaos_InheritParticleOwner(struct Particle *particle, const struct Thread *source)
{
	CTR_TEST_CHECK(particle == s_particle && source == s_defaultDrivers[0].instSelf->thread,
	               "orb particles inherit ownership from the firing controller");
}
bool Chaos_IsUntargetable(const struct Driver *driver) { (void)driver; return false; }
bool Chaos_DeferDriverDamage(struct Driver *victim, int damage, struct Driver *attacker, int reason)
{
	(void)victim; (void)damage; (void)attacker; (void)reason;
	CtrTest_Bail("orb launch must not defer driver damage");
	return false;
}

// Orb regression checks exercise launch and teardown without world assets.
s32 MATH_VectorNormalize(SVec3 *vector)
{
	(void)vector;
	CtrTest_Bail("orb launch must not inspect target path geometry");
	return 0;
}
void OtherFX_RecycleMute(u32 *sound) { *sound = 0; }
void ThTick_SetAndExec(struct Thread *thread, void (*tick)(struct Thread *))
{
	thread->funcThTick = tick;
	tick(thread);
}
s32 INSTANCE_GetNumAnimFrames(struct Instance *inst, s32 anim)
{
	(void)inst; (void)anim;
	return 1;
}
struct Thread *RB_GetThread_ClosestTracker(struct Driver *driver) { (void)driver; return NULL; }
int SquareRoot0_stub(int value) { (void)value; CtrTest_Bail("orb launch must not advance race segments"); return 0; }
void PlaySound3D_Flags(u32 *flags, u32 sound, struct Instance *inst) { (void)flags; (void)sound; (void)inst; }
void COLL_SearchBSP_CallbackQUADBLK(const SVec3 *top, const SVec3 *bottom, struct ScratchpadStruct *sps, s32 radius)
{
	(void)top; (void)bottom; (void)sps; (void)radius;
	if (s_dropTest)
	{
		static struct QuadBlock ground;
		static struct InstDef crate = {.modelID = PU_RANDOM_CRATE};
		static struct BSP hitbox;
		hitbox.data.hitbox.instDef = &crate;
		CTR_TEST_CHECK(s_dropProbeCount < 2, "a dropped item needs at most one terrain retry after hitting a crate");
		s_dropSearchFlags[s_dropProbeCount++] = sps->Union.QuadBlockColl.searchFlags;
		sps->boolDidTouchHitbox = s_dropHitsCrate && s_dropProbeCount == 1;
		sps->bspHitbox = &hitbox;
		sps->boolDidTouchQuadblock = true;
		sps->hit.ptrQuadblock = &ground;
		// Full-detail custom LEVs can produce quarter-length low-LOD normals.
		sps->hit.plane.normal = (SVec3){0, (sps->Union.QuadBlockColl.searchFlags & COLL_SEARCH_HIGH_LOD) != 0 ? FP_ONE : FP_ONE / 4, 0};
		sps->Union.QuadBlockColl.hitPos.y = 42;
		return;
	}
	CtrTest_Bail("orb launch must not run world collision");
}
void RB_MakeInstanceReflective(struct ScratchpadStruct *sps, struct Instance *inst) { (void)sps; (void)inst; }
struct Instance *RB_Hazard_CollideWithDrivers(struct Instance *inst, s16 safety, int radius, struct Instance *parent)
{
	(void)inst; (void)safety; (void)radius; (void)parent;
	CtrTest_Bail("orb launch must not test driver hits");
	return NULL;
}
int RB_Hazard_HurtDriver(struct Driver *victim, int damage, struct Driver *attacker, int reason)
{
	(void)victim; (void)damage; (void)attacker; (void)reason;
	CtrTest_Bail("orb launch must not hurt a driver");
	return 0;
}
s32 RB_Hazard_CollLevInst(struct ScratchpadStruct *sps, struct Thread *thread) { (void)sps; (void)thread; return 0; }
struct Instance *RB_Hazard_CollideWithBucket(struct Instance *inst, struct Thread *thread, struct Thread *bucket,
                                          s16 safety, int radius, struct Instance *parent)
{
	(void)inst; (void)thread; (void)bucket; (void)safety; (void)radius; (void)parent;
	return NULL;
}

// Item acquisition constants normally precede this module in VehPhysGeneral.c.
enum { ITEMSET_ACQUIRED_NORMAL_FX = 0x5e, ITEMSET_ACQUIRED_JUICED_FX = 0x41 };
#include <game/Vehicle/VehPhysProc_Items.c>
#include <game/231/RB_Warpball.c>
#include <game/Vehicle/VehPickupItem.c>
#include <game/MATH/MATH_0_Sin.c>

int ratan2(int y, int x)
{
	(void)y; (void)x;
	CtrTest_Bail("orb launch must not calculate angles");
	return 0;
}

void ConvertRotToMatrix(MATRIX *matrix, const SVec3 *rotation)
{
	(void)matrix; (void)rotation;
	CtrTest_Bail("orb launch must not animate matrices");
}

struct Particle *Particle_Init(u32 flags, struct IconGroup *icons, struct ParticleEmitter *emitter)
{
	(void)flags; (void)icons; (void)emitter;
	return s_particle;
}

void PlaySound3D(u32 sound, struct Instance *inst)
{
	(void)sound;
	if (s_dropTest)
	{
		CTR_TEST_CHECK(inst == s_spawnedOrb, "drop audio belongs to the spawned item");
		return;
	}
	const struct TrackerWeapon *weapon = inst->thread->object;
	CTR_TEST_CHECK(weapon->instParent == s_defaultDrivers[0].instSelf, "orb ownership is initialized before its launch sound inspects it");
}

// The real item dispatcher also links the other weapons; none may run here.
struct Instance *INSTANCE_BirthWithThread(s32 model, const char *name, s32 pool, s32 bucket,
                                        void *tick, s32 size, struct Thread *parent)
{
	(void)name; (void)pool; (void)bucket; (void)size; (void)parent;
	if (s_failureTest)
	{
		if (s_spawnedOrb != NULL)
		{
			s_spawnedOrb->thread->siblingThread = parent->childThread;
			parent->childThread = s_spawnedOrb->thread;
		}
		return s_spawnedOrb;
	}
	CTR_TEST_CHECK_EQ(model, s_dropTest ? s_dropModel : WARPBALL_MODEL, "launch allocates the requested weapon model");
	s_spawnedOrb->thread->funcThTick = tick;
	return s_spawnedOrb;
}
void GAMEPAD_ShockFreq(struct Driver *driver, int frames, int value) { (void)driver; (void)frames; (void)value; }
void GAMEPAD_ShockForce1(struct Driver *driver, int frames, int value) { (void)driver; (void)frames; (void)value; }
void Voiceline_RequestPlayOwned(u32 sound, u32 character, u32 flags, const struct Driver *speaker) { (void)sound; (void)character; (void)flags; (void)speaker; }
void PROC_DestroyInstance(struct Thread *thread) { (void)thread; }

s32 MixRNG_Scramble(void) { CtrTest_Bail("orb launch needs no retail RNG"); return 0; }
s32 RngDeadCoed(struct RngDeadCoedState *state) { (void)state; CtrTest_Bail("orb launch needs no potion RNG"); return 0; }
b32 LOAD_IsOpen_RacingOrBattle(void) { CtrTest_Bail("orb launch needs no mask overlay check"); return false; }
void RB_MaskWeapon_ThTick(struct Thread *thread) { (void)thread; CtrTest_Bail("orb launch must not tick a mask"); }
void RB_MovingExplosive_ThTick(struct Thread *thread) { (void)thread; CtrTest_Bail("orb launch must not tick a missile"); }
void RB_GenericMine_ThTick(struct Thread *thread) { (void)thread; CtrTest_Bail("orb launch must not tick a mine"); }
void RB_GenericMine_ThDestroy(struct Thread *thread, struct Instance *inst, struct MineWeapon *mine)
{
	(void)thread; (void)inst; (void)mine;
	CtrTest_Bail("dropping an item onto a normal crate must not destroy it");
}
void RB_ShieldDark_ThTick_Grow(struct Thread *thread) { (void)thread; CtrTest_Bail("orb launch must not tick a shield"); }
void PROC_DestroyTracker(struct Thread *thread) { (void)thread; CtrTest_Bail("orb launch must not destroy a tracker"); }
void RB_MinePool_Add(struct MineWeapon *mine)
{
	(void)mine;
	if (!s_dropTest)
	{
		CtrTest_Bail("orb launch must not create a mine");
	}
}
void RB_Follower_Init(struct Driver *driver, struct Thread *mine)
{
	(void)driver; (void)mine;
	if (!s_dropTest)
	{
		CtrTest_Bail("orb launch must not create a mine afterimage");
	}
}
struct Instance *INSTANCE_Birth3D(struct Model *model, const char *name, struct Thread *thread)
{
	(void)model; (void)name; (void)thread;
	if (s_failureTest)
	{
		CTR_TEST_CHECK(s_partBirths < (int)len(s_shieldParts), "shield birth attempts only its two visual parts");
		return s_shieldParts[s_partBirths++];
	}
	CtrTest_Bail("orb launch needs only its threaded instance");
	return NULL;
}
void INSTANCE_Death(struct Instance *instance)
{
	CTR_TEST_CHECK(s_failureTest && instance == s_shieldParts[0], "failed highlight birth releases the color instance");
	s_partDeaths++;
}
void PROC_DestroySelf(struct Thread *thread)
{
	CTR_TEST_CHECK(s_failureTest && thread == s_spawnedOrb->thread, "failed shield birth destroys only its new thread");
	s_threadDeaths++;
}
int OtherFX_Play(u32 sound, int flags) { (void)sound; (void)flags; CtrTest_Bail("orb launch uses spatial audio"); return 0; }
void OtherFX_Play_Echo(u32 sound, int flags, int echo) { (void)sound; (void)flags; (void)echo; CtrTest_Bail("orb launch uses spatial audio"); }
void VehFire_Increment(struct Driver *driver, int reserves, u32 type, int level)
{
	(void)driver; (void)reserves; (void)type; (void)level;
	CtrTest_Bail("orb launch must not grant turbo");
}
void VehPhysForce_RotAxisAngle(MATRIX *matrix, s16 *normal, s32 angle)
{
	(void)matrix; (void)normal; (void)angle;
	if (s_dropTest)
	{
		s_dropNormal = (SVec3){normal[0], normal[1], normal[2]};
		return;
	}
	CtrTest_Bail("orb launch must not rotate a missile");
}
void CTR_MatrixToRot(SVECTOR *rot, MATRIX *matrix, u32 flags)
{
	(void)rot; (void)matrix; (void)flags;
	CtrTest_Bail("orb launch must not rotate a missile");
}
int RB_Hazard_ThCollide_Missile(struct Thread *thread, struct Thread *other, void *collide, struct ScratchpadStruct *sps)
{
	(void)thread; (void)other; (void)collide; (void)sps;
	CtrTest_Bail("orb launch must not collide a missile");
	return 0;
}
int RB_Hazard_ThCollide_Generic(struct Thread *thread, struct Thread *other, void *collide, struct ScratchpadStruct *sps)
{
	(void)thread; (void)other; (void)collide; (void)sps;
	CtrTest_Bail("orb launch must not collide a mine");
	return 0;
}
void Chaos_ApplyItemRules(struct Driver *driver) { (void)driver; CtrTest_Bail("direct launch does not process item input"); }
int VehPickState_NewState(struct Driver *victim, int damage, struct Driver *attacker, int reason)
{
	(void)victim; (void)damage; (void)attacker; (void)reason;
	CtrTest_Bail("orb launch must not process pending damage");
	return 0;
}
void CTC2(u32 value, s32 reg) { (void)value; (void)reg; CtrTest_Bail("orb launch needs no projection"); }
void MTC2(u32 value, s32 reg) { (void)value; (void)reg; CtrTest_Bail("orb launch needs no projection"); }
s32 doCOP2(s32 op) { (void)op; CtrTest_Bail("orb launch needs no projection"); return 0; }
s32 MFC2_S(s32 reg) { (void)reg; CtrTest_Bail("orb launch needs no projection"); return 0; }
u32 CFC2(s32 reg) { (void)reg; CtrTest_Bail("orb launch needs no projection"); return 0; }
void NativeProjection_LoadTransform(const void *key, const s16 *rotation, const s32 *translation, int bank)
{
	(void)key; (void)rotation; (void)translation; (void)bank;
	CtrTest_Bail("orb launch needs no projection");
}

static void SetupArena(void)
{
	static struct Instance kart;
	sdata->gGT = &s_tracker;
	s_tracker.numPlyrCurrGame = 2;
	for (int i = 0; i < 2; i++)
	{
		s_defaultDrivers[i].driverID = i;
		s_defaultDrivers[i].instSelf = &kart;
		s_tracker.drivers[i] = &s_defaultDrivers[i];
	}
}

static void TestArenaWarpball(void)
{
	CTR_TEST_SECTION("orb launch and teardown do not require race checkpoints in crystal arenas");
	SetupArena();
	struct Level level = {0};
	struct Instance instance = {0};
	struct TrackerWeapon orb = {0};
	struct Thread thread = {.inst = &instance, .object = &orb};
	instance.thread = &thread;
	s_spawnedOrb = &instance;
	s_tracker.level1 = &level;
	s_tracker.gameMode1 |= CRYSTAL_CHALLENGE | WARPBALL_HELD;
	s_defaultDrivers[1].posCurr.x = 100 << 8;
	VehPickupItem_ShootNow(&s_defaultDrivers[0], WEAPON_ID_WARPBALL, 0);
	CTR_TEST_CHECK(orb.ptrNodeCurr == NULL && orb.ptrNodeNext == NULL, "arena launch leaves race-node pointers empty");
	CTR_TEST_CHECK(orb.driverTarget == NULL, "a crystal orb never selects another driver as a target");
	CTR_TEST_CHECK(thread.funcThTick == RB_Warpball_FadeAway, "a crystal orb starts fading immediately on spawn");
	s_tracker.drivers[1] = NULL;
	VehPickupItem_ShootNow(&s_defaultDrivers[0], WEAPON_ID_WARPBALL, 0);
	CTR_TEST_CHECK(orb.driverTarget == NULL, "solo crystal launch needs no target or checkpoint path");
	CTR_TEST_CHECK(thread.funcThTick == RB_Warpball_FadeAway, "a solo crystal orb also fades immediately without waiting for impact");
	for (int i = 0; i < 6; i++)
	{
		RB_Warpball_FadeAway(&thread);
	}
	CTR_TEST_CHECK((thread.flags & THREAD_FLAG_DEAD) != 0, "an arena orb completes teardown even without an allocated particle");
	CTR_TEST_CHECK((s_tracker.gameMode1 & WARPBALL_HELD) == 0, "orb teardown releases inventory ownership");
	struct Particle particle = {.framesLeftInLife = 10};
	s_particle = &particle;
	thread.flags = 0;
	s_tracker.gameMode1 = BATTLE_MODE | WARPBALL_HELD;
	VehPickupItem_ShootNow(&s_defaultDrivers[0], WEAPON_ID_WARPBALL, 0);
	CTR_TEST_CHECK(thread.funcThTick == RB_Warpball_FadeAway, "battle arenas use the same immediate fade without a race path");
	CTR_TEST_CHECK_EQ(particle.framesLeftInLife, 0, "immediate teardown also stops an allocated orb particle");

	struct CheckpointNode nodes[2] = {
		{.distToFinish = 1000, .nextIndex_forward = 1, .nextIndex_left = 0xff},
		{.distToFinish = 500, .nextIndex_forward = 0, .nextIndex_left = 0xff},
	};
	level.ptr_restart_points = nodes;
	level.cnt_restart_points = 2;
	s_tracker.gameMode1 = 0;
	thread.funcThTick = RB_Warpball_ThTick;
	VehPickupItem_ShootNow(&s_defaultDrivers[0], WEAPON_ID_WARPBALL, 0);
	CTR_TEST_CHECK(orb.ptrNodeCurr == &nodes[1] && orb.ptrNodeNext == &nodes[0], "normal tracks retain checkpoint-based launch and lookahead");
	CTR_TEST_CHECK(thread.funcThTick == RB_Warpball_ThTick, "race tracks keep the ordinary orb update instead of immediate fading");

	CTR_TEST_SECTION("targeted normal orbs preserve their launch target and coexist with inventory orbs");
	struct Driver *source = &s_defaultDrivers[0];
	struct Driver *target = &s_defaultDrivers[1];
	s_tracker.drivers[1] = target;
	source->numWumpas = DRIVER_WUMPA_JUICED_COUNT;
	source->driverRank = 0;
	target->driverRank = 1;
	source->heldItemID = HELD_ITEM_BOMB_3X;
	source->numHeldItems = 3;
	VehPickupItem_ShootWarpball(source, target);
	CTR_TEST_CHECK(orb.driverParent == source && orb.driverTarget == target, "the source can launch at a human behind it in the standings");
	CTR_TEST_CHECK((orb.flags & TRACKER_FLAG_WARPBALL_FIXED_TARGET) != 0 && !(orb.flags & TRACKER_FLAG_POWERED_UP), "a targeted orb stays normal even with ten source Wumpas");
	CTR_TEST_CHECK_EQ(source->heldItemID, HELD_ITEM_BOMB_3X, "direct orb launch preserves the source inventory");
	CTR_TEST_CHECK_EQ(source->numHeldItems, 3, "direct orb launch preserves the inventory stack");
	s_tracker.driversInRaceOrder[0] = source;
	CTR_TEST_CHECK(RB_Warpball_GetDriverTarget(&orb, &instance) == target, "refreshing the target ignores later rank changes");
	struct Thread anotherOrb = {.modelIndex = DYNAMIC_WARPBALL};
	s_tracker.threadBuckets[TRACKING].thread = &anotherOrb;
	orb.fadeFrame = 6;
	RB_Warpball_FadeAway(&thread);
	CTR_TEST_CHECK((s_tracker.gameMode1 & WARPBALL_HELD) != 0, "orb teardown preserves another deployed orb's ownership");
	anotherOrb.flags = THREAD_FLAG_DEAD;
	target->heldItemID = HELD_ITEM_WARPBALL;
	RB_Warpball_FadeAway(&thread);
	CTR_TEST_CHECK((s_tracker.gameMode1 & WARPBALL_HELD) != 0, "orb teardown preserves an inventory orb's ownership");
	target->heldItemID = HELD_ITEM_NONE;
	RB_Warpball_FadeAway(&thread);
	CTR_TEST_CHECK((s_tracker.gameMode1 & WARPBALL_HELD) == 0, "the final orb releases ownership after all other orbs are gone");
	target->actionsFlagSet |= ACTION_RACE_FINISHED;
	RB_Warpball_ThTick(&thread);
	CTR_TEST_CHECK(thread.funcThTick == RB_Warpball_FadeAway, "a fixed-target orb fades when its target finishes rather than retargeting");
}

static void TestExpandedTargetSelection(void)
{
	CTR_TEST_SECTION("a normal orb can target a racer beyond eighth");
	memset(&s_tracker, 0, sizeof(s_tracker));
	sdata->gGT = &s_tracker;
	struct Driver source = {0};
	struct Driver finished = {.actionsFlagSet = ACTION_RACE_FINISHED};
	struct Driver last = {.driverID = RACE_FIELD_CONFIG_MAX_RACERS - 1};
	struct TrackerWeapon orb = {.driverParent = &source};
	struct Instance instance = {0};
	s_tracker.driversInRaceOrder[0] = &finished;
	s_tracker.driversInRaceOrder[RACE_FIELD_FULL_GRID_RACERS] = &source;
	s_tracker.driversInRaceOrder[RACE_FIELD_CONFIG_MAX_RACERS - 1] = &last;
	CTR_TEST_CHECK(RB_Warpball_GetDriverTarget(&orb, &instance) == &last, "the last slot remains eligible when all earlier slots are ineligible");
	last.actionsFlagSet |= ACTION_RACE_FINISHED;
	CTR_TEST_CHECK(RB_Warpball_GetDriverTarget(&orb, &instance) == NULL, "a finished racer in the last slot is still skipped");
}

static void TestDroppedItemGroundLod(void)
{
	CTR_TEST_SECTION("dropped weapons use the loaded level's collision detail, including crate retries");
	static u8 scratchpad[0x400];
	static struct GamepadSystem gamepads;
	gCTRNativeScratchpadBase = scratchpad;
	sdata->gGamepads = &gamepads;
	sdata->gGT = &s_tracker;
	s_dropTest = true;
	const int models[] = {STATIC_CRATE_TNT, PU_EXPLOSIVE_CRATE, STATIC_BEAKER_GREEN, STATIC_BEAKER_RED};
	for (int players = 1; players <= 4; players++)
	{
		for (int highDetail = 0; highDetail <= 1; highDetail++)
		{
			for (int crate = 0; crate <= 1; crate++)
			{
				for (unsigned int item = 0; item < len(models); item++)
				{
					memset(&s_tracker, 0, sizeof(s_tracker));
					struct Level level = {0};
					struct Instance kart = {0};
					struct Driver driver = {.instSelf = &kart, .numWumpas = item % 2 != 0 ? DRIVER_WUMPA_JUICED_COUNT : 0};
					struct ModelHeader header = {0};
					struct Model model = {.id = models[item], .headers = &header};
					struct MineWeapon mine = {0};
					struct Thread thread = {.object = &mine};
					struct Instance instance = {.thread = &thread, .model = &model};
					thread.inst = &instance;
					s_spawnedOrb = &instance;
					s_dropModel = models[item];
					s_dropHitsCrate = crate != 0;
					s_dropProbeCount = 0;
					s_dropNormal = (SVec3){0};
					s_tracker.numPlyrCurrGame = players;
					s_tracker.level1 = &level;
					sdata->highDetailSplitScreenLevel = highDetail;
					VehPickupItem_ShootNow(&driver, item < 2 ? WEAPON_ID_MINE : WEAPON_ID_BEAKER, 0);
					const u32 lod = players < 3 || highDetail ? COLL_SEARCH_HIGH_LOD : 0;
					CTR_TEST_CHECK_EQ(s_dropProbeCount, crate ? 2 : 1, "a crate hit retries terrain without testing level instances");
					CTR_TEST_CHECK_EQ(s_dropSearchFlags[0], COLL_SEARCH_TEST_INSTANCES | lod, "all dropped weapons select collision detail from both player count and loaded level");
					if (crate)
					{
						CTR_TEST_CHECK_EQ(s_dropSearchFlags[1], lod, "a crate retry preserves the ground collision LOD");
					}
					CTR_TEST_CHECK_EQ(s_dropNormal.y, lod != 0 ? FP_ONE : FP_ONE / 4, "full-detail ground normals reach item orientation without shrinking the matrix");
					CTR_TEST_CHECK_EQ(mine.stopFallAtY, 42, "dropped items retain the probed ground height");
				}
			}
		}
	}
	s_dropTest = false;
	sdata->highDetailSplitScreenLevel = false;
}

static void TestShieldBirthFailures(void)
{
	CTR_TEST_SECTION("shield allocation failures preserve existing child threads");
	s_failureTest = true;
	sdata->gGT = &s_tracker;
	struct Thread existing = {0};
	struct Thread parent = {.childThread = &existing};
	struct Instance driverInstance = {.thread = &parent};
	struct Driver driver = {.instSelf = &driverInstance};
	s_spawnedOrb = NULL;
	VehPickupItem_ShootNow(&driver, WEAPON_ID_SHIELD, 0);
	CTR_TEST_CHECK(driver.instBubbleHold == NULL && parent.childThread == &existing,
	               "a failed threaded birth leaves the driver and its children untouched");

	// Exercise the private preparation operation to isolate allocation rollback
	// from unrelated shield audio and rendering initialization.
	for (int availableParts = 0; availableParts <= 2; availableParts++)
	{
		struct Shield shield = {0};
		struct Thread thread = {.object = &shield};
		struct Instance instance = {.thread = &thread};
		struct Instance color = {0};
		struct Instance highlight = {0};
		parent.childThread = &existing;
		s_spawnedOrb = &instance;
		s_shieldParts[0] = availableParts >= 1 ? &color : NULL;
		s_shieldParts[1] = availableParts >= 2 ? &highlight : NULL;
		s_partBirths = 0;
		s_partDeaths = 0;
		s_threadDeaths = 0;
		struct Instance *result = VehPickupItem_BirthShield(&driver);
		if (availableParts == 2)
		{
			CTR_TEST_CHECK(result == &instance && parent.childThread == &thread && thread.siblingThread == &existing,
			               "a complete shield retains its new thread ahead of existing children");
			CTR_TEST_CHECK(s_partDeaths == 0 && s_threadDeaths == 0, "successful preparation releases no resources");
		}
		else
		{
			CTR_TEST_CHECK(result == NULL && parent.childThread == &existing, "a partial shield is detached without losing existing children");
			CTR_TEST_CHECK_EQ(s_threadDeaths, 1, "a partial shield recycles its threaded instance exactly once");
			CTR_TEST_CHECK_EQ(s_partDeaths, availableParts, "only successfully created visual parts need cleanup");
		}
	}
	s_failureTest = false;
}

int main(void)
{
	TestArenaWarpball();
	TestExpandedTargetSelection();
	TestDroppedItemGroundLod();
	TestShieldBirthFailures();
	return CtrTest_Summary();
}
