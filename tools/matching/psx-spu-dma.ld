OUTPUT_ARCH(mips)
SECTIONS
{
    .resident_block_0 0x8007ab34 : SUBALIGN(4) {
        KEEP(*(._spu_FiDMA))
        KEEP(*(._spu_Fr_))
        KEEP(*(._spu_t))
        KEEP(*(._spu_Fr))
        KEEP(*(._spu_FsetRXX))
        KEEP(*(._spu_FsetRXXa))
        KEEP(*(.psxSpuSetDmaPriority))
        KEEP(*(.psxSpuSetDmaWriteMode))
        KEEP(*(.psxSpuSetDmaReadMode))
        KEEP(*(.psxSpuWaitReady)) . = 0x660;
    } = 0
    /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.gnu.attributes) *(.comment) }
}
