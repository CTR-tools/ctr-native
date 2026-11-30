#ifndef CTR_CHARACTER_RESOURCES_H
#define CTR_CHARACTER_RESOURCES_H

#include <stdbool.h>
#include <stdint.h>
#include <character_icon.h>

struct Model;
struct BigHeader;
struct OtherFX;
struct Icon;
struct NativeCharacterMetadata;
/* Prepare a detached import snapshot before its menu is drawn. */
void LOAD_PrepareCharacterMetadataIcon(const struct NativeCharacterMetadata *entry);

bool Bank_CustomCharacterVoice(uint16_t soundID, struct OtherFX *meta, uint16_t *spuAddr);

struct Model *LOAD_GetExtraCharacterModelByName(char *searchName);
void LOAD_FinalizeExtraCharacterModels(void);
void LOAD_ResetCharacterModelCache(void);
void LOAD_FinalizeCharacterModels(struct BigHeader *bigfile);
struct Model *LOAD_GetDriverModel(int driverID, int baseID);
struct Model *LOAD_GetCharacterPreviewModel(int driverID, int baseID, const char *identity);
struct Model *LOAD_GetRetailCharacterModel(const char *name);
// Menu-only preview of one model file, or of the base when modelPath is NULL, with its
// racing animations rebuilt as chosen; NULL choices keep the file's own. The model
// stays valid until the next different request or the release.
struct Model *LOAD_GetCharacterModelCandidate(int baseID, const char *modelPath, const unsigned char *animations);
void LOAD_ReleaseCharacterModelCandidate(void);
// Loads a custom podium model into the current pack, keeping the file header as
// retail podium entries do, and gives it the dance model ID the podium scene uses.
// A racer model stands still in its straight driving pose. NULL when it does not fit.
void *LOAD_ReadCustomPodiumModel(const char *path, int modelID, bool racer, int reservedBytes);


#endif
