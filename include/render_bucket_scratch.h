#ifndef CTR_RENDER_BUCKET_SCRATCH_H
#define CTR_RENDER_BUCKET_SCRATCH_H

/* Model draws cache colors and packed vertices in the scratchpad from 0x140, as retail
   does. A command addresses any of 256 stack entries, more than the PS1 scratchpad
   holds, so the native scratchpad extends past CTR_SCRATCHPAD_SIZE to cover them. */
enum
{
	RENDER_BUCKET_PAYLOAD_SCRATCH_OFFSET = 0x140,
	RENDER_BUCKET_STACK_ENTRIES = 256,
	RENDER_BUCKET_PACKED_VERTEX_BYTES = 8,
	RENDER_BUCKET_PAYLOAD_SCRATCH_BYTES = RENDER_BUCKET_STACK_ENTRIES * RENDER_BUCKET_PACKED_VERTEX_BYTES,
	RENDER_BUCKET_SCRATCH_END = RENDER_BUCKET_PAYLOAD_SCRATCH_OFFSET + RENDER_BUCKET_PAYLOAD_SCRATCH_BYTES,
	/* Colors a model's command list may copy into the cache. */
	RENDER_BUCKET_COLOR_CACHE_ENTRIES = RENDER_BUCKET_PAYLOAD_SCRATCH_BYTES / 4,
};

#endif
