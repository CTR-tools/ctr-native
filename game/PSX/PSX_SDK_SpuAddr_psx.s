# Matching-only NTSC-U 926 PsyQ 4.4 libspu SPU-RAM address register helper.
# Native builds use the host audio implementation in platform/.
# NOTE(aalhendi): Blocked in pure C under GCC 2.8.1 because GCC 2.8.1 lowers
# unsigned modulus as bnez; divu; break 7 instead of retail GCC 2.6.3's
# divu; bnez; nop; break 7 sequence.

.set noreorder
.set noat

.section ._spu_FsetRXXa,"ax",@progbits
.align 2
.globl _spu_FsetRXXa
.ent _spu_FsetRXXa
_spu_FsetRXXa:
	lui	$v0, %hi(psxSpuMemMode)
	lw	$v0, %lo(psxSpuMemMode)($v0)
	nop
	beq	$v0, $zero, .Lfsetrxxa_1
	addu	$a2, $a0, $zero
	lui	$a0, %hi(psxSpuMemModeUnit)
	lw	$a0, %lo(psxSpuMemModeUnit)($a0)
	nop
	divu	$zero, $a1, $a0
	bne	$a0, $zero, .Lfsetrxxa_0
	nop
	break	0x7
.Lfsetrxxa_0:
	mfhi	$v0
	beq	$v0, $zero, .Lfsetrxxa_1
	nop
	lui	$v0, %hi(psxSpuMemModeUnitM)
	lw	$v0, %lo(psxSpuMemModeUnitM)($v0)
	addu	$a1, $a1, $a0
	nor	$v0, $zero, $v0
	and	$a1, $a1, $v0
.Lfsetrxxa_1:
	lui	$v0, %hi(psxSpuMemModePlus)
	lw	$v0, %lo(psxSpuMemModePlus)($v0)
	nop
	srlv	$a3, $a1, $v0
	addiu	$v0, $zero, -2
	beq	$a2, $v0, .Lfsetrxxa_2
	addu	$v1, $a3, $zero
	addiu	$v0, $zero, -1
	bne	$a2, $v0, .Lfsetrxxa_3
	addu	$v0, $a1, $zero
	j	.Lfsetrxxa_4
	andi	$v0, $v1, 0xffff
.Lfsetrxxa_2:
	j	.Lfsetrxxa_4
	addu	$v0, $a1, $zero
.Lfsetrxxa_3:
	lui	$a0, %hi(psxSpuSdkRegs)
	lw	$a0, %lo(psxSpuSdkRegs)($a0)
	sll	$v1, $a2, 1
	addu	$v1, $v1, $a0
	sh	$a3, 0($v1)
.Lfsetrxxa_4:
	jr	$ra
	nop
.end _spu_FsetRXXa
