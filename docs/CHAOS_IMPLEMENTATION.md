# Chaos implementation contracts

## Source map

| Responsibility                                | Owner                                                                            |
|-----------------------------------------------|----------------------------------------------------------------------------------|
| Stable effect IDs, slugs, scope and selection | `include/chaos/chaos_effect.h`                                                         |
| Save encoding and runtime layouts             | `include/chaos/chaos_save.h`, `include/namespace_Memcard.h`, `include/chaos/chaos_runtime.h` |
| Eligibility and runtime                       | `include/chaos/chaos_gate.h`, `game/231/chaos/RB_Chaos.c`                                    |
| Effect implementations                        | `game/231/chaos/RB_ChaosEffects.c`                                                      |
| Thread and particle ownership                 | `game/231/chaos/RB_ChaosOwnership.c`                                                   |
| Audio attribution, freezing and effect cues   | `game/231/chaos/RB_ChaosAudio.c`                                                       |
| Shared driving-class constant loader          | `game/Vehicle/VehBirth_Consts.c` (included by `VehBirth.c`)                       |
| Creation flow and shared settings screen      | `game/230/MM_NewLoad.c`, `game/230/chaos/MM_ChaosConfig.c`                             |
| Pause entry and HUD                           | `game/MAIN/MainFreeze_Chaos.c`, `game/UI/UI_Chaos.c`                             |
| External filesystem interface                 | `platform/chaos/native_chaos_ipc.c`                                                    |

Player guide: [Chaos mode](features/CHAOS.md).
External protocol: [Chaos external file provider](features/CHAOS_EXTERNAL_PROVIDER.md).

Asset-free regression suites mirror these responsibilities:
`tests/chaos/test_chaos_runtime.c` covers scheduling, activation, triggers, IPC and HUD;
`tests/chaos/test_chaos_effects.c` covers gameplay modifiers and instant rewards.
Both use `tests/chaos/chaos_fixture.h` for the shared world, real module include
chain and integration doubles. `tests/test_warpball.c` independently covers orb
launch and teardown without loading the Chaos runtime. Visual/audio presentation,
AI movement after time skip and combined 2P/rescue/retry/quick-state
behavior also need in-game coverage; the asset-free suites use integration doubles
at those boundaries.

`RB_Chaos.c` owns activation, gameplay hooks and per-driver dispatch,
sharing `Chaos_TargetsDriver` for recipient checks. `RB_ChaosEffects.c` owns
effect operations, effect-specific state updates and queries, start-light drawing,
and Senile Mask warnings/voice.
`RB_ChaosRuntime.h` declares the pool queries shared by effects and audio, including
the time-stop query that retains immunity during pause. `RB_ChaosAudio.h` declares
engine changes and time-effect cues for the other Chaos modules. Spatial audio
inherits the caller's context only when its instance has no attributed owner;
ordinary thread audio continues to select the world context in that case.
Gameplay hooks check activation and applicability before invoking operations;
effect-specific adapters also query activation where needed. Operations retain their
gameplay conditions (terrain, fuel, pickup queues). The gameplay hooks preserve modifier
ordering and check eligibility before calling them; Hole in the Tank is tested
through `Chaos_ApplyDriver`.

## Time skip

King Crimson (instant ID 39, `king-crimson`) advances the event clock by 5,000 ms
and estimates unfinished bot travel from current AI speed in retail navigation
units, including Arena Champions' motion multiplier. `Chaos_GetTrackLength` shares
checkpoint-data validation with Yardrat Training; `Chaos_FindTrackDestination` shares its
route traversal and interpolation, including selected checkpoint branches.
Track-path lookup needs no mesh; only Yardrat Training's ground-placement operation
requires one. `BOTS_FindClosestNavFrame` and `BOTS_SetRotation` rebuild the
destination navigation estimate. Bot position,
backup, render translation and checkpoint projection are synchronized without
running world physics or consuming damage/item/Chaos durations. Stationary bots
and unavailable destinations are left in place.

AI reattachment targets the frame after the nearest navigation point on the bot's
current path. This is an accepted approximation, not a segment-projected or full
ten-second simulation; it can skip a navigation point near a corner. With valid
track data, the race clock still advances if a bot's destination/navigation is
unavailable.

`PlayLevel_CrossFinishLine` is extracted from ordinary lap statistics and handles
both normal crossings and skipped bot crossings. Skip crossings are dispatched in
time order, including multiple laps, so finished bots retain their actual order
and time within the interval. The next ordinary results update sorts the field
and applies the existing event-completion rules. King Crimson uses an instant
notice for its 500-ms world-only palette window and delayed time-crate break;
the cue helper suppresses Za Warudo's ticks for this effect. The two effects
replace each other; pending time-stop impacts resolve before bot relocation.

## Time stop

Za Warudo (ID 38, `za-warudo`) is timed and capped at 10,000 ms by the catalogue's `maxDurationMS`.
Shared distribution exempts all humans; personal distribution exempts only its
recipient controller and forbids concurrent time stops. The rules below describe
human exemptions collectively for Shared; personal exemptions use exact ownership.
`Chaos_Update` runs before the event clock and world updates. While stopped,
only its activation clock advances; other activation/notice/trigger clocks,
Fresh Start and transformation delays retain their values. Wumpa Tax cannot
repeat a suspended pulse. External command polling is also suspended: requests
remain pending until time resumes. Ordinary human driving cooldowns/reserves
still advance.

