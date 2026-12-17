#include <platform/native_bench.h>
#include <race_field_limits.h>
#include <platform/custom-tracks/native_track_registry.h>
#include <platform/native_audio.h>
#include <platform.h>

#include <stdlib.h>
#include <string.h>

enum
{
	NATIVE_BENCH_FPS = 30,
	NATIVE_BENCH_DEFAULT_SECONDS = 180,
};

static int s_benchRedraws;
static enum NativePresentationMode s_presentation;
static bool s_benchActive;
static bool s_benchGrid16;
static bool s_benchParallelSectors;

bool NativeBench_ParallelSectors(void)
{
	return s_benchParallelSectors;
}

bool NativeBench_Grid16(void)
{
	return s_benchGrid16;
}
static const char *s_benchLevel;

bool NativeBench_SunsetGrid(void)
{
	return s_benchGrid16 && s_benchLevel && strcmp(s_benchLevel, "local:sunset-vista") == 0;
}

static bool s_benchFullDetail;
static bool s_benchLevelMesh;
static bool s_benchLevelProjection;
static bool s_benchLevelRaster;

enum NativePresentationMode NativePresentation_Mode(void)
{
	if (s_benchActive || s_presentation != NATIVE_PRESENT_ORIGINAL)
	{
		return s_presentation;
	}
	if (g_config.frameRate < NATIVE_PRESENT_ORIGINAL || g_config.frameRate > NATIVE_PRESENT_UNLOCKED)
	{
		return NATIVE_PRESENT_ORIGINAL;
	}
	return g_config.frameRate;
}

static enum NativePresentationMode NativePresentation_Parse(const char *arg, bool bench)
{
	const char *prefix = bench ? "--bench-present-" : "--play-";
	size_t length = strlen(prefix);
	if (strncmp(arg, prefix, length) != 0)
	{
		return NATIVE_PRESENT_ORIGINAL;
	}
	const char *value = arg + length;
	if (strcmp(value, "auto") == 0)
	{
		return NATIVE_PRESENT_AUTO;
	}
	if (strcmp(value, "unlocked") == 0)
	{
		return NATIVE_PRESENT_UNLOCKED;
	}
	return strcmp(value, "60") == 0 ? NATIVE_PRESENT_60 : NATIVE_PRESENT_ORIGINAL;
}

bool NativePresentation_Enabled(void)
{
	return NativePresentation_Mode() != NATIVE_PRESENT_ORIGINAL;
}

int NativeBench_Redraws(void)
{
	return s_benchRedraws;
}

static bool s_benchUnpaced;
static int s_benchLevelID;
static int s_benchRaceFrames = NATIVE_BENCH_FPS * NATIVE_BENCH_DEFAULT_SECONDS;

static const char *NativeBench_ArgValue(int argc, char **argv, const char *name)
{
	for (int i = 1; i < argc - 1; i++)
	{
		if (strcmp(argv[i], name) == 0)
		{
			return argv[i + 1];
		}
	}

	return NULL;
}

void NativeBench_ConfigureFromArgs(int argc, char **argv)
{
	const char *level = NativeBench_ArgValue(argc, argv, "--bench-level");
	const char *frames = NativeBench_ArgValue(argc, argv, "--bench-frames");

	const char *redraws = NativeBench_ArgValue(argc, argv, "--bench-redraws");
	s_benchLevel = level;
	s_benchActive = level != NULL;
	s_benchGrid16 = false;
	s_benchParallelSectors = false;
	s_benchFullDetail = false;
	s_benchLevelMesh = false;
	s_benchLevelProjection = false;
	s_benchLevelRaster = false;
	s_benchRedraws = 0;
	s_presentation = NATIVE_PRESENT_ORIGINAL;
	s_benchUnpaced = false;
	for (int i = 1; i < argc; i++)
	{
		s_presentation = NativePresentation_Parse(argv[i], s_benchActive);
		if (s_presentation != NATIVE_PRESENT_ORIGINAL)
		{
			break;
		}
	}
	if (!s_benchActive)
	{
		return;
	}
	if (redraws)
	{
		enum { MAX_BENCH_REDRAWS = 16 };
		long count = strtol(redraws, NULL, 10);
		if (count > 0 && count <= MAX_BENCH_REDRAWS)
		{
			s_benchRedraws = (int)count;
			s_presentation = NATIVE_PRESENT_ORIGINAL;
		}
	}
	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--bench-parallel-sectors") == 0)
		{
			s_benchParallelSectors = true;
		}
		if (strcmp(argv[i], "--bench-grid16") == 0)
		{
			NativeConfig_DisableSave();
			s_benchGrid16 = true;
			g_config.raceKartCount = RACE_FIELD_CONFIG_MAX_RACERS;
			g_config.botSelectionMode = BOT_SELECTION_RANDOM_ALL;
		}
		if (strcmp(argv[i], "--bench-full-detail") == 0)
		{
			s_benchFullDetail = true;
		}
		if (strcmp(argv[i], "--bench-level-mesh") == 0)
		{
			s_benchLevelMesh = true;
		}
		if (strcmp(argv[i], "--bench-level-projection") == 0)
		{
			s_benchLevelProjection = true;
		}
		if (strcmp(argv[i], "--bench-level-raster") == 0)
		{
			s_benchLevelRaster = true;
		}
		if (strcmp(argv[i], "--bench-no-vsync") == 0)
		{
			NativeConfig_DisableSave();
			g_config.vsync = false;
		}
		if (!s_benchUnpaced && strcmp(argv[i], "--bench-unpaced") == 0)
		{
			s_presentation = NATIVE_PRESENT_ORIGINAL;
			s_benchUnpaced = true;
		}
	}
	if (frames != NULL && atoi(frames) > 0)
	{
		s_benchRaceFrames = atoi(frames);
	}
}

void NativeBench_StartTiming(void)
{
	if (s_benchUnpaced)
	{
		Platform_RequestUnpacedVBlanks();
		// Voice availability affects audio RNG even when the host cannot drain PCM in time.
		NativeAudio_SetDeterministicRenderMode(1);
	}
}

bool NativeBench_ResolveLevel(const struct NativeTrackRegistry *registry)
{
	if (!s_benchActive)
	{
		return true;
	}
	char *end;
	long id = strtol(s_benchLevel, &end, 10);
	if (end != s_benchLevel && *end == '\0' && id >= 0 && id <= NATIVE_TRACK_CUSTOM_ID_MAX)
	{
		s_benchLevelID = (int)id;
		return true;
	}
	return NativeTrackRegistry_Find(registry, s_benchLevel, &s_benchLevelID) != 0;
}

bool NativeBench_LevelMesh(void)
{
	return s_benchLevelMesh || s_benchLevelProjection || s_benchLevelRaster;
}

bool NativeBench_LevelRaster(void)
{
	return s_benchLevelRaster;
}

bool NativeBench_LevelProjection(void)
{
	return s_benchLevelProjection;
}

bool NativeBench_FullDetail(void)
{
	return s_benchFullDetail;
}

bool NativeBench_Active(void)
{
	return s_benchActive;
}

bool NativeBench_Unpaced(void)
{
	return s_benchUnpaced;
}

int NativeBench_LevelID(void)
{
	return s_benchLevelID;
}

int NativeBench_RaceFrames(void)
{
	return s_benchRaceFrames;
}

void NativeBench_Finish(void)
{
	// The platform's atexit handler closes the perf report.
	exit(0);
}
