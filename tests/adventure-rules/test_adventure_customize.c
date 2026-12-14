#include <shared/ctr_test.h>
#include <string.h>
#include "retail_fixture.h"
#include <common.h>
#include <character_reference.h>
#include <game/adventure-rules/AdventureRules.c>
#include <game/adventure-rules/AdventureProgress.c>
#include <game/adventure-rules/AdventureValidation.c>
#include <game/LevelInfo.c>
#include <platform/config/native_config.h>

struct sData sdata_static;
struct Data data;
NativeConfig g_config;

static struct RetailFixture s_fixture;
static struct AdventureRules s_retail;
static struct AdventureRules s_active;
static int s_begun;

const struct AdventureRules *AdventureSession_Rules(void) { return &s_active; }
const struct AdventureRules *AdventureSession_RetailRules(void) { return &s_retail; }
int AdventureSession_TokenColor(int level) { return s_fixture.source.tokenColorByLevel[level]; }
const char *AdventureBosses_Name(const struct AdventureBoss *boss) { return boss->custom[0] != '\0' ? boss->custom : "RETAIL"; }
void AdventureBosses_FullName(const struct AdventureBoss *boss, char *buffer, size_t capacity) { snprintf(buffer, capacity, "%s", AdventureBosses_Name(boss)); }
void RECTMENU_ClearInput(void) {}
static struct CharacterReference s_pickedFrom;
static MM_CharacterPicked s_picked;
void MM_Characters_Pick(struct CharacterReference current, MM_CharacterPicked picked)
{
	s_pickedFrom = current;
	s_picked = picked;
}
void AdventureSession_Customize(const struct AdventureRules *rules)
{
	s_active = *rules;
	s_begun++;
}
int NativeTrackLibrary_IsEnabled(const struct NativeTrackMetadata *track) { (void)track; return 1; }

// Every text is its number, so that rows can be told apart.
const char *LANG_GetString(s32 index)
{
	static char values[LNG_EXPANDED_STRING_END][16];
	snprintf(values[index], sizeof(values[index]), "T%d", (int)index);
	return values[index];
}

static char s_prompt[2][400];
static int s_prompts;

s32 DecalFont_GetLineWidth(char *text, s16 font) { (void)font; return (s32)strlen(text); }
void DecalFont_DrawLineOT(char *text, s16 x, s16 y, s16 font, s16 flags, u32 *ot)
{
	(void)y; (void)flags; (void)ot;
	if (x == 0x100 && font == FONT_SMALL && s_prompts < 2)
	{
		snprintf(s_prompt[s_prompts++], sizeof(s_prompt[0]), "%s", text);
	}
}
s32 DecalFont_DrawMultiLine(char *text, s16 x, s16 y, s16 width, s16 font, s16 flags)
{
	(void)x; (void)y; (void)width; (void)font; (void)flags;
	snprintf(s_prompt[s_prompts++], sizeof(s_prompt[0]), "%s", text);
	return 0;
}
int OtherFX_Play(u32 soundID, int flags) { (void)soundID; (void)flags; return 0; }
void RECTMENU_DrawInnerRect(RECT *rect, int inset, u32 *ot) { (void)rect; (void)inset; (void)ot; }
void RECTMENU_DrawFullRect(struct RectMenu *menu, RECT *rect) { (void)menu; (void)rect; }
void CTR_Box_DrawGradientBox(RECT *rect, const Color *top, const Color *bottom, u32 *ot, struct PrimMem *prims)
{ (void)rect; (void)top; (void)bottom; (void)ot; (void)prims; }
void CTR_Box_DrawSolidBox(RECT *rect, const Color *color, u32 *ot, struct PrimMem *prims) { (void)rect; (void)color; (void)ot; (void)prims; }
void CTR_Box_DrawClearBox(const RECT *rect, const Color *color, s32 transparency, u32 *ot, struct PrimMem *prims)
{ (void)rect; (void)color; (void)transparency; (void)ot; (void)prims; }

#include <game/230/adventure-customize/MM_AdventureCustomize.c>

static struct GameTracker s_tracker;
static struct DB s_buffer;

static void Frame(int tapped)
{
	sdata->frameCounter++;
	s_prompts = 0;
	memset(s_prompt, 0, sizeof(s_prompt));
	sdata->gGamepads->gamepad[0].buttonsTapped = tapped;
	sdata->adventureCustomizeMenu.funcPtr(&sdata->adventureCustomizeMenu);
}

