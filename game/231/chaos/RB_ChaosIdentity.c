#include <common.h>
#include <game/Vehicle/VehPhysForce.h>
#include <custom-characters/character_resources.h>
#include <game/custom-characters/character_policy.h>
#include <game/LOAD/LOAD_Roster.h>
#include "RB_ChaosEffects.h"
#include "RB_ChaosIdentity.h"

enum
{
	CHAOS_TRANSFORM_DELAY_MS = 100,
	CHAOS_TRANSFORM_SMOKE_COUNT = 8,
	CHAOS_TRANSFORM_SMOKE_ICON_GROUP = 1,
	CHAOS_TRANSFORM_SMOKE_SCALE = 0x2000,
	CHAOS_TRANSFORM_SMOKE_GROWTH = 0x200,
	// Mixed into a copy of the Chaos RNG for the target draw, so loading consumes
	// none of the effect sequence while staying reproducible.
	CHAOS_IDENTITY_DRAW_SALT = 0x1D3A7C15,
};

static const struct NativeCharacterMetadata *Chaos_TargetCustom(const struct ChaosIdentityTarget *target)
{
	return target->identity[0] != '\0' ? NativeCharacterLibrary_Find(target->identity) : NULL;
}

// Up to CHAOS_IDENTITY_TARGET_COUNT families, none of them already racing: the first
// entries of a shuffled pool, each with a random member. Retail locks do not apply.
static void Chaos_DrawIdentityTargets(void)
{
	struct ChaosIdentityTargets *targets = &sdata->chaosIdentityTargets;
	memset(targets, 0, sizeof(*targets));
	struct LOAD_Roster roster;
	LOAD_RosterPrepareAvailable(&roster, MainInit_ConfiguredDriverCount(sdata->gGT), true, false, NULL);
	u32 rng = sdata->chaosRng ^ CHAOS_IDENTITY_DRAW_SALT;
	for (int i = 0; i < roster.count && targets->count < CHAOS_IDENTITY_TARGET_COUNT; i++)
	{
		const int pick = i + (int)(ChaosEffect_NextRandom(&rng) % (u32)(roster.count - i));
		const struct LOAD_RosterEntry family = roster.entries[pick];
		roster.entries[pick] = roster.entries[i];
		const struct LOAD_RosterEntry entry =
		    LOAD_RosterMember(&family, (int)(ChaosEffect_NextRandom(&rng) % (u32)LOAD_RosterMemberCount(&family)));
		struct ChaosIdentityTarget *target = &targets->targets[targets->count++];
		target->baseID = entry.baseID;
		if (entry.custom != NULL) { snprintf(target->identity, sizeof(target->identity), "%s", entry.custom->identity); }
	}
	LOAD_RosterRelease(&roster);
}

static void Chaos_PreloadCharacterModel(struct BigHeader *bigfile, int character)
{
	if (sdata->chaosCharacterModels[character] != NULL) { return; }
	struct Model *model = VehBirth_GetModelByName(GAME_CHARACTER_METADATA[character].name_Debug);
	if (model != NULL)
	{
		sdata->chaosCharacterModels[character] = model;
		return;
	}
	u32 size;
	u8 *file = LOAD_DramFile(bigfile, BI_RACERMODELHI + character, NULL, &size, -1);
	if (file != NULL)
	{
		sdata->chaosCharacterModels[character] = (struct Model *)(file + LOAD_MODEL_FILE_HEADER_BYTES);
	}
}

// Draws the targets, then loads the retail model of each, which a custom target
// without a model of its own also wears.
void Chaos_PreloadCharacterModels(struct BigHeader *bigfile)
{
	Chaos_DrawIdentityTargets();
	for (int index = 0; index < sdata->chaosIdentityTargets.count; index++)
	{
		Chaos_PreloadCharacterModel(bigfile, sdata->chaosIdentityTargets.targets[index].baseID);
	}
}

