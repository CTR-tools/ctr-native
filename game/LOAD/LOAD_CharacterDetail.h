#ifndef CTR_LOAD_CHARACTER_DETAIL_H
#define CTR_LOAD_CHARACTER_DETAIL_H

#include <common.h>
#include <race_field.h>

enum
{
	LOAD_DEFAULT_CHARACTER_COUNT = 8,
	// Pura is omitted by the solo arcade pack when P1 is a boss.
	LOAD_UNCOVERED_BASE_RACER_ID = 7,
};

// Shared by retail pack requests and custom resource resolution.
static inline int LOAD_CharacterModelDetail(int driverID, int levelLOD)
{
	const struct GameTracker *gGT = sdata->gGT;
	bool human = driverID < gGT->numPlyrCurrGame;
	// The human ghost of a Time Trial, as detailed as its player.
	if (driverID == 1 && (gGT->gameMode1 & TIME_TRIAL) != 0 && !human) { return NATIVE_CHARACTER_MODEL_HI; }
	bool extended = RaceField_UsesExtendedGrid(gGT->gameMode1, gGT->cup.cupID, g_config.extendedMultiplayer);
	bool special = (gGT->gameMode1 & ADVENTURE_BOSS) != 0 || RaceField_IsPurpleGemCupRace(gGT->gameMode1, gGT->cup.cupID);
	if (human)
	{
		if (sdata->highDetailSplitScreenLevel || (driverID == 0 && (special || extended ||
		    levelLOD == LOAD_LEVEL_LOD_1P || levelLOD == LOAD_LEVEL_LOD_RELIC || (gGT->gameMode1 & TIME_TRIAL) != 0)))
		{
			return NATIVE_CHARACTER_MODEL_HI;
		}
		if (!special && (levelLOD == LOAD_LEVEL_LOD_3P || levelLOD == LOAD_LEVEL_LOD_4P)) { return NATIVE_CHARACTER_MODEL_LOW; }
		return NATIVE_CHARACTER_MODEL_MED;
	}
	bool configured = RaceField_UsesConfiguredGrid(gGT->gameMode1, gGT->cup.cupID, gGT->numPlyrCurrGame, g_config.extendedMultiplayer);
	bool soloPack = sdata->highDetailSplitScreenLevel || extended || levelLOD != LOAD_LEVEL_LOD_2P;
	int baseID = data.characterIDs[driverID];
	bool standalone = baseID >= LOAD_DEFAULT_CHARACTER_COUNT ||
	                  (baseID == LOAD_UNCOVERED_BASE_RACER_ID && data.characterIDs[0] >= LOAD_DEFAULT_CHARACTER_COUNT);
	if (configured && soloPack && standalone) { return NATIVE_CHARACTER_MODEL_HI; }
	return NATIVE_CHARACTER_MODEL_MED;
}

static inline int LOAD_CharacterModelFile(int driverID, int levelLOD)
{
	static const int files[NATIVE_CHARACTER_MODEL_DETAILS] = {BI_RACERMODELHI, BI_RACERMODELMED, BI_RACERMODELLOW};
	return files[LOAD_CharacterModelDetail(driverID, levelLOD)];
}

#endif