static void Select(int kind, int index, int detail)
{
	const struct CustomizeRows list = Customize_Rows();
	for (int row = 0; row < list.count; row++)
	{
		if (list.rows[row].kind == kind && list.rows[row].index == index && list.rows[row].detail == detail)
		{
			s_customize.rowOfPage[s_customize.page] = (s16)row;
			// Drawn once, as the player would see it before pressing anything.
			Frame(0);
			return;
		}
	}
	CtrTest_Bail("no such row on this page");
}

static void Press(int kind, int index, int detail, int button)
{
	Select(kind, index, detail);
	Frame(button);
}

static void ChooseLevel(int level)
{
	for (int i = 0; i < s_customize.levelCount; i++)
	{
		if (s_customize.levels[i] == level)
		{
			s_customize.rowOfPage[CUSTOMIZE_PAGE_LEVELS] = (s16)i;
			Frame(0);
			Frame(BTN_CROSS);
			return;
		}
	}
	CtrTest_Bail("the level is not offered");
}

static void Enter(void)
{
	s_active = s_retail;
	s_begun = 0;
	sdata->ptrDesiredMenu = NULL;
	MM_AdventureCustomize_Enter();
	Frame(0);
}

static bool Left(void)
{
	return sdata->ptrDesiredMenu == &sdata->adventureOptionsMenu;
}

static void OpenPortal(int hub, int portal)
{
	Press(CUSTOMIZE_ROW_HUB, hub, 0, BTN_CROSS);
	Press(CUSTOMIZE_ROW_PORTAL, portal, 0, BTN_CROSS);
}

static void BackToMain(void)
{
	while (s_customize.page != CUSTOMIZE_PAGE_MAIN)
	{
		Frame(BTN_TRIANGLE);
	}
}

static int RowOf(int kind, int index, int detail)
{
	const struct CustomizeRows list = Customize_Rows();
	for (int row = 0; row < list.count; row++)
	{
		if (list.rows[row].kind == kind && list.rows[row].index == index && list.rows[row].detail == detail)
		{
			return row;
		}
	}
	return -1;
}

