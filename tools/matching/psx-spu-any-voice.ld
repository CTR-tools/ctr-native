OUTPUT_ARCH(mips)
SECTIONS
{
    .resident_block_0 0x8007ffa0 : SUBALIGN(4) {
        KEEP(*(._SpuSetAnyVoice)) . = 0x2c0;
    } = 0
    /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.gnu.attributes) *(.comment) }
}
