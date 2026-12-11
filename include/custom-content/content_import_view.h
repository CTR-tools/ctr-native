#ifndef CTR_CONTENT_IMPORT_VIEW_H
#define CTR_CONTENT_IMPORT_VIEW_H

#include <platform/custom-characters/native_character_import.h>
#include <custom-characters/character_model_menu.h>
#include <custom-characters/character_voice_menu.h>
#include <custom-characters/character_color_menu.h>
#include <custom-characters/character_edit_rows.h>

struct CharacterImportReviewView
{
	const struct NativeCharacterImportCandidate *candidate;
	const char *editingValue, *message;
	int index, count, row, editing;
	int scrollOffset;
	int includedCount;
	bool tracksIncluded;
	bool skinOpen;
	int skinRow;
	const struct CharacterModelMenu *modelsPage;
	const struct CharacterVoiceMenu *voicesPage;
	const struct CharacterColorMenu *colorPage;
};

enum ContentImportFolder { CONTENT_IMPORT_FOLDER_TRACK, CONTENT_IMPORT_FOLDER_CHARACTER };

void MM_ContentImport_Reset(void);
void MM_ContentImport_OpenFolder(enum ContentImportFolder folder);
int MM_ContentImport_GetCharacterReview(struct CharacterImportReviewView *view);

#endif
