#include <shared/ctr_test.h>
#include <common.h>

struct sData sdata_static;
struct Data data;
NativeConfig g_config;
static struct GameTracker s_tracker;
static struct DB s_buffer;
static struct Icon s_icon;
static struct { struct IconGroup group; struct Icon *icons[48]; } s_atlas;
static POLY_GT4 s_glyphs[16];
static POLY_FT4 s_trackerQuads[4];
static float s_preciseLeft[16];
static float s_preciseRight[16];
static u32 s_originalOT[5];
static u32 s_targetOT[5];

#include <platform/native_gpu_links.c>
#include <game/widescreen.c>
#include <game/DecalGlobal.c>
#include <game/custom-characters/character_reference.c>
#include <game/LOAD/custom-characters/LOAD_CharacterIcons.c>
#include <game/DecalHUD.c>
#include <game/DecalFont.c>
#include <game/UI/UI_Icon.c>
#include <game/DotLights.c>

static struct NativeCharacterMetadata s_characters[CHARACTER_SELECT_EXTRA_SLOT_CAPACITY + 1];
static size_t s_characterCount = 3;
static int s_iconUploads;

size_t NativeCharacterLibrary_Count(void) { return s_characterCount; }

// One record table: the entries and their custom character identities.
static struct HighScoreEntry s_records[2];
static uint64_t s_recordIdentities[2];
uint64_t *GAMEPROG_HighScoreIdentity(const struct HighScoreEntry *entry)
{
	for (size_t index = 0; index < len(s_records); index++)
	{
		if (entry == &s_records[index]) { return &s_recordIdentities[index]; }
	}
	return NULL;
}
const struct NativeCharacterMetadata *NativeCharacterLibrary_Get(size_t index)
{
	return index < s_characterCount ? &s_characters[index] : NULL;
}
const char *NativeCharacterLibrary_ModelPath(const struct NativeCharacterMetadata *entry, int detail)
{
	return entry != NULL && detail == NATIVE_CHARACTER_MODEL_HI && entry->models[NATIVE_CHARACTER_MODEL_HI][0] != '\0' ? entry->models[NATIVE_CHARACTER_MODEL_HI] : NULL;
}
s16 SelectProfile_AdvMultiplayerPartner(const struct AdvMultiplayerSettings *settings)
{
	return settings->numPlayers == ADV_MULTIPLAYER_NUM_PLAYERS_MAX ? settings->characterID2 : ADV_MULTIPLAYER_NO_CHARACTER;
}
int NativeCharacterLibrary_ReadIconFiles(const char *pixelPath, const char *palettePath, unsigned short *pixels)
{
	(void)palettePath;
	if (strcmp(pixelPath, "icon-2") == 0) { return 0; }
	pixels[0] = strcmp(pixelPath, "icon-0") == 0 ? 1 : 2;
	return 1;
}
void NativeRenderer_ClearCharacterIcons(void) { s_iconUploads = 0; }
u32 NativeRenderer_UploadCharacterIcon(const u16 *pixels)
{
	s_iconUploads++;
	return 100 + pixels[0];
}
void SetPsyXTexture(DR_PSYX_TEX *p, u32 texture, int width, int height)
{
	p->code[0] = 0xb1000000 | texture;
	p->code[1] = (u32)width | ((u32)height << 16);
	setlen(p, 2);
}

static int lightSounds;
int OtherFX_Play(u32 soundID, int flags)
{
	if (soundID == DOT_LIGHT_FX_GREEN || soundID == DOT_LIGHT_FX_COUNTDOWN)
	{
		lightSounds++;
	}
	(void)flags;
	return 0;
}

int MATH_Sin(u32 angle)
{
	(void)angle;
	return 0;
}

void AddPrim(void *ot, void *p)
{
	u32 tag = CTR_GPU_ReadTagWord(p);
	CTR_GPU_WriteTagWord(p, CtrGpu_PackOTTag(CTR_GPU_ReadTagWord(ot), tag & 0xff000000u));
	CTR_GPU_WriteTagWord(ot, CtrGpu_PrimToOTLink24(p));
}

void AddPrimitive(void *p, void *ot)
{
	AddPrim(ot, p);
}

static int screenBindings;
void NativePgxp_BindWrittenXY(const void *destination, u32 value)
{
	(void)destination;
	(void)value;
	screenBindings++;
}

void NativeGpu_SetTextX(POLY_GT4 *poly, float left, float right)
{
	int index = (int)(poly - s_glyphs);
	s_preciseLeft[index] = left;
	s_preciseRight[index] = right;
}

static void ResetDrawing(void)
{
	memset(s_glyphs, 0, sizeof(s_glyphs));
	memset(s_preciseLeft, 0, sizeof(s_preciseLeft));
	memset(s_preciseRight, 0, sizeof(s_preciseRight));
	s_buffer.primMem.cursor = s_glyphs;
	for (int i = 0; i < 5; i++)
	{
		s_originalOT[i] = s_targetOT[i] = NATIVE_GPU_LINK_TERMINATOR;
	}
}

static int GlyphWidth(int index)
{
	return s_glyphs[index].x1 - s_glyphs[index].x0;
}

