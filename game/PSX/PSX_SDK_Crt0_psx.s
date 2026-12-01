# Matching-only NTSC-U 926 PsyQ 4.4 CRT0 startup and constructor hook.
# Native builds enter main() directly through the host C runtime.
# NOTE(aalhendi): Original Sony PsyQ snmain/crt0 hand-written MIPS assembly.
# Clears resident BSS, initializes $sp/$gp/$fp and heap bounds via InitHeap,
# and invokes main() before trapping with break.

.set noreorder
.set noat

.section .start,"ax",@progbits
.align 2
.globl start
.ent start
start:
	lui	$v0, %hi(_bss_start)
	addiu	$v0, $v0, %lo(_bss_start)
	lui	$v1, %hi(_bss_end)
	addiu	$v1, $v1, %lo(_bss_end)
.Lstart_clear_bss:
	sw	$zero, 0($v0)
	addiu	$v0, $v0, 4
	sltu	$at, $v0, $v1
	bne	$at, $zero, .Lstart_clear_bss
	nop

	lui	$v0, %hi(_ramsize)
	lw	$v0, %lo(_ramsize)($v0)
	nop
	addi	$v0, $v0, -8
	lui	$t0, 0x8000
	or	$sp, $v0, $t0

	lui	$a0, %hi(_bss_end)
	addiu	$a0, $a0, %lo(_bss_end)
	sll	$a0, $a0, 3
	srl	$a0, $a0, 3
	lui	$v1, %hi(_stacksize)
	lw	$v1, %lo(_stacksize)($v1)
	nop
	subu	$a1, $v0, $v1
	subu	$a1, $a1, $a0
	lui	$at, %hi(__heapsize)
	sw	$a1, %lo(__heapsize)($at)
	or	$a0, $a0, $t0
	lui	$at, %hi(__heapbase)
	sw	$a0, %lo(__heapbase)($at)

	lui	$at, %hi(psxCrt0SavedRa)
	sw	$ra, %lo(psxCrt0SavedRa)($at)
	lui	$gp, %hi(_gp)
	addiu	$gp, $gp, %lo(_gp)
	addu	$fp, $sp, $zero
	jal	InitHeap
	addi	$a0, $a0, 4

	lui	$ra, %hi(psxCrt0SavedRa)
	lw	$ra, %lo(psxCrt0SavedRa)($ra)
	nop
	jal	main
	nop
	break	0x0, 0x1
.end start

.section .__main,"ax",@progbits
.align 2
.globl __main
.ent __main
__main:
	lui	$t0, %hi(__initialized)
	lw	$t0, %lo(__initialized)($t0)
	addiu	$sp, $sp, -16
	sw	$s0, 4($sp)
	sw	$s1, 8($sp)
	sw	$ra, 12($sp)
	bne	$t0, $zero, .Lmain_ctor_done
	ori	$t0, $zero, 1

	lui	$at, %hi(__initialized)
	sw	$t0, %lo(__initialized)($at)
	lui	$s0, %hi(__CTOR_LIST__)
	addiu	$s0, $s0, %lo(__CTOR_LIST__)
	lui	$s1, %hi(__ctor_count)
	addiu	$s1, $s1, %lo(__ctor_count)
	beq	$s1, $zero, .Lmain_ctor_done
	nop
.Lmain_ctor_loop:
	lw	$t0, 0($s0)
	addiu	$s0, $s0, 4
	jalr	$t0
	addiu	$s1, $s1, -1
	bne	$s1, $zero, .Lmain_ctor_loop
	nop
.Lmain_ctor_done:
	lw	$ra, 12($sp)
	lw	$s1, 8($sp)
	lw	$s0, 4($sp)
	addiu	$sp, $sp, 16
	jr	$ra
	nop
.end __main
