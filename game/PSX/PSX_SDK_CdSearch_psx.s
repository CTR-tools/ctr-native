# Matching-only NTSC-U 926 PsyQ 4.4 libcd ISO-9660 volume and directory cache.
# Native builds use the host filesystem implementation in platform/.
# NOTE(aalhendi): Blocked in pure C under GCC 2.8.1 because reload's
# bad_spill_regs excludes $v0/$v1 from movstrsi_internal on 4-byte unaligned
# stack copies (swl/swr 27(sp)/24(sp)), emitting $t0 instead of $v0.

.set noreorder
.set noat

.section .CD_newmedia,"ax",@progbits
.align 2
.globl CD_newmedia
.ent CD_newmedia
CD_newmedia:
	addiu	$sp, $sp, -64
	addiu	$a0, $zero, 1
	addiu	$a1, $zero, 16
	sw	$s0, 32($sp)
	lui	$s0, %hi(psxCdSectorBuf)
	addiu	$s0, $s0, %lo(psxCdSectorBuf)
	addu	$a2, $s0, $zero
	sw	$ra, 60($sp)
	sw	$s6, 56($sp)
	sw	$s5, 52($sp)
	sw	$s4, 48($sp)
	sw	$s3, 44($sp)
	sw	$s2, 40($sp)
	jal	cd_read
	sw	$s1, 36($sp)
	addu	$s1, $v0, $zero
	addiu	$v0, $zero, 1
	beq	$s1, $v0, .Lnewmedia_0
	addiu	$a0, $s0, 1
	lui	$v0, %hi(CD_debug)
	lw	$v0, %lo(CD_debug)($v0)
	nop
	blez	$v0, .Lnewmedia_8
	addu	$v0, $zero, $zero
	lui	$a0, %hi(psxCdNewmediaPvdReadErr)
	jal	printf
	addiu	$a0, $a0, %lo(psxCdNewmediaPvdReadErr)
	j	.Lnewmedia_8
	addu	$v0, $zero, $zero
.Lnewmedia_0:
	lui	$a1, %hi(psxCdIsoMagic)
	addiu	$a1, $a1, %lo(psxCdIsoMagic)
	jal	strncmp
	addiu	$a2, $zero, 5
	beq	$v0, $zero, .Lnewmedia_1
	nop
	lui	$v0, %hi(CD_debug)
	lw	$v0, %lo(CD_debug)($v0)
	nop
	blez	$v0, .Lnewmedia_8
	addu	$v0, $zero, $zero
	lui	$a0, %hi(psxCdNewmediaFmtErr)
	jal	printf
	addiu	$a0, $a0, %lo(psxCdNewmediaFmtErr)
	j	.Lnewmedia_8
	addu	$v0, $zero, $zero
.Lnewmedia_1:
	lwl	$v0, 143($s0)
	lwr	$v0, 140($s0)
	nop
	swl	$v0, 27($sp)
	swr	$v0, 24($sp)
	addiu	$a0, $zero, 1
	lw	$a1, 24($sp)
	jal	cd_read
	addu	$a2, $s0, $zero
	beq	$v0, $s1, .Lnewmedia_2
	nop
	lui	$v0, %hi(CD_debug)
	lw	$v0, %lo(CD_debug)($v0)
	nop
	blez	$v0, .Lnewmedia_8
	addu	$v0, $zero, $zero
	lw	$a1, 24($sp)
	lui	$a0, %hi(psxCdNewmediaPtErr)
	jal	printf
	addiu	$a0, $a0, %lo(psxCdNewmediaPtErr)
	j	.Lnewmedia_8
	addu	$v0, $zero, $zero
.Lnewmedia_2:
	lui	$v0, %hi(CD_debug)
	lw	$v0, %lo(CD_debug)($v0)
	nop
	slti	$v0, $v0, 2
	bne	$v0, $zero, .Lnewmedia_3
	addu	$s1, $s0, $zero
	lui	$a0, %hi(psxCdNewmediaSearchDir)
	jal	printf
	addiu	$a0, $a0, %lo(psxCdNewmediaSearchDir)
