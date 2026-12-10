#include <macros.h>
#include <platform/native_checkpoint_slots.h>
#include "shared/ctr_test.h"

static struct NativeCheckpointSlots slots;
static u32 values[NATIVE_CHECKPOINT_POINTER_SLOT_CAP + 1];

int main(void)
{
	CTR_TEST_SECTION("checkpoint pointer slot registry");
	NativeCheckpointSlots_Reset(&slots);
	NativeCheckpointSlots_Insert(&slots, NULL);
	for (u32 i = 0; i < NATIVE_CHECKPOINT_POINTER_SLOT_CAP; i++)
	{
		NativeCheckpointSlots_Insert(&slots, &values[i]);
	}
	NativeCheckpointSlots_Insert(&slots, &values[NATIVE_CHECKPOINT_POINTER_SLOT_CAP]);
	CTR_TEST_CHECK(slots.count == NATIVE_CHECKPOINT_POINTER_SLOT_CAP, "registry respects its checkpoint capacity");
	NativeCheckpointSlots_Forget(&slots, &values[10], 20 * sizeof(values[0]));
	CTR_TEST_CHECK(slots.count == NATIVE_CHECKPOINT_POINTER_SLOT_CAP - 20, "forget removes the requested address range");
	CTR_TEST_CHECK(slots.ordered[10] == &values[30], "forget preserves registration order");
	NativeCheckpointSlots_Insert(&slots, &values[30]);
	CTR_TEST_CHECK(slots.count == NATIVE_CHECKPOINT_POINTER_SLOT_CAP - 20, "remaining slots are still deduplicated");
	NativeCheckpointSlots_Insert(&slots, &values[10]);
	NativeCheckpointSlots_Insert(&slots, &values[10]);
	CTR_TEST_CHECK(slots.count == NATIVE_CHECKPOINT_POINTER_SLOT_CAP - 19, "forgotten slots can be registered again once");
	NativeCheckpointSlots_Reset(&slots);
	NativeCheckpointSlots_Insert(&slots, &values[30]);
	CTR_TEST_CHECK(slots.count == 1 && slots.ordered[0] == &values[30], "reset clears the lookup and registration order");
	return CtrTest_Summary();
}
