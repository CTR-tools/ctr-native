#define SDL_MAIN_HANDLED

#include "platform/native_build_info.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <io.h>
#include "platform/native_win32.h"
#else
#include <unistd.h>
#endif

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#define _EnterCriticalSection(x)
#define EnterCriticalSection(x)
#define ExitCriticalSection()

#include "platform/native_assets.h"
#include "platform/native_audio.h"
#include "platform/config/native_controls.h"
#include "platform/config/native_profile.h"
#include "platform/native_log.h"
#include "platform/native_memory.h"
#include "platform/native_memtrack.h"
#include "platform/native_bench.h"
#include "platform/native_perf.h"
#include "platform/custom-tracks/native_track_preview.h"
#include "platform/native_renderer.h"
#include "platform/native_replay_scheduler.h"
#include "platform/native_savestate.h"

#include <platform.h>

#include "game/game_unity.h"

#include "game/zGlobal_RDATA.c"
#include "game/zGlobal_DATA.c"
#include "game/zGlobal_SDATA.c"
#include "game/widescreen.c"


#undef RECT

#include "platform/native_disc_image.c"
#include "platform/text/native_language_disc.c"
#include "platform/native_assets.c"
#include "platform/text/native_text_catalog.c"
#include "platform/text/native_text_runtime.c"
#include "platform/text/native_text_export.c"
#include "platform/custom-tracks/native_track_registry.c"
#include "platform/custom-tracks/native_track_library.c"
#include "platform/custom-tracks/native_track_file.c"
#include "platform/custom-tracks/native_track_validate.c"
#include "platform/custom-characters/native_character_model.c"
#include "platform/graphics/native_vram_extension.c"
#include "platform/custom-characters/native_character_textures.c"
#include "platform/custom-characters/native_character_library.c"
#include "platform/custom-characters/native_character_import.c"
#include "platform/custom-tracks/import/folder/track_folder_import.c"
#include "platform/custom-content/native_content_import.c"
#include "platform/custom-tracks/native_track_records.c"
#include "platform/native_id_files.c"
#include "platform/custom-cups/native_custom_cup_storage.c"
#include "platform/adventure-rules/native_adventure_rules_toml.c"
#include "platform/adventure-rules/native_adventure_rules_storage.c"
#include "platform/adventure-rules/native_adventure_library.c"
#include "platform/custom-tracks/native_track_preview.c"
#include "platform/custom-tracks/native_track_map.c"
#include "platform/custom-tracks/native_track_minimap.c"
CTR_STATIC_ASSERT((int)SCRAPBOOK < NATIVE_TRACK_CUSTOM_ID_BASE);
#include "platform/chaos/native_chaos_ipc.c"
#include "platform/native_audio.c"
#include "platform/native_memory.c"
#include "platform/native_checkpoint.c"
#include "platform/native_checkpoint_file.c"
#include "platform/native_cd.c"
#include "platform/native_gpu_links.c"
#include "platform/graphics/native_text_vertices.c"
#include "platform/native_gpu.c"
#include "platform/native_gte_core.c"
#include "platform/native_pgxp.c"
#include "platform/native_input.c"
#include "platform/text/native_text_edit.c"
#include "platform/native_inline_c.c"
#include "platform/native_libapi.c"
#include "platform/native_libetc.c"
#include "platform/native_libgte.c"
#include "platform/native_libgpu.c"
#include "platform/native_libpad.c"
#include "platform/native_libspu.c"
#include "platform/native_log.c"
#include "platform/native_memcard.c"
#include "platform/native_memcard_adapter.c"
#include "platform/native_memtrack.c"
#include "platform/native_bench.c"
#include "platform/native_tick_trace.c"
#include "platform/native_perf.c"
#include "platform/native_platform.c"
#include "platform/graphics/native_scene.c"
#include "platform/native_task.c"
#include "platform/native_replay_scheduler.c"
#include "platform/native_renderer.c"
#include "platform/native_savestate.c"
#include "platform/native_state.c"
#include "platform/native_str.c"

