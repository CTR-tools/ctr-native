# Matching-only NTSC-U 926 PsyQ 4.4 libpad multitap actuator header callback.
# Native builds use the host input implementation in platform/.
# NOTE(aalhendi): Blocked in pure C under GCC 2.8.1 because reorg.c treats $v0
# as live at the epilogue label immediately following the trailing loop
# back-edge (preventing delay-slot hoisting of li $v0,1) and CSE replaces
# immediate 0/5 with register copies.

.set noreorder
.set noat

.section ._mtapHeaderCb,"ax",@progbits
.align 2
.globl _mtapHeaderCb
.ent _mtapHeaderCb
_mtapHeaderCb:
	addiu	$sp, $sp, -24
	sw	$s0, 16($sp)
	addu	$s0, $a0, $zero
	addiu	$a0, $s0, 87
	sw	$ra, 20($sp)
	jal	bzero
	addiu	$a1, $zero, 6
	lhu	$v0, 230($s0)
	nop
	beq	$v0, $zero, .Lmtap_hdr_12
	nop
	lw	$v0, 40($s0)
	nop
	beq	$v0, $zero, .Lmtap_hdr_12
	nop
	lbu	$v0, 52($s0)
	nop
	sltiu	$v0, $v0, 7
	beq	$v0, $zero, .Lmtap_hdr_0
	addiu	$t1, $zero, 6
	lbu	$t1, 52($s0)
.Lmtap_hdr_0:
	lbu	$v0, 233($s0)
	nop
	beq	$v0, $zero, .Lmtap_hdr_17
	addu	$t0, $zero, $zero
	addiu	$t3, $zero, 1
	addu	$t2, $zero, $zero
.Lmtap_hdr_1:
	lw	$v0, 4($s0)
	addu	$a2, $zero, $zero
	addu	$v0, $t2, $v0
	lbu	$v0, 2($v0)
	nop
	beq	$v0, $zero, .Lmtap_hdr_2
	addiu	$a3, $zero, 1
	addiu	$a3, $zero, 255
.Lmtap_hdr_2:
	addiu	$a1, $s0, 93
	lw	$a0, 40($s0)
	beq	$t1, $zero, .Lmtap_hdr_5
	addu	$v1, $zero, $zero
.Lmtap_hdr_3:
	lbu	$v0, 0($a1)
	nop
	bne	$v0, $t0, .Lmtap_hdr_4
	nop
	lbu	$v0, 0($a0)
	nop
	and	$v0, $v0, $a3
	bne	$v0, $zero, .Lmtap_hdr_6
	nop
.Lmtap_hdr_4:
	addiu	$a1, $a1, 1
	addiu	$v1, $v1, 1
	slt	$v0, $v1, $t1
	bne	$v0, $zero, .Lmtap_hdr_3
	addiu	$a0, $a0, 1
.Lmtap_hdr_5:
	beq	$a2, $zero, .Lmtap_hdr_11
	nop
	lw	$v0, 4($s0)
	nop
	addu	$v0, $t2, $v0
	lbu	$v1, 3($v0)
	lui	$v0, %hi(psxPadStepState)
	lw	$v0, %lo(psxPadStepState)($v0)
	nop
	addu	$v1, $v0, $v1
	slti	$v0, $v1, 61
	beq	$v0, $zero, .Lmtap_hdr_7
	nop
	lui	$at, %hi(psxPadStepState)
	j	.Lmtap_hdr_8
	sw	$v1, %lo(psxPadStepState)($at)
.Lmtap_hdr_6:
	j	.Lmtap_hdr_5
	addiu	$a2, $zero, 1
.Lmtap_hdr_7:
	addu	$a2, $zero, $zero
.Lmtap_hdr_8:
	beq	$a2, $zero, .Lmtap_hdr_11
	nop
	addiu	$a1, $s0, 93
	addiu	$a0, $s0, 87
	beq	$t1, $zero, .Lmtap_hdr_11
	addu	$v1, $zero, $zero
.Lmtap_hdr_9:
	lbu	$v0, 0($a1)
	nop
	bne	$v0, $t0, .Lmtap_hdr_10
	addiu	$a1, $a1, 1
	sb	$t3, 0($a0)
.Lmtap_hdr_10:
	addiu	$v1, $v1, 1
	slt	$v0, $v1, $t1
	bne	$v0, $zero, .Lmtap_hdr_9
	addiu	$a0, $a0, 1
.Lmtap_hdr_11:
	lbu	$v0, 233($s0)
	addiu	$t0, $t0, 1
	slt	$v0, $t0, $v0
	bne	$v0, $zero, .Lmtap_hdr_1
	addiu	$t2, $t2, 5
	j	.Lmtap_hdr_17
	nop
.Lmtap_hdr_12:
	lbu	$v1, 232($s0)
	nop
	addiu	$v0, $v1, -4
	sltiu	$v0, $v0, 2
	bne	$v0, $zero, .Lmtap_hdr_13
	addiu	$v0, $zero, 7
	bne	$v1, $v0, .Lmtap_hdr_14
	nop
.Lmtap_hdr_13:
	lhu	$v0, 230($s0)
	nop
	bne	$v0, $zero, .Lmtap_hdr_14
	nop
	lbu	$v0, 52($s0)
	nop
	sltiu	$v0, $v0, 2
	bne	$v0, $zero, .Lmtap_hdr_14
	addiu	$v1, $zero, 64
	lw	$a0, 40($s0)
	nop
	lbu	$v0, 0($a0)
	nop
	andi	$v0, $v0, 0xc0
	bne	$v0, $v1, .Lmtap_hdr_17
	nop
	lbu	$v0, 1($a0)
	nop
	andi	$v0, $v0, 0x1
	beq	$v0, $zero, .Lmtap_hdr_17
	nop
	lui	$v0, %hi(psxPadStepState)
	lw	$v0, %lo(psxPadStepState)($v0)
	nop
	addiu	$v0, $v0, 10
	slti	$v0, $v0, 61
	beq	$v0, $zero, .Lmtap_hdr_17
	addiu	$v0, $zero, 1
	sb	$v0, 88($s0)
	sb	$v0, 87($s0)
	lui	$v0, %hi(psxPadStepState)
	lw	$v0, %lo(psxPadStepState)($v0)
	nop
	addiu	$v0, $v0, 10
	lui	$at, %hi(psxPadStepState)
	j	.Lmtap_hdr_17
	sw	$v0, %lo(psxPadStepState)($at)
.Lmtap_hdr_14:
	lbu	$v1, 232($s0)
	addiu	$v0, $zero, 3
	bne	$v1, $v0, .Lmtap_hdr_15
	addiu	$v0, $zero, 1
	j	.Lmtap_hdr_17
	sb	$v0, 87($s0)
.Lmtap_hdr_15:
	lhu	$v0, 230($s0)
	nop
	bne	$v0, $zero, .Lmtap_hdr_17
	addiu	$v0, $zero, 1
	addiu	$v1, $zero, 5
	addiu	$a0, $s0, 5
.Lmtap_hdr_16:
	sb	$v0, 87($a0)
	addiu	$v1, $v1, -1
	bgez	$v1, .Lmtap_hdr_16
	addiu	$a0, $a0, -1
.Lmtap_hdr_17:
	lw	$ra, 20($sp)
	lw	$s0, 16($sp)
	jr	$ra
	addiu	$sp, $sp, 24
.end _mtapHeaderCb
