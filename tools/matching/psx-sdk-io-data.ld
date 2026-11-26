OUTPUT_ARCH(mips)

SECTIONS
{
    .data.psx_sdk_spu_rev_state 0x8008c348 : SUBALIGN(4) { KEEP(*(.data.psx_sdk_spu_rev_state)) }
    .data.psx_sdk_spu_voice_env 0x8008c360 : SUBALIGN(4) { KEEP(*(.data.psx_sdk_spu_voice_env)) }
    .data.psx_sdk_spu_dma_regs 0x8008c3b8 : SUBALIGN(4) { KEEP(*(.data.psx_sdk_spu_dma_regs)) }
    .data.psx_sdk_spu_mem_mode 0x8008c3d4 : SUBALIGN(4) { KEEP(*(.data.psx_sdk_spu_mem_mode)) }
    .data.psx_sdk_spu_irq_cd_tag 0x8008c3f0 : SUBALIGN(4) { KEEP(*(.data.psx_sdk_spu_irq_cd_tag)) }
    .data.psx_sdk_cd_tables 0x8008c43c : SUBALIGN(4) { KEEP(*(.data.psx_sdk_cd_tables)) }
    .data.psx_sdk_cd_reg1 0x8008c6e4 : SUBALIGN(4) { KEEP(*(.data.psx_sdk_cd_reg1)) }
    .data.psx_sdk_cd_spu_reg 0x8008c6f4 : SUBALIGN(4) { KEEP(*(.data.psx_sdk_cd_spu_reg)) }
    .data.psx_sdk_cd_state_pad 0x8008c6fb : SUBALIGN(1) { KEEP(*(.data.psx_sdk_cd_state_pad)) }
    .data.psx_sdk_pad_reverb_dma 0x8008c6fc : SUBALIGN(4) { KEEP(*(.data.psx_sdk_pad_reverb_dma)) }
    .data.psx_exe_sdata_tail_pad 0x8008d668 : SUBALIGN(4) { KEEP(*(.data.psx_exe_sdata_tail_pad)) }

    /DISCARD/ :
    {
        *(.bss*) *(.sbss*) *(COMMON)
        *(.reginfo) *(.MIPS.abiflags) *(.pdr)
        *(.gnu.attributes) *(.comment)
    }
}

ASSERT(ADDR(.data.psx_sdk_spu_rev_state) == 0x8008c348 && SIZEOF(.data.psx_sdk_spu_rev_state) == 0x14, "SPU rev state mismatch")
ASSERT(ADDR(.data.psx_sdk_spu_voice_env) == 0x8008c360 && SIZEOF(.data.psx_sdk_spu_voice_env) == 0x54, "SPU voice env mismatch")
ASSERT(ADDR(.data.psx_sdk_spu_dma_regs) == 0x8008c3b8 && SIZEOF(.data.psx_sdk_spu_dma_regs) == 0x18, "SPU DMA regs mismatch")
ASSERT(ADDR(.data.psx_sdk_spu_mem_mode) == 0x8008c3d4 && SIZEOF(.data.psx_sdk_spu_mem_mode) == 0x18, "SPU mem mode mismatch")
ASSERT(ADDR(.data.psx_sdk_spu_irq_cd_tag) == 0x8008c3f0 && SIZEOF(.data.psx_sdk_spu_irq_cd_tag) == 0x2c, "SPU IRQ/CD tag mismatch")
ASSERT(ADDR(.data.psx_sdk_cd_tables) == 0x8008c43c && SIZEOF(.data.psx_sdk_cd_tables) == 0x2a4, "CD tables mismatch")
ASSERT(ADDR(.data.psx_sdk_cd_reg1) == 0x8008c6e4 && SIZEOF(.data.psx_sdk_cd_reg1) == 0x4, "CD reg1 mismatch")
ASSERT(ADDR(.data.psx_sdk_cd_spu_reg) == 0x8008c6f4 && SIZEOF(.data.psx_sdk_cd_spu_reg) == 0x4, "CD SPU reg mismatch")
ASSERT(ADDR(.data.psx_sdk_cd_state_pad) == 0x8008c6fb && SIZEOF(.data.psx_sdk_cd_state_pad) == 0x1, "CD state pad mismatch")
ASSERT(ADDR(.data.psx_sdk_pad_reverb_dma) == 0x8008c6fc && SIZEOF(.data.psx_sdk_pad_reverb_dma) == 0x870, "Pad/Reverb/DMA mismatch")
ASSERT(ADDR(.data.psx_exe_sdata_tail_pad) == 0x8008d668 && SIZEOF(.data.psx_exe_sdata_tail_pad) == 0x198, "SDATA tail pad mismatch")
