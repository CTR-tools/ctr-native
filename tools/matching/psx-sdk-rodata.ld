OUTPUT_ARCH(mips)

SECTIONS
{
    .rdata.psx_sdk_cd_gpu_head 0x80011a30 : SUBALIGN(4) { KEEP(*(.rdata.psx_sdk_cd_gpu_head)) }
    .rdata.psx_sdk_gpu_rect 0x80011d5c : SUBALIGN(4) { KEEP(*(.rdata.psx_sdk_gpu_rect)) }
    .rdata.psx_sdk_gpu_clear_otag 0x80011dce : SUBALIGN(1) { KEEP(*(.rdata.psx_sdk_gpu_clear_otag)) }
    .rdata.psx_sdk_gpu_disp_vsync 0x80011e29 : SUBALIGN(1) { KEEP(*(.rdata.psx_sdk_gpu_disp_vsync)) }
    .rdata.psx_sdk_io_and_tables 0x80011ec4 : SUBALIGN(4) { KEEP(*(.rdata.psx_sdk_io_and_tables)) }
    .rdata.psx_sdk_tail_pad 0x800123db : SUBALIGN(1) { KEEP(*(.rdata.psx_sdk_tail_pad)) }

    /DISCARD/ :
    {
        *(.bss*) *(.sbss*) *(COMMON)
        *(.reginfo) *(.MIPS.abiflags) *(.pdr)
        *(.gnu.attributes) *(.comment)
    }
}

ASSERT(ADDR(.rdata.psx_sdk_cd_gpu_head) == 0x80011a30 && SIZEOF(.rdata.psx_sdk_cd_gpu_head) == 0x2fc, "SDK CD/GPU head rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_gpu_rect) == 0x80011d5c && SIZEOF(.rdata.psx_sdk_gpu_rect) == 0x50, "SDK GPU rect rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_gpu_clear_otag) == 0x80011dce && SIZEOF(.rdata.psx_sdk_gpu_clear_otag) == 0x1a, "SDK GPU ClearOTag rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_gpu_disp_vsync) == 0x80011e29 && SIZEOF(.rdata.psx_sdk_gpu_disp_vsync) == 0x87, "SDK GPU disp/vsync rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_io_and_tables) == 0x80011ec4 && SIZEOF(.rdata.psx_sdk_io_and_tables) == 0x4ec, "SDK IO/tables rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_tail_pad) == 0x800123db && SIZEOF(.rdata.psx_sdk_tail_pad) == 0x5, "SDK rodata tail pad mismatch")
