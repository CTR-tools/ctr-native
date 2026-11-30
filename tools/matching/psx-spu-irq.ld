OUTPUT_ARCH(mips)
SECTIONS
{
    .rodata 0x80011a60 : SUBALIGN(4) { *(.rodata) *(.rodata.*) *(.rdata) *(.rdata.*) }
    .resident_block_0 0x80072138 : SUBALIGN(4) {
        KEEP(*(.SpuSetIRQ))
        . = 0x140;
    } = 0
    /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.gnu.attributes) *(.comment) }
}