`Chaos_ShouldFreezeThread` filters the staged driver loop, native thread walker
and direct tick transitions. Human drivers, cameras/HUD, attached masks, boost
flames and human-owned weapons continue. Turbo ownership is read only for TURBO-bucket threads running
`VehTurbo_ThTick`; static scenery can share the flame model ID with another object
layout. Frozen hazards run collision-only operations without advancing motion,
animation or cooldowns. Kart-to-kart collision searches and responses are skipped
during time stop. Nitro/potion contacts are retained regardless of ownership,
allowing passage without immediate damage or detonation. On resumption, Nitro
uses its ordinary area blast; red/green potions recheck their normal 3D contact
radius against current kart positions. An empty-radius potion still shatters,
without damaging its former toucher or applying a red cloud remotely.
Queue traversal and single-impact dispatch are separate; triggered-mine resolution
shares classification with enqueueing. Mask contacts with frozen karts
are recorded once per attacker/target and resolve on resumption without physical
collision response. Pickups remain
collectible through collision callbacks. World frame/texture,
vertex-animation and bot-global updates are skipped. Particle updates retain
human kart emissions by live owner-instance identity, not the camera filter;
new particles clear stale pool ownership and tag human-created weapon effects.
Particle integration is bounded to the eleven real axes: ownership metadata in
the flag word must never index past `Particle.axis` into the next pool record.
Split-screen exhaust emission uses the
live frame counter while the world clock is stopped. Human invisibility,
super-engine, received/sent clock, mask and shield/cloud durations stop separately
while human attachments update. Direct human collection and damage to humans
remain immediate. Human weapon impacts on frozen karts, weapons and level objects
are retained in the resident deferred-impact queue and dispatched before world
updates resume. An impacting mine/projectile waits at contact; explosion callbacks
retain their original source until dispatch. Dead participants cannot be recycled
while referenced. Reset discards pending operations; checkpoints relocate their
source, target and BSP pointers.

Chaos-owned thread and particle tables store controller attribution by actual
pool slot, outside generic object layouts. They are allocated alongside their
MEMPACK pools, cleared at slot birth and preserved through activation resets.
Checkpoint relocation repairs both table pointers. Collective-human flags remain
fallbacks for Shared only; they cannot grant personal immunity.

`ChaosAudioOwner` identifies world, UI, unattributed human or a controller.
`audioOwner` is the nested sound-generation context; `xaOwner` independently
identifies the playing XA clip. Chaos-owned tables attribute physical channels,
pause backups and queued voices, without generic `ChannelStats` ownership flags.
Pause restores attribution even when a channel receives a different physical ID.
Known-driver voice producers explicitly pass the speaker through
`Voiceline_RequestPlayOwned`; character identity is never used to guess ownership.
Personal queue arbitration can bypass frozen entries without consuming them;
Shared preserves the original head-of-queue policy.
Menu move/back/confirm/locked effects are
always exempt from time stop, including opening and closing pause. Menu sound
matching uses only the low 16-bit sample ID, excluding the instance counter packed
by `OtherFX_Play_LowLevel`. Positional sounds preserve an enclosing human context,
including Wumpa collection after its instance loses its thread; weapon sounds
also inherit live owner identity. Options slider FX/voice previews explicitly
enter UI audio context. The active
music slider's Aku/Uka preview alone may advance its sequencer and music channels;
channels resolve their sequence's song-pool slot, leaving race music suspended.
Other music sequencing and frozen FX lifetimes
stop; native audio suspends selected SPU voices and nonhuman XA without advancing
samples or envelopes. Human engine channels and human XA voices remain active.
Weapon owners are initialized before launch audio, and attribution compares owner
addresses against live human karts without dereferencing a recycled payload pointer.
Audio snapshot version 3 includes selective suspension. At the UI ordering-table
boundary, the GPU bridge flushes the completed world viewports and grades the main
target before drawing HUD/menu primitives. Luminance remaps the scene to a saturated
navy/electric-blue and gold/lemon-yellow palette, blended at 80% strength with
the original image and slightly dimmed for readability.
HUD colors are untouched in Original and direct/scaled presentation. Race completion/reset
releases suspension.

`Chaos_PlayTimeEffectSound` uses globally audible UI audio context for both time effects.
The crate-break cue follows the clock cue after 200 ms through
`Chaos_TickTimeEffectSound`. Za Warudo additionally plays the retail time-crate
tick (`0x40`) six times at normal pitch and sample lifetime, spaced 192 ms apart,
then stops.
It uses the normal demand-loading path from `KART.HWL` and is
tagged as effect audio so world-audio suspension does not mute it.

## Adventure saves

SLOTS uses native 32-bit little-endian layout. The retail profile and advertised
size remain `0x1600`; the co-op extension is unchanged.

| Payload offset | Contents                                     |
|----------------|----------------------------------------------|
| `0x1600`       | Four 4-byte `AdvMultiplayerSettings` entries |
| `0x1610`       | Four 24-byte `ChaosSettingsSaved` entries    |
| `0x1670`       | 14 unused bytes                              |
| `0x167e`       | Two-byte checksum                            |

Each V1 Chaos entry contains:

| Offset | Contents                                 |
|--------|------------------------------------------|
| `0x00` | `u16 durationSeconds`                    |
| `0x02` | `u16 triggerIntervalSeconds`             |
| `0x04` | `u8 trigger` (`ChaosTrigger`)            |
| `0x05` | `u8 armed`                               |
| `0x06` | 16-byte enabled-effect bitset            |
| `0x16` | `u16 format = 0x0143` (`'C'`, version 1) |

V2 keeps the same 24-byte slot, timing fields and effect IDs. It assigns the unused
tail of the V1 bitset to player options:

| Offset | V2 contents |
|--------|-------------|
| `0x06` | 11-byte enabled-effect bitset (88 effect IDs) |
| `0x11` | `u8 distribution` |
| `0x12` | Four `u8 disabledPlayers` values, normalized to live booleans |
| `0x16` | `u16 format = 0x0243` (`'C'`, version 2) |

V3 (`format = 0x0343`) shortens the bitset to 10 bytes (80 effect IDs) and stores
`u8 cooldownSeconds` at `0x10`; the player options keep their V2 offsets.

The writer always uses V3; V1 and V2 are only read, and an older entry becomes V3
when its slot is next saved. V1 decodes as Shared with all players enabled, ignoring
its unused tail. V1 and V2 decode with the default 40-second cooldown. Older builds do not recognize V3 Chaos rules. No version changes the retail
profile, other extension fields or slot offsets.

Effect ID `n` maps to bit `n % 8` of byte `n / 8`, least-significant bit first.
Never renumber existing IDs; slugs are stable external identifiers.
The live settings use `bool effects[CHAOS_EFFECT_COUNT]` and derived
`enabledCount`; encoding zeroes unused bits. Unknown bits are ignored on decode
and cleared on rewrite, so new effects start disabled in existing saves.
ID 35 belonged to the removed Body Swap and is now Out of Sight. A slot not
rewritten since Body Swap may still hold the bit and loads with Out of Sight
enabled; slots rewritten while the ID was unassigned have it disabled.

