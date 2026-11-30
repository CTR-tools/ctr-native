OUTPUT_ARCH(mips)
SECTIONS
{
    .rodata 0x80011ed0 : SUBALIGN(4) { *(.rodata) *(.rodata.*) }
    .resident_block_0 0x800769b0 : SUBALIGN(4) {
        KEEP(*(.psxCdReadSyncCb))
        KEEP(*(.psxCdReadReadyCb))
        KEEP(*(.psxCdReadDataCb))
        KEEP(*(.CD_read_retry))
        KEEP(*(.CdRead))
        KEEP(*(.CdReadSync))
    } = 0
    .resident_block_1 0x80078bf8 : SUBALIGN(4) {
        KEEP(*(.CdDiskReady))
    } = 0
    /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.gnu.attributes) *(.comment) }
}
