# Matching-only NTSC-U 926 PsyQ 4.4 libcd streaming CD-ready interrupt handler.
# Native builds use the host streaming implementation in platform/.
# NOTE(aalhendi): Blocked in pure C under GCC 2.8.1 because reload's
# bad_spill_regs excludes $a1 from movstrsi_internal whenever 2+ arg calls
# exist in the function (emitting $t1 instead of $a1 on unaligned header
# copies), alongside GCC 2.8.1's stack-slot offset ordering.

.set noreorder
.set noat

.section .StCdInterrupt,"ax",@progbits
.align 2
.globl StCdInterrupt
.ent StCdInterrupt
StCdInterrupt:
	addiu	$sp, $sp, -64
	lui	$v0, %hi(St_state8009ec1c)
	lw	$v0, %lo(St_state8009ec1c)($v0)
	addiu	$a0, $zero, 1
	beq	$v0, $a0, .Lstcd_39
	sw	$ra, 56($sp)
	lui	$v0, %hi(St_streamMode)
	lw	$v0, %lo(St_streamMode)($v0)
	nop
	beq	$v0, $zero, .Lstcd_1
	nop
	lui	$v0, %hi(psxStDmaMdecInChcr)
	lw	$v0, %lo(psxStDmaMdecInChcr)($v0)
	nop
	lw	$v0, 0($v0)
	lui	$v1, 0x100
	and	$v0, $v0, $v1
	beq	$v0, $zero, .Lstcd_1
	nop
	lui	$v0, %hi(St_state8009ebf4)
	lw	$v0, %lo(St_state8009ebf4)($v0)
	lui	$at, %hi(St_state8009ebf8)
	beq	$v0, $zero, .Lstcd_0
	sw	$a0, %lo(St_state8009ebf8)($at)
	lui	$v0, %hi(St_state8009ec14)
	lw	$v0, %lo(St_state8009ec14)($v0)
	nop
	addiu	$v0, $v0, 1
	lui	$at, %hi(St_state8009ec14)
	sw	$v0, %lo(St_state8009ec14)($at)
.Lstcd_0:
	lui	$at, %hi(psxStIntrState)
	j	.Lstcd_39
	sw	$a0, %lo(psxStIntrState)($at)
.Lstcd_1:
	jal	CdReady
	addiu	$a1, $sp, 48
	addiu	$v1, $zero, 5
	beq	$v0, $v1, .Lstcd_39
	nop
	lbu	$v0, 48($sp)
	lbu	$v1, 49($sp)
	sh	$v0, 34($sp)
	sh	$v1, 36($sp)
	lhu	$v0, 34($sp)
	nop
	andi	$v0, $v0, 0x4
	beq	$v0, $zero, .Lstcd_2
	addiu	$v0, $zero, 3
	lui	$at, %hi(psxStIntrState)
	j	.Lstcd_39
	sw	$v0, %lo(psxStIntrState)($at)
.Lstcd_2:
	lui	$v0, %hi(St_state8009ec28)
	lw	$v0, %lo(St_state8009ec28)($v0)
	lui	$v1, %hi(St_ringBase)
	lw	$v1, %lo(St_ringBase)($v1)
	sll	$v0, $v0, 5
	addu	$v1, $v1, $v0
	lui	$at, %hi(psxStSectorHdr)
	sw	$v1, %lo(psxStSectorHdr)($at)
	lhu	$v0, 0($v1)
	nop
	beq	$v0, $zero, .Lstcd_4
	nop
	lui	$v0, %hi(St_state8009ebf4)
	lw	$v0, %lo(St_state8009ebf4)($v0)
	nop
	beq	$v0, $zero, .Lstcd_3
	addiu	$v0, $zero, 4
	lui	$v0, %hi(St_state8009ec14)
	lw	$v0, %lo(St_state8009ec14)($v0)
	nop
	addiu	$v0, $v0, 1
	lui	$at, %hi(St_state8009ec14)
	sw	$v0, %lo(St_state8009ec14)($at)
	addiu	$v0, $zero, 4
