#include "AdventureSlots.h"
#include "AdventureRetailBits.h"

#include <platform/adventure-rules/native_adventure_rules_storage.h>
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
		NativeAdventureRulesStorage_Delete(slot);
		memset(&s_slots[slot], 0, sizeof(s_slots[slot]));
	}
}

bool AdventureSlots_Save(int slot)
{
	if (!AdventureSession_ValidSlot(slot))
	{
		return false;
	}
	// A retail adventure lives wholly in the card's profile. Clearing drops what a custom
	// adventure previously saved here may have left.
	if (!AdventureSession_IsCustom())
	{
		AdventureSlots_Clear(slot);
		return true;
	}
	struct AdventureSaveRecord record;
	AdventureSession_ExportCustom(&record);
	if (NativeAdventureRulesStorage_Save(slot, AdventureSession_Rules(), &record.rulesDigest) != NATIVE_ADVENTURE_RULES_OK)
	{
		return false;
	}
	AdventureSlots_SetRecord(slot, &record);
	return true;
}

enum AdventureSlotLoad AdventureSlots_Load(int slot)
{
	if (!AdventureSession_ValidSlot(slot))
	{
		return ADV_SLOT_RULES_UNUSABLE;
	}
	if (!s_slots[slot].custom)
	{
		AdventureSession_EndCustom();
		return ADV_SLOT_LOADED;
	}
	const struct AdventureSaveRecord *record = &s_slots[slot].record;
	struct AdventureRules rules;
	switch (NativeAdventureRulesStorage_Load(slot, record->rulesDigest, &rules))
	{
	case NATIVE_ADVENTURE_RULES_OK: AdventureSession_ResumeCustom(&rules, record); return ADV_SLOT_LOADED;
	case NATIVE_ADVENTURE_RULES_NOT_FOUND: return ADV_SLOT_RULES_MISSING;
	case NATIVE_ADVENTURE_RULES_CHANGED: return ADV_SLOT_RULES_CHANGED;
	case NATIVE_ADVENTURE_RULES_INVALID:
	case NATIVE_ADVENTURE_RULES_IO_ERROR: break;
	}
	return ADV_SLOT_RULES_UNUSABLE;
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

void AdventureSlots_Summary(int slot, const u32 *rewards, struct AdventureSummary *summary)
{
	struct AdventureSaveRecord record;
	if (AdventureSlots_Record(slot, &record))
	{
		*summary = record.summary;
		return;
	}
	AdventureRetailBits_Summary(rewards, summary);
}

void AdventureSlots_SetRecord(int slot, const struct AdventureSaveRecord *record)
{
	if (AdventureSession_ValidSlot(slot))
	{
		s_slots[slot].custom = record != NULL;
		s_slots[slot].record = record != NULL ? *record : (struct AdventureSaveRecord){0};
	}
}
