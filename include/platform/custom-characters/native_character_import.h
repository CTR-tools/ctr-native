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
enum ExpandedLngString NativeCharacterImport_Discover(struct NativeCharacterImport *batch,
    const char *work, const char *name, struct SDL_AtomicInt *cancel);
/* Stages a package in the library format: a valid character.ini, every model it
   names valid and at least one valid model in models/. */
enum ExpandedLngString NativeCharacterImport_AddFolder(struct NativeCharacterImport *batch,
    const char *work, const char *source, const char *name, struct SDL_AtomicInt *cancel);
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
/* Validate all selected destinations/identities before publication. Publish uses
   directory renames; Rollback restores this batch's directories to staging. */
enum ExpandedLngString NativeCharacterImport_Preflight(struct NativeCharacterImport *batch, const char *assets);
enum ExpandedLngString NativeCharacterImport_Publish(struct NativeCharacterImport *batch, struct SDL_AtomicInt *cancel);
int NativeCharacterImport_Rollback(struct NativeCharacterImport *batch);

#endif