static void TestCustomCharacterIcons(void)
{
	CTR_TEST_SECTION("race portraits follow driver identity rather than the shared retail base");
	g_config.aspectRatio = 0;
	s_tracker.numPlyrCurrGame = len(s_tracker.pushBuffer);
	data.MetaDataCharacters[POLAR].name_Debug = "polar";
	data.MetaDataCharacters[POLAR].iconID = 0;
	s_tracker.ptrIcons[0] = &s_icon;
	for (size_t index = 0; index < s_characterCount; index++)
	{
		snprintf(s_characters[index].identity, sizeof(s_characters[index].identity), "custom-%u", (unsigned int)index);
		strcpy(s_characters[index].base, "polar");
		snprintf(s_characters[index].iconPixels, sizeof(s_characters[index].iconPixels), "icon-%u", (unsigned int)index);
	}
	LOAD_RefreshCharacterIcons();
	CTR_TEST_CHECK_EQ(s_iconUploads, 2, "each readable icon is uploaded once before drawing");
	for (int driver = 0; driver < 5; driver++)
	{
		data.characterIDs[driver] = POLAR;
		if (driver < 2) { CustomCharacter_Select(driver, &s_characters[driver]); }
		if (driver == 3) { CustomCharacter_Select(driver, &s_characters[2]); }
		ResetDrawing();
		s_buffer.primMem.guardEnd = (char *)s_glyphs + sizeof(s_glyphs);
		UI_DrawDriverIcon(LOAD_GetCharacterIcon(Character_FromDriver(driver)), 100, 40, &s_buffer.primMem, s_originalOT, 1, FP(1), 0x808080);
		if (driver < 2)
		{
			DR_PSYX_TEX *bind = NativeGpuLinks_ToHostPointer(s_originalOT[0]);
			POLY_FT4 *quad = NativeGpuLinks_ToHostPointer(bind->tag & 0xffffff);
			DR_PSYX_TEX *reset = NativeGpuLinks_ToHostPointer(quad->tag & 0xffffff);
			CTR_TEST_CHECK_EQ(bind->code[0] & 0xffffff, 101u + (u32)driver, "each human's portrait binds its own custom texture");
			CTR_TEST_CHECK(quad->x0 == 100 && quad->y0 == 40 && quad->x1 - quad->x0 == 43 && quad->y2 - quad->y0 == 25,
			               "custom portraits retain the requested geometry and retail dimensions");
			CTR_TEST_CHECK_EQ(reset->code[0] & 0xffffff, 0, "the next retail primitive is not left bound to the custom texture");
		}
		else
		{
			CTR_TEST_CHECK(s_buffer.primMem.cursor == (char *)s_glyphs + sizeof(POLY_FT4),
			               "retail, missing-icon and AI drivers sharing Polar emit only the retail portrait");
		}
	}
	ResetDrawing();
	Color color = {.r = 128, .g = 128, .b = 128};
	DecalHUD_DrawPolyGT4(LOAD_GetCharacterIcon(Character_FromDriver(1)), 100, 40, &s_buffer.primMem, s_originalOT, color, color, color, color, 1, FP(0.5));
	DR_PSYX_TEX *bind = NativeGpuLinks_ToHostPointer(s_originalOT[0]);
	POLY_GT4 *quad = NativeGpuLinks_ToHostPointer(bind->tag & 0xffffff);
	CTR_TEST_CHECK_EQ(bind->code[0] & 0xffffff, 102, "multiplayer progress portraits also resolve the custom driver");
	CTR_TEST_CHECK_EQ(quad->x1 - quad->x0, 21, "multiplayer portraits preserve the caller's scale");
	CTR_TEST_CHECK_EQ(s_iconUploads, 2, "drawing across race and results paths performs no new uploads");
	ResetDrawing();
	DecalHUD_DrawPolyFT4(LOAD_GetCharacterIcon(Character_FromDriver(0)), 100, 40, &s_buffer.primMem, s_originalOT, 1, FP(1));
	bind = NativeGpuLinks_ToHostPointer(s_originalOT[0]);
	CTR_TEST_CHECK_EQ(bind->code[0] & 0xffffff, 101, "versus and battle result portraits share the same identity resolver");
	ResetDrawing();
	s_buffer.primMem.guardEnd = s_glyphs;
	UI_DrawDriverIcon(LOAD_GetCharacterIcon(Character_FromDriver(0)), 100, 40, &s_buffer.primMem, s_originalOT, 1, FP(1), 0x808080);
	CTR_TEST_CHECK(s_buffer.primMem.cursor == s_glyphs && s_originalOT[0] == NATIVE_GPU_LINK_TERMINATOR,
	               "an exhausted primitive buffer emits neither a portrait nor partial texture commands");
	LOAD_RefreshCharacterIcons();
	struct CharacterReference selected = {.baseID = POLAR, .identity = s_characters[1].identity};
	CTR_TEST_CHECK_EQ(DecalGlobal_GetIconTexture(LOAD_GetCharacterIcon(selected)), 102,
	                  "refreshing the menu rebuilds the shared identity lookup for the next race");
	strcpy(s_characters[0].identity, "changed-library-entry");
	LOAD_FinalizeCharacterIcons();
	CTR_TEST_CHECK_EQ(DecalGlobal_GetIconTexture(LOAD_GetCharacterIcon(Character_FromDriver(0))), 101,
	                  "level loading and checkpoint restore rebuild portraits from the selected snapshot, not mutable library positions");
	int bot = len(data.characterIDs) - 1;
	data.characterIDs[bot] = POLAR;
	sdata->customCharacters[bot] = sdata->customCharacters[1];
	int uploads = s_iconUploads;
	LOAD_FinalizeCharacterIcons();
	CTR_TEST_CHECK_EQ(s_iconUploads, uploads, "race portraits deduplicate shared identities across human and AI drivers");
	CTR_TEST_CHECK_EQ(s_iconUploads, 3, "portraits cover both driver snapshots and the installed entry outside the race");
	struct Icon *botIcon = LOAD_GetCharacterIcon(Character_FromDriver(bot));
	CTR_TEST_CHECK(botIcon == LOAD_GetCharacterIcon(Character_FromDriver(1)) && botIcon != &s_icon,
	               "the last expanded-grid AI slot resolves its own custom portrait");
	ResetDrawing();
	s_buffer.primMem.guardEnd = (char *)s_glyphs + sizeof(s_glyphs);
	UI_DrawDriverIcon(LOAD_GetCharacterIcon(Character_FromDriver(bot)), 100, 40, &s_buffer.primMem, s_originalOT, 1, FP(1), 0x808080);
	bind = NativeGpuLinks_ToHostPointer(s_originalOT[0]);
	CTR_TEST_CHECK_EQ(bind->code[0] & 0xffffff, 102, "AI portraits use the same generic host-texture drawing path");
	CustomCharacter_Select(bot, NULL);
	CTR_TEST_CHECK(LOAD_GetCharacterIcon(Character_FromDriver(bot)) == &s_icon, "a retail AI on the same base does not borrow the custom portrait");
}

static void TestRecordCharacterIcons(void)
{
	CTR_TEST_SECTION("records show the custom character that set them while it is installed");
	LOAD_ResetCharacterIcons();
	CustomCharacter_ClearDriversFrom(0);
	s_characterCount = 1;
	snprintf(s_characters[0].identity, sizeof(s_characters[0].identity), "record-holder");
	strcpy(s_characters[0].base, "polar");
	strcpy(s_characters[0].iconPixels, "icon-0");
	LOAD_PrepareCharacterIcons();
	data.characterIDs[0] = POLAR;
	CustomCharacter_Select(0, &s_characters[0]);
	s_records[0].characterID = POLAR;
	s_records[1].characterID = POLAR;
	s_recordIdentities[0] = CustomCharacter_DriverRecordIdentity(0);
	s_recordIdentities[1] = CUSTOM_CHARACTER_RECORD_RETAIL;
	struct Icon *custom = LOAD_GetCharacterIcon(Character_FromHighScore(&s_records[0]));
	CTR_TEST_CHECK(custom == LOAD_GetCharacterIcon(Character_FromDriver(0)) && custom != &s_icon,
	               "a record keeps the portrait of the custom character that set it");
	CTR_TEST_CHECK(LOAD_GetCharacterIcon(Character_FromHighScore(&s_records[1])) == &s_icon,
	               "a retail record on the same base keeps the retail portrait");
	strcpy(s_characters[0].identity, "uninstalled");
	CTR_TEST_CHECK(Character_FromHighScore(&s_records[0]).identity == NULL && Character_FromHighScore(&s_records[0]).baseID == POLAR,
	               "a record of a missing character falls back to its saved base");
	strcpy(s_characters[0].identity, "record-holder");
	CTR_TEST_CHECK(Character_FromHighScore(&s_records[0]).identity == s_characters[0].identity,
	               "reinstalling the character restores the record's identity");
	CustomCharacter_Select(0, NULL);
}