// Transformations use the high detail, as the retail targets do.
void Chaos_PreloadCustomCharacterModels(struct BigHeader *bigfile)
{
	for (int index = 0; index < sdata->chaosIdentityTargets.count; index++)
	{
		const struct NativeCharacterMetadata *entry = Chaos_TargetCustom(&sdata->chaosIdentityTargets.targets[index]);
		if (entry == NULL) { continue; }
		struct CustomCharacterSelection selection;
		CustomCharacter_MakeSelection(&selection, entry);
		if (selection.baseID >= 0) { LOAD_PrepareCustomCharacterModel(&selection, NATIVE_CHARACTER_MODEL_HI, bigfile); }
	}
}

void Chaos_SetCharacterModel(struct Driver *driver, int character, struct Model *model)
{
	struct Instance *instance = driver->instSelf;
	GAME_CHARACTER_IDS[driver->driverID] = character;
	instance->model = model;
	memcpy(instance->name, model->name, sizeof(instance->name));
	int frames = VehFrameInst_GetNumAnimFrames(instance, instance->animIndex);
	if (frames == 0)
	{
		instance->animIndex = 0;
		frames = VehFrameInst_GetNumAnimFrames(instance, 0);
	}
	if (instance->animFrame >= frames)
	{
		instance->animFrame = VehFrameInst_GetStartFrame(instance->animIndex, frames);
	}
	driver->matrixArray = BAKED_GTE_MATRIX_NONE;
	driver->matrixIndex = 0;
	VehBirth_SetWheels(driver, Character_DriverHasWheels(driver->driverID));
}

static void Chaos_SpawnTransformationSmoke(struct Driver *driver)
{
	for (int i = 0; i < CHAOS_TRANSFORM_SMOKE_COUNT; i++)
	{
		struct Particle *particle = Particle_Init(0, GAME_TRACKER->iconGroup[CHAOS_TRANSFORM_SMOKE_ICON_GROUP], data.emSet_BurnSmoke);
		if (particle == NULL)
		{
			break;
		}
		particle->axis[PARTICLE_AXIS_SCALE_X_OR_LINE_SCALE].startVal = CHAOS_TRANSFORM_SMOKE_SCALE;
		particle->axis[PARTICLE_AXIS_SCALE_X_OR_LINE_SCALE].velocity = CHAOS_TRANSFORM_SMOKE_GROWTH;
		VehPhysForce_ScaleParticle(driver, particle);
		particle->owner.driverInst = driver->instSelf;
		particle->otIndexOffset = driver->instSelf->depthBiasNormal;
	}
}

// The driver takes the pending character's selection, so icons, voices and mask follow it.
static void Chaos_ApplyTransformation(const struct ChaosIdentity *identity, struct Driver *driver)
{
	const int player = driver->driverID;
	const struct ChaosIdentityTarget *target = &sdata->chaosIdentityTargets.targets[identity->pendingTarget];
	const struct NativeCharacterMetadata *entry = Chaos_TargetCustom(target);
	CustomCharacter_Select(player, entry);
	const struct CustomCharacterSelection *selection = &sdata->customCharacters[player];
	// A custom target that no longer resolves, as after restoring a state recorded with
	// another library, wears its base: only targets whose base model is loaded are drawn.
	if (selection->baseID < 0)
	{
		Chaos_SetCharacterModel(driver, target->baseID, sdata->chaosCharacterModels[target->baseID]);
		return;
	}
	struct Model *model = LOAD_GetCustomCharacterModel(selection, NATIVE_CHARACTER_MODEL_HI);
	Chaos_SetCharacterModel(driver, selection->baseID, model != NULL ? model : sdata->chaosCharacterModels[selection->baseID]);
}

void Chaos_RestoreIdentity(struct Driver *driver, const struct ChaosIdentity *identity)
{
	const int player = driver->driverID;
	if (player >= 0 && player < (int)len(sdata->customCharacters))
	{
		sdata->customCharacters[player] = identity->originalSelection;
	}
	Chaos_SetCharacterModel(driver, identity->originalCharacter, identity->originalModel);
}

