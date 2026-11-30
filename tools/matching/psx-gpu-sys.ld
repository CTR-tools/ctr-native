OUTPUT_ARCH(mips)
SECTIONS
{
    .rodata 0x80011e60 : SUBALIGN(4) { *(.rodata) *(.rodata.*) }
    .resident_block_0 0x80073e28 : SUBALIGN(4) {
        KEEP(*(.psxGpuGetMode))
        KEEP(*(.psxGpuGetClipStart))
        KEEP(*(.psxGpuGetClipEnd))
        KEEP(*(.psxGpuGetOffset))
    } = 0
    .resident_block_1 0x80074014 : SUBALIGN(4) {
        KEEP(*(.psxGpuGetStatus))
    } = 0
    .resident_block_2 0x800747f8 : SUBALIGN(4) {
        KEEP(*(.psxGpuSetParam))
        KEEP(*(.psxGpuGetParam))
        KEEP(*(.psxGpuWriteBuf))
        KEEP(*(.psxGpuStartDmaList))
        KEEP(*(.psxGpuGetInfo))
        KEEP(*(.psxGpuDmaSend))
    } = 0
    .resident_block_3 0x80074bbc : SUBALIGN(4) {
        KEEP(*(.psxGpuDmaIntr))
        KEEP(*(.psxGpuResetCore))
        KEEP(*(.psxGpuSyncCore))
        KEEP(*(.psxGpuResetTimeout))
        KEEP(*(.psxGpuCheckTimeout))
    } = 0
    .resident_block_4 0x800752c0 : SUBALIGN(4) {
        KEEP(*(.psxGpuHookDma))
        KEEP(*(.psxGpuFillBytes)) . = 0x50;
    } = 0
    /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.gnu.attributes) *(.comment) }
}
