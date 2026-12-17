#include <shared/ctr_test.h>
#include <game/232/AH_RequirementDigits.h>
#include <game/230/TitleTrophy.h>

struct Glyph
{
	struct Instance instance;
	struct InstDrawPerPlayer view;
};

static struct Glyph live[2], sampled[2];
static bool hideTens;

static struct Instance *SampleGlyph(struct Instance *source)
{
	if (source == &live[0].instance)
	{
		return &sampled[0].instance;
	}
	return hideTens ? NULL : &sampled[1].instance;
}

int main(void)
{
	struct ModelHeader headers[8] = {0};
	struct Model model = {.headers = headers, .numHeaders = 8};
	struct ModelFrame frames[8] = {0};
	struct TextureLayout *textures[8] = {0};
	u32 colors[8] = {0};
	for (int i = 0; i < 8; i++)
	{
		headers[i].ptrCommandList = i + 1;
		headers[i].ptrFrameData = &frames[i];
		headers[i].ptrColors = &colors[i];
		headers[i].ptrTexLayout = &textures[i];
	}
	struct AHRequirements shown = {.count = 1, .amounts = {28}};
	shown.parts[0][AH_REQUIREMENT_ONES] = &live[0].instance;
	shown.parts[0][AH_REQUIREMENT_TENS] = &live[1].instance;
	for (int i = 0; i < 2; i++)
	{
		live[i].instance.model = sampled[i].instance.model = &model;
	}
	AH_Requirements_SelectDigits(&shown, NULL);
	CTR_TEST_CHECK(live[0].view.ptrCommandList == 8 && live[1].view.ptrCommandList == 2, "confirmed portal shows 28");
	for (int i = 0; i < 3; i++)
	{
		sampled[0].view.ptrCommandList = sampled[1].view.ptrCommandList = 1;
		sampled[0].view.mvp.t[0] = i;
		AH_Requirements_SelectDigits(&shown, SampleGlyph);
		CTR_TEST_CHECK(sampled[0].view.ptrCommandList == 8 && sampled[1].view.ptrCommandList == 2 &&
		               sampled[0].view.ptrCurrFrame == &frames[7] && sampled[0].view.ptrColorLayout == (u32)&colors[7] &&
		               sampled[0].view.ptrTexLayout == &textures[7] && sampled[0].view.mvp.t[0] == i,
		               "each redraw restores the glyph geometry while retaining the sampled transform");
	}
	hideTens = true;
	shown.amounts[0] = 45;
	AH_Requirements_SelectDigits(&shown, SampleGlyph);
	CTR_TEST_CHECK(sampled[0].view.ptrCommandList == 5 && live[0].view.ptrCommandList == 8 && live[1].view.ptrCommandList == 2,
	               "a missing sampled digit never redirects writes to the live queue");
	hideTens = false;
	shown.amounts[0] = 90;
	AH_Requirements_SelectDigits(&shown, SampleGlyph);
	CTR_TEST_CHECK(sampled[0].view.ptrCommandList == 5 && sampled[1].view.ptrCommandList == 2,
	               "standalone zero and nine models need no header substitution");
	CTR_TEST_SECTION("Title trophy uses only the sampled owner's ranges");
	hideTens = false;
	struct InstDrawPerPlayer before = live[0].view;
	sampled[0].view.instFlags = DRAW_SUCCESSFUL;
	sampled[1].view = (struct InstDrawPerPlayer){.instFlags = DRAW_SUCCESSFUL, .otRangeNormal = 11,
	                                             .otRangeSecondary = 12, .depthOffset = {13, 14}};
	CTR_TEST_CHECK(TitleTrophy_Link(&live[0].instance, &live[1].instance, SampleGlyph) &&
	               sampled[0].view.otRangeNormal == 11 && sampled[0].view.otRangeSecondary == 12 &&
	               sampled[0].view.depthOffset[0] == 13 && sampled[0].view.depthOffset[1] == 14 &&
	               (sampled[0].view.instFlags & DRAW_SUCCESSFUL), "both sampled ranges follow the owner");
	sampled[1].view.instFlags = 0;
	CTR_TEST_CHECK(TitleTrophy_Link(&live[0].instance, &live[1].instance, SampleGlyph) &&
	               !(sampled[0].view.instFlags & DRAW_SUCCESSFUL), "a hidden owner suppresses the trophy");
	hideTens = true;
	CTR_TEST_CHECK(!TitleTrophy_Link(&live[0].instance, &live[1].instance, SampleGlyph) &&
	               !memcmp(&live[0].view, &before, sizeof(before)), "a missing sampled owner cannot affect confirmed ranges");
	return CtrTest_Summary();
}
