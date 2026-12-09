#include "AdventureSlots.h"

#include <string.h>

// The card's copy of each profile slot: what a custom adventure keeps outside the retail
// profile. A slot without a record is a retail adventure.
static struct
{
	bool custom;
	struct AdventureSaveRecord record;
} s_slots[MEMCARD_ADV_PROFILE_COUNT];

static bool AdventureSession_ValidSlot(int slot)
{
	return slot >= 0 && slot < MEMCARD_ADV_PROFILE_COUNT;
}

void AdventureSlots_ResetCard(void)
{
	memset(s_slots, 0, sizeof(s_slots));
}

void AdventureSlots_Clear(int slot)
{
	if (AdventureSession_ValidSlot(slot))
	{
		memset(&s_slots[slot], 0, sizeof(s_slots[slot]));
	}
}

void AdventureSlots_Save(int slot)
{
	if (AdventureSession_ValidSlot(slot))
	{
		s_slots[slot].custom = AdventureSession_ExportCustom(&s_slots[slot].record);
		if (!s_slots[slot].custom)
		{
			memset(&s_slots[slot].record, 0, sizeof(s_slots[slot].record));
		}
	}
}

bool AdventureSlots_Load(int slot)
{
	if (!AdventureSession_ValidSlot(slot) || !s_slots[slot].custom)
	{
		AdventureSession_EndCustom();
		return AdventureSession_ValidSlot(slot);
	}
	// The rules of a custom slot come from the file its record names; until that
	// file can be read, the slot cannot be played as anything else.
	AdventureSession_EndCustom();
	return false;
}

bool AdventureSlots_Record(int slot, struct AdventureSaveRecord *record)
{
	if (!AdventureSession_ValidSlot(slot) || !s_slots[slot].custom)
	{
		return false;
	}
	*record = s_slots[slot].record;
	return true;
}

void AdventureSlots_SetRecord(int slot, const struct AdventureSaveRecord *record)
{
	if (AdventureSession_ValidSlot(slot))
	{
		s_slots[slot].custom = record != NULL;
		s_slots[slot].record = record != NULL ? *record : (struct AdventureSaveRecord){0};
	}
}
