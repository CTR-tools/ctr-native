#ifndef CTR_CHARACTER_RESOURCES_H
#define CTR_CHARACTER_RESOURCES_H

#include <stdbool.h>
#include <stdint.h>
#include <character_icon.h>

struct Model;
struct BigHeader;
struct OtherFX;
struct Icon;

bool Bank_CustomCharacterVoice(uint16_t soundID, struct OtherFX *meta, uint16_t *spuAddr);

struct Model *LOAD_GetExtraCharacterModelByName(char *searchName);
void LOAD_FinalizeExtraCharacterModels(void);
void LOAD_ResetCharacterModelCache(void);
void LOAD_FinalizeCharacterModels(struct BigHeader *bigfile);
struct Model *LOAD_GetDriverModel(int driverID, int baseID);
struct Model *LOAD_GetCharacterPreviewModel(int driverID, int baseID, const char *identity);
struct Model *LOAD_GetRetailCharacterModel(const char *name);


#endif
