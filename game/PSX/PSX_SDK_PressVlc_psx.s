# Matching-only NTSC-U 926 PsyQ 4.4 libpress VLC bitstream decoder kernels.
# Native builds use the portable C MDEC/VLC implementation in platform/.
# NOTE(aalhendi): Original Sony PsyQ libpress hand-written MIPS assembly.
# Uses custom resumable register-bank save/restore across partial-buffer calls
# and explicit add/addi/or/and encodings throughout the Huffman inner loop.

.set noreorder
.set noat

.section .DecDCTvlcSize2,"ax",@progbits
.align 2
.globl DecDCTvlcSize2
.ent DecDCTvlcSize2
DecDCTvlcSize2:
	lui	$t0, %hi(psxVlcBufLimit)
	addiu	$t0, $t0, %lo(psxVlcBufLimit)
	addi	$at, $a0, -1
	blez	$at, .Lvlc_size_unlimited
	lw	$v0, 0($t0)
	sll	$at, $a0, 1
	jr	$ra
	sw	$at, 0($t0)
.Lvlc_size_unlimited:
	lui	$at, 0xff
	ori	$at, $at, 0xffff
	jr	$ra
	sw	$at, 0($t0)
.end DecDCTvlcSize2

.section .DecDCTvlc2,"ax",@progbits
.align 2
.globl DecDCTvlc2
.ent DecDCTvlc2
DecDCTvlc2:
	lui	$t0, %hi(psxVlcBufLimit)
	addiu	$t0, $t0, %lo(psxVlcBufLimit)
	addi	$a2, $a2, 2048
	lui	$at, 1
	add	$a3, $a2, $at
	bne	$a0, $zero, .Lvlc_start
	lw	$t1, 0($t0)

	# Resume from saved state when bs == NULL.
	lui	$t0, %hi(psxVlcState)
	addiu	$t0, $t0, %lo(psxVlcState)
	lw	$a0, 0($t0)
	lw	$a1, 4($t0)
	lw	$v0, 8($t0)
	lw	$v1, 12($t0)
	lw	$t4, 16($t0)
	lw	$t5, 20($t0)
	lw	$t7, 24($t0)
	lw	$t8, 28($t0)
	lw	$t9, 32($t0)
	add	$t1, $t1, $t1
	beq	$zero, $zero, .Lvlc_ac_loop
	add	$t6, $a1, $t1

.Lvlc_start:
	add	$t5, $zero, $zero
	add	$t7, $zero, $zero
	add	$t8, $zero, $zero
	add	$t9, $zero, $zero
	add	$t1, $t1, $t1
	add	$t6, $a1, $t1
	lw	$t1, 0($a0)
	lhu	$t4, 4($a0)
	lhu	$t2, 6($a0)
	lhu	$v0, 8($a0)
	lhu	$v1, 10($a0)
	addi	$t2, $t2, -3
	bltz	$t2, .Lvlc_v2_stream
	sll	$t4, $t4, 10
	addi	$t5, $zero, 1
.Lvlc_v2_stream:
	addi	$a0, $a0, 12
	sll	$v0, $v0, 16
	or	$v0, $v0, $v1
	or	$v1, $zero, $zero
	sw	$t1, 0($a1)
	andi	$t1, $t1, 0xffff
	sll	$t1, $t1, 2
	addiu	$t1, $t1, 4
	add	$t1, $t1, $a1
	lui	$t0, %hi(psxVlcOutEnd)
	addiu	$t0, $t0, %lo(psxVlcOutEnd)
	sw	$t1, 0($t0)
	addi	$a1, $a1, 2

.Lvlc_block_dc:
	beq	$t5, $zero, .Lvlc_dc_v2
	srl	$t0, $v0, 22
	xori	$at, $t0, 0x3ff
	beq	$at, $zero, .Lvlc_done
	addi	$a1, $a1, 2
	addi	$at, $t5, -3
	bltz	$at, .Lvlc_dc_chroma
	addi	$at, $a2, -1024
	addi	$at, $at, -1024
.Lvlc_dc_chroma:
	srl	$t0, $v0, 24
	sll	$t0, $t0, 2
	add	$t0, $t0, $at
	lhu	$t1, 0($t0)
	lhu	$t2, 2($t0)
	and	$t0, $zero, $zero
	beq	$t2, $zero, .Lvlc_dc_diff_done
	sllv	$v0, $v0, $t1
	addi	$at, $zero, 32
	sub	$at, $at, $t2
	srlv	$t0, $v0, $at
	bltz	$v0, .Lvlc_dc_pos
	sllv	$v0, $v0, $t2
	addi	$t3, $zero, -1
	srlv	$t3, $t3, $at
	sub	$t0, $t0, $t3
.Lvlc_dc_pos:
	add	$v1, $v1, $t2
.Lvlc_dc_diff_done:
	add	$v1, $v1, $t1
	andi	$at, $v1, 0x10
	beq	$at, $zero, .Lvlc_dc_update_pred
	andi	$v1, $v1, 0xf
	lhu	$t1, 0($a0)
	addi	$a0, $a0, 2
	sllv	$t1, $t1, $v1
	or	$v0, $v0, $t1
.Lvlc_dc_update_pred:
	addi	$at, $t5, -2
	bgtz	$at, .Lvlc_dc_y
	add	$t1, $t9, $t0
	beq	$at, $zero, .Lvlc_dc_cr
	add	$t1, $t8, $t0
	add	$t1, $t7, $t0
	beq	$zero, $zero, .Lvlc_dc_emit_v3
	add	$t7, $t7, $t0
.Lvlc_dc_cr:
	beq	$zero, $zero, .Lvlc_dc_emit_v3
	add	$t8, $t8, $t0
