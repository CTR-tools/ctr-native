#include "VehCommon.h"

enum
{
	VEH_BIRTH_WHEEL_SIZE = 0xccc,
	VEH_BIRTH_KART_SCALE_NORMAL = 1,
	VEH_BIRTH_RESERVED_0x412_INITIAL = 0x600,
	VEH_BIRTH_STEERING_FRAMES_RESET = 10000,
	VEH_BIRTH_QUIP_NONE = -1,
};

void VehBirth_SetWheelSizeForCharacter(struct Driver *driver, int character)
{
	driver->wheelSize = character == NITROS_OXIDE ? 0 : VEH_BIRTH_WHEEL_SIZE;
}

void VehBirth_SetTireAppearance(struct Driver *driver)
{
	driver->wheelSprites = ICONGROUP_GETICONS(GAME_TRACKER->iconGroup[0]);
	driver->wheelSize = VEH_BIRTH_WHEEL_SIZE;
	driver->tireColor = DRIVER_TIRE_COLOR_DEFAULT;
}

void VehBirth_TireSprites(struct Thread *t)
{
	struct Driver *d = t->object;
	struct GameTracker *battleGameTracker;
	int battleTeamID;
	int battleLifeLimit;
	int driverID = d->driverID;

	VehBirth_SetTireAppearance(d);
	d->kartScale = VEH_BIRTH_KART_SCALE_NORMAL;

	// Menu birth keeps the default wheels until the selected character is shown.
	if (GAME_TRACKER->levelID != MAIN_MENU_LEVEL)
	{
		VehBirth_SetWheelSizeForCharacter(d, GAME_CHARACTER_IDS[driverID]);
	}
	d->tireColorCycleTimer = DRIVER_TIRE_COLOR_TIMER_INITIAL;
	d->heldItemID = HELD_ITEM_NONE;

	d->engineSoundMode = ENGINE_SOUND_DYNAMIC;

	d->AxisAngle1_normalVec.y = FP_ONE;
	d->AxisAngle2_normalVec.y = FP_ONE;
	d->reserved_0x412 = VEH_BIRTH_RESERVED_0x412_INITIAL;
	d->numFramesSpentSteering = VEH_BIRTH_STEERING_FRAMES_RESET;

	d->terrainMeta1 = VehAfterColl_GetTerrain(TERRAIN_NONE);

	battleGameTracker = GAME_TRACKER;
	battleTeamID = d->driverID;
	battleLifeLimit = battleGameTracker->battleLifeLimit;
	d->BattleHUD.teamID = battleTeamID;
	d->quip1 = VEH_BIRTH_QUIP_NONE;
	d->quip3 = VEH_BIRTH_QUIP_NONE;
	d->BattleHUD.numLives = battleLifeLimit;
}
