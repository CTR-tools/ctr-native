# Matching-only NTSC-U 926 PsyQ 4.4 hand-written GTE initialization, BIOS
# exception/card patchers, and PsyQ 4.4 library object header tags.
# Native builds use the host GTE and memory-card implementations in platform/.
# NOTE(aalhendi): Original Sony PsyQ hand-written MIPS/COP0/COP2 assembly.
# Patches PS1 BIOS exception and memory-card vectors using embedded MIPS
# instruction snippets referenced via local labels, and includes the three
# 8-byte PsyQ 4.4 "Ps" library version tags placed in retail .text.

.set noreorder
.set noat

# PsyQ 4.4 libgte object version tag immediately preceding InitGeom.
.section .PSX_SDK_LibGteTag,"ax",@progbits
.align 2
.globl PSX_SDK_LibGteTag
.ent PSX_SDK_LibGteTag
PSX_SDK_LibGteTag:
	.ascii	"Ps"
	.half	0x0009
	.word	0x00440000
.end PSX_SDK_LibGteTag

.section .InitGeom,"ax",@progbits
.align 2
.globl InitGeom
.ent InitGeom
InitGeom:
	lui	$at, %hi(psxGteInitSavedRa)
	sw	$ra, %lo(psxGteInitSavedRa)($at)
	jal	_patch_gte
	nop
	lui	$ra, %hi(psxGteInitSavedRa)
	lw	$ra, %lo(psxGteInitSavedRa)($ra)
	nop
	mfc0	$v0, $12
	lui	$v1, 0x4000
	or	$v0, $v0, $v1
	mtc0	$v0, $12
	nop
	addiu	$t0, $zero, 341
	ctc2	$t0, $29
	nop
	addiu	$t0, $zero, 256
	ctc2	$t0, $30
	nop
	addiu	$t0, $zero, 1000
	ctc2	$t0, $26
	nop
	addiu	$t0, $zero, -4194
	ctc2	$t0, $27
	nop
	lui	$t0, 0x0140
	ctc2	$t0, $28
	nop
	ctc2	$zero, $24
	ctc2	$zero, $25
	nop
	jr	$ra
	nop
.end InitGeom

# PsyQ 4.4 libapi object version tag immediately preceding _96_remove.
.section .PSX_SDK_LibApiTag,"ax",@progbits
.align 2
.globl PSX_SDK_LibApiTag
.ent PSX_SDK_LibApiTag
PSX_SDK_LibApiTag:
	.ascii	"Ps"
	.half	0x0000
	.word	0x00440000
.end PSX_SDK_LibApiTag

# PsyQ 4.4 libc object version tag immediately preceding puts.
.section .PSX_SDK_LibCTag,"ax",@progbits
.align 2
.globl PSX_SDK_LibCTag
.ent PSX_SDK_LibCTag
PSX_SDK_LibCTag:
	.ascii	"Ps"
	.half	0x0001
	.word	0x00440000
.end PSX_SDK_LibCTag

.section ._patch_gte,"ax",@progbits
.align 2
.globl _patch_gte
.ent _patch_gte
_patch_gte:
	lui	$at, %hi(psxPatchGteSavedRa)
	sw	$ra, %lo(psxPatchGteSavedRa)($at)
	jal	EnterCriticalSection
	nop
	addiu	$t1, $zero, 0x56
	addiu	$t2, $zero, 0xb0
	jalr	$t2
	nop
	lw	$v0, 24($v0)
	nop
	addiu	$v0, $v0, 40
	addu	$t7, $v0, $zero
	lui	$t2, %hi(.Lgte_orig_start)
	addiu	$t2, $t2, %lo(.Lgte_orig_start)
	lui	$t1, %hi(.Lgte_orig_end)
	addiu	$t1, $t1, %lo(.Lgte_orig_end)
.Lgte_cmp_loop:
	lw	$v1, 0($t2)
	lw	$t3, 0($v0)
	addiu	$t2, $t2, 4
	bne	$v1, $t3, .Lgte_patch_done
	addiu	$v0, $v0, 4
	bne	$t2, $t1, .Lgte_cmp_loop
	nop
	addu	$v0, $t7, $zero
	lui	$t2, %hi(.Lgte_new_start)
	addiu	$t2, $t2, %lo(.Lgte_new_start)
	lui	$t1, %hi(.Lgte_new_end)
	addiu	$t1, $t1, %lo(.Lgte_new_end)