.Lstcd_3:
	lui	$at, %hi(psxStIntrState)
	j	.Lstcd_39
	sw	$v0, %lo(psxStIntrState)($at)
.Lstcd_4:
	lui	$v0, %hi(psxStCdReg0)
	lw	$v0, %lo(psxStCdReg0)($v0)
	nop
	sb	$zero, 0($v0)
	lui	$v0, %hi(psxStCdReg3)
	lw	$v0, %lo(psxStCdReg3)($v0)
	nop
	sb	$zero, 0($v0)
	lui	$v0, %hi(psxStCdReg0)
	lw	$v0, %lo(psxStCdReg0)($v0)
	lui	$a0, 0x2
	sb	$zero, 0($v0)
	lui	$v1, %hi(psxStCdReg3)
	lw	$v1, %lo(psxStCdReg3)($v1)
	addiu	$v0, $zero, 128
	sb	$v0, 0($v1)
	lui	$v0, %hi(psxStComDelay)
	lw	$v0, %lo(psxStComDelay)($v0)
	ori	$a0, $a0, 0x943
	sw	$a0, 0($v0)
	lui	$v1, %hi(psxStCdDelay)
	lw	$v1, %lo(psxStCdDelay)($v1)
	addiu	$v0, $zero, 4899
	sw	$v0, 0($v1)
	lui	$v0, %hi(St_state8009ec90)
	lw	$v0, %lo(St_state8009ec90)($v0)
	nop
	bne	$v0, $zero, .Lstcd_7
	addu	$a0, $zero, $zero
	addiu	$a1, $sp, 40
.Lstcd_5:
	lui	$v0, %hi(psxStCdReg2)
	lw	$v0, %lo(psxStCdReg2)($v0)
	addu	$v1, $a1, $a0
	lbu	$v0, 0($v0)
	addiu	$a0, $a0, 1
	sb	$v0, 0($v1)
	sltiu	$v0, $a0, 4
	bne	$v0, $zero, .Lstcd_5
	nop
	addu	$a0, $zero, $zero
	lui	$v1, %hi(psxStCdReg2)
	lw	$v1, %lo(psxStCdReg2)($v1)
	nop
.Lstcd_6:
	lbu	$v0, 0($v1)
	addiu	$a0, $a0, 1
	sltiu	$v0, $a0, 8
	bne	$v0, $zero, .Lstcd_6
	nop
.Lstcd_7:
	lui	$v0, %hi(St_state8009ebf4)
	lw	$v0, %lo(St_state8009ebf4)($v0)
	nop
	beq	$v0, $zero, .Lstcd_8
	lui	$t0, 0x1100
	addiu	$a2, $zero, 8
	addu	$a3, $zero, $zero
	lui	$a1, %hi(St_state8009ec14)
	lw	$a1, %lo(St_state8009ec14)($a1)
	lui	$a0, %hi(psxStSectorHdr)
	lw	$a0, %lo(psxStSectorHdr)($a0)
	sll	$a1, $a1, 11
	jal	psxStCopyWords
	addu	$a1, $v0, $a1
	j	.Lstcd_9
	nop
.Lstcd_8:
	addiu	$a0, $zero, 3
	addu	$a2, $zero, $zero
	lui	$a1, %hi(psxStSectorHdr)
	lw	$a1, %lo(psxStSectorHdr)($a1)
	addiu	$a3, $zero, 8
	sw	$t0, 16($sp)
	sw	$zero, 20($sp)
	jal	psxStStartDma
	sw	$zero, 24($sp)
.Lstcd_9:
	lui	$a0, %hi(psxStDmaCdChcr)
	lw	$a0, %lo(psxStDmaCdChcr)($a0)
	nop
	lw	$v0, 0($a0)
	lui	$v1, 0x100
	and	$v0, $v0, $v1
	beq	$v0, $zero, .Lstcd_11
	addu	$v1, $a0, $zero
	lui	$a0, 0x100
.Lstcd_10:
	lw	$v0, 0($v1)
	nop
	and	$v0, $v0, $a0
	bne	$v0, $zero, .Lstcd_10
	nop
