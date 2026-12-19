#ifndef NATIVE_CONFIG_H
#define NATIVE_CONFIG_H

#include <stdbool.h>

enum NativePresentationMode
{
	NATIVE_PRESENT_ORIGINAL,
	NATIVE_PRESENT_60,
	NATIVE_PRESENT_AUTO,
	NATIVE_PRESENT_UNLOCKED,
};

typedef struct {
    const char *name;
    int value;
    int lngKey; // display text; name remains the stable INI representation
} ConfigEnumValue;

typedef struct {
    int textLanguage;
    int voiceLanguage;
    int retailTextPriority;
    bool skipIntro;             // false = off (default), true = skip all intros
    bool rememberCamera;
    int loadingScreen;          // LOADING_SCREEN_VANILLA, NO_TEXT, or FADE
    int menuAnimationSpeed;     // MENU_ANIMATION_SPEED_VANILLA (default), FAST, EXTRA_FAST, or INSTANT
    bool skipPodiumCeremonies;  // false = off (default), true = automatically leave post-event podiums
    bool showReservesMeter;     // true = show the in-game reserves meter (default = false)
    bool allowOxideStationMultiplayer; // false = retail 1P-only restriction, true = allow multiplayer
    bool allowRaceTracksInBattle; // false = battle arenas only, true = select race tracks in battle mode
    bool extendedMultiplayer; // allow 3P/4P Arcade races and the configured field in multiplayer
    int raceKartCount;          // total requested karts, including players
    int botSelectionMode;         // BOT_SELECTION_PREDETERMINED (default), RANDOM_UNLOCKED, or RANDOM_ALL
    bool skipHints;             // false = off (default), true = skip all mask hints in adventure mode
    int bossCutscenes;          // BOSS_CUTSCENES_UNSKIPPABLE (default), SKIPPABLE, or SKIP
    bool expandedAdventureOptions; // expose the additional new-Adventure choices
    bool extraDifficultyLevels; // offer Super Hard and Ultra Hard in Arcade
    bool engineSelection;       // allow players to choose their driving class
    bool expandedModes;         // offer custom cups, more Arcade event types, and Chaos outside Adventure
    int speedMultiplier;        // percent, 10%..200%, 100 = 1.0x (default)
    int gravityMultiplier;      // percent, 10%..300%, 100 = 1.0x (default)
    int turnMultiplier;         // percent, 10%..400%, 100 = 1.0x (default)
    int jumpMultiplier;         // percent, 10%..300%, 100 = 1.0x (default)
    int reserveMultiplier;      // percent, 0%..400%,  100 = 1.0x (default)
    bool unlockAllCharacters;   // false = off (normal unlock logic), true = all characters already unlocked
    bool unlockNitrosOxide;     // false = off, true = Nitros Oxide is selectable
    bool unlockCupDifficulties; // false = normal cup progression, true = all available cup difficulties unlocked
    bool unlockTurboTrack;      // false = normal progression, true = unlock Turbo Track
    bool unlockAllBattleArenas;  // false = normal progression, true = unlock all battle arenas
    bool unlockAllGates;        // false = off, true = all adventure mode wood doors open without keys
    bool unlockAllPortals;      // false = off, true = all warp pads and boss garages unlocked
    bool increaseDrawDistance;  // false = off (default), true = render NATIVE_DRAW_DISTANCE_SCALE x farther (platform/graphics/native_draw_distance.h)
    bool livePauseBackground;   // render the paused scene instead of a captured image
    bool disableSplitScreenLod; // false = off (default), true = use full-detail split-screen assets and effects
    bool fullscreen;            // false = windowed, true = borderless fullscreen
    bool vsync;                 // false = off (default), true = synchronize presentation to the display
    int frameRate;              // NativePresentationMode, defaults to original timing
    int aspectRatio;            // 0 = 4:3 (default), 1 = 16:9, 2 = 16:10, 3 = 21:10
    bool dithering;             // true = dithering enabled (default), false = disabled
    int renderScale;            // 1 = original, 2/3/4 = fixed multiples, 0 = native window
    bool smoothScaling;         // true = linear filtering for direct presentation
    bool fxaa;                  // Apply FXAA to the scene before drawing the UI.
    bool textureFiltering;      // true = bilinear PSX texture sampling
    bool anisotropicFiltering;  // true = hardware anisotropy up to 16x
    int requestedRenderer;      // Menu and persisted NativeRendererMode
    int renderer;               // Fixed for the entire frame, including redraws
    bool saveAnywhere;          // false = off (default), true = save anywhere in adventure mode by pressing select or from the pause menu
    int missileSpeedMultiplier; // percent, 20%..500%, 100 = 1.0x (default)
    int audioFxVolume;          // 0..255
    int audioMusicVolume;       // 0..255
    int audioVoiceVolume;       // 0..255
    bool audioStereo;           // true = stereo (default), false = mono
    bool audioSaved;            // config.ini holds explicit audio values; otherwise the memory card's apply
    int bombSpeedMultiplier;    // percent, 20%..300%, 100 = 1.0x (default)
    int warpballSpeedMultiplier; // percent, 20%..300%, 100 = 1.0x (default)
    int bombExplosionRadiusMultiplier; // percent, 50%..600%, 100 = 1.0x (default)
    int tntExplosionRadiusMultiplier;  // percent, 50%..600%, 100 = 1.0x (default)
    int maskMode;               // MASK_MODE_NORMAL=0(default), RANDOM=1, INVERTED=2, ALL_UKA=3, ALL_AKU=4
    bool maskProtectsFromDamage; // true (default) = immune to damage while mask is active, false = can take damage through mask
    bool maskDamagesOthers;      // true (default) = mask damages drivers on contact, false = no damage
    bool maskPersistsAfterOOB;   // false (default) = mask is consumed on OOB, true = mask continues after OOB
    int maskDurationMultiplier;  // percent, 20%..250%, 100 = 1.0x (default)
    int maskExtraSpeedMultiplier; // percent, 0%..300%, 100 = 1.0x (default)
    int clockDurationMultiplier;  // percent, 20%..250%, 100 = 1.0x (default)
    bool allowWeaponsDuringClock; // false (default) = clock blocks weapon usage, true = weapons work during clock
    bool autoEndRaceWhenOthersFinish; // false = off (vanilla behavior), true = end race when all other racers have finished
    bool developerHacksEnabled; // false = off (default), true = enable developer hacks menu/options
    bool omniController; // false = off (default), true = mirror port 1 input to all controller slots
    bool oneLapRaces; // false = off (default), true = force every race to a single lap, whatever the mode or menu allows
    bool towPlayer2; // false = off (default), true = hold the Adventure co-op partner kart behind the lead racer; select toggles the tow
    bool quickRace; // false = off (default), true = R3 in the main menu starts a 1P arcade race in Crash Cove as Crash
    bool chaosQuickRace; // Start on a Chaos effect during creation launches a focused Adventure test race
    bool skipStartCountdown; // false = off (default), true = skip the traffic light countdown and the start-line fly-in
    bool endRaceWithL3; // false = off (default), true = L3 in-race ends the race on the placings the field is standing on
    bool winRaceWithR3; // false = off (default), true = R3 in-race wins the race or crystal challenge
} NativeConfig;

