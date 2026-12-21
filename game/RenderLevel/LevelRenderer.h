#ifndef CTR_LEVEL_RENDERER_H
#define CTR_LEVEL_RENDERER_H

#include <common.h>

struct LevelView
{
	struct GameTracker *game;
	struct Level *level;
	struct mesh_info *mesh;
	int players;
	bool highDetail;
	const int *extendedFaces;
};

struct LevelRenderer
{
	// Prepare the entire set of views without emitting commands. On failure
	// the backend owns cleanup of any partial allocation.
	bool (*prepare)(const struct LevelView *view);
	void (*draw)(const struct LevelView *view);
	void (*release)(void);
};

struct LevelRenderRoute
{
	const struct LevelRenderer *requested;
	const struct LevelRenderer *active;
	uintptr_t level, mesh;
	int players;
	bool highDetail;
};

static inline void LevelRenderRoute_Reset(struct LevelRenderRoute *route)
{
	if (route->active && route->active->release)
	{
		route->active->release();
	}
	*route = (struct LevelRenderRoute){0};
}

// Only confirmed views establish identity. Samples can use temporary meshes.
static inline void LevelRenderRoute_Begin(struct LevelRenderRoute *route, const struct LevelView *view,
                                          const struct LevelRenderer *requested, const struct LevelRenderer *classic)
{
	if (route->active && route->requested == requested && route->level == (uintptr_t)view->level && route->mesh == (uintptr_t)view->mesh &&
	    route->players == view->players && route->highDetail == view->highDetail)
	{
		return;
	}
	LevelRenderRoute_Reset(route);
	route->requested = requested;
	route->level = (uintptr_t)view->level;
	route->mesh = (uintptr_t)view->mesh;
	route->players = view->players;
	route->highDetail = view->highDetail;
	route->active = requested && (!requested->prepare || requested->prepare(view)) ? requested : classic;
}

static inline bool LevelRenderRoute_CanSample(const struct LevelRenderRoute *route, const struct Level *level,
                                              const struct mesh_info *original, int players)
{
	return route->active && route->level == (uintptr_t)level && route->mesh == (uintptr_t)original && route->players == players;
}

#endif