.Lstcd_11:
	lui	$a0, 0x2
	ori	$a0, $a0, 0x843
	lui	$v0, %hi(psxStSectorHdr)
	lw	$v0, %lo(psxStSectorHdr)($v0)
	lui	$v1, %hi(psxStComDelay)
	lw	$v1, %lo(psxStComDelay)($v1)
	lwl	$a1, 43($sp)
	lwr	$a1, 40($sp)
	nop
	swl	$a1, 31($v0)
	swr	$a1, 28($v0)
	sw	$a0, 0($v1)
	lui	$v1, %hi(psxStCdDelay)
	lw	$v1, %lo(psxStCdDelay)($v1)
	addiu	$v0, $zero, 4901
	sw	$v0, 0($v1)
	lui	$v1, %hi(St_mask)
	lw	$v1, %lo(St_mask)($v1)
	addiu	$v0, $zero, 1
	bne	$v1, $v0, .Lstcd_13
	nop
	lui	$a0, %hi(St_maskStart)
	lw	$a0, %lo(St_maskStart)($a0)
	nop
	beq	$a0, $zero, .Lstcd_13
	nop
	lui	$v1, %hi(psxStSectorHdr)
	lw	$v1, %lo(psxStSectorHdr)($v1)
	nop
	lhu	$v0, 8($v1)
	nop
	beq	$a0, $v0, .Lstcd_12
	nop
	sh	$zero, 0($v1)
	lui	$v0, %hi(St_state8009ebf4)
	lw	$v0, %lo(St_state8009ebf4)($v0)
	nop
	beq	$v0, $zero, .Lstcd_39
	nop
	lui	$v0, %hi(St_state8009ec14)
	lw	$v0, %lo(St_state8009ec14)($v0)
	nop
	addiu	$v0, $v0, 1
	lui	$at, %hi(St_state8009ec14)
	j	.Lstcd_39
	sw	$v0, %lo(St_state8009ec14)($at)
.Lstcd_12:
	lui	$at, %hi(St_mask)
	sw	$zero, %lo(St_mask)($at)
.Lstcd_13:
	lui	$a0, %hi(psxStSectorHdr)
	lw	$a0, %lo(psxStSectorHdr)($a0)
	nop
	lhu	$v1, 0($a0)
	addiu	$v0, $zero, 352
	bne	$v1, $v0, .Lstcd_14
	nop
	lhu	$v0, 2($a0)
	lui	$v1, %hi(St_state8009ebfc)
	lw	$v1, %lo(St_state8009ebfc)($v1)
	srl	$v0, $v0, 10
	andi	$v0, $v0, 0x1f
	beq	$v0, $v1, .Lstcd_17
	nop
.Lstcd_14:
	lui	$v0, %hi(St_state8009ebf4)
	lw	$v0, %lo(St_state8009ebf4)($v0)
	nop
	beq	$v0, $zero, .Lstcd_15
	nop
	lui	$at, %hi(St_state8009ec14)
	j	.Lstcd_16
	sw	$zero, %lo(St_state8009ec14)($at)
.Lstcd_15:
	lhu	$v0, 0($a0)
.Lstcd_16:
	lui	$v1, %hi(psxStSectorHdr)
	lw	$v1, %lo(psxStSectorHdr)($v1)
	addiu	$v0, $zero, 5
	lui	$at, %hi(psxStIntrState)
	sw	$v0, %lo(psxStIntrState)($at)
	j	.Lstcd_39
	sh	$zero, 0($v1)
.Lstcd_17:
	lui	$v1, %hi(St_state8009ec18)
	lh	$v1, %lo(St_state8009ec18)($v1)
	lhu	$v0, 4($a0)
	nop
	bne	$v1, $v0, .Lstcd_18
	nop
	lui	$v1, %hi(St_state8009ec04)
	lw	$v1, %lo(St_state8009ec04)($v1)
	nop
	beq	$v1, $zero, .Lstcd_20
	nop
	lhu	$v0, 8($a0)
	nop
	beq	$v1, $v0, .Lstcd_20
	nop
