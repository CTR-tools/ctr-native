enum
{
	INVISIBILITY_CLEAR_DRAW_FLAGS = ~(DRAW_TRANSPARENT | GHOST_DRAW_TRANSPARENT),
	INVISIBILITY_DURATION_NORMAL = 0x1e00,
	INVISIBILITY_DURATION_JUICED = 0x2d00,
};

CTR_STATIC_ASSERT((u32)INVISIBILITY_CLEAR_DRAW_FLAGS == 0xfff8ffffu);

void VehPickupItem_ApplyInvisibility(struct Driver *driver)
{
	// The backup must hold the visible flags, so a running timer keeps it.
	if (driver->invisibleTimer == 0)
	{
		driver->instFlagsBackup = driver->instSelf->flags;

		driver->instSelf->flags &= INVISIBILITY_CLEAR_DRAW_FLAGS;
		driver->instSelf->flags |= GHOST_DRAW_TRANSPARENT;

		OtherFX_Play(SOUND_INVISIBILITY, 1);
	}

	driver->invisibleTimer = driver->numWumpas >= DRIVER_WUMPA_JUICED_COUNT ? INVISIBILITY_DURATION_JUICED : INVISIBILITY_DURATION_NORMAL;
}
