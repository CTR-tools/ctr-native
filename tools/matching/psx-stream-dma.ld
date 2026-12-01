OUTPUT_ARCH(mips)
SECTIONS
{
    .rodata 0x80012090 : SUBALIGN(4) { *(.rodata) *(.rodata.*) . = 0x20; } = 0
    .resident_block_0 0x80079650 : SUBALIGN(4) {
        KEEP(*(.psxStCopyWords))
        KEEP(*(.psxStStartDma))
    } = 0
    /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.gnu.attributes) *(.comment) }
}