.Lstcd_18:
	lui	$a0, %hi(St_state8009ec2c)
	lw	$a0, %lo(St_state8009ec2c)($a0)
	lui	$a1, %hi(St_state8009ec28)
	lw	$a1, %lo(St_state8009ec28)($a1)
	lui	$at, %hi(St_state8009ec04)
	sw	$zero, %lo(St_state8009ec04)($at)
	lui	$at, %hi(St_state8009ec18)
	sh	$zero, %lo(St_state8009ec18)($at)
	jal	init_ring_status
	subu	$a1, $a1, $a0
	lui	$v0, %hi(St_state8009ec2c)
	lw	$v0, %lo(St_state8009ec2c)($v0)
	lui	$v1, %hi(psxStSectorHdr)
	lw	$v1, %lo(psxStSectorHdr)($v1)
	lui	$at, %hi(St_state8009ec28)
	sw	$v0, %lo(St_state8009ec28)($at)
	sh	$zero, 0($v1)
	lui	$v0, %hi(St_state8009ebf4)
	lw	$v0, %lo(St_state8009ebf4)($v0)
	nop
	beq	$v0, $zero, .Lstcd_19
	addiu	$v0, $zero, 6
	lui	$v0, %hi(St_state8009ec14)
	lw	$v0, %lo(St_state8009ec14)($v0)
	nop
	addiu	$v0, $v0, 1
	lui	$at, %hi(St_state8009ec14)
	sw	$v0, %lo(St_state8009ec14)($at)
	addiu	$v0, $zero, 6
.Lstcd_19:
	lui	$at, %hi(psxStIntrState)
	j	.Lstcd_39
	sw	$v0, %lo(psxStIntrState)($at)
.Lstcd_20:
	lui	$v1, %hi(psxStSectorHdr)
	lw	$v1, %lo(psxStSectorHdr)($v1)
	nop
	lhu	$v0, 4($v1)
	nop
	bne	$v0, $zero, .Lstcd_31
	addiu	$v0, $zero, 10
	lhu	$v0, 8($v1)
	lui	$v1, %hi(St_maskEnd)
	lw	$v1, %lo(St_maskEnd)($v1)
	lui	$at, %hi(St_state8009ec18)
	sh	$zero, %lo(St_state8009ec18)($at)
	andi	$v0, $v0, 0xffff
	lui	$at, %hi(St_state8009ec04)
	sw	$v0, %lo(St_state8009ec04)($at)
	beq	$v1, $zero, .Lstcd_23
	sltu	$v0, $v0, $v1
	bne	$v0, $zero, .Lstcd_23
	nop
	lui	$a0, %hi(St_state8009ec2c)
	lw	$a0, %lo(St_state8009ec2c)($a0)
	lui	$a1, %hi(St_state8009ec28)
	lw	$a1, %lo(St_state8009ec28)($a1)
	lui	$at, %hi(St_state8009ec04)
	sw	$zero, %lo(St_state8009ec04)($at)
	lui	$at, %hi(St_state8009ec18)
	sh	$zero, %lo(St_state8009ec18)($at)
	jal	init_ring_status
	subu	$a1, $a1, $a0
	lui	$v0, %hi(St_state8009ec2c)
	lw	$v0, %lo(St_state8009ec2c)($v0)
	lui	$v1, %hi(psxStSectorHdr)
	lw	$v1, %lo(psxStSectorHdr)($v1)
	lui	$at, %hi(St_state8009ec28)
	sw	$v0, %lo(St_state8009ec28)($at)
	sh	$zero, 0($v1)
	lui	$v1, %hi(St_streamCallback2)
	lw	$v1, %lo(St_streamCallback2)($v1)
	addiu	$v0, $zero, 1
	lui	$at, %hi(St_mask)
	beq	$v1, $zero, .Lstcd_21
	sw	$v0, %lo(St_mask)($at)
	jalr	$v1
	nop
