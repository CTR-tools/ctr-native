#include <shared/ctr_test.h>
#include <platform/graphics/native_frame_clock.h>

#include <platform/native_bench.c>
#include <platform/custom-tracks/native_track_registry.c>

NativeConfig g_config;
static bool saveDisabled;

void NativeConfig_DisableSave(void)
{
	saveDisabled = true;
}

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
	char *autoPlay[] = {"game", "--play-auto"};
	char *unlocked[] = {"game", "--play-unlocked"};
	char *demo[] = {"game", "--bench-level", "0", "--bench-present-60"};
	NativeBench_ConfigureFromArgs(1, normal);
	CTR_TEST_CHECK(!NativePresentation_Enabled() && !NativeBench_Active(), "ordinary launch stays unchanged");
	g_config.frameRate = NATIVE_PRESENT_AUTO;
	CTR_TEST_CHECK(NativePresentation_Mode() == NATIVE_PRESENT_AUTO, "live switch picks up the configured rate");
	g_config.frameRate = -1;
	CTR_TEST_CHECK(!NativePresentation_Enabled(), "unknown mode falls back to original");
	g_config.frameRate = NATIVE_PRESENT_UNLOCKED;
	NativeBench_ConfigureFromArgs(2, play);
	CTR_TEST_CHECK(NativePresentation_Mode() == NATIVE_PRESENT_60, "explicit launch mode overrides saved rate");
	CTR_TEST_CHECK(NativePresentation_Enabled() && !NativeBench_Active() && !NativeBench_Unpaced() && !NativeBench_Redraws(),
	               "interactive mode has no demo, forced timing or stress passes");
	NativeBench_ConfigureFromArgs(2, autoPlay);
	CTR_TEST_CHECK(NativePresentation_Mode() == NATIVE_PRESENT_AUTO, "interactive auto follows the display");
	NativeBench_ConfigureFromArgs(2, unlocked);
	CTR_TEST_CHECK(NativePresentation_Mode() == NATIVE_PRESENT_UNLOCKED, "interactive unlocked mode");
	NativeBench_ConfigureFromArgs(4, demo);
	CTR_TEST_CHECK(NativePresentation_Enabled() && NativeBench_Active(), "paced demo stays available");
	NativeBench_ConfigureFromArgs(3, demo);
	CTR_TEST_CHECK(!NativePresentation_Enabled(), "baseline demo ignores the user's video mode");
	CTR_TEST_CHECK(NativeBench_ResolveLevel(NULL) && NativeBench_LevelID() == 0, "numeric benchmark without a library");
	char *custom[] = {"game", "--bench-level", "local:test", "--bench-full-detail", "--bench-no-vsync"};
	g_config.vsync = true;
	NativeBench_ConfigureFromArgs(5, custom);
	CTR_TEST_CHECK(!NativeBench_ResolveLevel(NULL), "unknown identity must not run level zero");
	CTR_TEST_CHECK(NativeBench_FullDetail() && !g_config.vsync && saveDisabled, "temporary reference settings");
	struct NativeTrackRegistry *registry = NativeTrackRegistry_Create();
	struct NativeTrackMetadata track = {.identity = "local:test", .title = "Test", .levPath = "test.lev", .vrmPath = "test.vrm"};
	int id;
	CTR_TEST_CHECK(NativeTrackRegistry_Add(registry, &track, &id) && NativeBench_ResolveLevel(registry) &&
	               NativeBench_LevelID() == id, "resolve installed identity after scanning");
	NativeTrackRegistry_Destroy(registry);
	char *grid[] = {"game", "--bench-level", "0", "--bench-grid16"};
	saveDisabled = false;
	NativeBench_ConfigureFromArgs(4, grid);
	CTR_TEST_CHECK(NativeBench_Grid16() && g_config.raceKartCount == 16 && saveDisabled, "16-kart benchmark overrides only this session");
	NativeBench_ConfigureFromArgs(1, normal);
	CTR_TEST_CHECK(!NativeBench_Grid16(), "regular launch clears the grid camera");
	CTR_TEST_CHECK(!NativeBench_FullDetail() && NativeBench_ResolveLevel(NULL), "normal launch needs no benchmark track");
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
	CTR_TEST_CHECK(!NativeFrameClock_CanSample(&logic, logic.next - 10, 10, 0), "respect render budget");
	CTR_TEST_CHECK(!NativeFrameClock_CanSample(&logic, logic.next, 0, 0), "skip late samples");
	uint64_t now = origin;
	bool ordered = true;
	enum { TICKS = 30000 };
	for (int tick = 0; tick < TICKS; tick++)
	{
		for (int remaining = 2; remaining > 0; remaining--)
		{
			ordered &= NativeFrameClock_CanSample(&logic, now, 40000, 0);
			now = logic.next;
			NativeFrameClock_Advance(&logic);
		}
	}
	CTR_TEST_CHECK(ordered, "both VBlank windows retain their rendering budget");
	CTR_TEST_CHECK(now == origin + 2ULL * TICKS * 10000000 * 897619 / 53693175, "all logical deadlines remain exact");
}

