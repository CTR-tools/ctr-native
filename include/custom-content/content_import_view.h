#ifndef CTR_CONTENT_IMPORT_VIEW_H
#define CTR_CONTENT_IMPORT_VIEW_H

#include <platform/adventure-rules/native_adventure_details.h>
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
	bool skinOpen;
	int skinRow;
	const struct CharacterModelMenu *modelsPage;
	const struct CharacterVoiceMenu *voicesPage;
	const struct CharacterColorMenu *colorPage;
};

enum AdventureImportReviewRow
{
	ADVENTURE_REVIEW_INCLUDE,
	ADVENTURE_REVIEW_NAME,
	ADVENTURE_REVIEW_AUTHOR,
	ADVENTURE_REVIEW_BACK,
	ADVENTURE_REVIEW_ROWS,
};

struct AdventureImportReviewView
{
	const struct NativeAdventureDetails *details;
	const char *editingValue, *message;
	int row;
	bool included;
};

enum ContentImportSource { CONTENT_IMPORT_TRACK_FOLDER, CONTENT_IMPORT_CHARACTER_FOLDER, CONTENT_IMPORT_PATCH, CONTENT_IMPORT_ADVENTURE_FILE };

void MM_ContentImport_Reset(void);
void MM_ContentImport_Open(enum ContentImportSource source);
int MM_ContentImport_GetCharacterReview(struct CharacterImportReviewView *view);
bool MM_ContentImport_GetAdventureReview(struct AdventureImportReviewView *view);

#endif
