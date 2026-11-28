#ifndef CTR_CHARACTER_ICON_H
#define CTR_CHARACTER_ICON_H

#include <character_reference.h>

struct Icon;

struct Icon *LOAD_GetCharacterIcon(struct CharacterReference character);
void LOAD_PrepareCharacterIcons(void);
void LOAD_RefreshCharacterIcons(void);
void LOAD_ResetCharacterIcons(void);
void LOAD_FinalizeCharacterIcons(void);

#endif