Out of Sight (`out-of-sight`) is instant and applies
`VehPickupItem_ApplyInvisibility`, the retail item operation, to each targeted
human. The retail driver timer owns expiry, with the juiced duration at ten Wumpa.

Rainy Day (ID 41, `rainy-day`) is instant and gives every unfinished bot the
red-potion outcome: `RB_Hazard_HurtDriver` and, only when the hit lands,
`RB_RainCloud_Init`. Extended race fields can exceed the retail rain pool of
eight; further clouds then have no rain drops.

`armed` distinguishes Chaos from Regular even with an empty selection. Missing
or unsupported format tags decode to unarmed, empty settings. Normal save/load
preserves the selected slot's settings; deleting a slot zeroes them. V1 to V3 are
supported. Field/trigger encoding changes or growth beyond V3's 80 effects require a
new format and migration; `namespace_Memcard.h` assertions pin the layout.

## Profile and menu integration

- Every New resets the live settings to Regular with all implemented effects
  selected. `MM_AdventureOptions.c` toggles Chaos and opens its setup during
  creation; loaded files use `chaosSettings.armed`. Adventure does not edit rules
  once the file is created.
- Turning Chaos off on Adventure Options keeps the rules chosen in its setup.
  Both Confirm and Start Adventure require a selected effect; this does not reinterpret
  an existing armed, empty file as Regular.
- All modes use the live `chaosSettings`, initialized to Regular at boot.
  General's `expanded_modes` offers the session modes' Regular/Chaos prompt (off by default);
  disabling it skips setup and disarms session rules on the next mode selection.
  Loading an Adventure restores its saved rules; creating one resets the live
  rules. Only Adventure saves encode them. `MM_ChaosSession.c` owns the
  main-menu prompt and resumes the retail menu chain without an extra recap box.
  The prompt follows event type and player count; Arcade then resumes difficulty,
  while VS/Battle exit to character selection. Setup and runtime share
  `ChaosEvent_EffectFits`; filtered rows map back to stable effect IDs without
  erasing hidden preferences. Confirm requires a compatible enabled effect.
  Live rules survive retries, cups and mode selection, but are replaced when
  loading or creating an Adventure and reset at application restart.
- Armed rules add **Chaos Rules** to Adventure and session pause menus.
  The shared setup screen is read-only, without Confirm. **Active Effects** lists
  enabled effects, not currently running activations, without ON/OFF controls.
- Custom menu strings live in `RECTMENU_Text.c`; `RECTMENU_GetString` handles
  retail LNG indices and custom IDs starting at `0x4000` for drawing and width.

## Runtime and checkpoints

`ChaosRuntime.players[]` owns four timed activations, four instant notices and a
trigger clock per controller. Shared uses only `players[0]` as its common pool;
ownership is implicit in the pool index. `distribution` selects the same runtime
paths in Adventure and session modes. Setup and pause expose it only with multiple
human players.
`disabledPlayers[]` is a boolean array: zero means every player
participates. The multiplayer Players page edits it, pause displays it read-only,
and Confirm requires at least one present participant. Solo setup re-enables player 1.
Adventure persists distribution and exclusions through the V2 encoding above.
In the Adventure hub, the read-only viewer uses `advMultiplayer.numPlayers` for
row visibility and effect compatibility: the hub's live kart count is always one,
even for a two-player save. It does not change the hub's actual player count.

Human-scoped activation targets, one-off operations and Pickup sources respect
the selection in both distributions. Personal Random skips excluded clocks;
Interval retains the common pool-zero clock even if player 1 is excluded. Shared
pool zero is never mistaken for player 1's personal eligibility. Bot/world scope
and time-stop immunity remain unchanged. Personal HUD still shows
global effects in excluded viewports. These settings are captured with resident
SDATA; as with other layout changes, cross-build checkpoint compatibility is not promised.

Personal External is unavailable in navigation and rejected by Confirm/runtime;
switching from shared External selects Interval without changing its cadence.

Personal Interval uses a common clock with independent selections; Random uses
independent clocks; Pickup dispatches to its source controller. Finished or absent
recipients are excluded. Personal selection removes rejected candidates and retries
until one succeeds or the finite candidate list is exhausted. Shared selection
is unchanged. Personal bot effects remain in their source pool but act globally;
running bot effects block all other bot effects, and their completion/instant
execution starts a resident global 30-second cooldown.

`Chaos_StartCooldowns` applies `cooldownSeconds` when a timed effect is removed
(expiry or replacement, keeping the overshoot) and when an instant effect runs, in
either distribution. `Chaos_IsEffectReady` also treats a running effect as
unavailable (its own pool for human effects, any pool otherwise), so no trigger can
refresh it. Human effects use the pool's `effectCooldownMS`; bot and world
effects share `globalEffectCooldownMS`. `Chaos_ActivateForPlayer` rejects an effect
that is not ready, which covers Pickup, personal rerolls and External; the shared picker also
filters those out first so ready effects stay equally likely.
Za Warudo suspends all other pool clocks and cooldowns through its expiry frame,
discarding time-stop overshoot rather than advancing suspended clocks.

Personal HUD collection combines the local pool with global bot/time-stop entries.
Compact rows show effect names without controller prefixes and fit
the actual viewport rectangle, reserving restart-light rows. Shared banners and
docked lists retain their existing layout. Asset-free presentation tests record
draw submissions, not pixels; in-game visual validation is still required.

`Chaos_BeginRace` runs after vehicle teleport in `MainGameStart_Initialize`.
`Chaos_Update` runs before gameplay threads, only after GO in eligible Adventure,
Arcade, VS and Battle events, with no active menu, debug menu or pending load.
Time Trial and demos are excluded. Pause freezes timers. Per-human runtime and
HUD reservation arrays support four players; bot-only effects require a bot grid.
Race end, retry teardown and level-load stage 0 clear runtime before driver reuse;
settings and the dedicated `chaosRng` survive. `Chaos_Init(seed)` initializes the
generator once at process startup; the host supplies a seed from SDL's
automatically seeded RNG, before replay restoration;
Adventure saves do not restore it. Checkpoints restore its exact captured state.
Use that RNG for scheduling and
selection rather than retail RNG. Unbreakable's retail weapon interactions can
still consume retail RNG; do not conceal this by restoring it.

