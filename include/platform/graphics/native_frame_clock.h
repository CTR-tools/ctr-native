#pragma once

#include <stdbool.h>
#include <stdint.h>

// Deadlines live in performance-counter units. Keep the fractional carry
// across frames so non-integer refresh rates never accumulate rounding error.
struct NativeFrameClock
{
	uint64_t next, step, fraction, carry, divisor;
};

static inline struct NativeFrameClock NativeFrameClock_Start(uint64_t origin, uint64_t frequency,
                                                             uint32_t numerator, uint32_t denominator)
{
	if (!numerator || !denominator || frequency > UINT64_MAX / denominator)
	{
		return (struct NativeFrameClock){0};
	}
	uint64_t period = frequency * denominator;
	if (period < numerator)
	{
		return (struct NativeFrameClock){0};
	}
	return (struct NativeFrameClock){
		.next = origin, .step = period / numerator, .fraction = period % numerator, .divisor = numerator,
	};
}

static inline void NativeFrameClock_Advance(struct NativeFrameClock *clock)
{
	clock->next += clock->step;
	clock->carry += clock->fraction;
	if (clock->carry >= clock->divisor)
	{
		clock->next++;
		clock->carry -= clock->divisor;
	}
}

// Retain the peak draw cost with gradual decay. After a missed opportunity
// decay once per idle tick as well, so an expensive scene cannot lock out
// sampling forever. Costs beyond a whole VBlank are equally unschedulable.
static inline uint64_t NativeFrameClock_SampleBudget(uint64_t previous, uint64_t cost, uint64_t step)
{
	if (cost > step)
	{
		cost = step;
	}
	// After a transient stall, a completed fast draw is better evidence
	// than an idle tick. Halve the excess while retaining a safety margin.
	uint64_t decayed = previous - previous / 8;
	if (cost && cost < decayed)
	{
		const uint64_t halfway = cost + (previous - cost) / 2;
		if (halfway < decayed)
		{
			decayed = halfway;
		}
	}
	return cost > decayed ? cost : decayed;
}

// A queued swap can return before the requested refresh. Pace subsequent
// samples in software until the driver starts blocking past the target.
static inline bool NativeFrameClock_PaceQueuedSwap(bool previous, uint64_t completed, uint64_t target, uint64_t margin)
{
	if (completed < target)
	{
		return previous || target - completed > margin;
	}
	return previous && completed - target <= margin;
}

// Only the intermediate callback has slack. Do not start a new draw
// after it is due, or let a draw consume time reserved for the next slot.
static inline bool NativeFrameClock_CanSample(const struct NativeFrameClock *clock, uint64_t now,
                                                   uint64_t budget, uint64_t slack)
{
	return clock->step && now < clock->next && clock->next - now + slack > budget;
}

// A cold renderer can take longer than the interval between two callbacks.
// Keep the pending callback and fractional carry, but do not burst through
// missed music updates when the menu has no simulation debt to repay.
static inline void NativeFrameClock_AlignLateFlip(struct NativeFrameClock *clock, uint64_t now)
{
	if (clock->step && now > clock->next && now - clock->next >= clock->step)
	{
		clock->next = now;
	}
}

// After the flip, skip its presentation only if the following tick is due.
// Leave both deadlines pending for the next pair of simulation callbacks.
static inline bool NativeFrameClock_TickDue(struct NativeFrameClock clock, uint64_t now)
{
	if (!clock.step || now < clock.next)
	{
		return false;
	}
	NativeFrameClock_Advance(&clock);
	return now >= clock.next;
}

struct NativeRefreshRate
{
	uint32_t numerator, denominator;
};

static inline struct NativeRefreshRate NativeFrameClock_Refresh(int numerator, int denominator, float hz)
{
	if (numerator > 0 && denominator > 0)
	{
		return (struct NativeRefreshRate){numerator, denominator};
	}
	if (hz >= 1 && hz <= UINT32_MAX / 1000)
	{
		return (struct NativeRefreshRate){(uint32_t)(hz * 1000.0 + 0.5), 1000};
	}
	return (struct NativeRefreshRate){60, 1};
}

// Allocate exactly the display periods earned by two NTSC VBlanks. Spread
// them within the tick, reserving the last slot for the confirmed image.
struct NativeTickFrames
{
	uint64_t carry, increment, divisor;
	unsigned count;
};

static inline struct NativeTickFrames NativeFrameClock_Rate(struct NativeRefreshRate rate,
                                                            uint32_t gpuHz, uint32_t cycles)
{
	return (struct NativeTickFrames){
		.increment = (uint64_t)rate.numerator * cycles * 2,
		.divisor = (uint64_t)rate.denominator * gpuHz,
	};
}

// The confirmed image reaches the window after the flip callback. Align
// software-paced swaps to that image without shifting the simulation phases.
static inline uint64_t NativeFrameClock_SampleTarget(uint64_t start, uint64_t step, uint64_t offset,
                                                    unsigned count, uint64_t confirmed)
{
	const uint64_t target = start + offset;
	if (count < 3 || confirmed <= start || confirmed >= start + step)
	{
		return target;
	}
	// Reserve at least half the final slot for the next callback.
	const uint64_t lag = confirmed - start;
	const uint64_t limit = step / count;
	const uint64_t shifted = target + (lag < limit ? lag : limit);
	return offset <= step && shifted > start + step ? start + step : shifted;
}

// A busy first half may leave the midpoint undrawn. Retry once after
// polling input, using the remaining budget before the confirmed flip.
static inline bool NativeFrameClock_RetryMidpoint(unsigned count, unsigned remaining, unsigned lastAttempt,
                                                 uint64_t budget, uint64_t step, bool vsync)
{
	if (remaining != 1 || count % 2 || lastAttempt >= count / 2)
	{
		return false;
	}
	// With more slots, reserve time for every later sample. A blocking
	// VSync swap could consume the entire next slot by itself.
	return count == 2 || (!vsync && budget < step / (count / 2));
}

static inline void NativeFrameClock_NextTick(struct NativeTickFrames *frames)
{
	frames->carry += frames->increment;
	frames->count = (unsigned)(frames->carry / frames->divisor);
	frames->carry %= frames->divisor;
}