static void TestDisplayRates(void)
{
	struct NativeRefreshRate fallback = NativeFrameClock_Refresh(0, 0, 0);
	CTR_TEST_CHECK(fallback.numerator == 60 && fallback.denominator == 1, "temporary refresh fallback");
	struct NativeRefreshRate decimal = NativeFrameClock_Refresh(0, 0, 59.94f);
	CTR_TEST_CHECK(decimal.numerator == 59940 && decimal.denominator == 1000, "decimal refresh fallback");
	const struct NativeRefreshRate rates[] = {
		{24, 1}, {50, 1}, NativeFrameClock_Refresh(60000, 1001, 60), fallback, {120, 1}, {144, 1},
	};
	CTR_TEST_CHECK(rates[2].denominator == 1001, "prefer the exact display ratio");
	for (size_t i = 0; i < sizeof(rates) / sizeof(*rates); i++)
	{
		struct NativeTickFrames frames = NativeFrameClock_Rate(rates[i], 53693175, 897619);
		enum { TICKS = 30000 };
		uint64_t total = 0;
		for (int tick = 0; tick < TICKS; tick++)
		{
			NativeFrameClock_NextTick(&frames);
			total += frames.count;
		}
		CTR_TEST_CHECK(total == 2ULL * TICKS * 897619 * rates[i].numerator / (53693175ULL * rates[i].denominator),
		               "display changes start a fresh rate without cumulative drift");
	}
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

static void TestSampleBudget(void)
{
	const struct NativeFrameClock clock = {.step = 16716, .next = 16716};
	const uint64_t now = 6716, margin = 500;
	uint64_t budget = NativeFrameClock_SampleBudget(4000, 13000, clock.step);
	CTR_TEST_CHECK(!NativeFrameClock_CanSample(&clock, now, budget + margin, 0), "a 13 ms redraw cannot fit in a 10 ms window");
	CTR_TEST_CHECK(NativeFrameClock_CanSample(&clock, now, 11000, 1200), "allow a draw to finish inside the available slack");
	CTR_TEST_CHECK(!NativeFrameClock_CanSample(&clock, now, 11000, 0), "protect the final flip");
	CTR_TEST_CHECK(!NativeFrameClock_CanSample(&clock, clock.next, 500, 1200), "a due callback takes priority");
	CTR_TEST_CHECK(NativeFrameClock_CanSample(&clock, 0, budget + margin, 0), "the same redraw can use a full window");
	budget = NativeFrameClock_SampleBudget(budget, 50000, clock.step);
	CTR_TEST_CHECK(!NativeFrameClock_CanSample(&clock, 0, budget + margin, 0), "an overrun suppresses the next attempt");
	for (int i = 0; i < 5; i++)
	{
		budget = NativeFrameClock_SampleBudget(budget, 0, clock.step);
	}
	CTR_TEST_CHECK(NativeFrameClock_CanSample(&clock, now, budget + margin, 0), "idle ticks allow a fresh measurement");
	budget = NativeFrameClock_SampleBudget(budget, 13000, clock.step);
	CTR_TEST_CHECK_EQ(budget, 13000, "a second expensive draw restores the peak immediately");
	CTR_TEST_CHECK_EQ(NativeFrameClock_SampleBudget(budget, 3000, clock.step), 8000, "a fresh draw halves the excess after a stall");
	CTR_TEST_CHECK_EQ(NativeFrameClock_SampleBudget(budget, 0, clock.step), 11375, "idle ticks decay cautiously");
	for (int i = 0; i < 12; i++)
	{
		budget = NativeFrameClock_SampleBudget(budget, 3000, clock.step);
	}
	CTR_TEST_CHECK_EQ(budget, 3000, "a lighter scene recovers its actual cost");
}

int main(void)
{
	TestSampleBudget();
	CTR_TEST_CHECK_EQ(NativeFrameClock_SampleTarget(100, 18, 6, 6, 102), 108, "pace from the previous confirmed swap");
	CTR_TEST_CHECK_EQ(NativeFrameClock_SampleTarget(100, 18, 18, 6, 102), 118, "keep the midpoint callback on time");
	CTR_TEST_CHECK_EQ(NativeFrameClock_SampleTarget(100, 18, 30, 6, 110), 133, "cap the shift after a late flip");
	CTR_TEST_CHECK_EQ(NativeFrameClock_SampleTarget(100, 18, 6, 6, 90), 106, "ignore a stale confirmed swap");
	CTR_TEST_CHECK(NativeFrameClock_PaceQueuedSwap(false, 4, 17, 1), "early swap enables pacing");
	CTR_TEST_CHECK(NativeFrameClock_PaceQueuedSwap(true, 16, 17, 1), "paced swap keeps its submission margin");
	CTR_TEST_CHECK(!NativeFrameClock_PaceQueuedSwap(false, 17, 17, 1), "blocking swap supplies its own wait");
	CTR_TEST_CHECK(!NativeFrameClock_PaceQueuedSwap(true, 20, 17, 1), "late swap hands pacing back to the driver");
	TestPlayableMode();
	struct NativeFrameClock menu = NativeFrameClock_Start(0, 1000, 60, 1);
	NativeFrameClock_Advance(&menu);
	NativeFrameClock_AlignLateFlip(&menu, 12);
	NativeFrameClock_AlignLateFlip(&menu, 20);
	CTR_TEST_CHECK(menu.next == 16, "on-time frames and ordinary menu jitter keep the original deadline");
	NativeFrameClock_AlignLateFlip(&menu, 145);
	CTR_TEST_CHECK(menu.next == 145, "the current callback is due immediately after a cold swap");
	NativeFrameClock_Advance(&menu);
	CTR_TEST_CHECK(menu.next == 162 && !NativeFrameClock_TickDue(menu, 145),
	               "the next audio update waits a full interval and retains fractional carry");
	CTR_TEST_CHECK(NativeFrameClock_RetryMidpoint(2, 1, 0, 10, 16, true), "unused midpoint has a second window");
	CTR_TEST_CHECK(NativeFrameClock_RetryMidpoint(6, 1, 2, 4, 16, false), "room for the midpoint and two later draws");
	CTR_TEST_CHECK(!NativeFrameClock_RetryMidpoint(2, 1, 1, 4, 16, false) && !NativeFrameClock_RetryMidpoint(2, 2, 0, 4, 16, false) &&
	               !NativeFrameClock_RetryMidpoint(5, 1, 1, 4, 16, false) && !NativeFrameClock_RetryMidpoint(4, 1, 1, 4, 16, true) &&
	               !NativeFrameClock_RetryMidpoint(6, 1, 3, 4, 16, false) && !NativeFrameClock_RetryMidpoint(6, 1, 2, 6, 16, false),
	               "never duplicate a frame or displace another scheduled slot");
	TestRate(53693175, 897619);
	TestRate(50, 1);
	TestRate(60000, 1001);
	TestRate(60, 1);
	TestRate(120, 1);
	TestRate(144, 1);
	TestPacedRace();
	TestSlowDisplay();
	TestDisplayRates();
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
