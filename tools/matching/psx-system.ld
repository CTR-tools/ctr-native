OUTPUT_ARCH(mips)
SECTIONS
{
    .rodata 0x80011f90 : SUBALIGN(4) {
        *(.rodata) *(.rodata.*)
        . = 0xe0;
    } = 0
    .resident_block_0 0x800771c4 : SUBALIGN(4) {
        KEEP(*(.ResetCallback))
        KEEP(*(.InterruptCallback))
        KEEP(*(.DMACallback))
        KEEP(*(.VSyncCallback))
    } = 0
    .resident_block_1 0x80077a54 : SUBALIGN(4) {
        KEEP(*(.BreakDraw))
        KEEP(*(.IsIdleGPU))
        KEEP(*(.SetRCnt))
        KEEP(*(.GetRCnt))
        KEEP(*(.StartRCnt))
        KEEP(*(.StopRCnt))
        KEEP(*(.ResetRCnt)) . = 0x264;
    } = 0
    .resident_block_2 0x80077e38 : SUBALIGN(4) {
        KEEP(*(.memmove)) . = 0x70;
    } = 0
    .resident_block_3 0x80078348 : SUBALIGN(4) {
        KEEP(*(.sprintf)) . = 0x890;
    } = 0
    /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.gnu.attributes) *(.comment) }
}
