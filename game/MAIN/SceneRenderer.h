#pragma once

#include <common.h>
#include <platform/config/native_config.h>

// A confirmed ordering table and every redraw of it share one decision.
struct SceneRenderer
{
	bool nativeWorld;
	bool nativeModels;
};

static inline struct SceneRenderer SceneRenderer_Select(const struct GameTracker *game, int mode)
{
	// The title keeps four player slots even when it only draws the logo.
	const bool title = (game->gameMode1 & MAIN_MENU) != 0;
	const bool native = mode == RENDERER_NATIVE;
	const bool world = native && game->numPlyrCurrGame > 0 && game->numPlyrCurrGame <= len(game->pushBuffer);
	return (struct SceneRenderer){
	    .nativeWorld = world && !title,
	    .nativeModels = world || (native && title),
	};
}

static inline bool SceneRenderer_DepthModel(const struct SceneRenderer *renderer, const struct GameTracker *game,
                                                const struct PushBuffer *view, u32 flags)
{
	if (!renderer->nativeModels || (flags & SCREENSPACE_INSTANCE))
	{
		return false;
	}
	for (int i = 0; i < game->numPlyrCurrGame && i < (int)len(game->pushBuffer); i++)
	{
		if (view == &game->pushBuffer[i])
		{
			return true;
		}
	}
	return false;
}
