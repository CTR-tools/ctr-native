# Matching-only NTSC-U 926 PsyQ 4.4 libgte fixed-point arctangent.
# Native builds use the portable C math implementation in platform/.
# NOTE(aalhendi): Blocked in pure C under GCC 2.8.1 because GCC 2.8.1 lowers
# signed division as bnez; div; break 7 instead of retail GCC 2.6.3's
# div; bnez; nop; break 7 + overflow trap sequence.

.set noreorder
.set noat

.section .ratan2,"ax",@progbits
.align 2
.globl ratan2
.ent ratan2
ratan2:
	addu	$a2, $zero, $zero
	bgez	$a1, .Lratan2_0
	addu	$a3, $zero, $zero
	addiu	$a2, $zero, 1
	subu	$a1, $zero, $a1
.Lratan2_0:
	bgez	$a0, .Lratan2_1
	nop
	addiu	$a3, $zero, 1
	subu	$a0, $zero, $a0
.Lratan2_1:
	bne	$a1, $zero, .Lratan2_2
	slt	$v0, $a0, $a1
	beq	$a0, $zero, .Lratan2_18
	addu	$v0, $zero, $zero
	slt	$v0, $a0, $a1
.Lratan2_2:
	beq	$v0, $zero, .Lratan2_9
	lui	$v0, 0x7fe0
	and	$v0, $a0, $v0
	beq	$v0, $zero, .Lratan2_5
	sra	$v0, $a1, 10
	div	$zero, $a0, $v0
	bne	$v0, $zero, .Lratan2_3
	nop
	break	0x7
.Lratan2_3:
	addiu	$at, $zero, -1
	bne	$v0, $at, .Lratan2_4
	lui	$at, 0x8000
	bne	$a0, $at, .Lratan2_4
	nop
	break	0x6
.Lratan2_4:
	mflo	$a0
	j	.Lratan2_8
	sll	$v0, $a0, 1
.Lratan2_5:
	sll	$v0, $a0, 10
	div	$zero, $v0, $a1
	bne	$a1, $zero, .Lratan2_6
	nop
	break	0x7
.Lratan2_6:
	addiu	$at, $zero, -1
	bne	$a1, $at, .Lratan2_7
	lui	$at, 0x8000
	bne	$v0, $at, .Lratan2_7
	nop
	break	0x6
.Lratan2_7:
	mflo	$a0
	sll	$v0, $a0, 1
.Lratan2_8:
	lui	$v1, %hi(psxGteAtanTable)
	addu	$v1, $v1, $v0
	lh	$v1, %lo(psxGteAtanTable)($v1)
	j	.Lratan2_16
	nop
.Lratan2_9:
	and	$v0, $a1, $v0
	beq	$v0, $zero, .Lratan2_12
	sra	$v0, $a0, 10
	div	$zero, $a1, $v0
	bne	$v0, $zero, .Lratan2_10
	nop
	break	0x7
.Lratan2_10:
	addiu	$at, $zero, -1
	bne	$v0, $at, .Lratan2_11
	lui	$at, 0x8000
	bne	$a1, $at, .Lratan2_11
	nop
	break	0x6
.Lratan2_11:
	mflo	$a0
	j	.Lratan2_15
	sll	$v0, $a0, 1
.Lratan2_12:
	sll	$v0, $a1, 10
	div	$zero, $v0, $a0
	bne	$a0, $zero, .Lratan2_13
	nop
	break	0x7
.Lratan2_13:
	addiu	$at, $zero, -1
	bne	$a0, $at, .Lratan2_14
	lui	$at, 0x8000
	bne	$v0, $at, .Lratan2_14
	nop
	break	0x6
.Lratan2_14:
	mflo	$a0
	sll	$v0, $a0, 1
.Lratan2_15:
	lui	$v1, %hi(psxGteAtanTable)
	addu	$v1, $v1, $v0
	lh	$v1, %lo(psxGteAtanTable)($v1)
	addiu	$v0, $zero, 1024
	subu	$v1, $v0, $v1
.Lratan2_16:
	beq	$a2, $zero, .Lratan2_17
	addiu	$v0, $zero, 2048
	subu	$v1, $v0, $v1
.Lratan2_17:
	beq	$a3, $zero, .Lratan2_18
	addu	$v0, $v1, $zero
	subu	$v1, $zero, $v1
	addu	$v0, $v1, $zero
.Lratan2_18:
	jr	$ra
	nop
.end ratan2
