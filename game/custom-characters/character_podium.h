#ifndef CTR_CHARACTER_PODIUM_H
#define CTR_CHARACTER_PODIUM_H

#include <character_defaults.h>
#include <game/Podium.h>
#include <platform/custom-characters/native_character_library.h>
#include <string.h>

// Podium_InitModels snapshots each rank's custom selection while finishing ranks
// are still readable; the hub replaces the racers before the podium loads.
static inline void CustomCharacter_ClearPodium(void)
{
	memset(sdata->customPodium, 0, sizeof(sdata->customPodium));
}

static inline void CustomCharacter_CapturePodium(int rank, int driverID)
{
	if (rank >= 0 && rank < PODIUM_RANK_COUNT && CustomCharacter_IsSelected(driverID))
	{
		sdata->customPodium[rank] = sdata->customCharacters[driverID];
	}
}

// Model file for a rank in a hub VRAM variant: the pose for that variant, then the
// other variant's, with a missing loss pose using the win pose, then the HI model.
// pose reports whether a podium pose was found. NULL keeps the retail dance.
static inline const char *CustomCharacter_PodiumModelPath(int rank, bool celebrates, int variant, bool *pose)
{
	enum { PODIUM_VARIANTS = 2 };
	*pose = false;
	if (rank < 0 || rank >= PODIUM_RANK_COUNT || sdata->customPodium[rank].identity[0] == '\0') { return NULL; }
	const struct CustomCharacterSelection *selection = &sdata->customPodium[rank];
	const int poses[] = {celebrates ? NATIVE_CHARACTER_MODEL_PODIUM_WIN : NATIVE_CHARACTER_MODEL_PODIUM_LOSE, NATIVE_CHARACTER_MODEL_PODIUM_WIN};
	for (size_t i = 0; i < len(poses); i++)
	{
		for (int step = 0; step < PODIUM_VARIANTS; step++)
		{
			const char *path = selection->modelPaths[poses[i] + (variant + step) % PODIUM_VARIANTS];
			if (path[0] != '\0')
			{
				*pose = true;
				return path;
			}
		}
	}
	const char *hi = selection->modelPaths[NATIVE_CHARACTER_MODEL_HI];
	return hi[0] != '\0' ? hi : NULL;
}

#endif