.Lnewmedia_3:
	addiu	$v1, $s1, 2048
	sltu	$v0, $s1, $v1
	beq	$v0, $zero, .Lnewmedia_6
	addu	$a3, $zero, $zero
	lui	$s4, %hi(psxCdDirTable+8)
	addiu	$s4, $s4, %lo(psxCdDirTable+8)
	addiu	$s6, $s4, 4
	addu	$s5, $v1, $zero
.Lnewmedia_4:
	lbu	$v0, 0($s1)
	nop
	beq	$v0, $zero, .Lnewmedia_6
	sll	$v0, $a3, 1
	addu	$v0, $v0, $a3
	sll	$v0, $v0, 2
	subu	$v0, $v0, $a3
	sll	$s0, $v0, 2
	addu	$v0, $s0, $s4
	lwl	$v1, 5($s1)
	lwr	$v1, 2($s1)
	nop
	swl	$v1, 3($v0)
	swr	$v1, 0($v0)
	addu	$s2, $s0, $s6
	addu	$a0, $s2, $zero
	lbu	$v0, 6($s1)
	addiu	$s3, $a3, 1
	lui	$at, %hi(psxCdDirTable)
	addu	$at, $at, $s0
	sw	$s3, %lo(psxCdDirTable)($at)
	lui	$at, %hi(psxCdDirTable+4)
	addu	$at, $at, $s0
	sw	$v0, %lo(psxCdDirTable+4)($at)
	lbu	$a2, 0($s1)
	jal	memcpy
	addiu	$a1, $s1, 8
	lbu	$v0, 0($s1)
	nop
	addu	$v0, $s2, $v0
	sb	$zero, 0($v0)
	lbu	$v1, 0($s1)
	nop
	andi	$v0, $v1, 0x1
	addiu	$v0, $v0, 8
	addu	$v1, $v1, $v0
	lui	$v0, %hi(CD_debug)
	lw	$v0, %lo(CD_debug)($v0)
	nop
	slti	$v0, $v0, 2
	bne	$v0, $zero, .Lnewmedia_5
	addu	$s1, $s1, $v1
	lui	$a1, %hi(psxCdDirTable+8)
	addu	$a1, $a1, $s0
	lw	$a1, %lo(psxCdDirTable+8)($a1)
	lui	$a2, %hi(psxCdDirTable)
	addu	$a2, $a2, $s0
	lw	$a2, %lo(psxCdDirTable)($a2)
	lui	$a3, %hi(psxCdDirTable+4)
	addu	$a3, $a3, $s0
	lw	$a3, %lo(psxCdDirTable+4)($a3)
	lui	$a0, %hi(psxCdNewmediaEntryFmt)
	addiu	$a0, $a0, %lo(psxCdNewmediaEntryFmt)
	jal	printf
	sw	$s2, 16($sp)
.Lnewmedia_5:
	addu	$a3, $s3, $zero
	slti	$v0, $a3, 128
	beq	$v0, $zero, .Lnewmedia_7
	sltu	$v0, $s1, $s5
	bne	$v0, $zero, .Lnewmedia_4
	nop
.Lnewmedia_6:
	slti	$v0, $a3, 128
	beq	$v0, $zero, .Lnewmedia_7
	sll	$v0, $a3, 1
	addu	$v0, $v0, $a3
	sll	$v0, $v0, 2
	subu	$v0, $v0, $a3
	sll	$v0, $v0, 2
	lui	$at, %hi(psxCdDirTable+4)
	addu	$at, $at, $v0
	sw	$zero, %lo(psxCdDirTable+4)($at)
.Lnewmedia_7:
	lui	$v0, %hi(CD_debug)
	lw	$v0, %lo(CD_debug)($v0)
	lui	$at, %hi(psxCdCurDirId)
	sw	$zero, %lo(psxCdCurDirId)($at)
	slti	$v0, $v0, 2
	bne	$v0, $zero, .Lnewmedia_8
	addiu	$v0, $zero, 1
	lui	$a0, %hi(psxCdNewmediaDirCount)
	addiu	$a0, $a0, %lo(psxCdNewmediaDirCount)
	jal	printf
	addu	$a1, $a3, $zero
	addiu	$v0, $zero, 1