Timed activations are ordered per pool, with at most four unique IDs. Reactivation removes the
old entry and appends a fresh one, resetting duration, phase, notice and one-off
behavior. Conflicts use last-activation-wins, as listed in the
[player guide](features/CHAOS.md#effects). Symmetric conflicts are represented once
as pairs; instant effects' one-way replacements remain explicit.
A fifth unrelated timed effect is
rejected; replacement remains possible at capacity. Expiry precedes scheduling,
so new entries receive their full duration.

Instant effects execute once and use a separate four-entry announcement queue,
without entering `active` or consuming timed capacity. Repeats execute again and
refresh their notice; overflow drops the oldest notice. Zero duration is invalid
for both kinds. Selection draws from enabled effects allowed in the current
event with `chaosRng`. Bots-only effects are excluded from relic, crystal,
time-trial and battle events; this rule also applies to publication and incoming
requests. Shared selection has no live recipient-availability filter. Application excludes
finished drivers and respects scope; bots-only scope selects slots above the
human count. Event filtering reuses `RACE_FIELD_NO_BOT_MODES` from race setup.

Trigger behavior is described in the [player guide](features/CHAOS.md#triggers).
Interval/Random retain frame overshoot; rejected scheduled events still consume
their gap and selection RNG. External restarts a full gap only after success.
Triggers normally do not wait for earlier effects to expire; Za Warudo suspends
trigger clocks and external polling until time resumes.

Pickup hooks run after full-size crates, loose Wumpa, crystals or CTR letters are
consumed. Weapon-owned rewards, hidden/regrowing crates, crates made solid by Unbreakable, bots
and finished humans do not count. Normal/super turbo pads dispatch after the
retail boost: one captured latch per human prevents repeats until leaving all
pad terrain. Pause freezes latches; race reset clears them.

SDATA checkpoints capture settings, RNG, runtime, creation flow/menu navigation
and pause rows; D230 captures the ordinary chain menus. The checkpoint relocator
repairs standalone menu, pause-return and chain pointers. Immutable catalogue,
titles and row specifications need no snapshot. Do not re-enter setup after
restore: that resets restored navigation. Changed resident layouts reject old
checkpoints; this is separate from Adventure-save compatibility.

Host command/catalogue files are outside checkpoints. Catalogue publication runs
at game initialization, `Chaos_BeginRace` and, as an empty list, when
`MainGameEnd_Initialize` ends the race. With shared External rules,
activations, cooldown starts and ends, and checkpoint restore call
`Chaos_MarkExternalEffectsDirty`; `Chaos_RefreshExternalEffects` then republishes
once at the end of the update. Playback performs no
provider file I/O; external request timing is not recorded.
Published commands are enabled, ready effects applicable to the current eligible race;
hubs publish an empty list. Requests are checked again at execution time.

## Effect integration

Effects target unfinished humans or bots according to their catalogue scope;
hubs are excluded. Apply local modifiers in
activation order without overwriting shared input or snapshotting another
effect's modified constants. Persistent ownership/baselines, if introduced, must
be captured and released before driver destruction; overlay changes alone do not
guarantee teardown.

| Effect                     | Hook and constraints                                                                                                                                                                    |
|----------------------------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| Mirror, Mirror | Mirror the resolved axis around the calibrated center. |
| Grounded | Clear resolved manual hop latch/buffer after input resolution and reduce gravity to 70%; preserve drift, forced jumps and cloud ownership. |
| Totally Sober | Two-second sine wave at 75% of controller range, clamped; phase uses captured activation elapsed time. |
| Fly Me to the Moon / Heavy Metal | Derive gravity from the live constant at 1/4 or 2× before terrain multipliers; Heavy Metal raises jump force to 140%. Preserve terminal velocity. |
| Sunday Driver / Gotta Go Fast | Scale the resolved forward target to 70% without a class-based cap / double forward target and positive acceleration. Sunday Driver also reduces gravity to 80% and raises jump force to 120%. Preserve reverse and the retail `0x6400` target limit. |
| Hole in the Tank | Clear both fuel timers in the driver-input hook; later retail grants survive until the next application. |
| Fair Mode | Clear inventory, pending launch and roulette before item processing; deployed effects remain active. |
| Wumpa Tax | Remove one credited fruit per crossed two-second period, at most once per frame; preserve pending HUD awards and stop at zero. No pulse at activation or expiry. |
| Clockblocked | Instant. Calls `VehPickupItem_ApplyClockHit` as a juiced clock (the retail clock branch uses the same helper): ordinary protection rules apply and the retail countdown owns `clockReceive` thereafter, scaled by `clockDurationMultiplier`. |
| Brown Fire | Subtract twice the live fire-speed bonus while reserves remain, clamping the forward target to zero; retain ordinary fuel/fire bookkeeping. |
| Anxious Mask               | After `CHAOS_ANXIOUS_MASK_GRACE_MS` of continuous contact with slowing terrain (`VehPhysForce_IsOnSlowTerrain`, per-human `slowTerrainContactMS`) a retail rescue is requested before checkpoint progress; other terrain resets the timer, and retail eligibility, destination and penalties remain authoritative. |
| Unboxing Gone Wrong | Direct human contact with a consumed item/Wumpa/time crate creates the retail burst and a blast through `VehPickState_NewState`, so mask, invincibility and shield apply; retain rewards and weapon-hit behavior. |
| Unbreakable | `Chaos_HardCrateResponse` (called from `RB_CrateCollision.c`) lets full-size item/Wumpa/time crates return `COLL_HITBOX_FORCE_SOLID` before breaking or granting rewards when the kart's path this step comes within the kart radius plus `CHAOS_HARD_CRATE_RADIUS_PERCENT` of the crate radius; otherwise it returns `COLL_HITBOX_IGNORE`. Retain weapon/bot/regrowth behavior. |
| Big Kart Energy | Target `Driver.kartScale = 2`; double models, tires and lateral collision radii, retain ground clearance, add 30% forward speed/jump force. Restore target 1 on deactivation/reset. |

Scale calculations belong in `VehPhysForce.c`; Chaos sets driver targets. Retail
interpolation owns body growth/squash/stretch. Giant-vs-smaller collisions use
retail squish damage with protection, skip normal bounce after a successful
squash and queue the forced hop; equal scales keep ordinary collision.
Gravity and jump-force modifiers from concurrently active effects multiply in a fixed order.

`Chaos_GiveRandomItem` owns inventory replacement, uniform selection from an
explicit list of distinct Race2 items and mask choice. It passes the resolved
item ID to `VehPhysProc_AssignHeldItem`, extracted from ordinary roulette
finalization to share orb ownership, missile limits and stack quantities.
`Chaos_ClearItems` cancels roulette, cooldown and pending fire input after calling
`VehPhysProc_RemoveHeldItem`. That shared item operation handles removal and
missile/orb ownership, and is also used when ordinary item use completes.
The reusable operations live in `VehPhysProc_Items.c`, included by `VehPhysProc.c`.
Ordinary roulette selection and finalization remain intact.
Use This! is available in relic/crystal events too.
Relic HUDs display granted inventory alongside their time-crate feedback.
It is I (ID 18, `it-is-i`) and Providence (ID 19, `providence`) grant a mask or
shield directly. These grants use normal activation without
consuming inventory; renewal reuses the existing mask model or shield layers.
The held item's mask choice is preserved.
The gift and ordinary roulette share `VehPhysProc_PlayItemAcquireSound`, using
the original `ITEMSET_ACQUIRED_*` sound IDs in `VehPhysGeneral.c`. Direct mask grants use
`VehPickupItem_MaskUseWeapon` with no inventory mask choice, allowing
normal renewal and configured mask selection. That power-up helper retains its
normal RNG; uniform inventory selection uses `chaosRng`.
Juiced Up tops up the ordinary pending Wumpa pickup queue;
HUD crediting animates the count and `RB_Player_ModifyWumpa` plays the full-count
chime. Existing pending fruit is counted toward the reward. Crystal challenges
credit Wumpas directly through that helper, keeping their crystal queue intact.

The warpball branch in `VehPickupItem_ShootNow` prepares its routing inline.
Race tracks use their checkpoint path;
crystal/battle arenas and levels without that path immediately start the normal
orb teardown after spawning, without seeking targets or running movement.
Teardown tolerates missing particles.

Reserve Injection brings reserves to at least 9,600 units (ten game seconds),
writing the reward directly, preserving larger balances and using `VehFire_Increment`
at third-drift-boost fire level if no boost remains. Reserve losses share
`VehFire_SetReserves`, whose single Chaos hook protects depletion, damage,
U-turn and rescue resets. `COLL_MOVED_ScrubImpact` skips clearing reserves and
`turbo_outsideTimer` for drivers protected by Too Boosted To Fail. While braking off a
turbo pad, `Chaos_UpdateBrakeReserves` sets the reserves aside in `reservesSetAside`
adds any grants received meanwhile, and restores the total on release or when the effect
ends; a reset discards them.
`VehFire_Increment` applies the original reserve grants directly, without
checking Chaos protection.

Sabotage (ID 22, `sabotage`) filters driver-local resolved brake input through
`Chaos_ApplyInputRules` before braking can clear reserves or affect target speed.
It disables Square and the positive/reverse halves of both vertical sticks,
preserving forward throttle and shared gamepad input. Recipient/activation checks
remain in `RB_Chaos.c`; `RB_ChaosEffects.c` owns the input operation.

This Is Fire (ID 23, `this-is-fire`) upgrades existing turbo at activation and
sets new boost grants to `VEH_PHYS_FORCE_SUPER_TURBO_PAD_FIRE_LEVEL`, using the existing super turbo pad constant.
`VehFire_SetLevel` shares normal fire speed/size assignment between activation
and `VehFire_Increment`; activation does not add reserves or count a boost.
`Chaos_FireLevelForDriver` filters new grants before their normal bookkeeping.
The effect replaces Brown Fire symmetrically. Expiry does not restore a
previous fire tier; earned USF remains subject to normal boost-loss rules.

Hydraulics (ID 24, `hydraulics`) renews a normal hop request in
`Chaos_ApplyDriver` by filling an empty `jump_TenBuffer` for the current physics
step. It preserves genuine input buffers and never changes shared pad input or
simulates a held shoulder. Normal jump/friction checks own eligibility and force,
so there is no extra delay, airborne impulse or cooldown bypass. Requests also
apply while drifting; damage states and jump-lockout clouds do not receive them.
Hydraulics and Grounded replace each other.

My Planet Needs Me (ID 25, `my-planet-needs-me`) adds one world-up impulse at
six times the effective normal jump force, including while airborne. It uses
the existing speed/vector converters and synchronizes the working velocity,
preserving horizontal momentum, inventory and reserves. It bypasses normal-hop
eligibility without changing cooldowns or queuing a repeated jump. Activation
removes Grounded/Hydraulics and preserves gravity modifiers. Before conversion,
the vertical component is bounded by the remaining length available in signed
16-bit `Driver.speed`, keeping the full vector at or below `INT16_MAX`. Horizontal
momentum is retained unless its reconstruction alone exceeds that limit through
fixed-point rounding or the negative-speed endpoint; only then is it normalized
to fit. Impulse/length calculations use 64-bit intermediates. Overflow regressions
exercise the real speed converter and square root across headings, rising/falling
motion, large jump forces and repeated launches; angle reconstruction uses a
math-backed test double.

Who Bound This? (ID 26, `who-bound-this`) keeps independent per-human permutations
and analog edge history in `ChaosRuntime`. `Chaos_ApplyInputRules` remaps fresh
local pad copies before applying Mirror, Mirror / Totally Sober and Sabotage. Driving
physics, drift entry and drift updates all use the same logical controls;
shared pad/menu input remains unchanged. Throttle (Cross and the analog throttle half
of `stickRY`) is not shuffled; four actions (brake, item, both hops) are permuted and the analog
reverse becomes a mapped button action while the effect is active. The effect's duration is capped
by the catalogue's `maxDurationMS` (10,000 ms), which `Chaos_ActivateForPlayer` applies to any effect that sets it. Grounded/Hydraulics stay in
`Chaos_ApplyDriver`, after normal jump-input resolution.

Try Something New (ID 27, `try-something-new`) is a one-off class change lasting
until race end. The runtime remembers the selected standard class so repeats
exclude the live class rather than always excluding the character baseline.
`VehBirth_SetConstsForClass` shares the ordinary metaphysics table loader and
configured multipliers; `VehBirth_SetConsts` still selects the character's class
for normal birth. Both live in `VehBirth_Consts.c`, allowing focused tests to use
the real loader without spawning vehicles. Changing class leaves characters,
shared metadata and current race state intact. Race teardown clears the selected
class bookkeeping; normal vehicle birth restores the character's class.
Class changes also stop the previous engine loop and start the selected class's
loop. `Chaos_EngineClassForDriver` keeps engine updates, audio initialization and
warp teardown on that same class, without overriding ghosts that share a player
ID. Reset restores character constants and the human engine loop before clearing
the override.

Identity Crisis (ID 34, `identity-crisis`) changes human identities once until
race end. At load stage 6, eligible races with the effect enabled first draw up to
`CHAOS_IDENTITY_TARGET_COUNT` (16) targets into `sdata->chaosIdentityTargets`:
the first entries of a shuffled `LOAD_RosterPrepareAvailable` pool of every retail
character, locked or not, and every active custom one, excluding the configured
field's racers (`MainInit_ConfiguredDriverCount`) by identity. The shuffle uses a
salted copy of the Chaos RNG, so loading stays reproducible without consuming the
effect sequence. Targets store the retail base and a custom character's stable
identity, never a library index; stage 0 clears them with the preloaded models,
and checkpoints capture them as plain SDATA.
Only the targets' retail models are then reused through `VehBirth_GetModelByName`
or loaded in high detail through the synchronous relocating DRAM loader;
the models live below the race-retry MEMPACK bookmark. SDATA stores their pointers
and each human's first original model/character; checkpoint restoration relocates
these pointers. After the drivers' own models, `Chaos_LoadCustomCharacterModels`
prepares the high-detail model of each custom target through
`LOAD_PrepareCustomCharacterModel`, in the host model arena, so
`customDriverModels` holds the drivers plus at most 16 targets; one without its
own model wears its base's retail model. Activation uses Chaos RNG to select a
target absent from live driver slots and pending transformations
(`LOAD_RosterEntryMatchesDriver`: custom drivers count by identity, the others by
retail ID); `ChaosIdentity.pendingTarget` indexes the target table.
`ChaosEvent_EffectFits` offers the effect while the field is smaller than
`CustomCharacter_RosterCount`. The transformed driver takes the target's selection
(or none for a retail target), so portraits, voices and mask follow it; the
first original selection is restored with the character and model. Eight growing retail burn-smoke
particles follow each kart in all viewports, scaled through `VehPhysForce_ScaleParticle`.
After 100 ms of eligible race time, the existing instance, animation bounds and
tires switch to the pending character. The retail emitter owns smoke fade/lifetime
(about 0.3 seconds). Pause freezes the delay; finished humans cancel it and reset
discards it. Particle pool exhaustion does not prevent the model change.
`Chaos_SetDrivingClass` shares class/audio updates with Try Something New, so the
latest change wins: class/audio update at activation, while only the model waits
for smoke coverage. Reset restores original identities before resetting engine
audio; ordinary birth restores class constants. No asset reads occur on activation.
Activation plays the retail invisibility sound once, shared by all recipients.

Yardrat Training (ID 36, `yardrat-training`) is instant and human-only, excluded from battle and
crystal challenges. It advances one tenth of the lap's retail progress distance,
interpolating checkpoint positions along the selected route. It reuses
`RB_Warpball_NewPathNode`, extracted unchanged into `RB_Warpball_Path.c` so the
asset-free suites also exercise retail branch selection. An unknown branch uses
the main route; traversal is bounded by the checkpoint count.

Checkpoint chords can cross kill planes or gaps (Polar Pass, for example), so
`Chaos_FindGroundedDestination` slides a destination without ground along the route
in steps of a hundredth of a lap, up to 10 times: forward for Yardrat Training,
backwards for Defective Teleport. `Chaos_RepositionDriver` probes destination ground
before mutating the driver. No ground after every step means no movement. A successful placement refreshes surfaces, terrain,
checkpoint/anti-cut state, previous position and orientation, preserving speed,
reserves and held items. Existing rescues/start holds are released; ordinary
damage callbacks remain installed. Motion is realigned to the destination yaw,
and camera repositioning requests one recovery blend.

`ChaosRuntime.teleportForwardCrossings` queues skipped finish crossings for
`PlayLevel_UpdateLapStats`, preserving retail lap times, start-line debt, final-lap
announcements and results. Crossings are consumed once for the affected kart.
Exact-line destinations use the subsequent physical crossing. Runtime checkpoints
capture pending crossings and the shared `cameraBlendPending` array.
Tests run the real route selection, repositioning and lap/results flow with world
collision, matrix construction and end-screen setup doubled. Focused geometry
checks also run the real progress projection and vector normalization through
the native GTE on a circuit with coherent world/progress distances, covering
placement, subsequent frames, finish wrapping and alternate-branch surfaces.

Defective Teleport (ID 37, `defective-teleport`) is instant, human-only and uses
the same event exclusions. It reuses Yardrat Training's path lookup and reposition,
a tenth of a retail lap backwards. `Chaos_FindOffsetPosition` then tries up to 16
random offsets: 768 units to either side of the path heading and 256 units upwards.
`Chaos_IsTeleportOnRoad` requires no ground surface within 256 units above and, within
512 units below, ground whose terrain is not slow (`VehPhysForce_IsSlowTerrainType`).
An accepted offset leaves the kart airborne with the destination road as `lastValid`;
otherwise it is grounded on the path.
Walls between the path and the offset are not tested. Going back over the finish line
calls `PlayLevel_MarkBackwardsCrossing`.

Both teleports use `Chaos_MoveDriver` for hold/rescue release, pose/motion,
camera recovery, turbo-pad latch invalidation and invisibility audio.
Both teleports install the destination surfaces and progress and keep canonical speed.
Normal physics and rescue rules can subsequently change speed or reserves.

Progress, checkpoint validation and mask saves use the ordinary retail rules;
neither teleport suspends progress.
Regression checks cover scatter range, ground and terrain filtering, the finish line,
repeatability, rescue anchors and lifecycle gates.

Small Kart Energy (ID 28, `small-kart-energy`) uses the same size pipeline as
Big Kart Energy. `Driver.kartScale` is a float multiplier (zero defaults to 1×),
resolved by `VehPhysForce_GetKartScale`; finished drivers use 1×. Visual scales,
tires and contact radii convert to integer dimensions through
`VehPhysForce_ScaleValue`. Squash compares the floating-point multipliers without
integer truncation and reuses normal damage protections. Small size is 0.5×;
forward speed targets and jump force are 0.7×. Size effects replace one another,
and expiry/reset restore normal size, including for finished humans.
Ground shadows scale their local footprint through the same helper, preserving
the normal height-based shrink/fade. Skid emission scales all four tire contact
positions, strip widths and lateral offsets before storing world-space vertices;
existing skid history keeps the size at which it was emitted. Both paths follow
`kartScale` directly, rather than checking individual Chaos effects.
Kart particles use `VehPhysForce_ScaleParticle` at emission, before adding world
positions. It scales spatial axes, growth and spatial oscillators together while
preserving angles, color and timing. Exhaust, burn smoke, terrain/wall/ground
sparks, mud and rescue/water particles share this path. `VehPhysForce_ScaleMatrix`
scales freshly rebuilt effect geometry for turbo flames, shields and masks;
attachment offsets are scaled separately from world positions. Water wake size,
revving animation and wall-crash scale resets also follow the kart multiplier.
TNT remains its original size: only its attachment offset follows the kart, so
it rests on the resized character's head without changing its animation/state.

Classic GTA (ID 29, `classic-gta`) overrides the final pose in `CAM_ThTick` after
normal camera processing, preserving the live mode and zoom state. Each human
viewport looks vertically down from `CHAOS_TOP_DOWN_HEIGHT` (2,560 world units), following kart yaw.
The driver's ground/contact block supplies visibility; only missing ground data
requires a driver-position camera probe. `Chaos_TopDownDriver` gates presentation
independently of simulation pause, so pause menus retain the camera/cutaway.
`Chaos_ApplyLevelVisibilityRules` runs after normal PVS processing and enables all
leaf/face mask bits for that viewport, leaving geometry selection to the overhead
frustum instead of the ground-level PVS. It invalidates the decoded-source caches
so expiry reloads retail masks even when the driver stays on the same block.
The four shared level BSP-list workers filter ceiling blocks before emission,
consuming visibility bits normally. Classification uses the high-detail triangle
topology and normal winding from collision, with 64-bit X/Z cross products.
Blocks with downward-facing triangles and no upward-facing triangles are omitted;
any road-facing triangle preserves the whole block. Vertical panels and the
driver's supporting/contact blocks remain. Triangular blocks use only their four
valid high-detail triangles. This avoids tile-boundary and driver-height toggles
and preserves unflagged ramps and mixed floor/ceiling geometry. Static level
models whose projected bounds cover the kart are culled before OT allocation if
they extend above the cutaway plane. Threaded gameplay objects are preserved.
These are per-viewport whole-object cutaways; they do not change collision data
or shared flags, and do not require checkpoint-owned camera state.

Arena Champions (ID 30, `arena-champions`) uses bots-only scope. Normal
rank/distance/leader-stat rubber-banding, boost, terrain and damage rules still
run. `Chaos_SpeedForDriver` applies a 150% multiplier to the final navigation
speed and horizontal velocity. AI dynamics stay in retail
units: scaling the output scales actual acceleration too, keeps existing caps
and airborne square calculations valid, and avoids accumulating multipliers.
The 16-bit speed/reporting mirrors saturate rather than wrapping; navigation and
32-bit horizontal velocity keep the full speed. Vertical jump/gravity and impact
offsets retain normal behavior. There is no saved baseline or teardown mutation.
Event filtering is static and never inspects whether any bot is still racing.

Arena Chumps (ID 40, `arena-chumps`) is the bots-only opposite of Arena
Champions, and the two replace each other. `Chaos_SpeedForDriver` and
`Chaos_AccelerationForDriver` scale bot speed and acceleration to 70% through the
same output hooks, leaving AI dynamics in retail units.

You've Got Mail (ID 31, `youve-got-mail`) is an instant bot-scoped action.
The last unfinished bot launches one normal orb at the highest-placed unfinished
human through the shared item dispatcher, preserving inventory. The fixed-target
tracker flag bypasses rank-based retargeting and the incidental-leader teardown;
source Wumpas do not power it up. A finished target fades the orb. Orb teardown
and inventory removal share ownership refresh across held and deployed orbs.

Return to Sender (ID 42, `return-to-sender`) mirrors it through
`Chaos_SendWarpball`: the last unfinished human launches at the leading
unfinished bot.

Relic races and crystal challenges create no Wumpa HUD. Juiced Up births it
through `UI_INSTANCE_BirthWithThread` on first use; it stays for that event.
In 1P, `UI_RelicHudShift` moves the weapon and Wumpa slots right, and
`UI_DrawRelicTimebox` moves the time crate counter left while an item is held.

Bottomless Bag (ID 43, `bottomless-bag`) is a timed human effect.
`Chaos_ApplyDriver` starts the crate roulette through
`VehPhysProc_StartItemRoulette` whenever a targeted driver holds nothing,
whatever emptied their hands. A received clock does not block the roulette, only
firing. Activations are capped at ten seconds. It and Fair Mode replace each other.

X-Ray Vision (ID 44, `x-ray-vision`) is a timed human visual effect.
`Chaos_ApplyViewStyles`, called by `RenderSubmit`, passes each viewport's
first ordering-table entry and effect state to `NativeGpu_SetViewStyle`. The GPU bridge draws that
viewport's onscreen batches as lines over a cleared background, until the next
viewport or the UI.

Out of Budget (ID 45, `out-of-budget`) uses the same view style to bind the
white texture instead of each onscreen batch's texture, as the F2 debug mode
does. It combines with X-Ray Vision.

Vacuum Cleaner (ID 46, `vacuum-cleaner`) is handled by `RB_ChaosVacuum.c`.
Each unfrozen frame, objects within `CHAOS_VACUUM_RADIUS` of an affected player
move toward the kart. Level Wumpa, crystals, C-T-R letters and crates go through
their retail `LInC` callback on arrival; their hitbox does not move, so they
return to their placement afterwards or when left behind. Resting mines,
including the driver's own, collide through their own tick and stay where they
are left. Hard Crates drivers do not pull crates.

Ghosting (ID 47, `ghosting`, 10 s cap) is handled by `RB_ChaosGhost.c`.
A ghost's thread carries `THREAD_FLAG_DISABLE_COLLISION` for kart and thread
searches. `Chaos_IgnoresContact` covers hazard searches,
`Chaos_InterceptDriverDamage` damage, and `Chaos_PlayerSearchFlags` level
instance hitboxes. `Chaos_ApplyInputRules` drops the item button press, so no
item is spent. `VehPickupItem_IsTargetable` keeps missiles and bombs from locking on, for
invisible drivers and, through `Chaos_IsUntargetable`, ghosts. Track
quadblocks still collide, so walls, pads and falls are unchanged. The ghost
state outlasts the effect while the kart overlaps another object. Activating it
removes Vacuum Cleaner. `Chaos_UpdateAudioMix` mutes in the mixer the channels
and XA voice owned by a ghost, engine included; they keep advancing silently.

Nitro-Fueled (ID 48, `nitro-fueled`) is handled by `RB_ChaosNitro.c`. It doubles
the collision radius for the world sweep, kart contacts and radius-based weapon
and hazard checks; box-shaped hazard checks and the visual scale are unchanged.
Touch hitboxes (pickups and crates) keep the retail radius.
`COLL_MOVED_ScrubImpact` drops the horizontal velocity of a kart driving into a
wall or solid obstacle before retail resolves the contact.

Wrong Kart Game (ID 49, `wrong-kart-game`) is handled by `RB_ChaosDrift.c`.
`Chaos_ChargeDrift` replaces the meter block of `VehPhysProc_PowerSlide_Update`,
charges three levels and holds `numFramesDrifting` at zero, which disables the
long-drift spinout. `Chaos_ReleaseDrift` boosts only when the drift button is
released; other exits lose the charge. The retail drift meter stays empty and every level plays a quiet boost sound.
`Chaos_TintDriftSmoke` colors new exhaust particles with the earned level.
Grounded and this effect replace each other.

You've Got Mail and Return to Sender are not ready (`Chaos_CanLaunchEffect`)
while four Warp Orbs are flying or no sender and target remain.

Silent Movie (ID 50, `silent-movie`) affects everyone. The view style carries the
pause screen's 16-color palette (`data.pauseScreenStrip`), which the world
shaders index by green level as the pause capture does.
`Chaos_UpdateAudioMix` mutes every channel but music and interface sounds, and
the XA voice; nothing is muted while paused.

Butterfingers (ID 51, `butterfingers`) lives in `RB_ChaosControls.c`. After a
usable item has been held for `CHAOS_BUTTERFINGERS_DELAY_MS`, the input rules tap
Circle until the retail fire path accepts it, so state restrictions, cooldowns
and stacks apply unchanged. As a real press would, it first detonates a bomb in
flight or launches a held shield.

Tilt Panic (ID 52, `tilt-panic`) is handled by `RB_ChaosTiltPanic.c`. One signed amount, a sine
sway faded in and out, drives both halves. The push is added to the velocity
only around the `DRIVER_FUNC_COLL_MOVED` stage, on ground and in air, and what
collision left of it is removed, because the next frame derives speed from
velocity. `Chaos_ApplyCameraRules` adds the camera roll after the retail update,
which rewrites it every frame. A mask grab instead eases the previous roll, so
none is added there.

Fresh Start (ID 32, `fresh-start`) stores per-human countdown, pending/active
flags, light history, suspension, temporary mask and camera-blend request in
`ChaosRestart`. Existing rescues finish, including descent, before local entry
into `VehStuckProc_RevEngine_Init`. Pause freezes the countdown; repeat activation
restarts it and reset releases the hold/mask.

Entry clears motion, jump requests, fire and reserves, bypassing reserve protection
without changing inventory or progress. Neutralization aligns physical heading
with visual yaw and clears drift/wobble/camera-lag offsets. Suspended karts share
`VehStuckProc_MaskGrab_SetFallPose` and use an independent mask that expires at
green/reset without renewing inventory power-ups.

Revving reads `Chaos_StartTimerForDriver`; driving re-entry uses only
`Chaos_IsWaitingForStart`, including after damage. Other drivers retain the global
timer. The requested Chaos duration does not affect the countdown or starting
boosts. `Chaos_AdvanceStartLights` groups synchronized players and calls
`DotLights_Advance` once per group for audio. `DotLights_Draw` samples the
panel position without advancing the sequence or changing the active lamp
between ticks. Rendering and HUD reservations use the
same animated `DotLights_GetBounds`, alongside Final Lap bounds.

`Chaos_ConsumeCameraBlend` requests the normal follow camera's eight-frame
damage-recovery interpolation for eye and look-at positions once at countdown
entry. Freecam and end-of-race cameras do not consume it.

Senile Mask (ID 33, `senile-mask`) dispatches false warnings only to unfinished
humans without `ACTION_DRIVING_WRONG_WAY`, leaving direction/progression untouched.
`Chaos_OverridesWrongWayWarning` replaces the retail HUD/voice paths while the
effect is active; its own paths warn only in the correct direction.
`UI_DrawWrongWay` shares blink timing, text and
viewport positioning; the Chaos HUD also supplies this path in crystal events.
`Voiceline_PlayWrongWay` shares mask choice and playback with the retail warning.
After normal voice-enable/cooldown/XA gates, Chaos repeats it with half the
track-length-plus-delay cooldown at normal voice volume. In 2P,
the first eligible human supplies the mask voice; the shared XA stream never
overlaps clips. No additional Chaos runtime state or user-volume changes are needed.

## HUD and audio

Each successful activation plays the preloaded double-gain transition swish and
starts a three-second announcement; timed effects then get 320 ms docking.
Instant notices expire without docking. Rejected requests
and redraws do neither. Race audio teardown releases level-local cached samples;
preloading avoids synchronous reads at activation.

The newest banner starts at the standard race-message baseline. Older banners
stack down in 1P and up in 2P, avoiding Final Lap. A separate right-hand table
shows at most four docked effects at 50% small-font scale, newest first. Docked
rows use UI OT slot 1 behind lap statistics; Final Lap is submitted after the HUD.
Pause freezes/hides announcements, menus hide them and all-human finish hides
them before results setup. Reset clears them.