enum
{
    LOADING_SCREEN_VANILLA,
    LOADING_SCREEN_NO_TEXT,
    LOADING_SCREEN_FADE,
};

enum
{
    MENU_ANIMATION_SPEED_VANILLA,
    MENU_ANIMATION_SPEED_FAST,       // 200% of vanilla
    MENU_ANIMATION_SPEED_EXTRA_FAST, // 400% of vanilla
    MENU_ANIMATION_SPEED_INSTANT,    // menu transitions are turned off
};

enum
{
    RETAIL_TEXT_PRIORITY_EXPANDED,
    RETAIL_TEXT_PRIORITY_ISO_EU,
};

enum
{
    MASK_MODE_NORMAL = 0,
    MASK_MODE_RANDOM = 1,
    MASK_MODE_INVERTED = 2,
    MASK_MODE_ALL_UKA = 3,
    MASK_MODE_ALL_AKU = 4,
};

enum
{
    BOT_SELECTION_PREDETERMINED = 0,
    BOT_SELECTION_RANDOM_UNLOCKED = 1,
    BOT_SELECTION_RANDOM_ALL = 2,
};

enum
{
    BOSS_CUTSCENES_UNSKIPPABLE = 0,
    BOSS_CUTSCENES_SKIPPABLE = 1,
    BOSS_CUTSCENES_SKIP = 2,
};