#ifndef CC
#if defined(__GNUC__)
#if _WIN32
#ifndef __clang__
#define CC "MINGW-GCC"
#else
#define CC "MINGW-CLANG"
#endif
#else
#ifndef __clang__
#define CC "GCC"
#else
#define CC "CLANG"
#endif
#endif
#elif defined(_MSC_VER)
#define CC "MSVC"
#else
#define CC "Unknown"
#endif
#endif

static int NativeConsole_ShouldPauseOnError(void)
{
#if defined(_WIN32)
	DWORD consoleProcesses[2];
	DWORD consoleProcessCount;

	if (GetConsoleWindow() == NULL)
		return 0;

	consoleProcessCount = GetConsoleProcessList(consoleProcesses, (DWORD)(sizeof(consoleProcesses) / sizeof(consoleProcesses[0])));
	return (consoleProcessCount == 1) && (consoleProcesses[0] == GetCurrentProcessId());
#else
	return 0;
#endif
}

static s32 NativeConsole_Return(const u32 result)
{
	if ((result != 0) && NativeConsole_ShouldPauseOnError())
	{
		fflush(stdout);
		fflush(stderr);
		fprintf(stderr, "\n" NATIVE_LOG_PREFIX "Press Enter to close this window...");
		fflush(stderr);

		while (getchar() != '\n' && !feof(stdin))
		{
		}
	}

	return (s32)result;
}

// TODO(aalhendi): just make an argparser?
static int NativeArg_IsVersion(const char *arg)
{
	return (arg != NULL) && ((strcmp(arg, "--version") == 0) || (strcmp(arg, "-v") == 0));
}


int main(int argc, char *argv[])
{
	for (int argIndex = 1; argIndex < argc; argIndex++)
	{
		if (NativeArg_IsVersion(argv[argIndex]))
		{
			printf("Crash Team Racing Expanded %s (%s)\n", NativeBuildInfo_GetVersion(), NativeBuildInfo_GetBuildId());
			return 0;
		}
	}

	if (!NativeTrackPreview_ParseCaptureArgs(argc, argv))
	{
		fprintf(stderr, NATIVE_LOG_PREFIX NATIVE_TRACK_PREVIEW_CAPTURE_ARG " needs a track folder\n");
		return NativeConsole_Return(1);
	}
	const bool capturingPreview = NativeTrackPreview_CaptureDirectory() != NULL;

	printf(NATIVE_LOG_PREFIX "Starting...\n");
	fflush(stdout);

	const char *sdlBasePath = SDL_GetBasePath();
	printf(NATIVE_LOG_PREFIX "SDL base path: %s\n", sdlBasePath ? sdlBasePath : "(null)");
	fflush(stdout);

	if (!NativeAssets_Init(sdlBasePath))
	{
		fprintf(stderr, NATIVE_LOG_PREFIX "Failed to initialize asset paths.\n");
		return NativeConsole_Return(1);
	}

	printf(NATIVE_LOG_PREFIX "Version: %s (%s)\n", NativeBuildInfo_GetVersion(), NativeBuildInfo_GetBuildId());
	printf(NATIVE_LOG_PREFIX "Built with: " CC "\n");
	printf(NATIVE_LOG_PREFIX "Base: %s\n", NativeAssets_GetBaseDir());
	printf(NATIVE_LOG_PREFIX "Assets: %s\n", NativeAssets_GetAssetDir());
	fflush(stdout);

	if (chdir(NativeAssets_GetBaseDir()) != 0)
	{
		fprintf(stderr, NATIVE_LOG_PREFIX "Failed to enter base directory: %s\n", NativeAssets_GetBaseDir());
		return NativeConsole_Return(1);
	}

	if (!NativeAssets_Validate())
	{
		return NativeConsole_Return(1);
	}

	NativeTextRuntime_DiscoverLanguages();
	NativeProfile_LoadStartup();
	if (!NativeLanguageDisc_HasAnyText())
	{
		g_config.retailTextPriority = RETAIL_TEXT_PRIORITY_EXPANDED;
	}
	NativeControls_Init();

#if defined(CTR_INTERNAL)
	if (NativeReplayScheduler_PrepareReportFromArgs(argc, argv) != 0)
	{
		return NativeConsole_Return(1);
	}
#endif

	NativeBench_ConfigureFromArgs(argc, argv);
	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--native-renderer") == 0)
		{
			g_config.requestedRenderer = RENDERER_NATIVE;
			NativeConfig_DisableSave();
			Platform_Log("Native renderer trial, config.ini saving disabled for this session.\n");
		}
	}
	NativeConfig_BeginRenderFrame();
	if (capturingPreview)
	{
		// These stay in memory: a helper never saves settings.
		g_config.skipIntro = true;
		g_config.fullscreen = false;
		g_config.aspectRatio = 0;
		NativeConfig_DisableSave();
		if (!NativeTrackPreview_Acquiring())
		{
			g_config.vsync = false;
			g_config.renderScale = 0;
			NativeRenderer_RequestHiddenWindow();
			Platform_RequestUnpacedVBlanks();
		}
		SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
		SDL_SetHintWithPriority(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "0", SDL_HINT_OVERRIDE);
		// Its own title keeps it off the running game's log file.
		Platform_Init("Crash Team Racing Expanded Capture", NATIVE_TRACK_PREVIEW_WIDTH, NATIVE_TRACK_PREVIEW_HEIGHT);
	}
	else
	{
		NativeAudio_BeginOpenDevice();
		// The preload worker has exclusive use of the disc cursors during platform setup.
		NativeAudio_BeginVoicePreload();
		Platform_Init("Crash Team Racing Expanded", 800, 600);
		NativeAudio_FinishVoicePreload();
	}

