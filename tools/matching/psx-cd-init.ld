OUTPUT_ARCH(mips)
SECTIONS
{
    .rodata 0x80011a40 : SUBALIGN(4) { *(.rodata) *(.rodata.*) *(.rdata) *(.rdata.*) }
    .resident_block_0 0x80071fe8 : SUBALIGN(4) {
        KEEP(*(.CdInit))
        KEEP(*(.psxCdInitStep))
        KEEP(*(.psxCdSyncEventCb))
        KEEP(*(.psxCdReadyEventCb))
        KEEP(*(.psxCdDataEventCb))
        . = 0x150;
    } = 0
    /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.gnu.attributes) *(.comment) }
}
