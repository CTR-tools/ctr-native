OUTPUT_ARCH(mips)
SECTIONS
{
    .rodata 0x80011a90 : SUBALIGN(4) { *(.rodata) *(.rodata.*) }
    .resident_block_0 0x800722b8 : SUBALIGN(4) {
        KEEP(*(.CdSearchFile))
        KEEP(*(.psxCdCompareName))
    } = 0
    .resident_block_1 0x80072874 : SUBALIGN(4) {
        KEEP(*(.CD_searchdir))
    } = 0
    .resident_block_2 0x80072bb4 : SUBALIGN(4) {
        KEEP(*(.cd_read)) . = 0x74;
    } = 0
    /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.gnu.attributes) *(.comment) }
}
