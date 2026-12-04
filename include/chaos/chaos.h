#ifndef CTR_NATIVE_CHAOS_H
#define CTR_NATIVE_CHAOS_H

void Chaos_Init(u32 seed);
void Chaos_Reset(void);
bool Chaos_IsRunning(const struct GameTracker *gGT);
bool Chaos_UsesPersonalPools(void);
bool Chaos_IsPlayerEnabled(int player);
void Chaos_BeginRace(struct GameTracker *gGT);
bool Chaos_ConsumeTeleportLapCrossing(const struct Driver *driver);
bool Chaos_IsTimeStopped(void);
bool Chaos_UsesTimePalette(void);
bool Chaos_IsHumanThread(const struct Thread *thread);
bool Chaos_IsHumanOwnedThread(const struct Thread *thread);
int Chaos_ThreadPlayer(const struct Thread *thread);
void Chaos_InitThreadOwners(void);
void Chaos_ClearThreadOwner(struct Thread *thread);
void Chaos_InheritThreadOwner(struct Thread *thread, const struct Thread *source);
void Chaos_InitParticleOwners(void);
void Chaos_ClearParticleOwner(struct Particle *particle);
int Chaos_ParticlePlayer(const struct Particle *particle);
void Chaos_InheritParticleOwner(struct Particle *particle, const struct Thread *source);
bool Chaos_IsTimeStopImmune(const struct Thread *thread);
bool Chaos_IsFrozenWorldThread(const struct Thread *thread);
bool Chaos_DeferImpact(enum ChaosImpactKind kind, struct Thread *source, struct Thread *target, struct BSP *bsp);
bool Chaos_DeferDriverDamage(struct Driver *victim, int damage, struct Driver *attacker, int reason);
void Chaos_RecordFrozenMaskContacts(struct Driver *attacker);
bool Chaos_HasDeferredImpact(const struct Thread *thread);
void Chaos_ResolveDeferredImpacts(void);
void Chaos_CollideFrozenThread(struct Thread *thread);
bool Chaos_ShouldFreezeThread(const struct Thread *thread);
bool Chaos_ShouldFreezeParticle(const struct Particle *particle);
enum ChaosAudioOwner Chaos_SetAudioOwner(enum ChaosAudioOwner owner);
enum ChaosAudioOwner Chaos_SetThreadAudio(const struct Thread *thread);
enum ChaosAudioOwner Chaos_SetSpatialAudio(const struct Thread *thread);
enum ChaosAudioOwner Chaos_SetDriverAudio(const struct Driver *driver);
void Chaos_TagVoiceline(const struct VoicelineItem *voice);
bool Chaos_ShouldFreezeVoiceline(const struct VoicelineItem *voice);
void Chaos_SetVoicelineXA(const struct VoicelineItem *voice);
void Chaos_SetDriverXA(const struct Driver *driver);
void Chaos_BackupAudioChannel(const struct ChannelStats *channel, int index);
void Chaos_RestoreAudioChannel(const struct ChannelStats *channel, int index);
void Chaos_TagAudioChannel(struct ChannelStats *channel);
bool Chaos_ShouldFreezeAudioChannel(const struct ChannelStats *channel);
bool Chaos_IsMenuPreviewSong(const struct Song *song);
void Chaos_UpdateAudioMix(void);
void Chaos_LoadCharacterModels(struct GameTracker *gGT, struct BigHeader *bigfile);
// After the drivers' own models, so transformation targets never displace them.
void Chaos_LoadCustomCharacterModels(struct GameTracker *gGT, struct BigHeader *bigfile);
void Chaos_Update(struct GameTracker *gGT);
void Chaos_PublishEffects(void);
// Call whenever the effects that can start may have changed.
void Chaos_MarkExternalEffectsDirty(void);
bool Chaos_Activate(ChaosEffectId effect, s32 durationMS);
bool Chaos_OnPickup(struct Driver *driver);
void Chaos_OnTurboPadContact(struct Driver *driver, bool touching);
bool Chaos_IsActive(ChaosEffectId effect);
bool Chaos_IsActiveForDriver(ChaosEffectId effect, const struct Driver *driver);
int Chaos_GravityForDriver(const struct Driver *driver);
int Chaos_SpeedForDriver(const struct Driver *driver, int speed);
int Chaos_JumpForceForDriver(const struct Driver *driver, int force);
int Chaos_AccelerationForDriver(const struct Driver *driver, int acceleration);
int Chaos_ReservesForDriver(const struct Driver *driver, int reserves);
void Chaos_UpdateBrakeReserves(struct Driver *driver, bool braking);
int Chaos_FireLevelForDriver(const struct Driver *driver, int fireLevel);
int Chaos_EngineClassForDriver(const struct Driver *driver, int engineClass);
int Chaos_StartTimerForDriver(const struct Driver *driver);
bool Chaos_IsWaitingForStart(const struct Driver *driver);
bool Chaos_ConsumeCameraBlend(struct CameraDC *camera);
void Chaos_ApplyStartPose(struct Driver *driver);
void Chaos_DrawStartLights(struct GameTracker *gGT);
void Chaos_DrawWrongWayWarnings(struct GameTracker *gGT);
bool Chaos_OverridesWrongWayWarning(const struct Driver *driver);
bool Chaos_PlayWrongWayVoice(void);
bool Chaos_ApplyCameraRules(struct CameraDC *camera);
void Chaos_ApplyTiltPanicRoll(struct CameraDC *camera);
// Around the driver's collision stage.
void Chaos_PushDriver(struct Driver *driver);
void Chaos_ReleaseDriver(struct Driver *driver);
void Chaos_ApplyLevelVisibilityRules(const struct PushBuffer *pushBuffer, struct VisMem *visibility,
                                   const struct mesh_info *mesh, int playerIndex);
