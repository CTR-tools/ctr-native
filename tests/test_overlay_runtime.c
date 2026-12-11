#include <shared/ctr_test.h>
#include <common.h>

#include <game/231/D231.c>

int main(void)
{
	CTR_TEST_SECTION("hazard bounds share overlay reset and snapshot ownership");
	OVR231_ResetRuntimeState();
	struct OverlayDATA_231 pristine = D231;
	D231.plantBounds.max.z = 0x1e0;
	D231.plantBounds.min.y = -0x40;
	D231.flameJetBounds.max.z = 0x140;
	D231.flameJetBounds.max.y = 0x80;
	struct OverlayDATA_231 captured = D231;

	OVR231_ResetRuntimeState();
	CTR_TEST_CHECK(memcmp(&D231, &pristine, sizeof(D231)) == 0,
	               "overlay reload clears hazard geometry with the mine pool");

	// Checkpoint D231 regions copy the entire aggregate, including hazard bounds.
	memcpy(&D231, &captured, sizeof(D231));
	CTR_TEST_CHECK_EQ(D231.plantBounds.max.z, 0x1e0, "snapshot restores plant reach");
	CTR_TEST_CHECK_EQ(D231.plantBounds.min.y, -0x40, "snapshot restores signed plant bounds");
	CTR_TEST_CHECK_EQ(D231.flameJetBounds.max.z, 0x140, "snapshot restores flame jet reach independently");
	CTR_TEST_CHECK_EQ(D231.flameJetBounds.max.y, 0x80, "snapshot restores flame jet height");
	OVR231_ResetRuntimeState();
	CTR_TEST_CHECK(memcmp(&D231, &pristine, sizeof(D231)) == 0,
	               "restoring runtime data does not replace the pristine reset snapshot");
	return CtrTest_Summary();
}
