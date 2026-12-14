static int s_characterReviewIndex, s_characterReviewRow, s_characterReviewEditing;
static struct FullScreenMenu_Scroll s_characterReviewScroll;
static struct CharacterModelMenu s_characterReviewModels;
static bool s_characterReviewModelsOpen;
static struct CharacterVoiceMenu s_characterReviewVoices;
static bool s_characterReviewVoicesOpen;
static struct CharacterColorMenu s_characterReviewColor;
static bool s_characterReviewColorOpen;
static bool s_characterReviewPrepared;
static bool s_characterReviewSkinOpen;
static short s_characterReviewSkinRow;

static void CharacterImportReview_Prepare(void)
{
	s_characterReviewPrepared = NativeContentImport_CharacterCount() != 0;
	s_characterReviewIndex = 0;
	CustomCharacter_PrepareLibrary();
}

// Portraits are read as their characters are shown: all at once would stall the menu.
static void CharacterImportReview_Show(int index)
{
	s_characterReviewIndex = index;
	LOAD_PrepareCharacterMetadataIcon(&NativeContentImport_Character(index)->metadata);
}

// Comes back to the character shown last.
static void CharacterImportReview_Enter(void)
{
	CharacterImportReview_Show(s_characterReviewIndex);
	s_characterReviewRow = 0;
	s_characterReviewScroll = (struct FullScreenMenu_Scroll){0};
	s_contentImportState = CONTENT_IMPORT_CHARACTER_REVIEW;
}

static void CharacterImportReview_RefreshInstalled(void)
{
	if (s_characterReviewPrepared) { NativeCharacterLibrary_RefreshAssets(); }
}

static void CharacterImportReview_Close(void)
{
	if (!s_characterReviewPrepared) { return; }
	MM_CharacterModels_Close(&s_characterReviewModels);
	s_characterReviewModelsOpen = false;
	if (s_characterReviewVoicesOpen) { MM_CharacterVoices_Close(&s_characterReviewVoices); }
	s_characterReviewVoicesOpen = false;
	MM_CharacterColor_Close(&s_characterReviewColor);
	s_characterReviewColorOpen = false;
	s_characterReviewEditing = 0;
	s_characterReviewSkinOpen = false;
	LOAD_RefreshCharacterIcons();
	s_characterReviewPrepared = false;
}

int MM_ContentImport_GetCharacterReview(struct CharacterImportReviewView *view)
{
	if (view == NULL || s_contentImportState != CONTENT_IMPORT_CHARACTER_REVIEW) { return 0; }
	const struct NativeCharacterImportCandidate *candidate = NativeContentImport_Character(s_characterReviewIndex);
	if (candidate == NULL) { return 0; }
	*view = (struct CharacterImportReviewView){.candidate = candidate,
	    .editingValue = s_characterReviewEditing ? NativeTextEdit_Value() : NULL,
	    .message = MM_ContentImport_ResolveMessage(s_contentImportMessage),
	    .index = s_characterReviewIndex, .count = (int)NativeContentImport_CharacterCount(),
	    .row = s_characterReviewRow, .editing = s_characterReviewEditing, .scrollOffset = s_characterReviewScroll.offset,
	    .modelsPage = s_characterReviewModelsOpen ? &s_characterReviewModels : NULL,
	    .voicesPage = s_characterReviewVoicesOpen ? &s_characterReviewVoices : NULL,
	    .colorPage = s_characterReviewColorOpen ? &s_characterReviewColor : NULL,
	    .skinOpen = s_characterReviewSkinOpen, .skinRow = s_characterReviewSkinRow};
	// Why it starts out excluded.
	if (view->message == NULL && !candidate->included && candidate->installed)
	{
		view->message = LANG_GetString(LNG_EXPANDED_CONTENT_CHARACTER_DUPLICATE);
	}
	return 1;
}

static int CharacterImportReview_Write(size_t index, const struct NativeCharacterMetadata *edited, bool included)
{
	const struct NativeCharacterImportFields fields = {.name = edited->name, .shortName = edited->shortName,
	    .author = edited->author, .base = edited->base, .mask = edited->mask, .engine = edited->engine,
	    .wheels = edited->wheels, .mapColor = edited->mapColor, .skinOf = edited->skinOf};
	return NativeContentImport_UpdateCharacter(index, &fields, included);
}