bool Chaos_HideCameraQuadBlock(const struct PushBuffer *pushBuffer, const struct QuadBlock *block, const struct LevVertex *vertices);
bool Chaos_HideCameraInstance(const struct PushBuffer *pushBuffer, const struct Instance *instance, int nearestDepth, bool coversKart);
void Chaos_ApplyItemRules(struct Driver *driver);
// Tells the renderer how to draw each world viewport this frame.
void Chaos_ApplyViewStyles(struct GameTracker *gGT);
// Ghost drivers pass through karts, hazards and level objects.
// Ghosts cannot be locked on, like invisible drivers.
bool Chaos_IsUntargetable(const struct Driver *driver);
u32 Chaos_PlayerSearchFlags(const struct Driver *driver, u32 flags);
// Wrong Kart Game drifting. ChargeDrift is true when it replaces the retail meter.
bool Chaos_ChargeDrift(struct Driver *driver);
void Chaos_ReleaseDrift(struct Driver *driver, u32 buttonsHeld);
void Chaos_TintDriftSmoke(const struct Driver *driver, struct Particle *particle);
// Nitro-Fueled collision sizes. Touch hitboxes (pickups) keep the retail reach.
int Chaos_CollisionRadius(const struct Driver *driver, int radius);
u32 Chaos_SquaredHitRadius(const struct Thread *thread, u32 radius);
s16 Chaos_PlayerSweepRadius(const struct Driver *driver, s16 radius);
s32 Chaos_HitboxSweepRadius(const struct ScratchpadStruct *sps, bool touch);
void Chaos_StopAtWall(const struct Driver *driver, const struct ScratchpadStruct *sps, SVec3 normal, Vec3 *velocity);
// Ghosts and the stopped world do not register this contact.
bool Chaos_IgnoresContact(const struct Thread *source, const struct Thread *target);
// True when the damage must not apply now.
bool Chaos_InterceptDriverDamage(struct Driver *victim, int damage, struct Driver *attacker, int reason);
// True while sounds are being raised on behalf of a ghost.
void Chaos_ApplyCrateRules(struct Driver *driver, struct Instance *crateInst);
// Hitbox response for a driver touching a full-size crate, or CHAOS_HARD_CRATE_NONE to leave the crate to retail.
enum { CHAOS_HARD_CRATE_NONE = -1 };
int Chaos_HardCrateResponse(const struct Instance *crateInst, const struct Thread *collidingTh,
                            const struct ScratchpadStruct *sps);
void Chaos_ApplyRescueRules(struct Driver *driver);
void Chaos_ApplyInputRules(const struct Driver *driver, struct GamepadBuffer *pad);
u32 Chaos_ApplyDriver(struct Driver *driver, u32 actions);
void UI_Chaos_DrawActivation(struct GameTracker *gGT);

#endif
