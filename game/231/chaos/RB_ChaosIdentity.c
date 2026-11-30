#include <common.h>
#include <game/Vehicle/VehPhysForce.h>
#include <custom-characters/character_resources.h>
#include <game/custom-characters/character_policy.h>
#include "RB_ChaosEffects.h"
#include "RB_ChaosIdentity.h"

enum
{
	CHAOS_TRANSFORM_DELAY_MS = 100,
	CHAOS_TRANSFORM_SMOKE_COUNT = 8,
	CHAOS_TRANSFORM_SMOKE_ICON_GROUP = 1,
	CHAOS_TRANSFORM_SMOKE_SCALE = 0x2000,
	CHAOS_TRANSFORM_SMOKE_GROWTH = 0x200,
};

void Chaos_PreloadCharacterModels(struct BigHeader *bigfile)
{
	for (int character = 0; character < GAME_CHARACTER_COUNT; character++)
	{
		struct Model *model = VehBirth_GetModelByName(GAME_CHARACTER_METADATA[character].name_Debug);
		if (model != NULL)
		{
			sdata->chaosCharacterModels[character] = model;
			continue;
		}
		u32 size;
		u8 *file = LOAD_DramFile(bigfile, BI_RACERMODELHI + character, NULL, &size, -1);
		if (file != NULL)
		{
			sdata->chaosCharacterModels[character] = (struct Model *)(file + LOAD_MODEL_FILE_HEADER_BYTES);
		}
	}
}

// Active custom characters join the retail ones as transformation targets.
static int Chaos_CustomTargetCount(void)
{
	int count = CustomCharacter_ActiveCount();
	return count < CHARACTER_SELECT_EXTRA_SLOT_CAPACITY ? count : CHARACTER_SELECT_EXTRA_SLOT_CAPACITY;
}

static const struct NativeCharacterMetadata *Chaos_CustomTarget(int index)
{
	const struct NativeCharacterMetadata *entry = NativeCharacterLibrary_GetActive((size_t)index);
	return entry != NULL && CustomCharacter_GetBaseID(entry->base) >= 0 ? entry : NULL;
}

static int Chaos_FindCustomTarget(const char *identity)
{
	for (int index = 0; index < Chaos_CustomTargetCount(); index++)
	{
		const struct NativeCharacterMetadata *entry = Chaos_CustomTarget(index);
		if (entry != NULL && strcmp(entry->identity, identity) == 0) { return index; }
	}
	return -1;
}

// Transformations use the high detail, as the retail targets do.
void Chaos_PreloadCustomCharacterModels(struct BigHeader *bigfile)
{
	for (int index = 0; index < Chaos_CustomTargetCount(); index++)
	{
		struct CustomCharacterSelection selection;
		CustomCharacter_MakeSelection(&selection, Chaos_CustomTarget(index));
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
	VehBirth_SetWheelSizeForCharacter(driver, character);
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
	const struct NativeCharacterMetadata *entry = identity->pendingCustom ? Chaos_CustomTarget(identity->pendingCharacter) : NULL;
	CustomCharacter_Select(player, entry);
	const struct CustomCharacterSelection *selection = &sdata->customCharacters[player];
	if (selection->baseID < 0)
	{
		const int character = identity->pendingCustom ? data.characterIDs[player] : identity->pendingCharacter;
		Chaos_SetCharacterModel(driver, character, sdata->chaosCharacterModels[character]);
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

struct ChaosCharacterChoice
{
	s16 character;
	bool custom;
};

// Characters racing or about to: custom drivers by identity, the others by retail ID.
static void Chaos_MarkPresentCharacters(bool *present, bool *customPresent)
{
	for (int i = 0; i < (int)len(GAME_CHARACTER_IDS); i++)
	{
		if (GAME_TRACKER->drivers[i] == NULL) { continue; }
		int custom = CustomCharacter_IsSelected(i) ? Chaos_FindCustomTarget(sdata->customCharacters[i].identity) : -1;
		if (custom >= 0) { customPresent[custom] = true; }
		else if (!CustomCharacter_IsSelected(i)) { present[GAME_CHARACTER_IDS[i]] = true; }
	}
	for (int i = 0; i < (int)len(sdata->chaosRuntime.identity); i++)
	{
		const struct ChaosIdentity *identity = &sdata->chaosRuntime.identity[i];
		if (identity->transformRemainingMS <= 0) { continue; }
		if (identity->pendingCustom) { customPresent[identity->pendingCharacter] = true; }
		else { present[identity->pendingCharacter] = true; }
	}
}

static int Chaos_CharacterChoices(struct ChaosCharacterChoice *choices)
{
	bool present[GAME_CHARACTER_COUNT] = {0};
	bool customPresent[CHARACTER_SELECT_EXTRA_SLOT_CAPACITY] = {0};
	Chaos_MarkPresentCharacters(present, customPresent);
	int count = 0;
	for (int character = 0; character < GAME_CHARACTER_COUNT; character++)
	{
		if (!present[character] && sdata->chaosCharacterModels[character] != NULL)
		{
			choices[count++] = (struct ChaosCharacterChoice){(s16)character, false};
		}
	}
	// A custom target without its own model wears its base's.
	for (int index = 0; index < Chaos_CustomTargetCount(); index++)
	{
		const struct NativeCharacterMetadata *entry = Chaos_CustomTarget(index);
		if (!customPresent[index] && entry != NULL && sdata->chaosCharacterModels[CustomCharacter_GetBaseID(entry->base)] != NULL)
		{
			choices[count++] = (struct ChaosCharacterChoice){(s16)index, true};
		}
	}
	return count;
}

void Chaos_ChangeIdentity(struct Driver *driver)
{
	struct ChaosCharacterChoice choices[GAME_CHARACTER_COUNT + CHARACTER_SELECT_EXTRA_SLOT_CAPACITY];
	int count = Chaos_CharacterChoices(choices);
	if (count == 0)
	{
		return;
	}
	const int player = driver->driverID;
	const struct ChaosCharacterChoice choice = choices[ChaosEffect_NextRandom(&sdata->chaosRng) % count];
	struct ChaosIdentity *identity = &sdata->chaosRuntime.identity[player];
	if (!identity->changed)
	{
		identity->originalCharacter = GAME_CHARACTER_IDS[player];
		identity->originalModel = driver->instSelf->model;
		identity->originalSelection = sdata->customCharacters[player];
		identity->changed = true;
	}
	const struct NativeCharacterMetadata *entry = choice.custom ? Chaos_CustomTarget(choice.character) : NULL;
	const int engine = entry != NULL ? CustomCharacter_GetEngine(entry) : GAME_CHARACTER_METADATA[choice.character].engineID;
	Chaos_SetDrivingClass(driver, engine);
	identity->pendingCharacter = choice.character;
	identity->pendingCustom = choice.custom;
	identity->transformRemainingMS = CHAOS_TRANSFORM_DELAY_MS;
	Chaos_SpawnTransformationSmoke(driver);
}

