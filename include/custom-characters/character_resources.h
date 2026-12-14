#ifndef CTR_CHARACTER_RESOURCES_H
#define CTR_CHARACTER_RESOURCES_H

#include <stdbool.h>
#include <stdint.h>
#include <character_icon.h>

struct Model;
struct OtherFX;
struct Icon;
struct NativeCharacterMetadata;
struct CustomCharacterSelection;
/* Prepare a detached import snapshot before its menu is drawn. */
void LOAD_PrepareCharacterMetadataIcon(const struct NativeCharacterMetadata *entry);

bool Bank_CustomCharacterVoice(uint16_t soundID, struct OtherFX *meta, uint16_t *spuAddr);

struct Model *LOAD_GetExtraCharacterModelByName(char *searchName);
void LOAD_FinalizeExtraCharacterModels(void);
void LOAD_ResetCharacterModelCache(void);
// Reads the drivers' models and rebuilds their animations on other threads. The
// models must not be used before LOAD_FinishCharacterModelBuilds.
void LOAD_StartCharacterModelBuilds(void);
bool LOAD_CharacterModelBuildsRunning(void);
// Waits for the builds that are still running.
void LOAD_FinishCharacterModelBuilds(void);
void LOAD_FinalizeCharacterModels(void);
struct Model *LOAD_GetDriverModel(int driverID, int baseID);
// A selection's own model at a detail, outside any driver: preparing loads it into
// the model arena after the drivers' models; the lookup is NULL without one.
void LOAD_PrepareCustomCharacterModel(const struct CustomCharacterSelection *selection, int detail);
struct Model *LOAD_GetCustomCharacterModel(const struct CustomCharacterSelection *selection, int detail);
struct Model *LOAD_GetCharacterPreviewModel(int driverID, int baseID, const char *identity);
struct Model *LOAD_GetRetailCharacterModel(const char *name);
// Menu-only preview of one model file, or of the base when modelPath is NULL, with its
// racing animations rebuilt as chosen; NULL choices keep the file's own. The model
// stays valid until the next different request or the release.
struct Model *LOAD_GetCharacterModelCandidate(int baseID, const char *modelPath, const unsigned char *animations);
void LOAD_ReleaseCharacterModelCandidate(void);
// Loads a custom podium model into the model arena, keeping the file header as
// retail podium entries do, and gives it the dance model ID the podium scene uses.
// A racer model stands still in its straight driving pose. NULL when it cannot load.
void *LOAD_ReadCustomPodiumModel(const char *path, int modelID, bool racer);


#endif
