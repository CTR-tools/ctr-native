#include <shared/ctr_test.h>
#include <platform/graphics/native_frame_clock.h>

#include <platform/native_bench.c>

void Platform_RequestUnpacedVBlanks(void)
{
	CtrTest_Bail("unexpected unpaced mode");
}

void NativeAudio_SetDeterministicRenderMode(int enabled)
{
	(void)enabled;
	CtrTest_Bail("unexpected benchmark audio");
}

static void TestPlayableMode(void)
{
	char *normal[] = {"game"};
	char *play[] = {"game", "--play-60"};
	char *demo[] = {"game", "--bench-level", "0", "--bench-present-60"};
	NativeBench_ConfigureFromArgs(1, normal);
	CTR_TEST_CHECK(!NativePresentation_Enabled() && !NativeBench_Active(), "ordinary launch stays unchanged");
	NativeBench_ConfigureFromArgs(2, play);
	CTR_TEST_CHECK(NativePresentation_Enabled() && !NativeBench_Active() && !NativeBench_Unpaced() && !NativeBench_Redraws(),
	               "interactive mode has no demo, forced timing or stress passes");
	NativeBench_ConfigureFromArgs(4, demo);
	CTR_TEST_CHECK(NativePresentation_Enabled() && NativeBench_Active(), "paced demo stays available");
}

static void TestRate(uint32_t numerator, uint32_t denominator)
{
	const uint64_t origin = 1234567;
	const uint64_t freq = 10000000;
	struct NativeFrameClock clock = NativeFrameClock_Start(origin, freq, numerator, denominator);
	bool exact = true;
	for (uint64_t i = 1; i <= 1000000; i++)
	{
		NativeFrameClock_Advance(&clock);
		if (clock.next != origin + (i * freq / numerator) * denominator +
		                  (i * freq % numerator) * denominator / numerator)
		{
			exact = false;
			break;
		}
	}
	CTR_TEST_CHECK(exact, "one million absolute deadlines agree with the exact ratio");
}

static void TestPacedRace(void)
{
	const uint64_t origin = 10000000;
	struct NativeFrameClock logic = NativeFrameClock_Start(origin, 10000000, 53693175, 897619);
	NativeFrameClock_Advance(&logic);
	CTR_TEST_CHECK(!NativeFrameClock_CanSample(&logic, 2, logic.next - 10, 10), "respect render budget");
	CTR_TEST_CHECK(!NativeFrameClock_CanSample(&logic, 2, logic.next, 0), "skip late samples");
	uint64_t now = origin;
	bool ordered = true;
	enum { TICKS = 30000 };
	for (int tick = 0; tick < TICKS; tick++)
	{
		for (int remaining = 2; remaining > 0; remaining--)
		{
			ordered &= NativeFrameClock_CanSample(&logic, remaining, now, 40000) == (remaining == 2);
			now = logic.next;
			NativeFrameClock_Advance(&logic);
		}
	}
	CTR_TEST_CHECK(ordered, "only the first VBlank of each tick admits a sample");
	CTR_TEST_CHECK(now == origin + 2ULL * TICKS * 10000000 * 897619 / 53693175, "all logical deadlines remain exact");
}

static void TestSlowDisplay(void)
{
	enum { TICKS = 300, DISPLAY_MS = 67 };
	struct NativeFrameClock clock = NativeFrameClock_Start(0, 1000, 53693175, 897619);
	NativeFrameClock_Advance(&clock);
	uint64_t now = 0;
	int shown = 0;
	for (int tick = 0; tick < TICKS; tick++)
	{
		for (int blank = 0; blank < 2; blank++)
		{
			if (now < clock.next)
			{
				now = clock.next;
			}
			NativeFrameClock_Advance(&clock);
		}
		if (!NativeFrameClock_TickDue(clock, now))
		{
			shown++;
			now += DISPLAY_MS;
		}
	}
	CTR_TEST_CHECK(shown >= 149 && shown <= 151, "a 15 Hz display presents about half of the ticks");
	CTR_TEST_CHECK(now >= 10000 && now < 10150, "300 ticks still take about ten seconds");
}

int main(void)
{
	TestPlayableMode();
	TestRate(53693175, 897619);
	TestRate(50, 1);
	TestRate(60000, 1001);
	TestRate(60, 1);
	TestRate(120, 1);
	TestRate(144, 1);
	TestPacedRace();
	TestSlowDisplay();
	struct NativeFrameClock late = NativeFrameClock_Start(0, 1000, 60, 1);
	NativeFrameClock_Advance(&late);
	CTR_TEST_CHECK(!NativeFrameClock_TickDue(late, 32), "one late VBlank still permits presentation");
	CTR_TEST_CHECK(NativeFrameClock_TickDue(late, 33), "a full overdue tick skips presentation");
	CTR_TEST_CHECK(late.next == 16, "checking backlog consumes no callbacks");
	NativeFrameClock_Advance(&late);
	NativeFrameClock_Advance(&late);
	CTR_TEST_CHECK(!NativeFrameClock_TickDue(late, 65) && NativeFrameClock_TickDue(late, 66),
	               "catch-up retains the fractional carry");
	CTR_TEST_CHECK(!NativeFrameClock_Start(0, 1, 0, 1).step, "zero rate rejected");
	CTR_TEST_CHECK(!NativeFrameClock_Start(0, UINT64_MAX, 60, 2).step, "overflow rejected");
	return CtrTest_Summary();
}