static void TestAdventureCharacterIcons(void)
{
	CTR_TEST_SECTION("Adventure portraits use saved identities outside the active menu roster");
	LOAD_ResetCharacterIcons();
	CustomCharacter_ResetAdventureCard();
	CustomCharacter_ResetAdventure();
	CustomCharacter_ClearDriversFrom(0);
	sdata->advProgress.characterID = POLAR;
	struct AdvProgress cardProfile = {.characterID = POLAR};
	static struct MemcardData card;
	sdata->ptrToMemcardBuffer2 = &card;
	card.extension.adventure[0].numPlayers = ADV_MULTIPLAYER_NUM_PLAYERS_MAX;
	card.extension.adventure[0].characterID2 = POLAR;
	s_characterCount = len(s_characters);
	for (size_t index = 0; index < s_characterCount; index++)
	{
		snprintf(s_characters[index].identity, sizeof(s_characters[index].identity), "adventure-%u", (unsigned int)index);
		strcpy(s_characters[index].base, "polar");
		strcpy(s_characters[index].iconPixels, "icon-0");
		if (index < CHARACTER_SELECT_EXTRA_SLOT_CAPACITY)
		{
			size_t players = len(sdata->customCharacterAdventureSaved[0].identity);
			strcpy(sdata->customCharacterAdventureSaved[index / players].identity[index % players], s_characters[index].identity);
		}
		else { strcpy(sdata->customCharacterAdventure.identity[0], s_characters[index].identity); }
	}
	LOAD_PrepareCharacterIcons();
	CTR_TEST_CHECK_EQ(s_iconUploads, (int)s_characterCount,
	                  "all saved portraits and the new live selection are prepared even when they exceed eight active slots");
	struct Icon *first = LOAD_GetCharacterIcon(Character_FromAdventure(&cardProfile, 0, 0));
	struct Icon *last = LOAD_GetCharacterIcon(Character_FromAdventure(&sdata->advProgress, 0, 0));
	CTR_TEST_CHECK(first != &s_icon && last != &s_icon && first != last,
	               "saved and live profiles sharing a base resolve their own portrait descriptors");
	struct Icon *partner = LOAD_GetCharacterIcon(Character_FromAdventure(&cardProfile, 0, 1));
	CTR_TEST_CHECK(partner != &s_icon && partner != first && partner != last,
	               "the same resolver identifies a saved co-op partner without borrowing the live driver's choice");
	data.characterIDs[0] = POLAR;
	CustomCharacter_Select(0, &s_characters[0]);
	CTR_TEST_CHECK(LOAD_GetCharacterIcon(Character_FromDriver(0)) == first,
	               "the same character reference resolves the same icon regardless of whether it came from a driver or a saved profile");
	CustomCharacter_Select(0, NULL);
	CTR_TEST_CHECK(LOAD_GetCharacterIcon(Character_FromDriver(-1)) == NULL &&
	               LOAD_GetCharacterIcon(Character_FromSavedID(GAME_CHARACTER_COUNT)) == NULL,
	               "invalid character references cannot resolve another character's icon");
	LOAD_PrepareCharacterIcons();
	CTR_TEST_CHECK_EQ(s_iconUploads, (int)s_characterCount, "repeated profile preparation deduplicates identities and retains existing icon addresses");
	CTR_TEST_CHECK(first == LOAD_GetCharacterIcon(Character_FromAdventure(&cardProfile, 0, 0)), "adding profile portraits never relocates registered icons");
	ResetDrawing();
	s_buffer.primMem.guardEnd = (char *)s_glyphs + sizeof(s_glyphs);
	Color color = {.r = 128, .g = 128, .b = 128};
	DecalHUD_DrawPolyGT4(last, 100, 40, &s_buffer.primMem, s_originalOT, color, color, color, color, 1, FP(1));
	DR_PSYX_TEX *bind = NativeGpuLinks_ToHostPointer(s_originalOT[0]);
	POLY_GT4 *quad = NativeGpuLinks_ToHostPointer(bind->tag & 0xffffff);
	CTR_TEST_CHECK_EQ(bind->code[0] & 0xffffff, 101, "the save screen's GT4 drawing path binds the prepared custom portrait");
	CTR_TEST_CHECK(quad->x0 == 100 && quad->y0 == 40 && quad->x1 - quad->x0 == 43 && quad->y2 - quad->y0 == 25,
	               "save portraits preserve retail position, scale and icon dimensions");
	strcpy(sdata->customCharacterAdventureSaved[0].identity[0], "missing");
	data.characterIDs[0] = POLAR;
	CustomCharacter_Select(0, &s_characters[CHARACTER_SELECT_EXTRA_SLOT_CAPACITY]);
	CTR_TEST_CHECK(LOAD_GetCharacterIcon(Character_FromSavedID(POLAR)) == &s_icon &&
	               LOAD_GetCharacterIcon(Character_FromAdventure(&cardProfile, 0, 0)) == &s_icon,
	               "legacy profiles and missing custom installations keep the retail portrait");
	strcpy(sdata->customCharacterAdventureSaved[0].identity[0], "");
	CTR_TEST_CHECK(LOAD_GetCharacterIcon(Character_FromAdventure(&cardProfile, 0, 0)) == &s_icon &&
	               LOAD_GetCharacterIcon(Character_FromDriver(0)) == last,
	               "an older retail-only Adventure does not become the currently selected custom on the same base");
	CTR_TEST_CHECK_EQ(s_iconUploads, (int)s_characterCount, "profile rendering never loads or uploads another portrait");
	LOAD_ResetCharacterIcons();
	strcpy(sdata->customCharacterAdventureSaved[0].identity[0], "adventure-0");
	strcpy(s_characters[0].iconPixels, "icon-2");
	LOAD_PrepareCharacterIcons();
	CTR_TEST_CHECK(LOAD_GetCharacterIcon(Character_FromAdventure(&cardProfile, 0, 0)) == &s_icon &&
	               LOAD_GetCharacterIcon(Character_FromAdventure(&cardProfile, 1, 0)) != &s_icon,
	               "one unreadable profile icon falls back independently of the other saved characters");
	CustomCharacter_ResetAdventureCard();
	CustomCharacter_ResetAdventure();
	CustomCharacter_ClearDriversFrom(0);
}

