OUTPUT_ARCH(mips)
SECTIONS
{
    .resident_block_0 0x80079e04 : SUBALIGN(4) {
        KEEP(*(.DecDCTvlcSize2))
        KEEP(*(.DecDCTvlc2)) . = 0x380;
    } = 0
    /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.gnu.attributes) *(.comment) }
}
