OUTPUT_ARCH(mips)

SECTIONS
{
    .rdata.psx_sdk_cd_none 0x80011a30 : SUBALIGN(4) { KEEP(*(.rdata.psx_sdk_cd_none)) }
    .rdata.psx_sdk_cd_init_pad 0x80011a55 : SUBALIGN(1) { KEEP(*(.rdata.psx_sdk_cd_init_pad)) }
    .rdata.psx_sdk_cd_search_pre_pad 0x80011a8f : SUBALIGN(1) { KEEP(*(.rdata.psx_sdk_cd_search_pre_pad)) }
    .rdata.psx_sdk_cd_gpu_mid 0x80011b1b : SUBALIGN(1) { KEEP(*(.rdata.psx_sdk_cd_gpu_mid)) }
    .rdata.psx_sdk_gpu_set_que 0x80011d17 : SUBALIGN(1) { KEEP(*(.rdata.psx_sdk_gpu_set_que)) }
    .rdata.psx_sdk_gpu_sync_tail_pad 0x80011d6d : SUBALIGN(1) { KEEP(*(.rdata.psx_sdk_gpu_sync_tail_pad)) }
    .rdata.psx_sdk_gpu_clear_image 0x80011d94 : SUBALIGN(4) { KEEP(*(.rdata.psx_sdk_gpu_clear_image)) }
    .rdata.psx_sdk_gpu_clear_otag 0x80011dce : SUBALIGN(1) { KEEP(*(.rdata.psx_sdk_gpu_clear_otag)) }
    .rdata.psx_sdk_gpu_draw_otag_env 0x80011e29 : SUBALIGN(1) { KEEP(*(.rdata.psx_sdk_gpu_draw_otag_env)) }
    .rdata.psx_sdk_gpu_timeout_pre_pad 0x80011e5d : SUBALIGN(1) { KEEP(*(.rdata.psx_sdk_gpu_timeout_pre_pad)) }
    .rdata.psx_sdk_gpu_load_image2 0x80011e92 : SUBALIGN(1) { KEEP(*(.rdata.psx_sdk_gpu_load_image2)) }
    .rdata.psx_sdk_cd_read_pre_pad 0x80011ec4 : SUBALIGN(4) { KEEP(*(.rdata.psx_sdk_cd_read_pre_pad)) }
    .rdata.psx_sdk_intr_id 0x80011f12 : SUBALIGN(1) { KEEP(*(.rdata.psx_sdk_intr_id)) }
    .rdata.psx_sdk_intr_pad 0x80011f89 : SUBALIGN(1) { KEEP(*(.rdata.psx_sdk_intr_pad)) }
    .rdata.psx_sdk_cd_err 0x80012070 : SUBALIGN(4) { KEEP(*(.rdata.psx_sdk_cd_err)) }
    .rdata.psx_sdk_mdec_pad 0x800120f9 : SUBALIGN(1) { KEEP(*(.rdata.psx_sdk_mdec_pad)) }
    .rdata.psx_sdk_cd_tables 0x80012148 : SUBALIGN(4) { KEEP(*(.rdata.psx_sdk_cd_tables)) }
    .rdata.psx_sdk_cd_bios_tail 0x80012348 : SUBALIGN(4) { KEEP(*(.rdata.psx_sdk_cd_bios_tail)) }
    .rdata.psx_sdk_tail_pad 0x800123db : SUBALIGN(1) { KEEP(*(.rdata.psx_sdk_tail_pad)) }

    /DISCARD/ :
    {
        *(.bss*) *(.sbss*) *(COMMON)
        *(.reginfo) *(.MIPS.abiflags) *(.pdr)
        *(.gnu.attributes) *(.comment)
    }
}

ASSERT(ADDR(.rdata.psx_sdk_cd_none) == 0x80011a30 && SIZEOF(.rdata.psx_sdk_cd_none) == 0x10, "SDK CD none rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_cd_init_pad) == 0x80011a55 && SIZEOF(.rdata.psx_sdk_cd_init_pad) == 0xb, "SDK CdInit pad rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_cd_search_pre_pad) == 0x80011a8f && SIZEOF(.rdata.psx_sdk_cd_search_pre_pad) == 0x1, "SDK CdSearch pre-pad rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_cd_gpu_mid) == 0x80011b1b && SIZEOF(.rdata.psx_sdk_cd_gpu_mid) == 0x19d, "SDK CD/GPU mid rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_gpu_set_que) == 0x80011d17 && SIZEOF(.rdata.psx_sdk_gpu_set_que) == 0x15, "SDK GPU SetGrapQue rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_gpu_sync_tail_pad) == 0x80011d6d && SIZEOF(.rdata.psx_sdk_gpu_sync_tail_pad) == 0x3, "SDK GPU sync tail pad mismatch")
ASSERT(ADDR(.rdata.psx_sdk_gpu_clear_image) == 0x80011d94 && SIZEOF(.rdata.psx_sdk_gpu_clear_image) == 0x18, "SDK GPU ClearImage rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_gpu_clear_otag) == 0x80011dce && SIZEOF(.rdata.psx_sdk_gpu_clear_otag) == 0x1a, "SDK GPU ClearOTag rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_gpu_draw_otag_env) == 0x80011e29 && SIZEOF(.rdata.psx_sdk_gpu_draw_otag_env) == 0x1f, "SDK GPU DrawOTagEnv rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_gpu_timeout_pre_pad) == 0x80011e5d && SIZEOF(.rdata.psx_sdk_gpu_timeout_pre_pad) == 0x3, "SDK GPU timeout pre-pad rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_gpu_load_image2) == 0x80011e92 && SIZEOF(.rdata.psx_sdk_gpu_load_image2) == 0xe, "SDK GPU LoadImage2 rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_cd_read_pre_pad) == 0x80011ec4 && SIZEOF(.rdata.psx_sdk_cd_read_pre_pad) == 0xc, "SDK CD read pre-pad rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_intr_id) == 0x80011f12 && SIZEOF(.rdata.psx_sdk_intr_id) == 0x42, "SDK intr id rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_intr_pad) == 0x80011f89 && SIZEOF(.rdata.psx_sdk_intr_pad) == 0x7, "SDK intr pad rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_cd_err) == 0x80012070 && SIZEOF(.rdata.psx_sdk_cd_err) == 0x20, "SDK CD error rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_mdec_pad) == 0x800120f9 && SIZEOF(.rdata.psx_sdk_mdec_pad) == 0x7, "SDK MDEC pad rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_cd_tables) == 0x80012148 && SIZEOF(.rdata.psx_sdk_cd_tables) == 0x144, "SDK CD tables rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_cd_bios_tail) == 0x80012348 && SIZEOF(.rdata.psx_sdk_cd_bios_tail) == 0x38, "SDK CD bios tail rodata mismatch")
ASSERT(ADDR(.rdata.psx_sdk_tail_pad) == 0x800123db && SIZEOF(.rdata.psx_sdk_tail_pad) == 0x5, "SDK rodata tail pad mismatch")