static void Chaos_TickTransformation(struct ChaosIdentity *identity, struct Driver *driver, s32 elapsedMS)
{
	identity->transformRemainingMS -= elapsedMS;
	if (identity->transformRemainingMS <= 0)
	{
		identity->transformRemainingMS = 0;
		Chaos_ApplyTransformation(identity, driver);
	}
}

void Chaos_UpdateTransformations(struct GameTracker *gGT)
{
	struct ChaosRuntime *runtime = &sdata->chaosRuntime;
	for (int i = 0; i < (int)len(runtime->identity); i++)
	{
		struct ChaosIdentity *identity = &runtime->identity[i];
		struct Driver *driver = gGT->drivers[i];
		if (identity->transformRemainingMS > 0 && driver != NULL)
		{
			if ((driver->actionsFlagSet & ACTION_RACE_FINISHED) != 0)
			{
				identity->transformRemainingMS = 0;
			}
			else
			{
				Chaos_TickTransformation(identity, driver, gGT->elapsedTimeMS);
			}
		}
	}
}

// A target is present when a racer already has it or a transformation is about to.
static bool Chaos_TargetIsPresent(int index)
{
	const struct ChaosIdentityTarget *target = &sdata->chaosIdentityTargets.targets[index];
	const struct LOAD_RosterEntry entry = {.baseID = target->baseID, .custom = Chaos_TargetCustom(target)};
	for (int i = 0; i < (int)len(GAME_CHARACTER_IDS); i++)
	{
		if (GAME_TRACKER->drivers[i] != NULL && LOAD_RosterEntryMatchesDriver(&entry, i)) { return true; }
	}
	for (int i = 0; i < (int)len(sdata->chaosRuntime.identity); i++)
	{
		const struct ChaosIdentity *identity = &sdata->chaosRuntime.identity[i];
		if (identity->transformRemainingMS > 0 && identity->pendingTarget == index) { return true; }
	}
	return false;
}

// Targets whose model is ready: a custom target without its own model wears its base's.
static int Chaos_CharacterChoices(s16 *choices)
{
	int count = 0;
	for (int index = 0; index < sdata->chaosIdentityTargets.count; index++)
	{
		const struct ChaosIdentityTarget *target = &sdata->chaosIdentityTargets.targets[index];
		const bool installed = target->identity[0] == '\0' || Chaos_TargetCustom(target) != NULL;
		if (installed && sdata->chaosCharacterModels[target->baseID] != NULL && !Chaos_TargetIsPresent(index))
		{
			choices[count++] = (s16)index;
		}
	}
	return count;
}

void Chaos_ChangeIdentity(struct Driver *driver)
{
	s16 choices[CHAOS_IDENTITY_TARGET_COUNT];
	int count = Chaos_CharacterChoices(choices);
	if (count == 0)
	{
		return;
	}
	const int player = driver->driverID;
	const int choice = choices[ChaosEffect_NextRandom(&sdata->chaosRng) % count];
	struct ChaosIdentity *identity = &sdata->chaosRuntime.identity[player];
	if (!identity->changed)
	{
		identity->originalCharacter = GAME_CHARACTER_IDS[player];
		identity->originalModel = driver->instSelf->model;
		identity->originalSelection = sdata->customCharacters[player];
		identity->changed = true;
	}
	const struct ChaosIdentityTarget *target = &sdata->chaosIdentityTargets.targets[choice];
	const struct NativeCharacterMetadata *entry = Chaos_TargetCustom(target);
	const int engine = entry != NULL ? CustomCharacter_GetEngine(entry) : GAME_CHARACTER_METADATA[target->baseID].engineID;
	Chaos_SetDrivingClass(driver, engine);
	identity->pendingTarget = (s16)choice;
	identity->transformRemainingMS = CHAOS_TRANSFORM_DELAY_MS;
	Chaos_SpawnTransformationSmoke(driver);
}