static bool CharacterImportReview_SetAuthor(const char *author)
{
	bool saved = true;
	for (size_t i = 0; i < NativeContentImport_CharacterCount(); i++)
	{
		const struct NativeCharacterImportCandidate *candidate = NativeContentImport_Character(i);
		struct NativeCharacterMetadata edited = candidate->metadata;
		CharacterEdit_SetText(&edited, CHARACTER_MENU_AUTHOR, author);
		saved = CharacterImportReview_Write(i, &edited, candidate->included) && saved;
	}
	return saved;
}

static int ContentImport_SaveCharacter(const struct NativeCharacterMetadata *edited, bool included)
{
	int ok = CharacterImportReview_Write(s_characterReviewIndex, edited, included);
	s_contentImportMessage = ok ? LNG_RESULT_OK : LNG_EXPANDED_PATCH_WRITE_METADATA_FAILED;
	if (!ok) { OtherFX_Play(2, 1); }
	return ok;
}

static int ContentImport_SaveModel(const struct NativeCharacterMetadata *entry, int detail, const char *relative, void *context)
{
	(void)entry; (void)context;
	return NativeContentImport_SetCharacterModel(s_characterReviewIndex, detail, relative);
}

static int ContentImport_SaveAnimation(const struct NativeCharacterMetadata *entry, int animation, int source, void *context)
{
	(void)entry; (void)context;
	return NativeContentImport_SetCharacterAnimation(s_characterReviewIndex, animation, source);
}

static int ContentImport_SaveVoices(const struct NativeCharacterMetadata *entry, int source, bool muteMissing, void *context)
{
	(void)entry; (void)context;
	return NativeContentImport_SetCharacterVoices(s_characterReviewIndex, source, muteMissing);
}

static int ContentImport_SaveColor(const struct NativeCharacterMetadata *entry, const char *hex)
{
	struct NativeCharacterMetadata edited = *entry;
	snprintf(edited.mapColor, sizeof(edited.mapColor), "%s", hex);
	return ContentImport_SaveCharacter(&edited, NativeContentImport_Character(s_characterReviewIndex)->included);
}

