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
	const bool native = mode == RENDERER_NATIVE && game->numPlyrCurrGame == 1;
	return (struct SceneRenderer){
	    .nativeLevel = meshDiagnostic ? game->levelID == targetLevel : native,
	    .nativeModels = native || (mode == RENDERER_NATIVE && title),
	    .transformWorld = native && raster && !title,
	};
}

static inline bool SceneRenderer_TransformModel(const struct SceneRenderer *renderer, const struct GameTracker *game,
                                                const struct PushBuffer *view, u32 flags)
{
	return renderer->transformWorld && view == &game->pushBuffer[0] && !(flags & SCREENSPACE_INSTANCE);
}
