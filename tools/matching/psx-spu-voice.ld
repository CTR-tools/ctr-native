OUTPUT_ARCH(mips)
SECTIONS
{
    .resident_block_0 0x80076420 : SUBALIGN(4) {
        KEEP(*(.SpuSetVoiceADSRAttr)) . = 0x140;
        KEEP(*(.SpuSetVoicePitch))
    } = 0
    .resident_block_1 0x80076890 : SUBALIGN(4) {
        KEEP(*(.SpuSetVoiceVolume)) . = 0x80;
        KEEP(*(.SpuSetVoiceStartAddr)) . = 0x100;
    } = 0
    /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.gnu.attributes) *(.comment) }
}
