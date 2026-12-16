#ifndef CTR_NATIVE_CHARACTER_LIBRARY_H
#define CTR_NATIVE_CHARACTER_LIBRARY_H

#include <stddef.h>
#include <stdbool.h>

/* Model roles: racing details, then podium poses for each hub VRAM variant. */
enum NativeCharacterModelDetail
{
	NATIVE_CHARACTER_MODEL_HI,
	NATIVE_CHARACTER_MODEL_MED,
	NATIVE_CHARACTER_MODEL_LOW,
	NATIVE_CHARACTER_RACER_DETAILS,
	NATIVE_CHARACTER_MODEL_PODIUM_WIN = NATIVE_CHARACTER_RACER_DETAILS,
	NATIVE_CHARACTER_MODEL_PODIUM_WIN_2,
	NATIVE_CHARACTER_MODEL_PODIUM_LOSE,
	NATIVE_CHARACTER_MODEL_PODIUM_LOSE_2,
	NATIVE_CHARACTER_MODEL_DETAILS,
};

/* Racer animations in retail order, and where a custom character takes each from. */
enum NativeCharacterAnimation
{
	NATIVE_CHARACTER_ANIMATION_TURN,
	NATIVE_CHARACTER_ANIMATION_REVERSE,
	NATIVE_CHARACTER_ANIMATION_BUMP,
	NATIVE_CHARACTER_ANIMATION_JUMP,
	NATIVE_CHARACTER_ANIMATIONS,
};

/* Where a custom character takes an animation or its voices from: custom uses its own,
   fallback the retail base's and off none. For animations, fallback transfers the
   base's frames onto the model and off holds the straight pose; custom without frames
   is off. For voices, off is silent. */
enum NativeCharacterSource
{
	NATIVE_CHARACTER_SOURCE_CUSTOM,
	NATIVE_CHARACTER_SOURCE_FALLBACK,
	NATIVE_CHARACTER_SOURCE_OFF,
	NATIVE_CHARACTER_SOURCES,
};

enum { NATIVE_CHARACTER_TEXT_BYTES = 256, NATIVE_CHARACTER_PATH_BYTES = 1024,
       NATIVE_CHARACTER_SHORT_VOICES = 2, NATIVE_CHARACTER_XA_VOICES = 16,
       NATIVE_CHARACTER_ICON_WIDTH = 44, NATIVE_CHARACTER_ICON_HEIGHT = 26 };

struct NativeCharacterMetadata
{
	char identity[NATIVE_CHARACTER_TEXT_BYTES];
	char name[NATIVE_CHARACTER_TEXT_BYTES];
	char shortName[NATIVE_CHARACTER_TEXT_BYTES];
	char author[NATIVE_CHARACTER_TEXT_BYTES];
	char base[NATIVE_CHARACTER_TEXT_BYTES];
	/* Character this one is a skin of: a retail racer name, as for base, or a custom
	   identity. Empty for a standalone character. */
	char skinOf[NATIVE_CHARACTER_TEXT_BYTES];
	/* Default mask and engine names, resolved by the game; empty follows the base. */
	char mask[NATIVE_CHARACTER_TEXT_BYTES];
	char engine[NATIVE_CHARACTER_TEXT_BYTES];
	/* "on" or "off" draws or hides the kart's wheels; empty follows the base. */
	char wheels[NATIVE_CHARACTER_TEXT_BYTES];
	/* Minimap dot colour as RRGGBB hex digits; empty follows the base. */
	char mapColor[NATIVE_CHARACTER_TEXT_BYTES];
	char models[NATIVE_CHARACTER_MODEL_DETAILS][NATIVE_CHARACTER_PATH_BYTES];
	/* NativeCharacterSource for each racing animation, shared by every detail. */
	unsigned char animations[NATIVE_CHARACTER_ANIMATIONS];
	/* NativeCharacterSource of the voices; a custom choice plays the base's voice, or
	   none when muteMissingVoices is set, for each voice the package lacks. */
	unsigned char voices;
	bool muteMissingVoices;
	bool active;
	char iconPixels[NATIVE_CHARACTER_PATH_BYTES];
	char iconClut[NATIVE_CHARACTER_PATH_BYTES];
	char directory[NATIVE_CHARACTER_PATH_BYTES];
	char shortVoices[NATIVE_CHARACTER_SHORT_VOICES][NATIVE_CHARACTER_PATH_BYTES];
	char xaVoices[NATIVE_CHARACTER_XA_VOICES][NATIVE_CHARACTER_PATH_BYTES];
};

struct NativeCharacterVoiceSample
{
	unsigned char *data;
	size_t size;
	unsigned char flags, volume;
	unsigned short pitch, duration;
};