static void TestLeaving(void)
{
	CTR_TEST_SECTION("Leaving and applying");
	Enter();
	CTR_TEST_CHECK(s_customize.playable && s_prompts == 0, "the original campaign has nothing to say");
	Press(CUSTOMIZE_ROW_APPLY, 0, 0, BTN_CROSS);
	Press(CUSTOMIZE_ROW_FIX, 0, 0, BTN_CROSS);
	CTR_TEST_CHECK(s_begun == 0 && s_customize.page == CUSTOMIZE_PAGE_MAIN, "nor anything to apply or fix");
	Frame(BTN_TRIANGLE);
	CTR_TEST_CHECK(Left(), "Back leaves at once when nothing changed");
	CTR_TEST_CHECK(memcmp(&s_active, &s_retail, sizeof(s_active)) == 0, "and the original campaign stays as it was");

	Enter();
	OpenPortal(ADV_HUB_THE_LOST_RUINS, ADV_RULES_OXIDE_PORTAL);
	Press(CUSTOMIZE_ROW_BOSS_CHARACTER, 0, 0, BTN_CROSS);
	CTR_TEST_CHECK(s_picked != NULL && s_pickedFrom.baseID == PAPU_PAPU, "a boss is chosen among all characters, starting from their own");
	const struct AdventureBoss *boss = &s_customize.rules.bosses[ADV_HUB_THE_LOST_RUINS];
	CTR_TEST_CHECK(s_picked(NULL) == &sdata->adventureCustomizeMenu && !Customize_IsDirty() && s_customize.page == CUSTOMIZE_PAGE_PORTAL,
	               "leaving without a choice returns to the garage as it was");
	s_picked(&(struct CharacterReference){.baseID = PURA, .identity = "my.cat"});
	CTR_TEST_CHECK(boss->character == PURA && strcmp(boss->custom, "my.cat") == 0 && boss->weapons == ADV_BOSS_PAPU_PAPU, "a custom character can wait there");
	s_picked(&(struct CharacterReference){.baseID = POLAR});
	CTR_TEST_CHECK(boss->character == POLAR && boss->custom[0] == '\0', "or any of the game's");
	Press(CUSTOMIZE_ROW_BOSS_WEAPONS, 0, 0, BTN_LEFT);
	Press(CUSTOMIZE_ROW_DESTINATION, 0, 0, BTN_CROSS);
	CTR_TEST_CHECK_EQ(s_customize.levelCount, NITRO_COURT, "a boss races on tracks only");
	ChooseLevel(TURBO_TRACK);
	BackToMain();
	Frame(BTN_TRIANGLE);
	CTR_TEST_CHECK(!Left() && s_customize.page == CUSTOMIZE_PAGE_DISCARD, "Back asks before losing changes");
	Frame(BTN_CROSS);
	CTR_TEST_CHECK(!Left() && s_customize.page == CUSTOMIZE_PAGE_MAIN && Customize_IsDirty(), "No keeps them");
	Press(CUSTOMIZE_ROW_APPLY, 0, 0, BTN_CROSS);
	CTR_TEST_CHECK(s_begun == 1 && s_customize.notice == LNG_EXPANDED_ADVENTURE_CUSTOMIZED, "Apply makes them the new adventure");
	CTR_TEST_CHECK(s_active.bosses[ADV_HUB_THE_LOST_RUINS].character == POLAR && s_active.bosses[ADV_HUB_THE_LOST_RUINS].weapons == ADV_BOSS_RIPPER_ROO &&
	                   s_active.portals[ADV_HUB_THE_LOST_RUINS][ADV_RULES_OXIDE_PORTAL].level == TURBO_TRACK,
	               "with the garage's boss, weapons and track");
	Frame(BTN_TRIANGLE);
	CTR_TEST_CHECK(Left(), "and leaves nothing to lose");

	Enter();
	Press(CUSTOMIZE_ROW_ONE_LAP_CUPS, 0, 0, BTN_RIGHT);
	CTR_TEST_CHECK(s_customize.rules.oneLapCups && s_customize.playable && Customize_IsDirty(), "the gem cups can race a single lap");
	Press(CUSTOMIZE_ROW_APPLY, 0, 0, BTN_CROSS);
	CTR_TEST_CHECK(s_begun == 1 && s_active.oneLapCups, "which Apply keeps");
	Press(CUSTOMIZE_ROW_ONE_LAP_CUPS, 0, 0, BTN_RIGHT);
	CTR_TEST_CHECK(!s_customize.rules.oneLapCups, "until it is turned off again");

	Enter();
	OpenPortal(ADV_HUB_N_SANITY_BEACH, 0);
	Press(CUSTOMIZE_ROW_REWARD, ADV_EVENT_TROPHY_RACE, 0, BTN_LEFT);
	BackToMain();
	Frame(BTN_TRIANGLE);
	Frame(BTN_DOWN);
	Frame(BTN_CROSS);
	CTR_TEST_CHECK(Left() && s_begun == 0, "Yes discards them");
}

static struct AdventureRules s_kept;
static bool s_keeps;
static bool Keep(const struct AdventureRules *rules)
{
	if (s_keeps)
	{
		s_kept = *rules;
	}
	return s_keeps;
}

static void TestOtherRules(void)
{
	CTR_TEST_SECTION("Rules of the library");
	struct RectMenu caller = {0};
	s_begun = 0;
	s_picked = NULL;
	MM_AdventureCustomize_Edit(&s_retail, Keep, &caller);
	Frame(0);
	OpenPortal(ADV_HUB_THE_LOST_RUINS, ADV_RULES_OXIDE_PORTAL);
	Press(CUSTOMIZE_ROW_BOSS_CHARACTER, 0, 0, BTN_CROSS);
	CTR_TEST_CHECK(s_picked != NULL, "a boss is chosen on the same character select");
	s_picked(&(struct CharacterReference){.baseID = POLAR});
	BackToMain();
	s_keeps = false;
	Press(CUSTOMIZE_ROW_APPLY, 0, 0, BTN_CROSS);
	CTR_TEST_CHECK(Customize_IsDirty() && s_customize.notice == LNG_EXPANDED_ADVENTURE_CONFIGURATION_NOT_SAVED, "a failed save keeps the changes to try again");
	s_keeps = true;
	Press(CUSTOMIZE_ROW_APPLY, 0, 0, BTN_CROSS);
	CTR_TEST_CHECK(!Customize_IsDirty() && memcmp(&s_kept, &s_customize.rules, sizeof(s_kept)) == 0, "Apply hands them to whoever opened the screen");
	Frame(BTN_TRIANGLE);
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &caller && s_begun == 0, "which is where Back leads, with the new adventure untouched");
}

