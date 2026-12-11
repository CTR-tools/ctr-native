#include <common.h>

// "Acquire": a free camera over the scene-only track, and the menu that either
// takes the shot or gives up.
enum TrackPreviewAcquireResult
{
	TRACK_ACQUIRE_FLYING,
	TRACK_ACQUIRE_SHOOT,
	TRACK_ACQUIRE_CANCEL,
};

enum TrackPreviewAcquireRow
{
	TRACK_ACQUIRE_ROW_SHOOT,
	TRACK_ACQUIRE_ROW_CANCEL,
	TRACK_ACQUIRE_ROW_COUNT,
};

enum
{
	TRACK_ACQUIRE_MOVE_STEP = 96,
	TRACK_ACQUIRE_FAST_FACTOR = 4,
	TRACK_ACQUIRE_TURN_STEP = 56,
	TRACK_ACQUIRE_STICK_CENTER = 0x80,
	TRACK_ACQUIRE_STICK_DEAD_ZONE = 0x28,
	// Rotations use 0x1000 per turn, and a level camera pitches around 0x800.
	TRACK_ACQUIRE_PITCH_LEVEL = 0x800,
	TRACK_ACQUIRE_PITCH_LIMIT = 0x380,
	TRACK_ACQUIRE_MENU_X = 256,
	TRACK_ACQUIRE_MENU_Y = 90,
	TRACK_ACQUIRE_MENU_LINE = 20,
	TRACK_ACQUIRE_HINT_Y = 200,
};

static struct
{
	bool menu;
	int row;
} s_trackAcquire;

// Full deflection is +-0x1000, as MATH_Sin returns.
static s32 TrackPreviewAcquire_Axis(s16 value)
{
	s32 offset = value - TRACK_ACQUIRE_STICK_CENTER;
	if (offset > -TRACK_ACQUIRE_STICK_DEAD_ZONE && offset < TRACK_ACQUIRE_STICK_DEAD_ZONE)
	{
		return 0;
	}
	s32 axis = offset * 0x1000 / (TRACK_ACQUIRE_STICK_CENTER - 1);
	return axis < -0x1000 ? -0x1000 : axis > 0x1000 ? 0x1000 : axis;
}

static s32 TrackPreviewAcquire_Buttons(u32 held, u32 negative, u32 positive)
{
	return ((held & positive) != 0 ? 0x1000 : 0) - ((held & negative) != 0 ? 0x1000 : 0);
}

static s16 TrackPreviewAcquire_Clamp(s32 value, s32 low, s32 high)
{
	return (s16)(value < low ? low : value > high ? high : value);
}

static void TrackPreviewAcquire_Move(struct PushBuffer *pb, const struct GamepadBuffer *pad)
{
	u32 held = pad->buttonsHeldCurrFrame;
	s32 forward = -TrackPreviewAcquire_Axis(pad->stickLY);
	s32 side = TrackPreviewAcquire_Axis(pad->stickLX);
	s32 turn = TrackPreviewAcquire_Axis(pad->stickRX) + TrackPreviewAcquire_Buttons(held, BTN_SQUARE, BTN_CIRCLE);
	s32 look = -TrackPreviewAcquire_Axis(pad->stickRY) + TrackPreviewAcquire_Buttons(held, BTN_CROSS, BTN_TRIANGLE);
	s32 climb = TrackPreviewAcquire_Buttons(held, BTN_L2, BTN_R2);
	s32 speed = TRACK_ACQUIRE_MOVE_STEP * ((held & BTN_R1) != 0 ? TRACK_ACQUIRE_FAST_FACTOR : 1);

	// Turning right lowers the yaw.
	pb->rot.y = (s16)((pb->rot.y - turn * TRACK_ACQUIRE_TURN_STEP / 0x1000) & 0xfff);
	pb->rot.x = TrackPreviewAcquire_Clamp(pb->rot.x + look * TRACK_ACQUIRE_TURN_STEP / 0x1000,
	    TRACK_ACQUIRE_PITCH_LEVEL - TRACK_ACQUIRE_PITCH_LIMIT, TRACK_ACQUIRE_PITCH_LEVEL + TRACK_ACQUIRE_PITCH_LIMIT);

	// The camera looks along -(sin, cos) of the yaw, raised by its pitch.
	s32 sinYaw = MATH_Sin(pb->rot.y);
	s32 cosYaw = MATH_Cos(pb->rot.y);
	s32 pitch = pb->rot.x - TRACK_ACQUIRE_PITCH_LEVEL;
	s32 ahead = forward * speed / 0x1000;
	s32 aside = side * speed / 0x1000;
	s32 level = (ahead * MATH_Cos(pitch)) >> 12;
	s32 x = pb->pos.x + ((-level * sinYaw + aside * cosYaw) >> 12);
	s32 y = pb->pos.y + ((ahead * MATH_Sin(pitch)) >> 12) + climb * speed / 0x1000;
	s32 z = pb->pos.z + ((-level * cosYaw - aside * sinYaw) >> 12);
	pb->pos.x = TrackPreviewAcquire_Clamp(x, -0x8000, 0x7fff);
	pb->pos.y = TrackPreviewAcquire_Clamp(y, -0x8000, 0x7fff);
	pb->pos.z = TrackPreviewAcquire_Clamp(z, -0x8000, 0x7fff);
}