/* Replaces the scan only on success. Results remain valid until the next scan. */
int NativeCharacterLibrary_Refresh(const char *directory);
int NativeCharacterLibrary_RefreshAssets(void);
unsigned NativeCharacterLibrary_Generation(void);
size_t NativeCharacterLibrary_Count(void);
const struct NativeCharacterMetadata *NativeCharacterLibrary_Get(size_t index);
void NativeCharacterLibrary_Shutdown(void);
const struct NativeCharacterMetadata *NativeCharacterLibrary_Find(const char *identity);
/* Manifest key of a model role; racing keys are also extraction directory names. */
const char *NativeCharacterLibrary_ModelKey(int detail);
/* Manifest key of a racing animation, and the manifest value of an animation source. */
const char *NativeCharacterLibrary_AnimationKey(int animation);
const char *NativeCharacterLibrary_SourceKey(int source);
/* Manifest key of a local voice, also the stem of its imported audio file. */
const char *NativeCharacterLibrary_VoiceKey(int index, bool xa);
/* NULL selects the retail base's model for a racing detail; the game resolves podium poses. */
const char *NativeCharacterLibrary_ModelPath(const struct NativeCharacterMetadata *entry, int detail);
/* Writes an edited copy of an installed entry to its character.ini, keeping
   unrelated lines, then publishes it in place: borrowed addresses stay valid. */
int NativeCharacterLibrary_Save(const struct NativeCharacterMetadata *edited);
/* Writes a new import package manifest without publishing or refreshing the
   installed library. Empty model paths explicitly select retail fallback.
   Activation is left unset, so the next preparation makes it active. */
int NativeCharacterLibrary_WriteImportManifest(const struct NativeCharacterMetadata *entry);
/* Read a package snapshot without replacing the installed library. */
int NativeCharacterLibrary_ReadMetadata(const char *directory, struct NativeCharacterMetadata *entry);
/* Resolves missing activation preferences once (ON when the base is valid), then
   exposes an indexed roster. The game supplies retail-base validation. */
void NativeCharacterLibrary_PrepareActive(int (*resolveBase)(const char *));
size_t NativeCharacterLibrary_ActiveCount(void);
const struct NativeCharacterMetadata *NativeCharacterLibrary_GetActive(size_t index);
size_t NativeCharacterLibrary_IndexOf(const struct NativeCharacterMetadata *entry);
int NativeCharacterLibrary_SetActive(const struct NativeCharacterMetadata *entry, bool active);
/* relativePath names a file inside the package; NULL selects the fallback, which
   for podium roles is the HI model. Racing details take racer models and podium
   roles take podium poses. */
int NativeCharacterLibrary_SetModel(const struct NativeCharacterMetadata *entry, int detail, const char *relativePath);
/* Applies a validated package-relative selection to a detached snapshot. */
int NativeCharacterLibrary_AssignModel(struct NativeCharacterMetadata *entry, int detail, const char *relativePath);
int NativeCharacterLibrary_SetAnimation(const struct NativeCharacterMetadata *entry, int animation, int source);
/* An empty skinOf makes the entry standalone. */
int NativeCharacterLibrary_SetSkin(const struct NativeCharacterMetadata *entry, const char *skinOf);
/* The parent an active skin is listed under: *retailID through the base resolver, or
   *custom, an active character that is not a skin. False for standalone characters,
   including skins whose parent is unavailable. */
bool NativeCharacterLibrary_SkinParent(const struct NativeCharacterMetadata *entry, int *retailID,
                                       const struct NativeCharacterMetadata **custom);
int NativeCharacterLibrary_SetVoices(const struct NativeCharacterMetadata *entry, int source, bool muteMissing);
/* Removes the package directory and rescans, invalidating every entry pointer. */
int NativeCharacterLibrary_Delete(const struct NativeCharacterMetadata *entry);

/* Model files (.ctr) in a package, sorted, as package-relative paths, with their role. */
struct NativeCharacterModels;
struct NativeCharacterModels *NativeCharacterLibrary_ScanModels(const struct NativeCharacterMetadata *entry);
size_t NativeCharacterModels_Count(const struct NativeCharacterModels *models);
const char *NativeCharacterModels_Get(const struct NativeCharacterModels *models, size_t index);
bool NativeCharacterModels_IsPodium(const struct NativeCharacterModels *models, size_t index);
void NativeCharacterModels_Free(struct NativeCharacterModels *models);
int NativeCharacterLibrary_ReadIcon(const struct NativeCharacterMetadata *metadata, unsigned short *pixels);
int NativeCharacterLibrary_ReadIconFiles(const char *pixelPath, const char *palettePath, unsigned short *pixels);
/* Audio indices are character-local, not retail sound IDs. Returned paths live until refresh. */
int NativeCharacterLibrary_ReadVoice(const char *directory, int index, struct NativeCharacterVoiceSample *sample);
int NativeCharacterLibrary_ReadVoiceFile(const char *path, struct NativeCharacterVoiceSample *sample);
const char *NativeCharacterLibrary_GetVoicePath(const char *directory, int index, int xa);
/* An entry's own voice file, or NULL when the package lacks it. */
const char *NativeCharacterLibrary_VoicePath(const struct NativeCharacterMetadata *entry, int index, bool xa);

#endif
