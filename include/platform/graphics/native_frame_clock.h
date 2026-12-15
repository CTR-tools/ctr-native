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

// The first of two VBlanks is the midpoint. A separate 60 Hz clock
// would drift relative to NTSC and periodically bunch frames together.
static inline bool NativeFrameClock_CanSample(const struct NativeFrameClock *clock, unsigned remaining,
                                              uint64_t now, uint64_t budget)
{
	return remaining == 2 && clock->step && now < clock->next && clock->next - now > budget;
}
