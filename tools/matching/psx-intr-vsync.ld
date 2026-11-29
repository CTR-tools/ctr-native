OUTPUT_ARCH(mips)
SECTIONS
{
    .resident_block_0 0x8007c880 : SUBALIGN(4) {
        KEEP(*(.startIntrVSync))
        KEEP(*(._trapIntrVSync))
        KEEP(*(._setIntrVSync))
        KEEP(*(._clearIntrVSyncTable))
        . = 0x120;
    } = 0
    /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.gnu.attributes) *(.comment) }
}
