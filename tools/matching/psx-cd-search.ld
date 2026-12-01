OUTPUT_ARCH(mips)
SECTIONS
{
    .rodata 0x80011a90 : SUBALIGN(4) { *(.rodata) *(.rodata.*) }
    .resident_block_0 0x800722b8 : SUBALIGN(4) {
        KEEP(*(.CdSearchFile))
        KEEP(*(.psxCdCompareName))
        KEEP(*(.CD_newmedia))
        KEEP(*(.CD_searchdir))
        KEEP(*(.CD_cachefile))
        KEEP(*(.cd_read)) . = 0x970;
    } = 0
    /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.gnu.attributes) *(.comment) }
}