// The hint while flying, or the menu. Called while the frame is being built.
static void TrackPreviewAcquire_Draw(void)
{
	if (!s_trackAcquire.menu)
	{
		DecalFont_DrawLine((char *)LANG_GetString(LNG_EXPANDED_TRACKS_PREVIEW_ACQUIRE_HINT), TRACK_ACQUIRE_MENU_X, TRACK_ACQUIRE_HINT_Y, FONT_SMALL,
		    JUSTIFY_CENTER | WHITE);
		return;
	}
	static const int labels[TRACK_ACQUIRE_ROW_COUNT] = {LNG_EXPANDED_TRACKS_PREVIEW_ACQUIRE, LNG_EXPANDED_TRACKS_PREVIEW_ACQUIRE_CANCEL};
	for (int row = 0; row < TRACK_ACQUIRE_ROW_COUNT; row++)
	{
		DecalFont_DrawLine((char *)LANG_GetString(labels[row]), TRACK_ACQUIRE_MENU_X, TRACK_ACQUIRE_MENU_Y + row * TRACK_ACQUIRE_MENU_LINE, FONT_BIG,
		    JUSTIFY_CENTER | (row == s_trackAcquire.row ? WHITE : ORANGE));
	}
}

static enum TrackPreviewAcquireResult TrackPreviewAcquire_Update(struct GameTracker *gGT)
{
	const struct GamepadBuffer *pad = &sdata->gGamepads->gamepad[0];
	u32 tapped = pad->buttonsTapped;

	// The camera thread leaves a free camera where it is put, and keeps the
	// visible geometry following it.
	gGT->cameraDC[0].cameraMode = CAMERA_MODE_FREECAM;

	if (!s_trackAcquire.menu)
	{
		if ((tapped & BTN_START) != 0)
		{
			s_trackAcquire.menu = true;
			s_trackAcquire.row = TRACK_ACQUIRE_ROW_SHOOT;
			OtherFX_Play(1, 1);
			return TRACK_ACQUIRE_FLYING;
		}
		TrackPreviewAcquire_Move(&gGT->pushBuffer[0], pad);
		return TRACK_ACQUIRE_FLYING;
	}
	if ((tapped & (BTN_UP | BTN_DOWN)) != 0)
	{
		s_trackAcquire.row = (s_trackAcquire.row + 1) % TRACK_ACQUIRE_ROW_COUNT;
		OtherFX_Play(0, 1);
	}
	if ((tapped & (BTN_START | BTN_TRIANGLE)) != 0)
	{
		s_trackAcquire.menu = false;
		return TRACK_ACQUIRE_FLYING;
	}
	if ((tapped & (BTN_CROSS | BTN_CIRCLE)) != 0)
	{
		return s_trackAcquire.row == TRACK_ACQUIRE_ROW_SHOOT ? TRACK_ACQUIRE_SHOOT : TRACK_ACQUIRE_CANCEL;
	}
	return TRACK_ACQUIRE_FLYING;
}
