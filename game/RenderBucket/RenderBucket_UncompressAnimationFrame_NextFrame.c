#include <common.h>

#ifdef CTR_NATIVE
#include "RenderBucket_UncompressAnimationFrame_NextFrame_Native.c"
#else
// NOTE(aalhendi): Renderer register ABI: at=scratch1f800000; t3=command;
// t4/t5=packed masks; s7/t8=current/next stream; s8=shared temporal cursor;
// s1/s2=independent MSB banks; s3=one shared signed bit count; gp=palette.
// a1 slot pointer is saved at scratch20 only for delta. Byte accumulators
// are current58/5a/59 and next5c/5e/5d. t0/v1 return packed coordinates;
// t1 color is pending at return and retires after the actual caller instruction.
// The split decoder is a separate entry, not part of this register contract.
#include "RenderBucket_DecoderInstructions.inc"
// clang-format off
__asm__(".section .RenderBucket_UncompressAnimationFrame_NextFrame,\"ax\",@progbits\n"
        ".align 2\n"
        ".ent\tRenderBucket_UncompressAnimationFrame_NextFrame\n"
        ".globl RenderBucket_UncompressAnimationFrame_NextFrame\n"
        ".set\tnoreorder\n"
        ".set\tnoat\n"
        "RenderBucket_UncompressAnimationFrame_NextFrame:\n"
        CTR_RB_DECODER_PAIRED_FRAMES(".Lrb_decoder_next_")
        CTR_RB_DECODER_CACHE_PACKED_VERTEX
        CTR_RB_DECODER_RETURN_COMMAND_COLOR(".Lrb_decoder_next_")
        ".end\tRenderBucket_UncompressAnimationFrame_NextFrame\n"
        ".size RenderBucket_UncompressAnimationFrame_NextFrame,.-RenderBucket_UncompressAnimationFrame_NextFrame\n"
        ".set\tat\n"
        ".set\treorder\n"
        ".text\n");
// clang-format on
#undef CTR_RB_DECODER_SINGLE_FRAME
#undef CTR_RB_DECODER_PAIRED_FRAMES
#undef CTR_RB_DECODER_CACHE_PACKED_VERTEX
#undef CTR_RB_DECODER_TRANSFORM_PACKED_VERTEX
#undef CTR_RB_DECODER_RETURN_COMMAND_COLOR
#endif