.Lgte_copy_loop:
	lw	$v1, 0($t2)
	nop
	sw	$v1, 0($v0)
	addiu	$t2, $t2, 4
	bne	$t2, $t1, .Lgte_copy_loop
	addiu	$v0, $v0, 4
.Lgte_patch_done:
	jal	FlushCache
	nop
	jal	ExitCriticalSection
	nop
	lui	$ra, %hi(psxPatchGteSavedRa)
	lw	$ra, %lo(psxPatchGteSavedRa)($ra)
	nop
	jr	$ra
	nop

	# Embedded BIOS exception-entry snippets compared and installed above.
.Lgte_orig_start:
	sw	$at, 4($k0)
	sw	$v0, 8($k0)
	sw	$v1, 12($k0)
	sw	$ra, 124($k0)
	mfc0	$v1, $14
	nop
.Lgte_orig_end:
.Lgte_new_start:
	sw	$at, 4($k0)
	sw	$v0, 8($k0)
	mfc0	$v0, $13
	sw	$v1, 12($k0)
	mfc0	$v1, $14
	sw	$ra, 124($k0)
.Lgte_new_end:
	nop
.end _patch_gte

.section ._patch_card_low,"ax",@progbits
.align 2
.globl _patch_card_low
.ent _patch_card_low
_patch_card_low:
	# Relocated to PS1 BIOS low RAM (0x0000df80) by _copy_memcard_patch.
	lhu	$t7, 10($v1)
	lui	$t0, 0
	or	$t8, $t7, $v0
	ori	$t9, $t8, 0x12
	sh	$t9, 10($v1)
	addiu	$t0, $zero, 40
.Lcard_low_delay:
	addiu	$t0, $t0, -1
	bne	$t0, $zero, .Lcard_low_delay
	nop
	jr	$ra
	nop

	lw	$v0, 4212($v1)
	nop
	andi	$v0, $v0, 0x80
	beq	$v0, $zero, .Lcard_low_ret
	nop
.Lcard_low_wait:
	lw	$v0, 4164($v1)
	nop
	andi	$v0, $v0, 0x80
	bne	$v0, $zero, .Lcard_low_wait
	nop
	lui	$v0, 1
	lw	$v0, -8196($v0)
	nop
	jr	$v0
	nop
.Lcard_low_ret:
	jr	$ra
	nop
.Lcard_low_end:

	# Hook trampolines copied into BIOS card handlers by _patch_card/_patch_card2.
.Lcard_hook1_start:
	lui	$v0, 0xa001
	addiu	$v0, $v0, -8276
	jr	$v0
	nop
	nop
.Lcard_hook1_end:
.Lcard_hook2_start:
	lui	$t0, 0xa001
	addiu	$t0, $t0, -8320
	jalr	$t0
	nop
	nop
.Lcard_hook2_end:
.end _patch_card_low

.section ._patch_card,"ax",@progbits
.align 2
.globl _patch_card
.ent _patch_card
_patch_card:
	lui	$at, %hi(psxPatchCardSavedRa)
	sw	$ra, %lo(psxPatchCardSavedRa)($at)
	jal	EnterCriticalSection
	nop
	addiu	$t1, $zero, 0x56
	addiu	$t2, $zero, 0xb0
	jalr	$t2
	nop
	lw	$v0, 24($v0)
	nop
	lw	$v1, 112($v0)
	nop
	andi	$t1, $v1, 0xffff
	sll	$t1, $t1, 16
	lw	$v1, 116($v0)
	nop
	andi	$t2, $v1, 0xffff
	addu	$v1, $t1, $t2
	addiu	$v0, $v1, 40
	lui	$t2, %hi(.Lcard_hook1_start)
	addiu	$t2, $t2, %lo(.Lcard_hook1_start)
	lui	$t1, %hi(.Lcard_hook1_end)
	addiu	$t1, $t1, %lo(.Lcard_hook1_end)
