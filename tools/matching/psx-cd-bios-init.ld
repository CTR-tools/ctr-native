OUTPUT_ARCH(mips)
SECTIONS
{
    .rodata 0x80012380 : SUBALIGN(4)
    {
        *(.rodata) *(.rodata.*)
        . = 0x30;
    } = 0
    .resident_block_0 0x8007c208 : SUBALIGN(4)
    {
        KEEP(*(.CD_init))
        KEEP(*(.CD_datasync))
    } = 0
    /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.gnu.attributes) *(.comment) }
}
