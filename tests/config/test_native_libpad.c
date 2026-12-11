#include <macros.h>
#include <platform/native_input.h>
#include <psx/libpad.h>
#include <shared/ctr_test.h>

static int s_port;
static unsigned char *s_table;
static int s_length;

void Platform_InputPadInit(int slot, unsigned char *data) { (void)slot; (void)data; }
int Platform_InputPadGetState(int port) { (void)port; return PadStateStable; }
void Platform_InputPadVibrate(int port, unsigned char *table, int len)
{
	s_port = port;
	s_table = table;
	s_length = len;
}

int main(void)
{
	unsigned char motors[2] = {1, 128};
	CTR_TEST_SECTION("Legacy actuator negotiation and submission");
	CTR_TEST_CHECK(PadSetMainMode(0, 1, 0) != 0, "analog mode negotiation succeeds");
	CTR_TEST_CHECK(PadInfoAct(0, -1, 0) == 2, "two motors are reported");
	CTR_TEST_CHECK(PadInfoAct(0, 0, 4) + PadInfoAct(0, 1, 4) == 30, "motor power matches the legacy protocol");
	CTR_TEST_CHECK(PadInfoAct(0, 2, 4) == 0, "unknown motors have no power");
	CTR_TEST_CHECK(PadSetActAlign(0, motors) != 0, "actuator alignment succeeds");
	PadSetAct(3, motors, sizeof(motors));
	CTR_TEST_CHECK(s_port == 3 && s_table == motors && s_length == sizeof(motors), "motor commands reach the assigned port");
	return CtrTest_Summary();
}
