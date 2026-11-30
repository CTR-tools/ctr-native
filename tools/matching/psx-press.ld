OUTPUT_ARCH(mips)
SECTIONS
{
    .rodata 0x800120b0 : SUBALIGN(4) { *(.rodata) *(.rodata.*) *(.rdata) *(.rdata.*) }
    .resident_block_0 0x80079884 : SUBALIGN(4) {
        KEEP(*(.DecDCTReset))
        KEEP(*(.DecDCTBufSize))
        KEEP(*(.DecDCTin))
        KEEP(*(.DecDCTout))
        KEEP(*(.DecDCToutCallback))
        KEEP(*(.psxDctResetHw))
        KEEP(*(.psxDctInHw))
        KEEP(*(.psxDctOutHw))
        KEEP(*(.psxDctInSyncHw))
        KEEP(*(.psxDctOutSyncHw))
        KEEP(*(.psxDctStatusHw))
        KEEP(*(.psxDctTimeoutHw))
        . = 0x4d0;
    } = 0
    /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.gnu.attributes) *(.comment) }
}
