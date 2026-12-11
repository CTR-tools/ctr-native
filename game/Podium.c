#include <common.h>
#include <game/Podium.h>
#include <game/custom-characters/character_podium.h>

bool Podium_RankCelebrates(const struct GameTracker *gGT, int rank)
{
	return rank == PODIUM_RANK_FIRST || (rank == PODIUM_RANK_SECOND && gGT->podium_secondPlaceCelebrates);
}

int Podium_RankModelID(const struct GameTracker *gGT, int rank)
{
	return rank >= 0 && rank < PODIUM_RANK_COUNT ? (&gGT->podium_modelIndex_First)[rank] : 0;
}

struct Model *Podium_RankModel(int rank)
{
	return rank >= 0 && rank < PODIUM_RANK_COUNT ? (&data.podiumModel_firstPlace)[rank] : NULL;
}

void Podium_InitModels(struct GameTracker *gGT)
{
	gGT->podium_modelIndex_First = 0;
	gGT->podium_modelIndex_Second = 0;
	gGT->podium_modelIndex_Third = 0;
	gGT->podium_modelIndex_tawna = STATIC_TAWNA1;
	CustomCharacter_ClearPodium();

	// This is the last point where the finishing order is still readable: by the time
	// the podium overlay runs the racers have been replaced by the hub's single player.
	gGT->podium_secondPlaceCelebrates = MainGameEnd_PodiumSharesWin(gGT);

	for (int i = 0; i < (int)len(gGT->drivers); i++)
	{
		struct Driver *driver = gGT->drivers[i];

		if (driver == NULL)
		{
			continue;
		}

		s16 rank = driver->driverRank;

		switch (rank)
		{
		case PODIUM_RANK_FIRST:
		case PODIUM_RANK_SECOND:
		case PODIUM_RANK_THIRD:
		{
			u8 characterID = data.characterIDs[driver->driverID];
			u8 modelIndex = characterID + STATIC_CRASHDANCE;
			switch (rank)
			{
			case PODIUM_RANK_FIRST:
				gGT->podium_modelIndex_First = modelIndex;
				break;
			case PODIUM_RANK_SECOND:
				gGT->podium_modelIndex_Second = modelIndex;
				break;
			case PODIUM_RANK_THIRD:
				gGT->podium_modelIndex_Third = modelIndex;
				break;
			}
			CustomCharacter_CapturePodium(rank, driver->driverID);

			if (rank != PODIUM_RANK_FIRST)
			{
				break;
			}

			switch (characterID)
			{
			case CRASH_BANDICOOT:
			case COCO_BANDICOOT:
				gGT->podium_modelIndex_tawna = STATIC_TAWNA2;
				break;

			case POLAR:
			case PURA:
				gGT->podium_modelIndex_tawna = STATIC_TAWNA3;
				break;

			case NEO_CORTEX:
			case N_GIN:
				gGT->podium_modelIndex_tawna = STATIC_TAWNA4;
				break;

			default:
				gGT->podium_modelIndex_tawna = STATIC_TAWNA1;
				break;
			}
			break;
		}

		default:
			break;
		}
	}
}