static void TestPortal(void)
{
	CTR_TEST_SECTION("A portal");
	Enter();
	OpenPortal(ADV_HUB_N_SANITY_BEACH, 0);
	const struct AdventurePortal *portal = Customize_Portal();
	Press(CUSTOMIZE_ROW_DESTINATION, 0, 0, BTN_CROSS);
	CTR_TEST_CHECK_EQ(s_customize.levelCount, NITRO_COURT + ADV_REWARD_HUB_COUNT + ADV_REWARD_GEM_COUNT, "it can play any track, arena or cup");
	CTR_TEST_CHECK_EQ(s_customize.levels[s_customize.rowOfPage[CUSTOMIZE_PAGE_LEVELS]], CRASH_COVE, "starting from its own");
	ChooseLevel(ROO_TUBES);
	CTR_TEST_CHECK(portal->level == ROO_TUBES && s_customize.page == CUSTOMIZE_PAGE_PORTAL && s_prompts == 1 &&
	                   strstr(s_prompt[0], LANG_GetString(LNG_EXPANDED_ADVENTURE_ALSO_IN)) != NULL,
	               "a track played twice is allowed, and said");
	CTR_TEST_CHECK_EQ(Customize_OtherHubOf(ROO_TUBES), ADV_HUB_N_SANITY_BEACH, "naming where");

	Press(CUSTOMIZE_ROW_EVENT, ADV_EVENT_RELIC_RACE, 0, BTN_CROSS);
	CTR_TEST_CHECK(portal->events[ADV_EVENT_RELIC_RACE] < 0 && RowOf(CUSTOMIZE_ROW_REWARD, ADV_EVENT_RELIC_RACE, 0) < 0, "an event turned off takes its rewards away");
	Press(CUSTOMIZE_ROW_EVENT, ADV_EVENT_RELIC_RACE, 0, BTN_CROSS);
	CTR_TEST_CHECK(portal->events[ADV_EVENT_RELIC_RACE] >= 0 && RowOf(CUSTOMIZE_ROW_REWARD, ADV_EVENT_RELIC_RACE, ADV_RELIC_PLATINUM) >= 0, "and brings them back");
	Press(CUSTOMIZE_ROW_REWARD, ADV_EVENT_RELIC_RACE, ADV_RELIC_PLATINUM, BTN_RIGHT);
	CTR_TEST_CHECK_EQ(s_customize.rules.events[portal->events[ADV_EVENT_RELIC_RACE]].positions[ADV_RELIC_PLATINUM], ADV_REWARD_KIND_KEY, "each time has its own reward");
	char name[CUSTOMIZE_TEXT_SIZE];
	Customize_RowValue(&(struct CustomizeRow){CUSTOMIZE_ROW_REWARD, ADV_EVENT_RELIC_RACE, ADV_RELIC_PLATINUM}, name, sizeof(name));
	CTR_TEST_CHECK(strcmp(name, LANG_GetString(LNG_EXPANDED_ADVENTURE_REWARD_KEY)) == 0, "named as the single prize it is");
	Customize_CounterName(&s_customize.rules, ADV_COUNTER_KEYS, 0, name, sizeof(name));
	CTR_TEST_CHECK(strcmp(name, LANG_GetString(LNG_EXPANDED_ADVENTURE_KEYS)) == 0, "while requirements count several");
	bool offersOther = false;
	for (int i = 0; i < ADV_REWARD_KIND_COUNT; i++)
	{
		Press(CUSTOMIZE_ROW_REWARD, ADV_EVENT_TROPHY_RACE, 0, BTN_RIGHT);
		const int reward = s_customize.rules.events[portal->events[ADV_EVENT_TROPHY_RACE]].positions[0];
		offersOther |= reward == ADV_REWARD_KIND_FINALE || reward == ADV_REWARD_KIND_NONE;
	}
	CTR_TEST_CHECK(!offersOther, "neither nothing nor the end of the adventure is a reward to give");
	CTR_TEST_CHECK(RowOf(CUSTOMIZE_ROW_ACCESS, ADV_ACTIVATION_CHALLENGE, 0) >= 0, "the challenges have requirements of their own");
	Press(CUSTOMIZE_ROW_EVENT, ADV_EVENT_TROPHY_RACE, 0, BTN_CROSS);
	CTR_TEST_CHECK(RowOf(CUSTOMIZE_ROW_ACCESS, ADV_ACTIVATION_CHALLENGE, 0) < 0, "but not without the trophy race before them");

	Press(CUSTOMIZE_ROW_EVENT, ADV_EVENT_CTR_CHALLENGE, 0, BTN_CROSS);
	Press(CUSTOMIZE_ROW_EVENT, ADV_EVENT_RELIC_RACE, 0, BTN_CROSS);
	CTR_TEST_CHECK(portal->events[ADV_EVENT_CTR_CHALLENGE] < 0 && portal->events[ADV_EVENT_RELIC_RACE] >= 0, "the last event of a portal stays on");

	Press(CUSTOMIZE_ROW_DESTINATION, 0, 0, BTN_CROSS);
	ChooseLevel(AdventureRules_CupLevel(2));
	Press(CUSTOMIZE_ROW_EVENT, ADV_EVENT_GEM_CUP, 0, BTN_CROSS);
	CTR_TEST_CHECK(portal->events[ADV_EVENT_GEM_CUP] >= 0, "so a cup cannot be turned off");
	Press(CUSTOMIZE_ROW_CUP_TRACK, 3, 0, BTN_CROSS);
	CTR_TEST_CHECK_EQ(s_customize.levelCount, NITRO_COURT, "a cup races on tracks only");
	ChooseLevel(SLIDE_COLISEUM);
	CTR_TEST_CHECK(s_customize.rules.cupTracks[2][3] == SLIDE_COLISEUM && portal->level == AdventureRules_CupLevel(2), "its races are chosen one by one");
	Press(CUSTOMIZE_ROW_DESTINATION, 0, 0, BTN_CROSS);
	Frame(BTN_TRIANGLE);
	CTR_TEST_CHECK(s_customize.page == CUSTOMIZE_PAGE_PORTAL && s_customize.levels == NULL, "Back leaves the list without choosing");
}

