# Matching-only NTSC-U 926 PsyQ 4.4 libspu voice ADSR attribute setter.
# Native builds use the host audio implementation in platform/.
# NOTE(aalhendi): Blocked in pure C under GCC 2.8.1 because assign_parms
# eagerly hoists unsigned-short stack arguments (RR/SL) at function entry
# rather than loading them lazily at 24(sp)/28(sp) as retail GCC 2.6.3 did.

.set noreorder
.set noat

.section .SpuSetVoiceADSRAttr,"ax",@progbits
.align 2
.globl SpuSetVoiceADSRAttr
.ent SpuSetVoiceADSRAttr
SpuSetVoiceADSRAttr:
	addiu	$sp, $sp, -8
	andi	$a3, $a3, 0x7f
	sll	$a3, $a3, 6
	andi	$a1, $a1, 0x7f
	sll	$a1, $a1, 8
	andi	$a2, $a2, 0xf
	lw	$v0, 32($sp)
	sll	$a2, $a2, 4
	xori	$v0, $v0, 0x5
	sltiu	$v0, $v0, 1
	sll	$t0, $v0, 15
	lw	$v0, 24($sp)
	or	$a1, $a1, $a2
	andi	$v0, $v0, 0x1f
	or	$a3, $a3, $v0
	lw	$v0, 28($sp)
	lui	$v1, %hi(psxSpuSdkRegs)
	lw	$v1, %lo(psxSpuSdkRegs)($v1)
	andi	$v0, $v0, 0xf
	or	$a1, $a1, $v0
	or	$a1, $a1, $t0
	addiu	$t0, $zero, 16384
	sll	$v0, $a0, 4
	addu	$v0, $v0, $v1
	sh	$a1, 8($v0)
	sll	$a1, $a0, 3
	addiu	$v0, $zero, 5
	lw	$v1, 36($sp)
	lw	$a0, 40($sp)
	beq	$v1, $v0, .Ladsr_2
	slti	$v0, $v1, 6
	beq	$v0, $zero, .Ladsr_0
	addiu	$v0, $zero, 1
	beq	$v1, $v0, .Ladsr_1
	addiu	$v0, $zero, 7
	j	.Ladsr_5
	nop
.Ladsr_0:
	addiu	$v0, $zero, 7
	beq	$v1, $v0, .Ladsr_3
	nop
	j	.Ladsr_5
	nop
.Ladsr_1:
	j	.Ladsr_4
	addu	$t0, $zero, $zero
.Ladsr_2:
	j	.Ladsr_4
	ori	$t0, $zero, 0x8000
.Ladsr_3:
	ori	$t0, $zero, 0xc000
.Ladsr_4:
	addiu	$v0, $zero, 7
.Ladsr_5:
	bne	$a0, $v0, .Ladsr_6
	or	$a0, $a3, $t0
	ori	$t0, $t0, 0x20
	or	$a0, $a3, $t0
.Ladsr_6:
	lui	$v1, %hi(psxSpuSdkRegs)
	lw	$v1, %lo(psxSpuSdkRegs)($v1)
	sll	$v0, $a1, 1
	addu	$v0, $v0, $v1
	sh	$a0, 10($v0)
	addiu	$v0, $zero, 1
	sw	$v0, 4($sp)
	j	.Ladsr_8
	sw	$zero, 0($sp)
.Ladsr_7:
	lw	$v1, 4($sp)
	nop
	sll	$v0, $v1, 1
	addu	$v0, $v0, $v1
	sll	$v0, $v0, 2
	addu	$v0, $v0, $v1
	sw	$v0, 4($sp)
	lw	$v0, 0($sp)
	nop
	addiu	$v0, $v0, 1
	sw	$v0, 0($sp)
.Ladsr_8:
	lw	$v0, 0($sp)
	nop
	slti	$v0, $v0, 2
	bne	$v0, $zero, .Ladsr_7
	nop
	jr	$ra
	addiu	$sp, $sp, 8
.end SpuSetVoiceADSRAttr