static void TestHostIconTextures(void)
{
	CTR_TEST_SECTION("host icon textures are independent of character loading");
	struct Icon icon = {0};
	icon.texLayout.u1 = icon.texLayout.u3 = 7;
	icon.texLayout.v2 = icon.texLayout.v3 = 9;
	struct DecalIconTexture binding = {0};
	struct DecalIconTexture unrelated = {0};
	DecalGlobal_RegisterIconTexture(&binding, &icon, 701);
	DecalGlobal_RegisterIconTexture(&unrelated, &s_icon, 702);
	CTR_TEST_CHECK_EQ(DecalGlobal_GetIconTexture(&icon), 701, "an arbitrary icon can use a host texture without a character identity");
	ResetDrawing();
	s_buffer.primMem.guardEnd = (char *)s_glyphs + sizeof(s_glyphs);
	DecalHUD_DrawPolyFT4(&icon, 100, 40, &s_buffer.primMem, s_originalOT, 1, FP(1));
	DR_PSYX_TEX *bind = NativeGpuLinks_ToHostPointer(s_originalOT[0]);
	POLY_FT4 *quad = NativeGpuLinks_ToHostPointer(bind->tag & 0xffffff);
	DR_PSYX_TEX *reset = NativeGpuLinks_ToHostPointer(quad->tag & 0xffffff);
	CTR_TEST_CHECK_EQ(bind->code[0] & 0xffffff, 701, "the generic decal path binds the registered host texture");
	CTR_TEST_CHECK_EQ(bind->code[1], 8u | (10u << 16), "host texture dimensions come from the arbitrary icon, not the character format");
	CTR_TEST_CHECK(quad->x1 - quad->x0 == 7 && quad->y2 - quad->y0 == 9, "generic host icons retain their own dimensions");
	CTR_TEST_CHECK_EQ(reset->code[0] & 0xffffff, 0, "generic host icons restore normal texture sampling after the draw");
	LOAD_RefreshCharacterIcons();
	CTR_TEST_CHECK_EQ(DecalGlobal_GetIconTexture(&icon), 701, "refreshing character resources preserves unrelated host icon bindings");
	DecalGlobal_RegisterIconTexture(&binding, &icon, 703);
	CTR_TEST_CHECK_EQ(DecalGlobal_GetIconTexture(&icon), 703, "re-registering a binding replaces its texture without duplicating the registry entry");
	DecalGlobal_UnregisterIconTexture(&unrelated);
	CTR_TEST_CHECK_EQ(DecalGlobal_GetIconTexture(&s_icon), 0, "unregistering an icon restores its normal retail sampling");
	CTR_TEST_CHECK_EQ(DecalGlobal_GetIconTexture(&icon), 703, "removing another binding does not invalidate a retained texture");
	DecalGlobal_RegisterIconTexture(&binding, &icon, 0);
	CTR_TEST_CHECK_EQ(DecalGlobal_GetIconTexture(&icon), 0, "registering texture zero removes the host override");
	DecalGlobal_UnregisterIconTexture(&binding);
	CTR_TEST_CHECK_EQ(DecalGlobal_GetIconTexture(&icon), 0, "unregistering an already removed binding is harmless");
}

