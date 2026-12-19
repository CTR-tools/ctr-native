#pragma once

#include <common.h>
#include <platform/config/native_config.h>

// A confirmed ordering table and every redraw of it share one decision.
// The level diagnostics can independently request a mesh on their target track.
struct SceneRenderer
{
	bool nativeLevel;
	bool nativeModels;
	bool transformWorld;
};

static inline struct SceneRenderer SceneRenderer_Select(const struct GameTracker *game, int mode,
                                                         bool meshDiagnostic, int targetLevel, bool raster)
{
	// The title keeps four player slots even when it only draws the logo.
	const bool title = (game->gameMode1 & MAIN_MENU) != 0;
	const bool native = mode == RENDERER_NATIVE;
	const bool world = native && game->numPlyrCurrGame > 0 && game->numPlyrCurrGame <= len(game->pushBuffer);
	return (struct SceneRenderer){
	    .nativeLevel = meshDiagnostic ? game->levelID == targetLevel && game->numPlyrCurrGame == 1 : world && !title,
	    .nativeModels = world || (native && title),
	    .transformWorld = world && raster && !title,
	};
}

static inline bool SceneRenderer_TransformModel(const struct SceneRenderer *renderer, const struct GameTracker *game,
                                                const struct PushBuffer *view, u32 flags)
{
	if (!renderer->transformWorld || (flags & SCREENSPACE_INSTANCE))
	{
		return false;
	}
	for (int i = 0; i < game->numPlyrCurrGame; i++)
	{
		if (view == &game->pushBuffer[i])
		{
			return true;
		}
	}
	return false;
}
