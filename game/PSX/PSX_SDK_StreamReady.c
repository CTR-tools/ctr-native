#include "PSX_SDK_StreamState.h"

void data_ready_callback(void)
{
	register u32 statePage CTR_PSX_REGISTER("$1");
	// NOTE(aalhendi): Prefer the SDK's entry register while the copy scratch values are live.
	StHEADER *entry CTR_PSX_LOCAL_REGISTER_HINT("$3") = (StHEADER *)((u8 *)St_ringBase + (St_state8009ec2c << 5));
	u32 frame;
	u32 next;
	StStreamCallback callback;
	entry->id = StCOMPLETE;
	// NOTE(aalhendi): Stage the unaligned RAM word before writing; scalar byte
	// operands avoid GCC 2.8's array-operand decay while preferring $a2 locally.
	{
		u32 copyWord;
		u8 *copyAddress CTR_PSX_LOCAL_REGISTER_HINT("$6");
		__asm__ volatile("la %1,%2\n\t"
		                 "lwl %0,%9\n\t"
		                 "lwr %0,%6\n\t"
		                 "swl %0,3(%1)\n\t"
		                 "swr %0,0(%1)"
		                 : "=&r"(copyWord), "=&r"(copyAddress), "=m"(((u8 *)&St_backloc)[0]), "=m"(((u8 *)&St_backloc)[1]), "=m"(((u8 *)&St_backloc)[2]),
		                   "=m"(((u8 *)&St_backloc)[3])
		                 : "m"(((const u8 *)&entry->loc)[0]), "m"(((const u8 *)&entry->loc)[1]), "m"(((const u8 *)&entry->loc)[2]),
		                   "m"(((const u8 *)&entry->loc)[3]));
	}
	frame = entry->frameCount;
	next = St_state8009ec28;
	callback = St_streamCallback1;
	ST_STORE(u32, St_backframe, 5056u, frame);
	ST_STORE(u32, St_state8009ec2c, 5076u, next);
	if (callback != 0)
	{
		callback();
	}
	ST_STORE(u32, St_state8009ec1c, 5092u, 0);
}

// NOTE(aalhendi): CdReadyCallback's status/result are ignored by the SDK's stream thunk.
void St_cdready_callback(u8 status, u8 *result)
{
	(void)status;
	(void)result;
	StCdInterrupt();
}