// Sub-pixel vertex precision, implemented in platform/native_pgxp.c. The PS1
// GTE truncates every RTPS/RTPT projection to an integer SXY before the CPU
// stores it into a GPU packet; keeping the fractional position and view depth
// next to that integer removes the polygon wobble as the camera moves.
enum
{
    PGXP_MODE_OFF = 0,
    // Sub-pixel vertex positions, retail affine texture mapping.
    PGXP_MODE_GEOMETRY = 1,
    // Sub-pixel vertex positions and perspective-correct texture mapping.
    PGXP_MODE_PERSPECTIVE = 2,
};

enum NativeRendererMode
{
    RENDERER_CLASSIC = PGXP_MODE_OFF,
    RENDERER_PGXP_GEOMETRY = PGXP_MODE_GEOMETRY,
    RENDERER_PGXP_PERSPECTIVE = PGXP_MODE_PERSPECTIVE,
    RENDERER_NATIVE,
};

typedef enum { CFG_BOOL, CFG_INT, CFG_ENUM, CFG_ACTION, CFG_SUBSECTION } ConfigType;

// The game's own audio defaults.
#define CONFIG_AUDIO_DEFAULT_FX_VOLUME    215
#define CONFIG_AUDIO_DEFAULT_MUSIC_VOLUME 175
#define CONFIG_AUDIO_DEFAULT_VOICE_VOLUME 255
#define CONFIG_AUDIO_VOLUME_MAX 255

#define CONFIG_SECTION_DEVELOPER_HACKS "Developer Hacks"
#define CONFIG_SECTION_CONTROLS      "Controls"
#define CONFIG_SECTION_AUDIO         "Audio"
#define CONFIG_SECTION_LANGUAGE      "Language"
#define CONFIG_SECTION_CUSTOM_TRACKS "Custom Tracks"

typedef struct ConfigEntry {
    const char *section;
    const char *key;
    int lngKey;                 // Expanded LNG ID for the menu label
    ConfigType type;
    void *valuePtr;             // points into g_config (e.g. &g_config.skipIntro)
    int min, max, step;         // slider bounds, ignored for CFG_BOOL/CFG_ENUM
    const ConfigEnumValue *enumValues;  // value-name pairs for CFG_ENUM
    int numEnumValues;                  // number of entries in enumValues
    bool availableDuringPause; // false = visible but read-only while a session is paused
    const char *intSuffix; // CFG_INT display suffix; NULL uses "%"
    const struct ConfigEntry *legacy; // read-only alias with its original value table
} ConfigEntry;

// CFG_ACTION and CFG_SUBSECTION have no g_config backing or file representation.
// CFG_ACTION exists only to
// give a section a row in the options menu, and the section's own screen draws
// and edits everything under it. NativeConfig_Load and NativeConfig_Save skip it,
// so it never reaches config.ini.

extern NativeConfig g_config;
extern const ConfigEntry g_configEntries[];
extern const int g_numConfigEntries;

// A frame must use the same command format from buffer reset through presentation.
static inline void NativeConfig_BeginRenderFrame(void)
{
    g_config.renderer = g_config.requestedRenderer;
}

void NativeConfig_Save(void);
// Makes saving a no-op, for a run whose settings are only borrowed.
void NativeConfig_DisableSave(void);
void NativeConfig_ApplyDependencies(const ConfigEntry *changedEntry);

typedef enum {
    CONFIG_LOAD_OK,
    CONFIG_LOAD_NOT_FOUND,
    CONFIG_LOAD_FILE_ERROR,
    CONFIG_LOAD_INVALID,
} ConfigLoadResult;

ConfigLoadResult NativeConfig_Load(void);

// Apply only the keys present in the file. Invalid files leave g_config intact.
ConfigLoadResult NativeConfig_ApplyPresetFile(const char *path);


#endif
