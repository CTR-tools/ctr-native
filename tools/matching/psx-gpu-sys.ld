OUTPUT_ARCH(mips)
SECTIONS
{
    .rodata 0x80011e60 : SUBALIGN(4) { *(.rodata) *(.rodata.*) }
    .resident_block_0 0x800739c0 : SUBALIGN(4) {
        KEEP(*(.SetDrawEnv))
        KEEP(*(.psxGpuBuildDrawEnv))
        KEEP(*(.psxGpuGetMode))
        KEEP(*(.psxGpuGetClipStart))
        KEEP(*(.psxGpuGetClipEnd))
        KEEP(*(.psxGpuGetOffset))
        KEEP(*(.psxGpuGetTexWin))
        KEEP(*(.psxGpuGetStatus))
        KEEP(*(.psxGpuOtc))
        KEEP(*(.psxGpuClearImage))
        KEEP(*(.psxGpuLoadImage))
        KEEP(*(.psxGpuStoreImage))
        KEEP(*(.psxGpuSetParam))
        KEEP(*(.psxGpuGetParam))
        KEEP(*(.psxGpuWriteBuf))
        KEEP(*(.psxGpuStartDmaList))
        KEEP(*(.psxGpuGetInfo))
        KEEP(*(.psxGpuDmaSend))
        KEEP(*(.psxGpuAddQue))
        KEEP(*(.psxGpuDmaIntr))
        KEEP(*(.psxGpuResetCore))
        KEEP(*(.psxGpuSyncCore))
        KEEP(*(.psxGpuResetTimeout))
        KEEP(*(.psxGpuCheckTimeout))
        KEEP(*(.psxGpuDetectVersion))
        KEEP(*(.psxGpuHookDma))
        KEEP(*(.psxGpuFillBytes)) . = 0x1950;
    } = 0
    /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.gnu.attributes) *(.comment) }
}
