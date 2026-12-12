#ifndef CTR_PODIUM_H
#define CTR_PODIUM_H

#include <stdbool.h>

struct GameTracker;
struct Model;

enum PodiumRank
{
	PODIUM_RANK_FIRST = 0,
	PODIUM_RANK_SECOND = 1,
	PODIUM_RANK_THIRD = 2,
	PODIUM_RANK_COUNT,
};

// The winner always celebrates. A co-op team that won the round shares the winner's
// celebration with the racer on the second step.
bool Podium_RankCelebrates(const struct GameTracker *gGT, int rank);
// Dance model ID standing on a rank, or 0 when nobody does.
int Podium_RankModelID(const struct GameTracker *gGT, int rank);
// Model loaded for a rank's podium scene, or NULL.
struct Model *Podium_RankModel(int rank);
static inline int AdventureAward_Offset(int index, int count)
{
	enum { HALF_SPACING = 48 };
	return (2 * index + 1 - count) * HALF_SPACING;
}

void CS_Podium_PlayAwardVoice(int model);

#endif