.Lvlc_dc_y:
	add	$t9, $t9, $t0
.Lvlc_dc_emit_v3:
	sll	$t1, $t1, 2
	andi	$t1, $t1, 0x3ff
	or	$t1, $t4, $t1
	addi	$t5, $t5, 1
	addi	$at, $t5, -7
	bne	$at, $zero, .Lvlc_check_limit
	sh	$t1, 0($a1)
	beq	$zero, $zero, .Lvlc_check_limit
	addi	$t5, $t5, -6

.Lvlc_dc_v2:
	xori	$at, $t0, 0x1ff
	beq	$at, $zero, .Lvlc_done
	addi	$a1, $a1, 2
	sll	$v0, $v0, 10
	addi	$v1, $v1, 10
	andi	$at, $v1, 0x10
	beq	$at, $zero, .Lvlc_dc_v2_emit
	andi	$v1, $v1, 0xf
	lhu	$t1, 0($a0)
	addi	$a0, $a0, 2
	sllv	$t1, $t1, $v1
	or	$v0, $v0, $t1
.Lvlc_dc_v2_emit:
	or	$t0, $t4, $t0
	sh	$t0, 0($a1)

.Lvlc_check_limit:
	subu	$at, $a1, $t6
	bgez	$at, .Lvlc_yield
	addi	$a1, $a1, 2

.Lvlc_ac_loop:
	srl	$t0, $v0, 19
	sll	$t0, $t0, 3
	add	$t0, $t0, $a2
	lw	$t1, 0($t0)
	nop
	bne	$t1, $zero, .Lvlc_ac_short
	andi	$at, $t1, 0xff
	sll	$v0, $v0, 8
	addi	$v1, $v1, 8
	andi	$at, $v1, 0x10
	beq	$at, $zero, .Lvlc_ac_long
	andi	$v1, $v1, 0xf
	lhu	$t0, 0($a0)
	addi	$a0, $a0, 2
	sllv	$t0, $t0, $v1
	or	$v0, $v0, $t0
.Lvlc_ac_long:
	srl	$t0, $v0, 23
	sll	$t0, $t0, 2
	add	$t0, $t0, $a3
	lw	$t1, 0($t0)
	add	$t3, $zero, $zero
	beq	$zero, $zero, .Lvlc_ac_shift
	andi	$at, $t1, 0xff
.Lvlc_ac_short:
	lw	$t3, 4($t0)
.Lvlc_ac_shift:
	sllv	$v0, $v0, $at
	add	$v1, $v1, $at
	andi	$at, $v1, 0x10
	beq	$at, $zero, .Lvlc_ac_emit
	andi	$v1, $v1, 0xf
	lhu	$t0, 0($a0)
	addi	$a0, $a0, 2
	sllv	$t0, $t0, $v1
	or	$v0, $v0, $t0
.Lvlc_ac_emit:
	srl	$t1, $t1, 16
	xori	$at, $t1, 0x7c1f
	beq	$at, $zero, .Lvlc_ac_escape
	xori	$at, $t1, 0xfe00
	beq	$at, $zero, .Lvlc_block_dc
	sh	$t1, 0($a1)
	beq	$t3, $zero, .Lvlc_ac_loop
	addi	$a1, $a1, 2
	andi	$t2, $t3, 0xffff
	xori	$at, $t2, 0x7c1f
	beq	$at, $zero, .Lvlc_ac_escape
	xori	$at, $t2, 0xfe00
	beq	$at, $zero, .Lvlc_block_dc
	sh	$t2, 0($a1)
	srl	$t2, $t3, 16
	beq	$t2, $zero, .Lvlc_ac_loop
	addi	$a1, $a1, 2
	xori	$at, $t2, 0x7c1f
	beq	$at, $zero, .Lvlc_ac_escape
	xori	$at, $t2, 0xfe00
	beq	$at, $zero, .Lvlc_block_dc
	sh	$t2, 0($a1)
	beq	$zero, $zero, .Lvlc_ac_loop
	addi	$a1, $a1, 2

.Lvlc_ac_escape:
	srl	$t0, $v0, 16
	sh	$t0, 0($a1)
	addi	$a1, $a1, 2
	lhu	$t0, 0($a0)
	addi	$a0, $a0, 2
	sll	$v0, $v0, 16
	sllv	$t0, $t0, $v1
	beq	$zero, $zero, .Lvlc_ac_loop
	or	$v0, $v0, $t0

.Lvlc_done:
	lui	$t0, %hi(psxVlcOutEnd)
	addiu	$t0, $t0, %lo(psxVlcOutEnd)
	lw	$t1, 0($t0)
	ori	$t0, $zero, 0xfe00
.Lvlc_pad_eob:
	subu	$at, $a1, $t1
	bgez	$at, .Lvlc_ret_done
	nop
	sh	$t0, 0($a1)
	beq	$zero, $zero, .Lvlc_pad_eob
	addi	$a1, $a1, 2
.Lvlc_ret_done:
	jr	$ra
	add	$v0, $zero, $zero

.Lvlc_yield:
	lui	$t0, %hi(psxVlcState)
	addiu	$t0, $t0, %lo(psxVlcState)
	sw	$a0, 0($t0)
	sw	$a1, 4($t0)
	sw	$v0, 8($t0)
	sw	$v1, 12($t0)
	sw	$t4, 16($t0)
	sw	$t5, 20($t0)
	sw	$t7, 24($t0)
	sw	$t8, 28($t0)
	sw	$t9, 32($t0)
	jr	$ra
	addi	$v0, $zero, 1
.end DecDCTvlc2
