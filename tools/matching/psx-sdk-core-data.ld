OUTPUT_ARCH(mips)

SECTIONS
{
    .data.psx_sdk_ratan_pad 0x8008ac82 : SUBALIGN(2) { KEEP(*(.data.psx_sdk_ratan_pad)) }
    .data.psx_sdk_cd_control 0x8008ac84 : SUBALIGN(4) { KEEP(*(.data.psx_sdk_cd_control)) }
    .data.psx_sdk_gpu_etc 0x8008ad14 : SUBALIGN(4) { KEEP(*(.data.psx_sdk_gpu_etc)) }
    .data.psx_sdk_stream_press 0x8008c0b8 : SUBALIGN(4) { KEEP(*(.data.psx_sdk_stream_press)) }

    /DISCARD/ :
    {
        *(.bss*) *(.sbss*) *(COMMON)
        *(.reginfo) *(.MIPS.abiflags) *(.pdr)
        *(.gnu.attributes) *(.comment)
    }
}

ASSERT(ADDR(.data.psx_sdk_ratan_pad) == 0x8008ac82, "Ratan alignment pad misplaced")
ASSERT(SIZEOF(.data.psx_sdk_ratan_pad) == 0x2, "Ratan alignment pad size changed")
ASSERT(ADDR(.data.psx_sdk_cd_control) == 0x8008ac84, "CD control data misplaced")
ASSERT(SIZEOF(.data.psx_sdk_cd_control) == 0x8c, "CD control data size changed")
ASSERT(ADDR(.data.psx_sdk_gpu_etc) == 0x8008ad14, "GPU/ETC data misplaced")
ASSERT(SIZEOF(.data.psx_sdk_gpu_etc) == 0x13a0, "GPU/ETC data size changed")
ASSERT(ADDR(.data.psx_sdk_stream_press) == 0x8008c0b8, "Stream/Press data misplaced")
ASSERT(SIZEOF(.data.psx_sdk_stream_press) == 0x28c, "Stream/Press data size changed")
