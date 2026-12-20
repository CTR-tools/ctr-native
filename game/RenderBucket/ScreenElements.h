#pragma once

#include <platform/native_gpu.h>
#include <stdlib.h>

// The address identifies this tick's packet, never the
// object across ticks. Scope nested draws by their semantic owner and part.
enum ScreenPart
{
	SCREEN_ICON, SCREEN_WEAPON, SCREEN_SHADED_ICON, SCREEN_ARROW,
	SCREEN_LINE, SCREEN_OUTLINE_TOP, SCREEN_OUTLINE_BOTTOM, SCREEN_CLEAR, SCREEN_SOLID, SCREEN_GRADIENT,
	SCREEN_SHINE, SCREEN_TRACKER, SCREEN_DRIVER, SCREEN_BATTLE_ARROW, SCREEN_TRACKER_EDGE, SCREEN_TRACKER_FILL,
	SCREEN_NEEDLE, SCREEN_DIAL, SCREEN_DIAL_EDGE, SCREEN_JUMP_EDGE, SCREEN_JUMP_FILL, SCREEN_JUMP_BASE,
	SCREEN_TURBO, SCREEN_RESERVES, SCREEN_TURBO_COUNTER, SCREEN_WUMPA, SCREEN_STAT, SCREEN_MAP,
	SCREEN_FLAG, SCREEN_FLAG_FADE, SCREEN_REWARD, SCREEN_TRIANGLE, SCREEN_SAVE, SCREEN_PREVIEW, SCREEN_BATTLE_ICON
};

struct ScreenElementCapture
{
	struct NativeScreenElement *items;
	size_t count, capacity;
	const struct PrimMem *memory;
	uint64_t scope;
	unsigned glyph;
	bool text;
};

extern struct ScreenElementCapture screenElements;

static inline uint64_t ScreenKey(uint64_t parent, uintptr_t part)
{
	return (parent ^ part) * UINT64_C(1099511628211);
}

static inline void ScreenElement(const struct PrimMem *memory, const void *packet, const void *resource, enum ScreenPart kind, unsigned part)
{
	if (!screenElements.memory || memory != screenElements.memory)
	{
		return;
	}
	uintptr_t address = (uintptr_t)packet;
	// A temporary pass may have rewound the primitive arena.
	while (screenElements.count && address <= screenElements.items[screenElements.count - 1].address)
	{
		screenElements.count--;
	}
	if (screenElements.count == screenElements.capacity)
	{
		enum { INITIAL_ELEMENTS = 128 };
		size_t capacity = screenElements.capacity ? screenElements.capacity * 2 : INITIAL_ELEMENTS;
		struct NativeScreenElement *items = realloc(screenElements.items, capacity * sizeof(*items));
		if (!items)
		{
			screenElements.memory = NULL;
			screenElements.count = 0;
			return;
		}
		screenElements.items = items;
		screenElements.capacity = capacity;
	}
	uint64_t key = ScreenKey(ScreenKey(ScreenKey(screenElements.scope, kind), (uintptr_t)resource), part);
	if (screenElements.text)
	{
		key = ScreenKey(key, screenElements.glyph++);
	}
	screenElements.items[screenElements.count++] = (struct NativeScreenElement){address, key};
}