static void ContentImport_UpdateCharacter(u32 buttons)
{
	const struct NativeCharacterImportCandidate *candidate = NativeContentImport_Character(s_characterReviewIndex);
	if (candidate == NULL) { return; }
	const struct NativeCharacterMetadata *entry = &candidate->metadata;
	if (s_characterReviewSkinOpen)
	{
		struct FullScreenMenu_Scroll scroll = {0};
		FullScreenMenu_NavTapped(buttons, &scroll, &s_characterReviewSkinRow, CharacterEdit_SkinChoiceCount(entry));
		bool back = FullScreenMenu_Back(buttons);
		if (back || FullScreenMenu_Confirm(buttons))
		{
			if (!back)
			{
				struct NativeCharacterMetadata edited = *entry;
				snprintf(edited.skinOf, sizeof(edited.skinOf), "%s", CharacterEdit_SkinChoice(entry, s_characterReviewSkinRow, false));
				ContentImport_SaveCharacter(&edited, candidate->included);
			}
			s_characterReviewSkinOpen = false;
		}
		return;
	}
	if (s_characterReviewModelsOpen)
	{
		static const struct CharacterModelMenuSave save = {ContentImport_SaveModel, ContentImport_SaveAnimation, NULL};
		s_characterReviewModelsOpen = MM_CharacterModels_Update(&s_characterReviewModels, entry, buttons, &save) != 0;
		return;
	}
	if (s_characterReviewColorOpen)
	{
		static const struct CharacterColorMenuSave save = {ContentImport_SaveColor};
		s_characterReviewColor.row = (short)s_characterReviewRow;
		s_characterReviewColorOpen = MM_CharacterColor_Update(&s_characterReviewColor, entry, buttons, &save) != 0;
		s_characterReviewRow = s_characterReviewColorOpen ? s_characterReviewColor.row : CHARACTER_MENU_MAP_COLOR;
		return;
	}
	if (s_characterReviewVoicesOpen)
	{
		static const struct CharacterVoiceMenuSave save = {ContentImport_SaveVoices, NULL};
		s_characterReviewVoicesOpen = MM_CharacterVoices_Update(&s_characterReviewVoices, entry, buttons, &save) != 0;
		return;
	}
	if (s_characterReviewEditing)
	{
		enum NativeTextEditResult result = NativeTextEdit_Result();
		if (result == NATIVE_TEXT_EDIT_ACTIVE) { return; }
		if (result == NATIVE_TEXT_EDIT_ACCEPTED)
		{
			struct NativeCharacterMetadata edited = *entry;
			CharacterEdit_SetText(&edited, s_characterReviewRow, NativeTextEdit_Value());
			ContentImport_SaveCharacter(&edited, candidate->included);
		}
		NativeTextEdit_Close();
		s_characterReviewEditing = 0;
		return;
	}
	short row = (short)s_characterReviewRow;
	FullScreenMenu_NavTapped(buttons, &s_characterReviewScroll, &row, CHARACTER_MENU_ROWS);
	s_characterReviewRow = row;
	bool back = FullScreenMenu_Back(buttons);
	bool confirm = !back && FullScreenMenu_Confirm(buttons);
	if (back || (confirm && row == CHARACTER_MENU_BACK))
	{
		MM_ContentImport_ShowReview();
		return;
	}
	int direction = FullScreenMenu_ChoiceDirection(buttons);
	bool change = direction != 0;
	if (row == CHARACTER_MENU_SELECTOR && change)
	{
		int count = (int)NativeContentImport_CharacterCount();
		CharacterImportReview_Show(FullScreenMenu_CycleChoice(s_characterReviewIndex, count, direction));
	}
	else if (row == CHARACTER_MENU_STATUS && change)
	{
		ContentImport_SaveCharacter(entry, !candidate->included);
	}
	else if (row == CHARACTER_MENU_SKIN && change)
	{
		if (CharacterEdit_HasSkinChildren(entry))
		{
			s_contentImportMessage = LNG_EXPANDED_CHARACTERS_SKIN_HAS_CHILDREN;
			OtherFX_Play(2, 1);
		}
		else
		{
			s_characterReviewSkinRow = CharacterEdit_SkinChoiceIndex(entry);
			s_characterReviewSkinOpen = true;
			s_contentImportMessage = LNG_RESULT_OK;
		}
	}
	else if ((row == CHARACTER_MENU_BASE || row == CHARACTER_MENU_MASK || row == CHARACTER_MENU_ENGINE || row == CHARACTER_MENU_WHEELS) && change)
	{
		struct NativeCharacterMetadata edited = *entry;
		CharacterEdit_Step(&edited, row, direction);
		ContentImport_SaveCharacter(&edited, candidate->included);
	}
	else if (confirm && row == CHARACTER_MENU_MAP_COLOR)
	{
		MM_CharacterColor_Open(&s_characterReviewColor, entry);
		s_characterReviewRow = 0;
		s_characterReviewColorOpen = true;
	}
	else if (confirm && row >= CHARACTER_MENU_NAME && row <= CHARACTER_MENU_AUTHOR)
	{
		s_characterReviewEditing = CharacterEdit_BeginText(entry, row);
	}
	else if (confirm && (row == CHARACTER_MENU_MODELS || row == CHARACTER_MENU_ANIMATIONS))
	{
		enum CharacterModelMenuPage page = row == CHARACTER_MENU_MODELS ? CHARACTER_MODEL_MENU_MODELS : CHARACTER_MODEL_MENU_ANIMATIONS;
		s_characterReviewModelsOpen = MM_CharacterModels_Open(&s_characterReviewModels, entry, page) != 0;
		if (!s_characterReviewModelsOpen) { s_contentImportMessage = LNG_EXPANDED_CHARACTERS_MODELS_FAILED; }
	}
	else if (confirm && row == CHARACTER_MENU_VOICES)
	{
		MM_CharacterVoices_Open(&s_characterReviewVoices);
		s_characterReviewVoicesOpen = true;
	}
}