.Lstcd_21:
	lui	$v0, %hi(St_state8009ebf4)
	lw	$v0, %lo(St_state8009ebf4)($v0)
	nop
	beq	$v0, $zero, .Lstcd_22
	addiu	$v0, $zero, 7
	lui	$v0, %hi(St_state8009ec14)
	lw	$v0, %lo(St_state8009ec14)($v0)
	nop
	addiu	$v0, $v0, 1
	lui	$at, %hi(St_state8009ec14)
	sw	$v0, %lo(St_state8009ec14)($at)
	addiu	$v0, $zero, 7
.Lstcd_22:
	lui	$at, %hi(psxStIntrState)
	j	.Lstcd_39
	sw	$v0, %lo(psxStIntrState)($at)
.Lstcd_23:
	lui	$v0, %hi(St_ringCount)
	lw	$v0, %lo(St_ringCount)($v0)
	lui	$v1, %hi(St_state8009ec28)
	lw	$v1, %lo(St_state8009ec28)($v1)
	lui	$a0, %hi(psxStSectorHdr)
	lw	$a0, %lo(psxStSectorHdr)($a0)
	subu	$v0, $v0, $v1
	lhu	$v1, 6($a0)
	addiu	$v0, $v0, -1
	sltu	$v0, $v0, $v1
	beq	$v0, $zero, .Lstcd_30
	nop
	lui	$v0, %hi(St_maskEnd)
	lw	$v0, %lo(St_maskEnd)($v0)
	nop
	bne	$v0, $zero, .Lstcd_26
	addiu	$v0, $zero, 1
	sh	$v0, 0($a0)
	lui	$v1, %hi(St_streamCallback2)
	lw	$v1, %lo(St_streamCallback2)($v1)
	addiu	$v0, $zero, 1
	lui	$at, %hi(St_mask)
	beq	$v1, $zero, .Lstcd_24
	sw	$v0, %lo(St_mask)($at)
	jalr	$v1
	nop
.Lstcd_24:
	lui	$v0, %hi(St_state8009ebf4)
	lw	$v0, %lo(St_state8009ebf4)($v0)
	nop
	beq	$v0, $zero, .Lstcd_25
	addiu	$v0, $zero, 8
	lui	$v0, %hi(St_state8009ec14)
	lw	$v0, %lo(St_state8009ec14)($v0)
	nop
	addiu	$v0, $v0, 1
	lui	$at, %hi(St_state8009ec14)
	sw	$v0, %lo(St_state8009ec14)($at)
	addiu	$v0, $zero, 8
.Lstcd_25:
	lui	$at, %hi(psxStIntrState)
	j	.Lstcd_39
	sw	$v0, %lo(psxStIntrState)($at)
.Lstcd_26:
	lui	$v0, %hi(St_ringBase)
	lw	$v0, %lo(St_ringBase)($v0)
	nop
	lh	$v0, 0($v0)
	nop
	beq	$v0, $zero, .Lstcd_28
	addiu	$v0, $zero, 1
	sh	$zero, 0($a0)
	lui	$v0, %hi(St_state8009ebf4)
	lw	$v0, %lo(St_state8009ebf4)($v0)
	nop
	beq	$v0, $zero, .Lstcd_27
	addiu	$v0, $zero, 9
	lui	$v0, %hi(St_state8009ec14)
	lw	$v0, %lo(St_state8009ec14)($v0)
	nop
	addiu	$v0, $v0, 1
	lui	$at, %hi(St_state8009ec14)
	sw	$v0, %lo(St_state8009ec14)($at)
	addiu	$v0, $zero, 9
.Lstcd_27:
	lui	$at, %hi(psxStIntrState)
	j	.Lstcd_39
	sw	$v0, %lo(psxStIntrState)($at)
.Lstcd_28:
	sh	$v0, 0($a0)
	lui	$a1, %hi(St_ringBase)
	lw	$a1, %lo(St_ringBase)($a1)
	lui	$v1, %hi(psxStSectorHdr)
	lw	$v1, %lo(psxStSectorHdr)($v1)
	addu	$a0, $zero, $zero
	lui	$at, %hi(St_state8009ec28)
	sw	$zero, %lo(St_state8009ec28)($at)