#if defined(CTR_INTERNAL)
	NativeBench_StartTiming();
	if (!NativeTickTrace_Open(argc, argv) || NativePerf_ConfigureFromArgs(argc, argv) != 0)
	{
		Platform_LogFlush();
		Platform_Shutdown();
		return NativeConsole_Return(1);
	}
#endif

	Platform_InitScratchpad();
	Platform_RepairResidentPointers(0);
	Chaos_Init(SDL_rand_bits());

#if defined(CTR_INTERNAL)
	if (NativeReplayScheduler_ConfigureFromArgs(argc, argv) != 0)
	{
		Platform_LogFlush();
		Platform_Shutdown();
		return NativeConsole_Return(1);
	}
#else
	(void)argc;
	(void)argv;
#endif

	char trackDirectory[1024];
	int trackPathLength = snprintf(trackDirectory, sizeof(trackDirectory), "%s/tracks", NativeAssets_GetAssetDir());
	if (trackPathLength >= 0 && (size_t)trackPathLength < sizeof(trackDirectory))
	{
		SDL_PathInfo trackPathInfo;
		if (SDL_GetPathInfo(trackDirectory, &trackPathInfo))
		{
			struct NativeTrackScanResult trackScan;
			if (trackPathInfo.type == SDL_PATHTYPE_DIRECTORY && NativeTrackLibrary_Refresh(trackDirectory, &trackScan))
			{
				printf("[Custom Tracks] Found %zu tracks; %zu rejected.\n", trackScan.installed, trackScan.rejected);
			}
			else
			{
				fprintf(stderr, "[Custom Tracks] Could not scan %s.\n", trackDirectory);
			}
		}
	}
	else
	{
		fprintf(stderr, "[Custom Tracks] Asset path is too long.\n");
	}

	if (!NativeBench_ResolveLevel(NativeTrackLibrary_Current()))
	{
		fprintf(stderr, "[Bench] Unknown --bench-level ID or track identity.\n");
		NativeTrackLibrary_Shutdown();
		Platform_Shutdown();
		return NativeConsole_Return(1);
	}
	NativeCharacterLibrary_RefreshAssets();
	atexit(SceneRedraw_Shutdown);
	const int result = CTR_Main();

	NativeTrackLibrary_Shutdown();
	NativeCharacterLibrary_Shutdown();
	LOAD_ResetCharacterIcons();
	Platform_Shutdown();
	return NativeConsole_Return(result);
}
