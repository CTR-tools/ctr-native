enum
{
	CLOCK_HURT_DURATION_NORMAL = 0x1e00,
	CLOCK_HURT_DURATION_JUICED = 0x2d00,
	CLOCK_FLASH_FRAMES = 4,
	CLOCK_HURT_REASON = 1,
};

void VehPickupItem_ApplyClockHit(struct Driver *victim, bool juiced)
{
	victim->clockFlash = CLOCK_FLASH_FRAMES;
	if (RB_Hazard_HurtDriver(victim, CLOCK_HURT_REASON, 0, 0) != 0)
	{
		const int duration = juiced ? CLOCK_HURT_DURATION_JUICED : CLOCK_HURT_DURATION_NORMAL;
		victim->clockReceive = duration * g_config.clockDurationMultiplier / 100;
	}
}