.Lstcd_29:
	lw	$v0, 0($v1)
	addiu	$v1, $v1, 4
	addiu	$a0, $a0, 1
	sw	$v0, 0($a1)
	sltiu	$v0, $a0, 8
	bne	$v0, $zero, .Lstcd_29
	addiu	$a1, $a1, 4
	lui	$v0, %hi(St_ringBase)
	lw	$v0, %lo(St_ringBase)($v0)
	lui	$at, %hi(psxStSectorHdr)
	sw	$v0, %lo(psxStSectorHdr)($at)
.Lstcd_30:
	lui	$v0, %hi(St_state8009ec28)
	lw	$v0, %lo(St_state8009ec28)($v0)
	lui	$at, %hi(St_state8009ec2c)
	sw	$v0, %lo(St_state8009ec2c)($at)
	addiu	$v0, $zero, 10
.Lstcd_31:
	lui	$at, %hi(psxStIntrState)
	sw	$v0, %lo(psxStIntrState)($at)
	lui	$v0, %hi(St_state8009ec18)
	lhu	$v0, %lo(St_state8009ec18)($v0)
	lui	$a0, %hi(St_ringCount)
	lw	$a0, %lo(St_ringCount)($a0)
	lui	$v1, %hi(St_ringBase)
	lw	$v1, %lo(St_ringBase)($v1)
	lui	$a1, %hi(St_state8009ec28)
	lw	$a1, %lo(St_state8009ec28)($a1)
	addiu	$v0, $v0, 1
	sll	$a0, $a0, 5
	addu	$v1, $v1, $a0
	lui	$at, %hi(St_state8009ec18)
	sh	$v0, %lo(St_state8009ec18)($at)
	sll	$v0, $a1, 6
	subu	$v0, $v0, $a1
	sll	$v0, $v0, 5
	lui	$a0, %hi(St_streamMode)
	lw	$a0, %lo(St_streamMode)($a0)
	addu	$v1, $v1, $v0
	lui	$at, %hi(St_state8009ec20)
	sw	$v1, %lo(St_state8009ec20)($at)
	beq	$a0, $zero, .Lstcd_32
	lui	$t0, 0x1100
	lui	$v1, 0x2
	lui	$v0, %hi(psxStComDelay)
	lw	$v0, %lo(psxStComDelay)($v0)
	ori	$v1, $v1, 0x943
	sw	$v1, 0($v0)
	lui	$v1, %hi(psxStCdDelay)
	lw	$v1, %lo(psxStCdDelay)($v1)
	addiu	$v0, $zero, 4899
	j	.Lstcd_33
	sw	$v0, 0($v1)
.Lstcd_32:
	lui	$v1, 0x2102
	ori	$v1, $v1, 0x843
	lui	$t0, 0x1140
	lui	$v0, %hi(psxStComDelay)
	lw	$v0, %lo(psxStComDelay)($v0)
	ori	$t0, $t0, 0x100
	sw	$v1, 0($v0)
.Lstcd_33:
	lui	$v0, %hi(psxStSectorHdr)
	lw	$v0, %lo(psxStSectorHdr)($v0)
	nop
	lhu	$v1, 6($v0)
	lhu	$v0, 4($v0)
	addiu	$v1, $v1, -1
	bne	$v1, $v0, .Lstcd_36
	addiu	$v1, $zero, 1
	lui	$v0, %hi(St_state8009ebf4)
	lw	$v0, %lo(St_state8009ebf4)($v0)
	lui	$at, %hi(St_state8009ec1c)
	sw	$v1, %lo(St_state8009ec1c)($at)
	beq	$v0, $zero, .Lstcd_34
	addiu	$a2, $zero, 504
	addiu	$a3, $zero, 1
	lui	$a1, %hi(St_state8009ec14)
	lw	$a1, %lo(St_state8009ec14)($a1)
	lui	$a0, %hi(St_state8009ec20)
	lw	$a0, %lo(St_state8009ec20)($a0)
	sll	$a1, $a1, 11
	addu	$a1, $v0, $a1
	jal	psxStCopyWords
	addiu	$a1, $a1, 32
	lui	$v0, %hi(St_state8009ec14)
	lw	$v0, %lo(St_state8009ec14)($v0)
	nop
	addiu	$v0, $v0, 1
	lui	$at, %hi(St_state8009ec14)
	j	.Lstcd_35
	sw	$v0, %lo(St_state8009ec14)($at)