.Lnewmedia_8:
	lw	$ra, 60($sp)
	lw	$s6, 56($sp)
	lw	$s5, 52($sp)
	lw	$s4, 48($sp)
	lw	$s3, 44($sp)
	lw	$s2, 40($sp)
	lw	$s1, 36($sp)
	lw	$s0, 32($sp)
	jr	$ra
	addiu	$sp, $sp, 64
.end CD_newmedia

.section .CD_cachefile,"ax",@progbits
.align 2
.globl CD_cachefile
.ent CD_cachefile
CD_cachefile:
	lui	$v0, %hi(psxCdCurDirId)
	lw	$v0, %lo(psxCdCurDirId)($v0)
	addiu	$sp, $sp, -64
	sw	$s6, 56($sp)
	addu	$s6, $a0, $zero
	sw	$ra, 60($sp)
	sw	$s5, 52($sp)
	sw	$s4, 48($sp)
	sw	$s3, 44($sp)
	sw	$s2, 40($sp)
	sw	$s1, 36($sp)
	beq	$s6, $v0, .Lcachefile_10
	sw	$s0, 32($sp)
	addiu	$a0, $zero, 1
	sll	$v0, $s6, 1
	addu	$v0, $v0, $s6
	sll	$v0, $v0, 2
	subu	$v0, $v0, $s6
	sll	$v0, $v0, 2
	lui	$a1, %hi(psxCdFileTable+1500)
	addu	$a1, $a1, $v0
	lw	$a1, %lo(psxCdFileTable+1500)($a1)
	lui	$s0, %hi(psxCdSectorBuf)
	addiu	$s0, $s0, %lo(psxCdSectorBuf)
	jal	cd_read
	addu	$a2, $s0, $zero
	addiu	$v1, $zero, 1
	beq	$v0, $v1, .Lcachefile_0
	nop
	lui	$v0, %hi(CD_debug)
	lw	$v0, %lo(CD_debug)($v0)
	nop
	blez	$v0, .Lcachefile_11
	addiu	$v0, $zero, -1
	lui	$a0, %hi(psxCdCacheDirNotFound)
	jal	printf
	addiu	$a0, $a0, %lo(psxCdCacheDirNotFound)
	j	.Lcachefile_11
	addiu	$v0, $zero, -1
.Lcachefile_0:
	lui	$v0, %hi(CD_debug)
	lw	$v0, %lo(CD_debug)($v0)
	nop
	slti	$v0, $v0, 2
	bne	$v0, $zero, .Lcachefile_1
	addiu	$v0, $s0, 2048
	lui	$a0, %hi(psxCdCacheSearching)
	jal	printf
	addiu	$a0, $a0, %lo(psxCdCacheSearching)
	addiu	$v0, $s0, 2048
.Lcachefile_1:
	sltu	$v0, $s0, $v0
	beq	$v0, $zero, .Lcachefile_8
	addu	$s2, $zero, $zero
	lui	$s5, %hi(psxCdFileTable)
	addiu	$s5, $s5, %lo(psxCdFileTable)
	addiu	$s3, $s5, 8
	addu	$s1, $zero, $zero
	addu	$s4, $s5, $zero
.Lcachefile_2:
	lbu	$v0, 0($s0)
	nop
	beq	$v0, $zero, .Lcachefile_8
	nop
	lwl	$v0, 5($s0)
	lwr	$v0, 2($s0)
	nop
	swl	$v0, 27($sp)
	swr	$v0, 24($sp)
	lw	$a0, 24($sp)
	jal	CdIntToPos
	addu	$a1, $s4, $zero
	addiu	$v0, $s5, 4
	addu	$v0, $s1, $v0
	lwl	$v1, 13($s0)
	lwr	$v1, 10($s0)
	nop
	swl	$v1, 3($v0)
	swr	$v1, 0($v0)
	beq	$s2, $zero, .Lcachefile_3
	addiu	$v0, $zero, 1
	beq	$s2, $v0, .Lcachefile_4
	addu	$a0, $s3, $zero
	j	.Lcachefile_5
	nop
