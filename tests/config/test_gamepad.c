#include <shared/ctr_test.h>
#include <common.h>
#include <platform/native_input.h>

struct sData sdata_static;
struct Data data;
static struct GameTracker s_tracker;
static struct GamepadSystem s_pads;
static int s_submissions;
static bool s_vibration = true;

#include <game/GAMEPAD.c>

void Platform_InputPadInit(int slot, unsigned char *bytes) { (void)slot; (void)bytes; }
int Platform_InputPadGetState(int port) { (void)port; return PadStateStable; }
void Platform_InputPadVibrate(int port, unsigned char *bytes, int length)
{
	(void)port; (void)bytes; (void)length; s_submissions++;
}
bool NativeControls_GetPlayerVibration(int player) { (void)player; return s_vibration; }
b32 RaceFlag_IsTransitioning(void) { return false; }

int main(void)
{
	sdata->gGT = &s_tracker;
	sdata->gGamepads = &s_pads;
	memset(s_pads.slotBuffer, 0xff, sizeof(s_pads.slotBuffer));
	GAMEPAD_Init(&s_pads);
	data.gamepadMapBtn[0] = (struct GamepadButtonMap){.rawInput = 0x40, .buttons = BTN_CROSS_one};
	struct ControllerPacket *single = &s_pads.slotBuffer[0].controller;
	*single = (struct ControllerPacket){.plugged = PLUGGED, .controllerData = (PAD_ID_DIGITAL << 4) | 1};
	single->input.high = 0xff;
	single->input.low = 0xbf;
	CTR_TEST_SECTION("hotplug replaces packet views before decoding without consuming disconnects");
	GAMEPAD_ProcessAnyoneVars(&s_pads);
	CTR_TEST_CHECK(s_pads.gamepad[0].ptrControllerPacket == single, "a single pad uses the physical port header as its packet");
	CTR_TEST_CHECK((s_pads.gamepad[0].buttonsTapped & BTN_CROSS_one) != 0, "the first live input is decoded immediately");
	GAMEPAD_GetNumConnected(&s_pads);
	CTR_TEST_CHECK_EQ(s_pads.gamepadsConnectedByFlag, 1, "connection acknowledgement stores the current bus state");

	memset(&s_pads.slotBuffer[0], 0xff, sizeof(s_pads.slotBuffer[0]));
	struct MultitapPacket *tap = &s_pads.slotBuffer[0].multitap;
	tap->plugged = PLUGGED;
	tap->controllerData = PAD_ID_MULTITAP << 4;
	tap->controllers[0] = (struct ControllerPacket){.plugged = PLUGGED, .controllerData = (PAD_ID_DIGITAL << 4) | 1};
	tap->controllers[0].input.high = 0xff;
	tap->controllers[0].input.low = 0xbf;
	GAMEPAD_ProcessAnyoneVars(&s_pads);
	CTR_TEST_CHECK(s_pads.gamepad[0].ptrControllerPacket == &tap->controllers[0], "a newly inserted multitap replaces the old single-pad view");
	tap->plugged = 0xff;
	GAMEPAD_ProcessAnyoneVars(&s_pads);
	CTR_TEST_CHECK(s_pads.gamepad[0].ptrControllerPacket == NULL, "an unplugged multitap cannot expose stale connected child packets");
	CTR_TEST_CHECK_EQ(s_pads.gamepad[0].buttonsTapped, 0, "the disconnected tail retains no taps");
	CTR_TEST_CHECK_EQ(s_pads.gamepad[0].buttonsHeldCurrFrame, 0, "the disconnected tail retains no held buttons");
	CTR_TEST_CHECK_EQ(s_pads.gamepadsConnectedByFlag, 1, "input refresh leaves the disconnect notification pending");
	CTR_TEST_CHECK(GAMEPAD_GetNumConnected(&s_pads) != 0, "the later connection check still reports the disconnect");

	CTR_TEST_SECTION("stable pads submit motors every poll and respect player configuration");
	struct GamepadBuffer *pad = &s_pads.gamepad[0];
	pad->gamepadType = 0;
	GAMEPAD_ProcessState(pad, PadStateStable, 0);
	GAMEPAD_ProcessState(pad, PadStateStable, 0);
	CTR_TEST_CHECK_EQ(pad->gamepadType, 2, "actuator negotiation reaches the ready state");
	CTR_TEST_CHECK_EQ(s_submissions, 1, "the negotiation poll submits the motor buffer");
	GAMEPAD_ProcessState(pad, PadStateStable, 0);
	CTR_TEST_CHECK_EQ(s_submissions, 2, "an already negotiated pad submits again on the next poll");
	struct Driver driver = {.driverID = 0};
	GAMEPAD_ShockFreq(&driver, 5, 1);
	CTR_TEST_CHECK_EQ(pad->shockFrameFreq, 5, "enabled player vibration accepts a shock request");
	s_vibration = false;
	GAMEPAD_ShockFreq(&driver, 10, 1);
	CTR_TEST_CHECK_EQ(pad->shockFrameFreq, 5, "disabled player vibration rejects a new shock request");
	return CtrTest_Summary();
}