.Lcard_patch1_loop:
	lw	$v1, 0($t2)
	nop
	sw	$v1, 0($v0)
	addiu	$t2, $t2, 4
	bne	$t2, $t1, .Lcard_patch1_loop
	addiu	$v0, $v0, 4
	lui	$at, 1
	jal	FlushCache
	sw	$v0, -8196($at)
	lui	$ra, %hi(psxPatchCardSavedRa)
	lw	$ra, %lo(psxPatchCardSavedRa)($ra)
	nop
	jr	$ra
	nop
.end _patch_card

.section ._patch_card2,"ax",@progbits
.align 2
.globl _patch_card2
.ent _patch_card2
_patch_card2:
	lui	$at, %hi(psxPatchCardSavedRa)
	sw	$ra, %lo(psxPatchCardSavedRa)($at)
	jal	EnterCriticalSection
	nop
	addiu	$t1, $zero, 0x57
	addiu	$t2, $zero, 0xb0
	jalr	$t2
	nop
	lw	$v0, 364($v0)
	nop
	lw	$v1, 2504($v0)
	lui	$t2, %hi(.Lcard_hook2_start)
	addiu	$t2, $t2, %lo(.Lcard_hook2_start)
	lui	$t1, %hi(.Lcard_hook2_end)
	addiu	$t1, $t1, %lo(.Lcard_hook2_end)
.Lcard_patch2_loop:
	lw	$t0, 0($t2)
	nop
	sw	$t0, 2504($v0)
	addiu	$t2, $t2, 4
	bne	$t2, $t1, .Lcard_patch2_loop
	addiu	$v0, $v0, 4
	jal	FlushCache
	nop
	lui	$ra, %hi(psxPatchCardSavedRa)
	lw	$ra, %lo(psxPatchCardSavedRa)($ra)
	nop
	jr	$ra
	nop
.end _patch_card2

.section ._copy_memcard_patch,"ax",@progbits
.align 2
.globl _copy_memcard_patch
.ent _copy_memcard_patch
_copy_memcard_patch:
	ori	$v0, $zero, 0xdf80
	lui	$t2, %hi(_patch_card_low)
	addiu	$t2, $t2, %lo(_patch_card_low)
	lui	$t1, %hi(.Lcard_low_end)
	addiu	$t1, $t1, %lo(.Lcard_low_end)
.Lcard_copy_low_loop:
	lw	$v1, 0($t2)
	nop
	sw	$v1, 0($v0)
	addiu	$t2, $t2, 4
	bne	$t2, $t1, .Lcard_copy_low_loop
	addiu	$v0, $v0, 4
	jr	$ra
	nop
.end _copy_memcard_patch

.section ._ExitCard,"ax",@progbits
.align 2
.globl _ExitCard
.ent _ExitCard
_ExitCard:
	lui	$at, %hi(psxExitCardSavedRa)
	sw	$ra, %lo(psxExitCardSavedRa)($at)
	jal	EnterCriticalSection
	nop
	addiu	$t1, $zero, 0x56
	addiu	$t2, $zero, 0xb0
	jalr	$t2
	nop
	lw	$v0, 24($v0)
	lui	$t2, %hi(.Lexit_card_clear_start)
	addiu	$t2, $t2, %lo(.Lexit_card_clear_start)
	lui	$t1, %hi(.Lexit_card_clear_end)
	addiu	$t1, $t1, %lo(.Lexit_card_clear_end)
.Lexit_card_clear_loop:
	lw	$v1, 0($t2)
	nop
	sw	$v1, 112($v0)
	addiu	$t2, $t2, 4
	bne	$t2, $t1, .Lexit_card_clear_loop
	addiu	$v0, $v0, 4
	jal	FlushCache
	nop
	jal	ExitCriticalSection
	nop
	lui	$ra, %hi(psxExitCardSavedRa)
	lw	$ra, %lo(psxExitCardSavedRa)($ra)
	nop
	jr	$ra
	nop

	# Three NOP words copied over BIOS card hook vector at exit.
.Lexit_card_clear_start:
	nop
	nop
	nop
.Lexit_card_clear_end:
.end _ExitCard