.Lcachefile_3:
	lui	$v0, %hi(psxCdDotStr)
	lhu	$v0, %lo(psxCdDotStr)($v0)
	j	.Lcachefile_6
	sh	$v0, 8($s5)
.Lcachefile_4:
	lui	$v0, %hi(psxCdDotDotStr)
	lh	$v0, %lo(psxCdDotDotStr)($v0)
	lui	$v1, %hi(psxCdDotDotStr+2)
	lb	$v1, %lo(psxCdDotDotStr+2)($v1)
	sh	$v0, 32($s5)
	j	.Lcachefile_6
	sb	$v1, 34($s5)
.Lcachefile_5:
	lbu	$a2, 32($s0)
	jal	memcpy
	addiu	$a1, $s0, 33
	lbu	$v0, 32($s0)
	nop
	addu	$v0, $s3, $v0
	sb	$zero, 0($v0)
.Lcachefile_6:
	lui	$v0, %hi(CD_debug)
	lw	$v0, %lo(CD_debug)($v0)
	nop
	slti	$v0, $v0, 2
	bne	$v0, $zero, .Lcachefile_7
	nop
	lui	$a1, %hi(psxCdFileTable)
	addu	$a1, $a1, $s1
	lbu	$a1, %lo(psxCdFileTable)($a1)
	lui	$a2, %hi(psxCdFileTable+1)
	addu	$a2, $a2, $s1
	lbu	$a2, %lo(psxCdFileTable+1)($a2)
	lui	$a3, %hi(psxCdFileTable+2)
	addu	$a3, $a3, $s1
	lbu	$a3, %lo(psxCdFileTable+2)($a3)
	lui	$v0, %hi(psxCdFileTable+4)
	addu	$v0, $v0, $s1
	lw	$v0, %lo(psxCdFileTable+4)($v0)
	lui	$a0, %hi(psxCdCacheFileFmt)
	addiu	$a0, $a0, %lo(psxCdCacheFileFmt)
	sw	$s3, 20($sp)
	jal	printf
	sw	$v0, 16($sp)
.Lcachefile_7:
	addiu	$s3, $s3, 24
	addiu	$s1, $s1, 24
	lbu	$v0, 0($s0)
	addiu	$s2, $s2, 1
	addu	$s0, $s0, $v0
	slti	$v0, $s2, 64
	beq	$v0, $zero, .Lcachefile_8
	addiu	$s4, $s4, 24
	lui	$v0, %hi(psxCdSectorBuf+2048)
	addiu	$v0, $v0, %lo(psxCdSectorBuf+2048)
	sltu	$v0, $s0, $v0
	bne	$v0, $zero, .Lcachefile_2
	nop
.Lcachefile_8:
	lui	$at, %hi(psxCdCurDirId)
	sw	$s6, %lo(psxCdCurDirId)($at)
	slti	$v0, $s2, 64
	beq	$v0, $zero, .Lcachefile_9
	sll	$v0, $s2, 1
	addu	$v0, $v0, $s2
	sll	$v0, $v0, 3
	lui	$at, %hi(psxCdFileTable+8)
	addu	$at, $at, $v0
	sb	$zero, %lo(psxCdFileTable+8)($at)
.Lcachefile_9:
	lui	$v0, %hi(CD_debug)
	lw	$v0, %lo(CD_debug)($v0)
	nop
	slti	$v0, $v0, 2
	bne	$v0, $zero, .Lcachefile_11
	addiu	$v0, $zero, 1
	lui	$a0, %hi(psxCdCacheFileCount)
	addiu	$a0, $a0, %lo(psxCdCacheFileCount)
	jal	printf
	addu	$a1, $s2, $zero
.Lcachefile_10:
	addiu	$v0, $zero, 1
.Lcachefile_11:
	lw	$ra, 60($sp)
	lw	$s6, 56($sp)
	lw	$s5, 52($sp)
	lw	$s4, 48($sp)
	lw	$s3, 44($sp)
	lw	$s2, 40($sp)
	lw	$s1, 36($sp)
	lw	$s0, 32($sp)
	jr	$ra
	addiu	$sp, $sp, 64
.end CD_cachefile
