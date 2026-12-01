OUTPUT_ARCH(mips)
SECTIONS
{
    .resident_block_0 0x8007784c : SUBALIGN(4) {
        KEEP(*(.PSX_SDK_LibGteTag))
        KEEP(*(.InitGeom)) . = 0x90;
    } = 0
    .resident_block_1 0x80077d08 : SUBALIGN(4) {
        KEEP(*(.PSX_SDK_LibApiTag))
    } = 0
    .resident_block_2 0x8007c9a0 : SUBALIGN(4) {
        KEEP(*(.PSX_SDK_LibCTag))
    } = 0
    .resident_block_3 0x80080540 : SUBALIGN(4) {
        KEEP(*(._patch_gte))
    } = 0
    .resident_block_4 0x80080650 : SUBALIGN(4) {
        KEEP(*(._patch_card_low))
        KEEP(*(._patch_card))
        KEEP(*(._patch_card2))
        KEEP(*(._copy_memcard_patch))
    } = 0
    .resident_block_5 0x80080840 : SUBALIGN(4) {
        KEEP(*(._ExitCard)) . = 0x80;
    } = 0
    /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.gnu.attributes) *(.comment) }
}