static void TestRequirements(void)
{
	CTR_TEST_SECTION("Requirements");
	Enter();
	OpenPortal(ADV_HUB_N_SANITY_BEACH, 1);
	Press(CUSTOMIZE_ROW_ACCESS, ADV_ACTIVATION_MAIN, 0, BTN_CROSS);
	const struct AdventureRequirement *gate = &Customize_Portal()->access[ADV_ACTIVATION_MAIN];
	Press(CUSTOMIZE_ROW_CLAUSE, ADV_COUNTER_KEYS, 0, BTN_RIGHT);
	Press(CUSTOMIZE_ROW_CLAUSE, ADV_COUNTER_GEMS, 0, BTN_RIGHT);
	Press(CUSTOMIZE_ROW_CLAUSE, ADV_COUNTER_TOKEN_COLOR, 2, BTN_RIGHT);
	Press(CUSTOMIZE_ROW_CLAUSE, ADV_COUNTER_RELICS, 0, BTN_RIGHT);
	Press(CUSTOMIZE_ROW_CLAUSE, ADV_COUNTER_TROPHIES, 0, BTN_RIGHT);
	CTR_TEST_CHECK(gate->clauseCount == ADV_RULES_MAX_CLAUSES && AdventureRules_Amount(gate, ADV_COUNTER_TROPHIES, 0) == 0, "a requirement asks for four things at most");
	Press(CUSTOMIZE_ROW_CLAUSE, ADV_COUNTER_GEMS, 0, BTN_LEFT);
	CTR_TEST_CHECK_EQ(gate->clauseCount, ADV_RULES_MAX_CLAUSES - 1, "taking one to none makes room");
	for (int i = 0; i < 10; i++)
	{
		Press(CUSTOMIZE_ROW_CLAUSE, ADV_COUNTER_KEYS, 0, BTN_RIGHT);
	}
	CTR_TEST_CHECK_EQ(AdventureRules_Amount(gate, ADV_COUNTER_KEYS, 0), ADV_REWARD_BOSS_KEY_COUNT, "and no more than there is to collect");
	Frame(BTN_TRIANGLE);
	CTR_TEST_CHECK_EQ(s_customize.page, CUSTOMIZE_PAGE_PORTAL, "Back returns to the portal");
	Frame(BTN_TRIANGLE);
	Press(CUSTOMIZE_ROW_PORTAL, ADV_RULES_OXIDE_PORTAL, 0, BTN_CROSS);
	Press(CUSTOMIZE_ROW_ACCESS, ADV_ACTIVATION_MAIN, 0, BTN_CROSS);
	CTR_TEST_CHECK(RowOf(CUSTOMIZE_ROW_CLAUSE, ADV_COUNTER_HUB_TROPHIES, ADV_HUB_N_SANITY_BEACH) < 0, "garages no longer ask for the trophies of their hub");
	bool countAnywhere = true;
	for (int hub = ADV_HUB_N_SANITY_BEACH; hub <= ADV_HUB_CITADEL_CITY; hub++)
	{
		const struct AdventureRequirement *garage = &s_customize.rules.portals[hub][ADV_RULES_OXIDE_PORTAL].access[ADV_ACTIVATION_MAIN];
		countAnywhere &= garage->clauseCount == 1 && AdventureRules_Amount(garage, ADV_COUNTER_TROPHIES, 0) == hub * ADV_RULES_HUB_PORTAL_COUNT;
	}
	CTR_TEST_CHECK(countAnywhere, "but for 4, 8, 12 and 16 from any hub");

	CTR_TEST_SECTION("Fixing what cannot be met");
	Enter();
	Press(CUSTOMIZE_ROW_GATES, 0, 0, BTN_CROSS);
	Press(CUSTOMIZE_ROW_GATE, ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY, 0, BTN_CROSS);
	Press(CUSTOMIZE_ROW_CLAUSE, ADV_COUNTER_KEYS, 0, BTN_RIGHT);
	Press(CUSTOMIZE_ROW_CLAUSE, ADV_COUNTER_KEYS, 0, BTN_RIGHT);
	Frame(BTN_TRIANGLE);
	CTR_TEST_CHECK_EQ(s_customize.page, CUSTOMIZE_PAGE_GATES, "a gate's requirement returns to the gates");
	BackToMain();
	Select(CUSTOMIZE_ROW_APPLY, 0, 0);
	CTR_TEST_CHECK(!s_customize.playable && s_prompts == 2, "the screen says what stops the adventure");
	char door[CUSTOMIZE_TEXT_SIZE];
	Customize_DoorName(&s_customize.rules, ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY, door, sizeof(door));
	CTR_TEST_CHECK(strcmp(s_prompt[0], door) == 0, "naming the gate");
	Frame(BTN_CROSS);
	CTR_TEST_CHECK_EQ(s_begun, 0, "which cannot be applied");
	const struct AdventureRules broken = s_customize.rules;
	Press(CUSTOMIZE_ROW_FIX, 0, 0, BTN_CROSS);
	CTR_TEST_CHECK(s_customize.page == CUSTOMIZE_PAGE_FIX && s_customize.changeCount > 0, "the fix is shown first");
	Frame(BTN_TRIANGLE);
	CTR_TEST_CHECK(s_customize.page == CUSTOMIZE_PAGE_MAIN && memcmp(&broken, &s_customize.rules, sizeof(broken)) == 0, "and can be refused");
	Press(CUSTOMIZE_ROW_FIX, 0, 0, BTN_CROSS);
	Frame(BTN_CROSS);
	CTR_TEST_CHECK_EQ(s_customize.page, CUSTOMIZE_PAGE_FIX, "a change is not the confirmation");
	Frame(BTN_UP);
	Frame(BTN_CROSS);
	CTR_TEST_CHECK(s_customize.page == CUSTOMIZE_PAGE_MAIN && s_customize.playable && s_prompts == 0, "accepting it makes the adventure playable again");
	CTR_TEST_CHECK(!Customize_IsDirty(), "asking for no less than it has to");
}

int main(void)
{
	RetailFixture_Init(&s_fixture);
	AdventureRules_InitRetail(&s_retail, &s_fixture.source);
	sdata->gGT = &s_tracker;
	s_tracker.backBuffer = &s_buffer;
	sdata->gGamepads = &sdata->gamepadSystem;
	TestLeaving();
	TestOtherRules();
	TestPortal();
	TestRequirements();
	return CtrTest_Summary();
}
