OUTPUT_ARCH(mips)

SECTIONS
{
    .data.renderbucket_brightness 0x8008a2c4 : { KEEP(*(.data.renderbucket_brightness)) }
    .data.renderbucket_dispatch 0x8008a428 : { KEEP(*(.data.renderbucket_dispatch)) }

    /DISCARD/ :
    {
        *(.bss*) *(.sbss*) *(COMMON)
        *(.reginfo) *(.MIPS.abiflags) *(.pdr)
        *(.gnu.attributes) *(.comment)
    }
}

ASSERT(ADDR(.data.renderbucket_brightness) == 0x8008a2c4, "RenderBucket brightness table misplaced")
ASSERT(SIZEOF(.data.renderbucket_brightness) == 0x80, "RenderBucket brightness table size changed")
ASSERT(ADDR(.data.renderbucket_dispatch) == 0x8008a428, "RenderBucket dispatch table misplaced")
ASSERT(SIZEOF(.data.renderbucket_dispatch) == 0x58, "RenderBucket dispatch table size changed")