int main(void)
{
	static u32 colors[4];
	sdata->gGT = &s_tracker;
	s_tracker.backBuffer = &s_buffer;
	s_tracker.pushBuffer_UI.ptrOT = s_originalOT;
	s_atlas.group.numIcons = 48;
	s_atlas.icons[0] = &s_icon;
	s_atlas.icons[0x2f] = &s_icon;
	s_atlas.icons[0x24] = &s_icon;
	s_atlas.icons[0x25] = &s_icon;
	s_atlas.icons[0x2c] = &s_icon;
	s_atlas.icons[0x2e] = &s_icon;
	s_tracker.iconGroup[0] = &s_atlas.group;
	s_icon.texLayout.u1 = s_icon.texLayout.u3 = 12;
	s_icon.texLayout.v2 = s_icon.texLayout.v3 = 10;
	data.ptrColor[ORANGE] = colors;
	data.font_charPixWidth[FONT_SMALL] = 13;
	data.trigApprox[0].cos = FP(1.0);
	NativeGpuLinks_RegisterRangeChecked("font test primitives", s_glyphs, sizeof(s_glyphs));
	NativeGpuLinks_RegisterRangeChecked("tracker test primitives", s_trackerQuads, sizeof(s_trackerQuads));

	CTR_TEST_SECTION("native screen icons bypass projected vertex binding");
	ResetDrawing();
	g_config.renderer = RENDERER_NATIVE;
	DecalHUD_DrawPolyFT4(&s_icon, 100, 40, &s_buffer.primMem, s_originalOT, 1, FP(1));
	CTR_TEST_CHECK_EQ(screenBindings, 0, "native icon uses screen coordinates");
	const struct NativeScreenImage *image = (const void *)s_glyphs;
	CTR_TEST_CHECK(image->code == NATIVE_SCREEN_IMAGE && image->blend && image->points[3].y == 50 &&
	               image->uv[3][0] == 12 && image->uv[3][1] == 10, "raw icon stores native geometry and texture corners");
	ResetDrawing();
	g_config.renderer = RENDERER_PGXP_PERSPECTIVE;
	DecalHUD_DrawPolyFT4(&s_icon, 100, 40, &s_buffer.primMem, s_originalOT, 1, FP(1));
	CTR_TEST_CHECK_EQ(screenBindings, 4, "compatibility icon maintains all four shadow entries");
	g_config.renderer = RENDERER_CLASSIC;

	CTR_TEST_SECTION("rotated menu arrows preserve their center");
	for (int aspect = 0; aspect < 4; aspect++)
	{
		g_config.aspectRatio = aspect;
		ResetDrawing();
		Color white = {.r = 255, .g = 255, .b = 255};
		DecalHUD_Arrow2D(&s_icon, 100, 50, &s_buffer.primMem, s_originalOT, white, white, white, white, 0, FP(1.0), 0);
		CTR_TEST_CHECK_EQ(s_glyphs[0].x0, 100 + Widescreen_ScaleWidth(-6), "arrow left edge follows widescreen around its center");
		CTR_TEST_CHECK_EQ(s_glyphs[0].x1, 100 + Widescreen_ScaleWidth(7), "arrow right edge follows widescreen around its center");
		CTR_TEST_CHECK_EQ(s_glyphs[0].y0, 45, "arrow vertical extent stays unchanged");
	}

	CTR_TEST_SECTION("widescreen edge insets");
	CTR_TEST_SECTION("tracker quadrants scale around the tracked driver");
	int trackerX[4][2];
	int trackerY[4][2];
	g_config.aspectRatio = 0;
	ResetDrawing();
	s_buffer.primMem.cursor = s_trackerQuads;
	sdata->wumpaShineTheta = 0x1234ff00;
	UI_TrackerBG(&s_icon, 100, 40, &s_buffer.primMem, s_originalOT, 0, FP(1.0), FP(1.0), 0, 112);
	CTR_TEST_CHECK_EQ(sdata->wumpaShineTheta, 0x12340000, "tracker phase wraps without carrying into the upper halfword");
	for (int i = 0; i < 4; i++)
	{
		POLY_FT4 *quad = &s_trackerQuads[i];
		trackerX[i][0] = quad->x0;
		trackerX[i][1] = quad->x1;
		trackerY[i][0] = quad->y0;
		trackerY[i][1] = quad->y2;
	}
	g_config.aspectRatio = 3;
	ResetDrawing();
	s_buffer.primMem.cursor = s_trackerQuads;
	UI_TrackerBG(&s_icon, 100, 40, &s_buffer.primMem, s_originalOT, 0, FP(1.0), FP(1.0), 0, 112);
	for (int i = 0; i < 4; i++)
	{
		POLY_FT4 *quad = &s_trackerQuads[i];
		CTR_TEST_CHECK_EQ(quad->x0, 112 + Widescreen_ScaleWidth(trackerX[i][0] - 112), "tracker quadrant starts at the corrected horizontal position");
		CTR_TEST_CHECK_EQ(quad->x1, 112 + Widescreen_ScaleWidth(trackerX[i][1] - 112), "tracker quadrant ends at the corrected horizontal position");
		CTR_TEST_CHECK_EQ(quad->y0, trackerY[i][0], "tracker quadrant top stays unchanged");
		CTR_TEST_CHECK_EQ(quad->y2, trackerY[i][1], "tracker quadrant bottom stays unchanged");
	}
	const int shadowWidths[][2] = {{12, 4}, {9, 3}, {9, 3}, {6, 2}};
	const int expectedInsets[] = {0, 6, 4, 10};
	for (int aspect = 0; aspect < 4; aspect++)
	{
		g_config.aspectRatio = aspect;
		int centered = Widescreen_CenteredEdgeShift(49);
		CTR_TEST_CHECK_EQ(Widescreen_ScaleWidth(12), shadowWidths[aspect][0], "standard menu shadow offset follows the aspect ratio");
		CTR_TEST_CHECK_EQ(Widescreen_ScaleWidth(4), shadowWidths[aspect][1], "small menu shadow offset follows the aspect ratio");
		CTR_TEST_CHECK_EQ(centered, expectedInsets[aspect], "centered inset scales each edge for the selected aspect ratio");
		CTR_TEST_CHECK(Widescreen_FixedEdgeShift(49) == 2 * centered, "fixed-edge shift matches both centered edge movements");
	}
	CTR_TEST_SECTION("character selection rectangles follow portrait compression");
	for (int aspect = 0; aspect < 4; aspect++)
	{
		g_config.aspectRatio = aspect;
		RECT frame = {100, 50, 52, 33};
		RECT highlight = {103, 52, 46, 29};
		Widescreen_CompressRect(&frame);
		Widescreen_CompressRect(&highlight);
		CTR_TEST_CHECK_EQ(2 * frame.x + frame.w, 252, "frame remains centered on the portrait");
		CTR_TEST_CHECK_EQ(2 * highlight.x + highlight.w, 252, "selection highlight remains centered on the portrait");
		CTR_TEST_CHECK_EQ(frame.w, 52 - 2 * Widescreen_CenteredEdgeShift(52), "frame width follows the portrait aspect correction");
		CTR_TEST_CHECK_EQ(frame.y, 50, "frame vertical position is unchanged");
		CTR_TEST_CHECK_EQ(frame.h, 33, "frame height is unchanged");
	}
	CTR_TEST_SECTION("character grid spacing follows each layout center");
	for (int aspect = 0; aspect < 4; aspect++)
	{
		g_config.aspectRatio = aspect;
		for (int center = 154; center <= 250; center += 96)
		{
			const int left = center + Widescreen_ScaleWidth(-96);
			const int right = center + Widescreen_ScaleWidth(96);
			CTR_TEST_CHECK_EQ(left + right, 2 * center, "the grid remains centered on its original layout");
			const int innerLeft = center + Widescreen_ScaleWidth(-32);
			const int innerRight = center + Widescreen_ScaleWidth(32);
			CTR_TEST_CHECK(abs((innerRight - innerLeft) - (innerLeft - left)) <= 1,
			               "the center gap matches neighboring columns within one pixel");
			if (aspect == 0)
			{
				CTR_TEST_CHECK_EQ(left, center - 96, "4:3 retains the original grid position");
			}
		}
	}
	g_config.aspectRatio = 0;
	CTR_TEST_CHECK_EQ(Widescreen_ScaleXFromAnchor(400, 500), 400, "4:3 preserves map coordinates");
	g_config.aspectRatio = 1;
	CTR_TEST_CHECK_EQ(Widescreen_ScaleXFromAnchor(400, 500), 424, "16:9 shifts the map edge toward its right anchor");
	CTR_TEST_CHECK_EQ(Widescreen_ScaleXFromAnchor(500, 500), 500, "the map anchor stays fixed");
	CTR_TEST_CHECK_EQ(Widescreen_ScaleXFromAnchor(600, 500), 576, "coordinates on the other side move toward the anchor");
	g_config.aspectRatio = 3;
	CTR_TEST_CHECK_EQ(Widescreen_ScaleXFromAnchor(350, 440), 388, "the three-player map uses its shifted anchor");
	g_config.aspectRatio = 0;

	CTR_TEST_SECTION("wumpa and weapon shine quadrants");
	for (int aspect = 0; aspect < 4; aspect++)
	{
		g_config.aspectRatio = aspect;
		ResetDrawing();
		UI_WeaponBG_DrawShine(&s_icon, 100, 40, &s_buffer.primMem, s_originalOT, 1, FP(1.0), FP(1.0), 0);
		CTR_TEST_CHECK(s_buffer.primMem.cursor == s_glyphs + 4, "the shine emits four quadrants");
		CTR_TEST_CHECK(s_glyphs[0].x1 >= s_glyphs[1].x1, "upper quadrants meet at the center without a gap");
		CTR_TEST_CHECK(s_glyphs[2].x1 >= s_glyphs[3].x1, "lower quadrants meet at the center without a gap");
		CTR_TEST_CHECK_EQ(s_glyphs[0].x0, s_glyphs[2].x0, "left quadrants share their outer edge");
		CTR_TEST_CHECK_EQ(s_glyphs[1].x0, s_glyphs[3].x0, "right quadrants share their outer edge");
		if (aspect == 0)
		{
			CTR_TEST_CHECK_EQ(s_glyphs[0].x0, 100, "4:3 preserves the original shine position");
			CTR_TEST_CHECK_EQ(s_glyphs[1].x0, 123, "4:3 preserves the mirrored shine edge");
		}
	}
	g_config.aspectRatio = 0;

	CTR_TEST_SECTION("map marker alignment");
	g_config.aspectRatio = 3;
	ResetDrawing();
	int mapLeft = Widescreen_ScaleXFromAnchor(400, 500);
	int markerX = Widescreen_ScaleXFromAnchor(400, 500) - Widescreen_CenteredEdgeShift(12);
	Color markerColor = {0};
	DecalHUD_DrawPolyGT4(&s_icon, markerX, 40, &s_buffer.primMem, s_originalOT,
	                     markerColor, markerColor, markerColor, markerColor, 0, FP(1.0));
	CTR_TEST_CHECK_EQ(s_glyphs[0].x0, mapLeft, "the marker left edge follows the transformed map edge at 21:9");
	g_config.aspectRatio = 0;

	CTR_TEST_SECTION("scaled font emits real geometry with alignment and ordering-table ownership");
	ResetDrawing();
	DecalFont_DrawLineScaledOT("AB", 100, 40, FONT_SMALL, JUSTIFY_RIGHT | ORANGE, FP(0.5), s_targetOT);
	CTR_TEST_CHECK(s_buffer.primMem.cursor == s_glyphs + 2, "scaled drawing emits both glyph packets");
	CTR_TEST_CHECK_EQ(s_glyphs[0].x0, 87, "the right-aligned origin uses the scaled total width");
	CTR_TEST_CHECK_EQ(s_glyphs[1].x0, 93, "glyph positions scale the cumulative advance");
	CTR_TEST_CHECK_EQ(s_glyphs[0].y0, 40, "scaling preserves the requested baseline");
	CTR_TEST_CHECK_EQ(GlyphWidth(0), 6, "half-scale glyph geometry has half the atlas width in 4:3");
	CTR_TEST_CHECK_EQ(s_glyphs[0].y2 - s_glyphs[0].y0, 5, "half-scale glyph geometry has half the atlas height");
	CTR_TEST_CHECK(NativeGpuLinks_ToHostPointer(s_targetOT[0]) == &s_glyphs[1], "glyphs are linked into the requested ordering table");
	CTR_TEST_CHECK(NativeGpuLinks_ToHostPointer(s_glyphs[1].tag & 0xffffffu) == &s_glyphs[0], "glyphs retain their primitive chain");
	CTR_TEST_CHECK_EQ(s_originalOT[0], NATIVE_GPU_LINK_TERMINATOR, "the caller's ordering table receives no glyph packets");
	CTR_TEST_CHECK(s_tracker.pushBuffer_UI.ptrOT == s_originalOT, "scaled drawing restores the caller's ordering table");

	ResetDrawing();
	DecalFont_DrawLineScaledOT("AB", 100, 40, FONT_SMALL, JUSTIFY_CENTER | ORANGE, FP(0.5), s_targetOT);
	CTR_TEST_CHECK_EQ(s_glyphs[0].x0, 94, "center alignment uses half the scaled width");
	ResetDrawing();
	data.font_indentPixDimensions[FONT_SMALL * 2] = 2;
	data.font_indentPixDimensions[FONT_SMALL * 2 + 1] = 4;
	DecalFont_DrawLineScaledOT("\1A", 100, 40, FONT_SMALL, ORANGE, FP(0.5), s_targetOT);
	CTR_TEST_CHECK_EQ(s_glyphs[0].x0, 101, "accent horizontal offsets scale with their glyphs");
	CTR_TEST_CHECK_EQ(s_glyphs[0].y0, 42, "accent vertical offsets scale with their glyphs");
	CTR_TEST_CHECK_EQ(s_glyphs[1].x0, 100, "accent placeholders still have zero advance");
	ResetDrawing();
	DecalFont_DrawLineScaledOT("\3N", 100, 40, FONT_SMALL, JUSTIFY_RIGHT | ORANGE, FP(1.0), s_targetOT);
	CTR_TEST_CHECK_EQ(DecalFont_GetLineWidth("\3N", FONT_SMALL), 13, "PAL tilde does not affect text width");
	CTR_TEST_CHECK(s_buffer.primMem.cursor == s_glyphs + 2, "PAL tilde and its letter both draw");
	CTR_TEST_CHECK_EQ(s_glyphs[0].x0, 89, "PAL tilde is positioned above the following letter");
	CTR_TEST_CHECK_EQ(s_glyphs[1].x0, 87, "PAL tilde does not advance the following letter");
	CTR_TEST_CHECK_EQ(s_glyphs[0].y0, 35, "the small tilde uses the PAL vertical offset");
	CTR_TEST_CHECK_EQ(GlyphWidth(0), 9, "the small tilde uses three-quarter PAL scale");
	data.font_charPixWidth[FONT_BIG] = 17;
	ResetDrawing();
	DecalFont_DrawLineOT("\3N", 100, 40, FONT_BIG, ORANGE, s_targetOT);
	CTR_TEST_CHECK_EQ(s_glyphs[0].y0, 29, "the big tilde uses its PAL vertical offset");
	CTR_TEST_CHECK_EQ(GlyphWidth(0), 9, "the big tilde uses the PAL scale");
	ResetDrawing();
	DecalFont_DrawLineOT("A\3NO", 0, 40, FONT_SMALL, ORANGE, s_targetOT);
	CTR_TEST_CHECK_EQ(s_glyphs[2].x0, 13, "the N immediately follows the preceding letter");
	CTR_TEST_CHECK_EQ(s_glyphs[3].x0, 26, "the letter after N retains normal spacing");

	CTR_TEST_SECTION("PAL punctuation and inline colors");
	data.font_charPixHeight[FONT_SMALL] = 10;
	ResetDrawing();
	DecalFont_DrawLineOT("\"A", 20, 40, FONT_SMALL, ORANGE, s_targetOT);
	CTR_TEST_CHECK(s_buffer.primMem.cursor == s_glyphs + 3, "quotation marks draw two apostrophes and one following glyph");
	CTR_TEST_CHECK_EQ(s_glyphs[1].x0 - s_glyphs[0].x0, 4, "quotation marks use small-font apostrophe spacing");
	CTR_TEST_CHECK_EQ(s_glyphs[2].x0, 33, "quotation marks advance by one character");
	ResetDrawing();
	DecalFont_DrawLineOT("#$&", 20, 40, FONT_SMALL, ORANGE, s_targetOT);
	CTR_TEST_CHECK(s_buffer.primMem.cursor == s_glyphs + 3, "Spanish punctuation and ordinal indicator draw");
	CTR_TEST_CHECK(s_glyphs[0].x0 > s_glyphs[0].x1 && s_glyphs[1].x0 > s_glyphs[1].x1,
	               "inverted punctuation rotates the glyphs by half a turn");
	CTR_TEST_CHECK_EQ(s_glyphs[2].y0, 37, "ordinal indicator uses the PAL vertical offset");
	static u32 alternateColors[4] = {0x00000012, 0x00000012, 0x00000012, 0x00000012};
	data.ptrColor[WHITE] = alternateColors;
	ResetDrawing();
	DecalFont_DrawLineOT("A~04B", 100, 40, FONT_SMALL, JUSTIFY_RIGHT | ORANGE, s_targetOT);
	CTR_TEST_CHECK_EQ(DecalFont_GetLineWidth("A~04B", FONT_SMALL), 26, "inline color markers do not add width");
	CTR_TEST_CHECK_EQ(s_glyphs[0].x0, 74, "alignment ignores inline color markers");
	CTR_TEST_CHECK(s_buffer.primMem.cursor == s_glyphs + 2 && s_glyphs[1].r0 == 0x12,
	               "inline color changes the following glyph without drawing the marker");
	CTR_TEST_CHECK_EQ(DecalFont_GetLineWidthStrlen("~04A", 2, FONT_SMALL), 26,
	                  "a truncated color marker is not consumed");
	CTR_TEST_CHECK_EQ(DecalFont_GetLineWidth("~99A", FONT_SMALL), 52,
	                  "out-of-range color markers do not index the palette");

	CTR_TEST_SECTION("small glyphs retain widescreen compression after fractional scaling");
	const int halfWidths[] = { 6, 4, 4, 3 };
	const int fractionalWidths[] = { 6, 4, 5, 3 };
	const int fullWidths[] = { 13, 9, 10, 7 };
	const int halfAdvances[] = {6, 4, 5, 3};
	const int fullAdvances[] = {13, 9, 10, 7};
	const int lineWidths[] = {26, 19, 21, 14};
	for (int aspect = 0; aspect < 4; aspect++)
	{
		g_config.aspectRatio = aspect;
		s_icon.texLayout.u1 = s_icon.texLayout.u3 = 12;
		ResetDrawing();
		DecalFont_DrawLineScaledOT("AB", 100, 40, FONT_SMALL, JUSTIFY_RIGHT | ORANGE, FP(0.5), s_targetOT);
		CTR_TEST_CHECK_EQ(GlyphWidth(0), halfWidths[aspect], "half-size glyphs use the requested display proportions");
		CTR_TEST_CHECK_EQ(s_glyphs[1].x0 - s_glyphs[0].x0, halfAdvances[aspect], "scaled text advances with the display aspect");
		CTR_TEST_CHECK_EQ(s_glyphs[0].y0, 40, "aspect correction preserves the text baseline");
		CTR_TEST_CHECK_EQ(s_glyphs[0].y2 - s_glyphs[0].y0, 5, "aspect correction does not alter glyph height");
		CTR_TEST_CHECK_EQ(s_glyphs[0].x2, s_glyphs[0].x0, "the lower left edge follows the corrected upper edge");
		CTR_TEST_CHECK_EQ(s_glyphs[0].x3, s_glyphs[0].x1, "the lower right edge follows the corrected upper edge");

		// The advance and both glyph edges use the same cumulative transform.
		s_icon.texLayout.u1 = s_icon.texLayout.u3 = 13;
		ResetDrawing();
		DecalFont_DrawLineScaledOT("A", 100, 40, FONT_SMALL, ORANGE, FP(0.49), s_targetOT);
		CTR_TEST_CHECK_EQ(GlyphWidth(0), fractionalWidths[aspect], "fractional scale and aspect are combined before rounding");

		ResetDrawing();
		DecalFont_DrawLineOT("AB", 100, 40, FONT_SMALL, JUSTIFY_RIGHT | ORANGE, s_targetOT);
		CTR_TEST_CHECK_EQ(GlyphWidth(0), fullWidths[aspect], "ordinary drawing retains its original aspect-corrected geometry");
		CTR_TEST_CHECK_EQ(s_glyphs[1].x0 - s_glyphs[0].x0, fullAdvances[aspect], "ordinary text advances with the display aspect");
		CTR_TEST_CHECK(s_tracker.pushBuffer_UI.ptrOT == s_originalOT, "ordinary drawing restores the ordering table");
		CTR_TEST_CHECK_EQ(DecalFont_GetLineWidth("AB", FONT_SMALL), lineWidths[aspect], "reported width matches the widescreen text layout");
		int rightAlignedX = s_glyphs[0].x0;
		ResetDrawing();
		DecalFont_DrawLineOT("AB", 100, 40, FONT_SMALL, ORANGE, s_targetOT);
		CTR_TEST_CHECK_EQ(s_glyphs[0].x0 - rightAlignedX, lineWidths[aspect], "right alignment uses the displayed line width");
		int leftAlignedX = s_glyphs[0].x0;
		ResetDrawing();
		DecalFont_DrawLineOT("AB", 100, 40, FONT_SMALL, JUSTIFY_CENTER | ORANGE, s_targetOT);
		CTR_TEST_CHECK_EQ(leftAlignedX - s_glyphs[0].x0, lineWidths[aspect] / 2, "center alignment uses the displayed line width");
		ResetDrawing();
		DecalFont_DrawLineOT("AAA", 100, 40, FONT_SMALL, ORANGE, s_targetOT);
		CTR_TEST_CHECK_EQ(s_glyphs[0].x1, s_glyphs[1].x0, "adjacent glyph edges share the same rounded coordinate");
		CTR_TEST_CHECK_EQ(s_glyphs[1].x1, s_glyphs[2].x0, "rounding does not create gaps or overlaps between glyphs");
		if (aspect != 0)
		{
			CTR_TEST_CHECK(s_preciseRight[0] == s_preciseLeft[1], "subpixel edges meet without rounding gaps");
			CTR_TEST_CHECK(s_preciseRight[1] == s_preciseLeft[2], "subpixel edges stay aligned across the line");
		}
	}
	CTR_TEST_SECTION("multiline wrapping uses displayed width");
	ResetDrawing();
	screenElements.memory = &s_buffer.primMem;
	DecalFont_DrawLineOT("AAA", 100, 40, FONT_SMALL, ORANGE, s_targetOT);
	CTR_TEST_CHECK_EQ(screenElements.count, 3, "one identity per emitted glyph");
	uint64_t first = screenElements.items[0].key;
	CTR_TEST_CHECK(first != screenElements.items[1].key, "repeated letters have separate identities");
	ResetDrawing();
	DecalFont_DrawLineOT("AB", 10, 10, FONT_SMALL, ORANGE, s_targetOT);
	DecalFont_DrawLineOT("AAA", 130, 48, FONT_SMALL, WHITE, s_targetOT);
	CTR_TEST_CHECK(screenElements.items[2].key == first, "preceding text, motion and tint preserve glyph identity");
	CTR_TEST_CHECK(screenElements.items[0].key != first, "another line never borrows the first glyph");
	free(screenElements.items);
	screenElements = (struct ScreenElementCapture){0};

	char wrappedText[] = "AB AB";
	g_config.aspectRatio = 0;
	ResetDrawing();
	CTR_TEST_CHECK_EQ(DecalFont_DrawMultiLine(wrappedText, 10, 20, 50, FONT_SMALL, ORANGE), 20,
	                  "4:3 wraps text that exceeds the available width");
	g_config.aspectRatio = 3;
	ResetDrawing();
	CTR_TEST_CHECK_EQ(DecalFont_DrawMultiLine(wrappedText, 10, 20, 50, FONT_SMALL, ORANGE), 10,
	                  "21:9 keeps the narrower text on one line");

	CTR_TEST_SECTION("starting lights stay adjacent and centered");
	static POLY_FT4 lights[4];
	NativeGpuLinks_RegisterRangeChecked("starting light primitives", lights, sizeof(lights));
	for (int i = 0; i < 4; i++)
	{
		s_tracker.trafficLights.all[i] = &s_icon;
	}
	s_icon.texLayout.u1 = s_icon.texLayout.u3 = 24;
	s_icon.texLayout.v2 = s_icon.texLayout.v3 = 24;
	for (int players = 1; players <= 4; players++)
	{
		s_tracker.numPlyrCurrGame = players;
		s_tracker.pushBuffer[0].rect = (RECT){players > 2 ? 259 : 0, 0, players > 2 ? 253 : 512, 106};
		s_tracker.pushBuffer[0].ptrOT = s_targetOT;
		for (int aspect = 0; aspect < 4; aspect++)
		{
			g_config.aspectRatio = aspect;
			s_buffer.primMem.cursor = lights;
			s_targetOT[0] = NATIVE_GPU_LINK_TERMINATOR;
			const struct DotLightSequence sequence = {.timer = 960, .players = 1};
			DotLights_Draw(&s_tracker, &sequence, NULL);
			RECT bounds;
			CTR_TEST_CHECK(DotLights_GetBounds(&s_tracker, 0, 960, &bounds), "visible lights provide bounds");
			for (int i = 0; i < 3; i++)
			{
				CTR_TEST_CHECK_EQ(lights[i].x1, lights[i + 1].x0, "adjacent lights have no widescreen gaps");
			}
			CTR_TEST_CHECK_EQ(lights[0].x0 + s_tracker.pushBuffer[0].rect.x, bounds.x, "bounds begin at the first light");
			CTR_TEST_CHECK_EQ(lights[3].x1 + s_tracker.pushBuffer[0].rect.x, bounds.x + bounds.w, "bounds end at the last light");
			CTR_TEST_CHECK(abs(2 * bounds.x + bounds.w - (2 * s_tracker.pushBuffer[0].rect.x + s_tracker.pushBuffer[0].rect.w)) <= 1,
			               "the light group remains centered in its viewport");
		}
	}
	CTR_TEST_SECTION("start lights sample motion without replaying countdown events");
	s_tracker.numPlyrCurrGame = 1;
	s_tracker.pushBuffer[0].rect = (RECT){0, 0, 512, 240};
	s_tracker.elapsedTimeMS = 32;
	s_tracker.gameMode1 = 0;
	struct Icon greenIcon = s_icon;
	greenIcon.texLayout.u0 = 1;
	s_tracker.trafficLights.all[DOT_LIGHT_GREEN_INDEX] = &greenIcon;
	s_tracker.trafficLightsTimer = 8;
	sdata->trafficLightsTimer_prevFrame = 40;
	lightSounds = 0;
	const struct DotLightSequence moving = {.timer = -320, .step = 32, .players = 1};
	struct NativeScreenGroup group;
	RECT previous, current;
	DotLights_GetBounds(&s_tracker, 0, moving.timer + moving.step, &previous);
	DotLights_GetBounds(&s_tracker, 0, moving.timer, &current);
	s_buffer.primMem.cursor = lights;
	s_targetOT[0] = NATIVE_GPU_LINK_TERMINATOR;
	CTR_TEST_CHECK(DotLights_Draw(&s_tracker, &moving, &group) == 1 &&
	               group.dy == current.y - previous.y && !group.dx && group.packets.first == (uintptr_t)lights &&
	               group.packets.end == (uintptr_t)s_buffer.primMem.cursor, "each panel moves only its own four lights");
	const struct DotLightSequence beforeGreen = DotLights_AdvanceRace(&s_tracker);
	s_buffer.primMem.cursor = lights;
	s_targetOT[0] = NATIVE_GPU_LINK_TERMINATOR;
	DotLights_Draw(&s_tracker, &beforeGreen, NULL);
	CTR_TEST_CHECK_EQ(lights[DOT_LIGHT_GREEN_INDEX].u0, s_icon.texLayout.u0, "prediction past zero cannot turn the lamp green early");
	CTR_TEST_CHECK_EQ(lightSounds, 0, "prediction past zero cannot sound the green cue early");
	s_tracker.trafficLightsTimer = DOT_LIGHT_TIMER_GREEN;
	const struct DotLightSequence green = DotLights_AdvanceRace(&s_tracker);
	CTR_TEST_CHECK_EQ(lightSounds, 1, "green sounds once even before any presentation");
	s_tracker.trafficLightsTimer = DOT_LIGHT_TIMER_HIDE;
	for (int i = 0; i < 3; i++)
	{
		s_buffer.primMem.cursor = lights;
		s_targetOT[0] = NATIVE_GPU_LINK_TERMINATOR;
		s_tracker.gameMode1 = i == 2 ? PAUSE_ALL : 0;
		DotLights_Draw(&s_tracker, &green, NULL);
		CTR_TEST_CHECK_EQ(lights[DOT_LIGHT_GREEN_INDEX].u0, greenIcon.texLayout.u0, "the lamp stays green on every presentation after the cue");
		RECT expected;
		DotLights_GetBounds(&s_tracker, 0, 0, &expected);
		CTR_TEST_CHECK_EQ(lights[0].y0, expected.y, "drawing uses the captured countdown");
	}
	CTR_TEST_CHECK_EQ(lightSounds, 1, "drawing never repeats the cue");
	CTR_TEST_CHECK_EQ(sdata->trafficLightsTimer_prevFrame, DOT_LIGHT_TIMER_GREEN, "drawing never commits a newer timer");
	s_tracker.trafficLights.all[DOT_LIGHT_GREEN_INDEX] = &s_icon;
	s_tracker.gameMode1 = 0;
	TestCustomCharacterIcons();
	TestRecordCharacterIcons();
	TestAdventureCharacterIcons();
	TestHostIconTextures();
	return CtrTest_Summary();
}

struct ScreenElementCapture screenElements;