.Lstcd_34:
	addiu	$a0, $zero, 3
	addu	$a2, $zero, $zero
	lui	$a1, %hi(St_state8009ec20)
	lw	$a1, %lo(St_state8009ec20)($a1)
	addiu	$a3, $zero, 504
	sw	$t0, 16($sp)
	sw	$v1, 20($sp)
	jal	psxStStartDma
	sw	$zero, 24($sp)
.Lstcd_35:
	lui	$v0, %hi(St_state8009ec00)
	lw	$v0, %lo(St_state8009ec00)($v0)
	lui	$at, %hi(St_state8009ec18)
	sh	$zero, %lo(St_state8009ec18)($at)
	lui	$at, %hi(St_state8009ec04)
	sw	$zero, %lo(St_state8009ec04)($at)
	lui	$at, %hi(St_state8009ebfc)
	j	.Lstcd_38
	sw	$v0, %lo(St_state8009ebfc)($at)
.Lstcd_36:
	lui	$v0, %hi(St_state8009ebf4)
	lw	$v0, %lo(St_state8009ebf4)($v0)
	nop
	beq	$v0, $zero, .Lstcd_37
	addiu	$a2, $zero, 504
	addu	$a3, $zero, $zero
	lui	$a1, %hi(St_state8009ec14)
	lw	$a1, %lo(St_state8009ec14)($a1)
	lui	$a0, %hi(St_state8009ec20)
	lw	$a0, %lo(St_state8009ec20)($a0)
	sll	$a1, $a1, 11
	addu	$a1, $v0, $a1
	jal	psxStCopyWords
	addiu	$a1, $a1, 32
	lui	$v0, %hi(St_state8009ec14)
	lw	$v0, %lo(St_state8009ec14)($v0)
	nop
	addiu	$v0, $v0, 1
	lui	$at, %hi(St_state8009ec14)
	j	.Lstcd_38
	sw	$v0, %lo(St_state8009ec14)($at)
.Lstcd_37:
	addiu	$a0, $zero, 3
	addu	$a2, $zero, $zero
	lui	$a1, %hi(St_state8009ec20)
	lw	$a1, %lo(St_state8009ec20)($a1)
	addiu	$a3, $zero, 504
	sw	$t0, 16($sp)
	sw	$zero, 20($sp)
	jal	psxStStartDma
	sw	$zero, 24($sp)
.Lstcd_38:
	lui	$v1, %hi(psxStCdDelay)
	lw	$v1, %lo(psxStCdDelay)($v1)
	addiu	$v0, $zero, 4901
	sw	$v0, 0($v1)
	lui	$v1, %hi(psxStSectorHdr)
	lw	$v1, %lo(psxStSectorHdr)($v1)
	addiu	$v0, $zero, 3
	sh	$v0, 0($v1)
	lui	$v0, %hi(St_state8009ec28)
	lw	$v0, %lo(St_state8009ec28)($v0)
	lui	$v1, %hi(St_state8009ebf4)
	lw	$v1, %lo(St_state8009ebf4)($v1)
	addiu	$v0, $v0, 1
	lui	$at, %hi(St_state8009ec28)
	beq	$v1, $zero, .Lstcd_39
	sw	$v0, %lo(St_state8009ec28)($at)
	lui	$v0, %hi(St_state8009ec1c)
	lw	$v0, %lo(St_state8009ec1c)($v0)
	nop
	beq	$v0, $zero, .Lstcd_39
	nop
	jal	data_ready_callback
	nop
.Lstcd_39:
	lw	$ra, 56($sp)
	addiu	$sp, $sp, 64
	jr	$ra
	nop
.end StCdInterrupt
