#include <shared/ctr_test.h>
#include <game/RenderWeather/WeatherFrame.c>

static struct GameTracker game;
static struct DB db;
static unsigned rainCalls, confettiCalls;

void RenderWeather(struct PushBuffer *pb, struct PrimMem *mem, const struct RainFrame *rain)
{
	CTR_TEST_CHECK(pb == game.pushBuffer && mem == &db.primMem, "rain targets the first viewport");
	CTR_TEST_CHECK_EQ(rain->previousCamera.y, 8, "redraw keeps the old camera");
	CTR_TEST_CHECK_EQ(rain->particles, 3, "rain uses the updated count");
	rainCalls++;
}

void DrawConfetti(struct PushBuffer *pb, struct PrimMem *mem, u32 particles, u32 timer, s32 velocityY)
{
	const unsigned i = confettiCalls++ % 3;
	const u32 counts[] = {3, 6, 7};
	CTR_TEST_CHECK(pb == &game.pushBuffer[2 - i] && mem == &db.primMem, "winner order is stable");
	CTR_TEST_CHECK_EQ(particles, counts[i], "each winner gets the count at its own step");
	CTR_TEST_CHECK(timer == 12 && velocityY == -4, "redraw reuses timing and velocity");
}

int main(void)
{
	game.backBuffer = &db;
	struct QuadBlock block = {.weather_intensity = 9, .weather_vanishRate = 3};
	game.numPlyrCurrGame = 2;
	game.cameraDC[0].ptrQuadBlock = &block;
	game.rainBuffer[1].numParticles_max = 5;
	WeatherFrame_UpdateIntensity(&game);
	CTR_TEST_CHECK_EQ(game.rainBuffer[0].numParticles_max, 18, "local weather is divided between players");
	CTR_TEST_CHECK_EQ(game.rainBuffer[0].vanishRate, 6, "local vanish rate follows the viewport count");
	CTR_TEST_CHECK_EQ(game.rainBuffer[1].numParticles_max, 5, "a missing quad leaves local weather unchanged");
	game.numPlyrCurrGame = 1;
	game.renderFlags = RENDER_FLAG_RAIN;
	struct RainBuffer *rain = game.rainBuffer;
	rain->numParticles_max = 5;
	rain->vanishRate = 3;
	rain->scrollXY = CTR_PackS16Pair(12, 10);
	rain->velocityXY = CTR_PackS16Pair(4, 4);
	rain->scrollZ = 2;
	rain->velocityZ = (u32)-5;
	rain->cameraPos.y = 8;
	game.pushBuffer[0].pos.y = -3;
	const struct WeatherFrame first = WeatherFrame_Advance(&game);
	CTR_TEST_CHECK_EQ(first.rain.startXY, CTR_PackS16Pair(14, 12), "half-step rain origin");
	CTR_TEST_CHECK_EQ(rain->scrollXY, CTR_PackS16Pair(16, 14), "full-step scroll");
	CTR_TEST_CHECK_EQ(first.rain.startZ, (u32)-1, "negative half velocity rounds down");
	CTR_TEST_CHECK_EQ(rain->scrollZ, (u32)-3, "negative scroll wraps");
	CTR_TEST_CHECK_EQ(rain->cameraPos.y, -4, "camera Y clears its low bit");
	WeatherFrame_Draw(&game, &first);
	WeatherFrame_Draw(&game, &first);
	CTR_TEST_CHECK_EQ(rainCalls, 2, "both draws emit rain");
	game.gameMode1 = PAUSE_ALL;
	const struct WeatherFrame paused = WeatherFrame_Advance(&game);
	CTR_TEST_CHECK_EQ(paused.rain.startZ, (u32)-6, "paused streaks retain their length");
	CTR_TEST_CHECK(rain->numParticles_curr == 3 && rain->scrollZ == (u32)-3, "pause preserves count and scroll");

	game.gameMode1 = 0;
	game.numPlyrCurrGame = 3;
	game.renderFlags |= RENDER_FLAG_CONFETTI;
	game.numWinners = 3;
	game.winnerIndex[0] = 2;
	game.winnerIndex[1] = 1;
	game.confetti.numParticles_max = 7;
	game.confetti.vanishRate = 3;
	game.confetti.velY = -4;
	game.frameTimer_Confetti = 12;
	const struct WeatherFrame winners = WeatherFrame_Advance(&game);
	CTR_TEST_CHECK(!winners.rainEnabled, "split screen skips rain");
	game.frameTimer_Confetti++;
	game.confetti.velY = 0;
	game.winnerIndex[0] = 0;
	WeatherFrame_Draw(&game, &winners);
	WeatherFrame_Draw(&game, &winners);
	CTR_TEST_CHECK_EQ(confettiCalls, 6, "both draws include every winner");
	game.confetti.numParticles_max = 2;
	game.gameMode1 = PAUSE_ALL;
	CTR_TEST_CHECK_EQ(WeatherFrame_Advance(&game).winners[2].particles, 7, "paused winners keep the last count");
	game.gameMode1 = 0;
	CTR_TEST_CHECK_EQ(WeatherFrame_Advance(&game).winners[1].particles, 2, "descending count clamps at target");
	return CtrTest_Summary();
}
