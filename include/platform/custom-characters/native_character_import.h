#ifndef CTR_NATIVE_CHARACTER_IMPORT_H
#define CTR_NATIVE_CHARACTER_IMPORT_H

#include <platform/custom-characters/native_character_library.h>
#include <text/namespace_Lng.h>

struct SDL_AtomicInt;

struct NativeCharacterImport;
struct NativeCharacterImportCandidate
{
	struct NativeCharacterMetadata metadata;
	bool included;
	bool installed; /* The library already has this identity. */
	int sourceID; /* Source asset slot, never the editable fallback. */
};

/* A folder package has no source slot of a patched disc. */
enum { NATIVE_CHARACTER_IMPORT_NO_SOURCE = -1 };

/* A retail racer the importer can detect: its CTR-tools file name, the English
   text indices of its long and short display names, and the manifest names of its
   default mask and engine. The game owns the table. */
struct NativeCharacterRetailSource
{
	const char *fileName;
	int longName, shortName;
	const char *mask, *engine;
};

/* Review-editable manifest text; every field is required. */
struct NativeCharacterImportFields
{
	const char *name, *shortName, *author, *base, *mask, *engine, *wheels, *mapColor, *skinOf;
};

/* Fills the source for a retail ID; false past the roster. Called from the import worker. */
typedef bool (*NativeCharacterRetailLookup)(int id, struct NativeCharacterRetailSource *source);

/* The batch owns snapshots and temporary packages, never the installed library.
   An empty successful scan is not an error. Discard is owned by the coordinator. */
struct NativeCharacterImport *NativeCharacterImport_Create(NativeCharacterRetailLookup retail);
void NativeCharacterImport_Destroy(struct NativeCharacterImport *batch);
enum ExpandedLngString NativeCharacterImport_DiscoverRetailSlots(struct NativeCharacterImport *batch,
    const char *work, const char *name, struct SDL_AtomicInt *cancel);
/* Stages a package in the library format: a valid character.ini, every model it
   names valid and at least one valid model in models/. */
enum ExpandedLngString NativeCharacterImport_AddFolder(struct NativeCharacterImport *batch,
    const char *work, const char *source, const char *name, struct SDL_AtomicInt *cancel);
/* Adds the racer models a patch appended to its BIGFILE, extracted as .ctr files into
   work/appended-models. Models are grouped by name into one candidate each, and the
   retail base is guessed from the name. Models equal to a retail one are ignored. Run
   after the slot discovery and its resources, which only know retail slots. */
enum ExpandedLngString NativeCharacterImport_DiscoverAppendedEntries(struct NativeCharacterImport *batch,
    const char *work, struct SDL_AtomicInt *cancel);
/* Names the appended characters from a list of fixed-size names, one per racer model in
   disc order, and how many it named. Nothing changes unless the list has a name for each. */
enum ExpandedLngString NativeCharacterImport_NameAppended(struct NativeCharacterImport *batch, const char *names,
    size_t stride, size_t count, size_t *named);
/* A portrait as the game draws it: 4bpp pixels and a 16-colour palette. */
struct NativeCharacterImportIcon
{
	bool present;
	unsigned char pixels[NATIVE_CHARACTER_ICON_WIDTH * NATIVE_CHARACTER_ICON_HEIGHT / 2], palette[32];
};
/* Gives the appended characters their portraits from a list with one entry per racer
   model in disc order, and counts them. Nothing changes unless the list has an entry
   for each. */
enum ExpandedLngString NativeCharacterImport_IconAppended(struct NativeCharacterImport *batch,
    const struct NativeCharacterImportIcon *icons, size_t count, size_t *iconed);
/* The appended character at a position of those lists, or NULL if their length does not match. */
const struct NativeCharacterImportCandidate *NativeCharacterImport_Appended(const struct NativeCharacterImport *batch, size_t index, size_t count);
/* Repacks the textures of every candidate's racer models into the package, from the
   patch's shared VRAM and the texture sets it appended. Run after all discovery. */
enum ExpandedLngString NativeCharacterImport_CollectTextures(struct NativeCharacterImport *batch,
    const char *work, struct SDL_AtomicInt *cancel);
size_t NativeCharacterImport_Count(const struct NativeCharacterImport *batch);
size_t NativeCharacterImport_IncludedCount(const struct NativeCharacterImport *batch);
const struct NativeCharacterImportCandidate *NativeCharacterImport_Get(const struct NativeCharacterImport *batch, size_t index);
int NativeCharacterImport_Update(struct NativeCharacterImport *batch, size_t index,
    const struct NativeCharacterImportFields *fields, bool included);
int NativeCharacterImport_SetShortVoice(struct NativeCharacterImport *batch, size_t index, int voice,
    const void *header, const void *sample, size_t size);
int NativeCharacterImport_SetModel(struct NativeCharacterImport *batch, size_t index, int detail, const char *relativePath);
int NativeCharacterImport_SetAnimation(struct NativeCharacterImport *batch, size_t index, int animation, int source);
int NativeCharacterImport_SetVoices(struct NativeCharacterImport *batch, size_t index, int source, bool muteMissing);
enum ExpandedLngString NativeCharacterImport_CollectResources(struct NativeCharacterImport *batch,
    const char *work, struct SDL_AtomicInt *cancel);
/* Finds the candidates the library already has and leaves them out. */
void NativeCharacterImport_ExcludeInstalled(struct NativeCharacterImport *batch, const char *assets);
/* Validate all selected destinations/identities before publication. Publish uses
   directory renames; Rollback restores this batch's directories to staging. */
enum ExpandedLngString NativeCharacterImport_Preflight(struct NativeCharacterImport *batch, const char *assets);
enum ExpandedLngString NativeCharacterImport_Publish(struct NativeCharacterImport *batch, struct SDL_AtomicInt *cancel);
int NativeCharacterImport_Rollback(struct NativeCharacterImport *batch);

#endif
