# Matching-only NTSC-U 926 heat-warp / torch card rasterizer.
# Native builds use the portable C implementation in game/Torch.c.
# NOTE(aalhendi): Original hand-written MIPS/GTE kernel. Torch_Main saves all
# callee-saved registers, $gp, $sp, $fp and $ra into PS1 scratchpad (0x1f800000)
# via $at, then dispatches to custom-ABI ring and FT3/FT4 emitters.

.set noreorder
.set noat

# PS1 scratchpad layout (base held in $at = 0x1f800000), matching struct TorchScratch
.equ SPAD_SAVE_S0,      0x00
.equ SPAD_SAVE_S1,      0x04
.equ SPAD_SAVE_S2,      0x08
.equ SPAD_SAVE_S3,      0x0c
.equ SPAD_SAVE_S4,      0x10
.equ SPAD_SAVE_S5,      0x14
.equ SPAD_SAVE_S6,      0x18
.equ SPAD_SAVE_S7,      0x1c
.equ SPAD_SAVE_GP,      0x20
.equ SPAD_SAVE_SP,      0x24
.equ SPAD_SAVE_FP,      0x28
.equ SPAD_SAVE_RA,      0x2c
.equ SPAD_FIRST_PART,   0x30
.equ SPAD_SWAP_IDX,     0x38
.equ SPAD_COLOR,        0x44
.equ SPAD_SCREEN_W_FP,  0x48
.equ SPAD_SCREEN_H_FP,  0x4c
.equ SPAD_RECT_X,       0x50
.equ SPAD_RECT_Y,       0x52
.equ SPAD_MAX_X,        0x54
.equ SPAD_MAX_Y,        0x56
.equ SPAD_UV0,          0x5c
.equ SPAD_CLUT_ZERO,    0x5e
.equ SPAD_UV1,          0x60
.equ SPAD_TPAGE,        0x62
.equ SPAD_UV2,          0x64
.equ SPAD_UV3,          0x66

# Concentric 9-point ring offsets in scratchpad (sizeof(TorchRingScratch) == 0x24)
.equ TORCH_RING0,       0x68
.equ TORCH_RING1,       0x8c
.equ TORCH_RING2,       0xb0

# Ring point offsets within each TorchRingScratch
.equ PT_CENTER,         0x00
.equ PT_TOP,            0x04
.equ PT_TOP_RIGHT,      0x08
.equ PT_RIGHT,          0x0c
.equ PT_BOTTOM_RIGHT,   0x10
.equ PT_BOTTOM,         0x14
.equ PT_BOTTOM_LEFT,    0x18
.equ PT_LEFT,           0x1c
.equ PT_TOP_LEFT,       0x20

# Clamp screen-space (v1=x, t0=y) to [0..maxX, 0..maxY], subtract tileUBase (s7),
# and add viewport (rectX, rectYWithSwapchain). Shared by Subset3 and Subset4..9.
.macro TORCH_CLAMP_SCREEN_UV tag
	lhu	$t1, SPAD_MAX_X($at)
	bgez	$v1, .L\tag\()_x_nonneg
	subu	$t1, $v1, $t1
	bgez	$zero, .L\tag\()_x_done
	addiu	$v1, $zero, 0
.L\tag\()_x_nonneg:
	bltz	$t1, .L\tag\()_x_done
	nop
	lhu	$v1, SPAD_MAX_X($at)
.L\tag\()_x_done:
	lh	$t1, SPAD_RECT_X($at)
	subu	$v1, $v1, $s7
	addu	$v1, $v1, $t1
	lhu	$t1, SPAD_MAX_Y($at)
	bgez	$t0, .L\tag\()_y_nonneg
	subu	$t1, $t0, $t1
	bgez	$zero, .L\tag\()_y_done
	addiu	$t0, $zero, 0
.L\tag\()_y_nonneg:
	bltz	$t1, .L\tag\()_y_done
	nop
	lhu	$t0, SPAD_MAX_Y($at)
.L\tag\()_y_done:
	lh	$t1, SPAD_RECT_Y($at)
	nop
	addu	$t0, $t0, $t1
.endm

# Load one ring vertex (x,y), clamp to framebuffer tile UV, and store into scratchpad.
.macro TORCH_STORE_VERTEX_UV tag, base_reg, ring_off, uv_off
	lhu	$v1, (\ring_off)(\base_reg)
	lhu	$t0, (\ring_off + 2)(\base_reg)
	TORCH_CLAMP_SCREEN_UV \tag
	sb	$v1, (\uv_off)($at)
	sb	$t0, (\uv_off + 1)($at)
.endm

# Pack one diagonal ring corner (a0 +/- t1, a1 +/- t2) into 32-bit SXY and store.
.macro TORCH_STORE_DIAG_CORNER x_op, y_op, out_off
	\x_op	$v1, $a0, $t1
	\y_op	$t0, $a1, $t2
	andi	$v1, $v1, 0xffff
	sll	$t0, $t0, 16
	or	$v1, $v1, $t0
	sw	$v1, (\out_off)($a3)
.endm

# Prepend emitted GPU packet at $v0 onto OT slot ($s6) and advance $v0.
.macro TORCH_LINK_PRIM tag_hi, size_bytes
	lw	$v1, 0($s6)
	lui	$t0, \tag_hi
	sll	$t2, $v0, 8
	or	$v1, $v1, $t0
	sw	$v1, 0($v0)
	srl	$v1, $t2, 8
	addiu	$v0, $v0, \size_bytes
	jr	$ra
	sw	$v1, 0($s6)
.endm

# Parameterized POLY_FT3 body (Torch_Subset4 / Torch_Subset5 / Torch_Subset6).
# Inputs: $a0/$a1 = scratchpad base + point offsets, $v0 = PrimMem cursor, $s6 = OT ptr, $s7 = tileUBase.
.macro TORCH_EMIT_FT3_BODY tag, uv1_ring, uv2_ring, xy1_ring, xy2_ring
	TORCH_STORE_VERTEX_UV \tag\()_v0, $at, TORCH_RING0, SPAD_UV0
	TORCH_STORE_VERTEX_UV \tag\()_v1, $a0, \uv1_ring, SPAD_UV1
	TORCH_STORE_VERTEX_UV \tag\()_v2, $a1, \uv2_ring, SPAD_UV2
	lw	$v1, TORCH_RING0($at)
	lw	$t0, (\xy1_ring)($a0)
	lw	$t1, (\xy2_ring)($a1)
	sw	$v1, 8($v0)
	sw	$t0, 16($v0)
	sw	$t1, 24($v0)
	lw	$v1, SPAD_COLOR($at)
	lui	$t0, 0x2400
	or	$v1, $v1, $t0
	sw	$v1, 4($v0)
	lw	$v1, SPAD_UV0($at)
	lw	$t0, SPAD_UV1($at)
	lw	$t1, SPAD_UV2($at)
	sw	$v1, 12($v0)
	sw	$t0, 20($v0)
	sw	$t1, 28($v0)
	TORCH_LINK_PRIM 0x0700, 32
.endm

# Parameterized POLY_FT4 body (Torch_Subset7 / Torch_Subset8 / Torch_Subset9).
# Inputs: $a0/$a1 = scratchpad base + point offsets, $v0 = PrimMem cursor, $s6 = OT ptr, $s7 = tileUBase.
.macro TORCH_EMIT_FT4_BODY tag, uv01_ring, uv2_ring, uv3_ring, xy01_ring, xy2_ring, xy3_ring
	TORCH_STORE_VERTEX_UV \tag\()_v0, $a0, \uv01_ring, SPAD_UV0
	TORCH_STORE_VERTEX_UV \tag\()_v1, $a1, \uv01_ring, SPAD_UV1
	TORCH_STORE_VERTEX_UV \tag\()_v2, $a0, \uv2_ring, SPAD_UV2
	TORCH_STORE_VERTEX_UV \tag\()_v3, $a1, \uv3_ring, SPAD_UV3
	lw	$v1, SPAD_COLOR($at)
	lui	$t0, 0x2c00
	or	$v1, $v1, $t0
	sw	$v1, 4($v0)
	lw	$v1, SPAD_UV0($at)
	lw	$t0, SPAD_UV1($at)
	lw	$t1, SPAD_UV2($at)
	sw	$v1, 12($v0)
	sw	$t0, 20($v0)
	sw	$t1, 28($v0)
	srl	$t1, $t1, 16
	sw	$t1, 36($v0)
	lw	$v1, (\xy01_ring)($a0)
	lw	$t0, (\xy01_ring)($a1)
	lw	$t1, (\xy2_ring)($a0)
	lw	$t2, (\xy3_ring)($a1)
	sw	$v1, 8($v0)
	sw	$t0, 16($v0)
	sw	$t1, 24($v0)
	sw	$t2, 32($v0)
	TORCH_LINK_PRIM 0x0900, 40
.endm

# void Torch_Main(void *particleList, struct PushBuffer *pb, struct PrimMem *primMem, u8 numPlyr, int swapchainIndex)
.section .Torch_Main, "ax", @progbits
.align 2
.globl	Torch_Main
.ent	Torch_Main
.type	Torch_Main, @function
Torch_Main:
	lui	$at, 0x1f80
	sw	$s0, SPAD_SAVE_S0($at)
	sw	$s1, SPAD_SAVE_S1($at)
	sw	$s2, SPAD_SAVE_S2($at)
	sw	$s3, SPAD_SAVE_S3($at)
	sw	$s4, SPAD_SAVE_S4($at)
	sw	$s5, SPAD_SAVE_S5($at)
	sw	$s6, SPAD_SAVE_S6($at)
	sw	$s7, SPAD_SAVE_S7($at)
	sw	$gp, SPAD_SAVE_GP($at)
	sw	$sp, SPAD_SAVE_SP($at)
	sw	$fp, SPAD_SAVE_FP($at)
	sw	$ra, SPAD_SAVE_RA($at)
	addu	$s1, $a0, $zero
	addu	$s2, $a1, $zero
	addu	$s3, $a2, $zero
	addiu	$s4, $a3, -1
	lw	$v1, 16($sp)
	lw	$v0, 12($s3)
	beq	$s1, $zero, .Ltorch_epilogue
	sw	$s1, SPAD_FIRST_PART($at)
	sw	$v1, SPAD_SWAP_IDX($at)
	addiu	$t9, $zero, 12
	sh	$zero, SPAD_CLUT_ZERO($at)

.Ltorch_viewport_loop:
	lw	$t3, 40($s2)
	lw	$t4, 44($s2)
	lw	$t5, 48($s2)
	lw	$t6, 52($s2)
	lw	$t7, 56($s2)
	lw	$a0, 60($s2)
	lw	$a1, 64($s2)
	lw	$a2, 68($s2)
	ctc2	$t3, $8
	ctc2	$t4, $9
	ctc2	$t5, $10
	ctc2	$t6, $11
	ctc2	$t7, $12
	ctc2	$a0, $13
	ctc2	$a1, $14
	ctc2	$a2, $15
	addiu	$v1, $zero, 4096
	ctc2	$v1, $0
	ctc2	$zero, $1
	ctc2	$zero, $3
	ctc2	$v1, $4
	ctc2	$zero, $5
	ctc2	$zero, $6
	ctc2	$zero, $7
	lh	$v1, 32($s2)
	lh	$t0, 34($s2)
	lw	$t1, 24($s2)
	sll	$v1, $v1, 15
	sll	$t0, $t0, 15
	sw	$v1, SPAD_SCREEN_W_FP($at)
	sw	$t0, SPAD_SCREEN_H_FP($at)
	ctc2	$t1, $26
	lh	$v1, 28($s2)
	lh	$t0, 30($s2)
	lw	$t1, SPAD_SWAP_IDX($at)
	sh	$v1, SPAD_RECT_X($at)
	addu	$t0, $t0, $t1
	sh	$t0, SPAD_RECT_Y($at)
	lh	$v1, 32($s2)
	lh	$t0, 34($s2)
	addiu	$v1, $v1, -1
	addiu	$t0, $t0, -1
	sh	$v1, SPAD_MAX_X($at)
	sh	$t0, SPAD_MAX_Y($at)
	lw	$t7, 32($s2)
	lw	$s5, 244($s2)

.Ltorch_particle_check:
	beq	$s1, $zero, .Ltorch_next_viewport
	nop
	lw	$v1, 36($s1)
	lw	$t0, 44($s1)
	lw	$t1, 52($s1)
	sra	$v1, $v1, 8
	sra	$t0, $t0, 8
	sra	$t1, $t1, 8
	andi	$v1, $v1, 0xffff
	sll	$t0, $t0, 16
	or	$v1, $v1, $t0
	mtc2	$v1, $0
	mtc2	$t1, $1
	lbu	$s6, 61($s1)
	lbu	$s7, 69($s1)
	c2	0x4a2012
	lbu	$v1, 93($s1)
	lbu	$t0, 101($s1)
	lbu	$t1, 109($s1)
	lbu	$t8, 77($s1)
	sll	$t0, $t0, 8
	sll	$t1, $t1, 16
	or	$v1, $v1, $t0
	or	$v1, $v1, $t1
	sw	$v1, SPAD_COLOR($at)
	mfc2	$a0, $25
	mfc2	$a1, $26
	mfc2	$a2, $27
	andi	$a0, $a0, 0xffff
	mtc2	$a2, $1
	mtc2	$a2, $3
	mtc2	$a2, $5
	addiu	$v1, $zero, 4096
	lw	$t0, SPAD_SCREEN_W_FP($at)
	lw	$t1, SPAD_SCREEN_H_FP($at)
	ctc2	$v1, $2
	ctc2	$t0, $24
	ctc2	$t1, $25
	sll	$v1, $a1, 16
	or	$v1, $v1, $a0
	mtc2	$v1, $0
	addiu	$t0, $zero, 2896
	multu	$s6, $t0
	c2	0x180001
	mflo	$t0
	sra	$t0, $t0, 12
	sll	$v1, $t0, 16
	or	$t0, $t0, $v1
	mfc2	$a0, $14
	cfc2	$t1, $31
	sra	$a1, $a0, 16
	sll	$t1, $t1, 14
	bltz	$t1, .Ltorch_next_particle
	andi	$a0, $a0, 0xffff
	swc2	$14, TORCH_RING0($at)
	addiu	$v1, $zero, 2560
	ctc2	$v1, $2
	ctc2	$zero, $24
	ctc2	$zero, $25
	mtc2	$s6, $0
	sll	$v1, $s6, 16
	mtc2	$v1, $2
	mtc2	$t0, $4
	addiu	$t0, $zero, 2896
	mult	$s7, $t0
	c2	0x280030
	mflo	$t0
	sra	$t0, $t0, 12
	sll	$v1, $t0, 16
	or	$t0, $t0, $v1
	mfc2	$t4, $12
	mfc2	$t6, $13
	addiu	$v1, $t4, -128
	bgez	$v1, .Ltorch_next_particle
	mtc2	$s7, $0
	sll	$v1, $s7, 16
	mtc2	$v1, $2
	mtc2	$t0, $4
	jal	Torch_Subset1
	sll	$v1, $a1, 16
	sra	$v1, $t5, 16
	addiu	$v1, $v1, -24
	blez	$v1, .Ltorch_next_particle
	subu	$v1, $t3, $t7
	subu	$t0, $t4, $t7
	subu	$t1, $t5, $t7
	subu	$t2, $t6, $t7
	and	$a3, $t3, $t4
	and	$a3, $a3, $t5
	and	$a3, $a3, $t6
	or	$v1, $v1, $t0
	or	$v1, $v1, $t1
	nor	$v1, $v1, $t2
	or	$v1, $v1, $a3
	bltz	$v1, .Ltorch_next_particle
	sll	$v1, $v1, 16
	bltz	$v1, .Ltorch_next_particle
	nop
	jal	Torch_Subset2
	addiu	$a3, $at, TORCH_RING0
	addiu	$t0, $zero, 2896
	mult	$t8, $t0
	c2	0x280030
	mflo	$t0
	sra	$t0, $t0, 12
	sll	$v1, $t0, 16
	or	$t0, $t0, $v1
	mfc2	$t4, $12
	mfc2	$t6, $13
	mtc2	$t8, $0
	sll	$v1, $t8, 16
	mtc2	$v1, $2
	mtc2	$t0, $4
	jal	Torch_Subset1
	sll	$v1, $a1, 16
	jal	Torch_Subset2
	addiu	$a3, $at, TORCH_RING1
	c2	0x280030
	lb	$v1, 24($s1)
	sra	$s6, $a2, 6
	addu	$s6, $s6, $v1
	bgez	$s6, .Ltorch_ot_nonneg
	addiu	$v1, $s6, -1024
	addiu	$s6, $zero, 0
.Ltorch_ot_nonneg:
	bltz	$v1, .Ltorch_ot_clamped
	sll	$s6, $s6, 2
	addiu	$s6, $zero, 4092
.Ltorch_ot_clamped:
	addu	$s6, $s6, $s5
	mfc2	$t4, $12
	mfc2	$t6, $13
	jal	Torch_Subset1
	sll	$v1, $a1, 16
	jal	Torch_Subset2
	addiu	$a3, $at, TORCH_RING2

	# Emit 8 wedges (inner FT3 + outer FT4 per wedge) around the 3 concentric rings.
	lh	$v1, (TORCH_RING0 + PT_TOP)($at)
	jal	Torch_Subset3
	lh	$t0, (TORCH_RING0 + PT_TOP + 2)($at)
	addiu	$a0, $at, PT_TOP_RIGHT
	jal	Torch_Subset6
	addiu	$a1, $at, PT_TOP
	addiu	$a0, $at, PT_TOP
	jal	Torch_Subset9
	addiu	$a1, $at, PT_TOP_RIGHT

	lh	$v1, (TORCH_RING0 + PT_CENTER)($at)
	jal	Torch_Subset3
	lh	$t0, (TORCH_RING0 + PT_TOP_RIGHT + 2)($at)
	addiu	$a0, $at, PT_TOP_RIGHT
	jal	Torch_Subset6
	addiu	$a1, $at, PT_RIGHT
	addiu	$a0, $at, PT_RIGHT
	jal	Torch_Subset9
	addiu	$a1, $at, PT_TOP_RIGHT

	lh	$v1, (TORCH_RING0 + PT_CENTER)($at)
	jal	Torch_Subset3
	lh	$t0, (TORCH_RING0 + PT_CENTER + 2)($at)
	addiu	$a0, $at, PT_RIGHT
	jal	Torch_Subset6
	addiu	$a1, $at, PT_BOTTOM_RIGHT
	addiu	$a0, $at, PT_RIGHT
	jal	Torch_Subset9
	addiu	$a1, $at, PT_BOTTOM_RIGHT

	addiu	$a0, $at, PT_BOTTOM_RIGHT
	jal	Torch_Subset6
	addiu	$a1, $at, PT_BOTTOM
	addiu	$a0, $at, PT_BOTTOM
	jal	Torch_Subset9
	addiu	$a1, $at, PT_BOTTOM_RIGHT

	lh	$v1, (TORCH_RING0 + PT_BOTTOM_LEFT)($at)
	jal	Torch_Subset3
	lh	$t0, (TORCH_RING0 + PT_CENTER + 2)($at)
	addiu	$a0, $at, PT_BOTTOM_LEFT
	jal	Torch_Subset5
	addiu	$a1, $at, PT_BOTTOM
	addiu	$a0, $at, PT_BOTTOM_LEFT
	jal	Torch_Subset8
	addiu	$a1, $at, PT_BOTTOM

	lh	$v1, (TORCH_RING0 + PT_LEFT)($at)
	jal	Torch_Subset3
	lh	$t0, (TORCH_RING0 + PT_LEFT + 2)($at)
	addiu	$a0, $at, PT_LEFT
	jal	Torch_Subset4
	addiu	$a1, $at, PT_BOTTOM_LEFT
	addiu	$a0, $at, PT_LEFT
	jal	Torch_Subset7
	addiu	$a1, $at, PT_BOTTOM_LEFT

	lh	$v1, (TORCH_RING0 + PT_LEFT)($at)
	jal	Torch_Subset3
	lh	$t0, (TORCH_RING0 + PT_TOP_LEFT + 2)($at)
	addiu	$a0, $at, PT_TOP_LEFT
	jal	Torch_Subset4
	addiu	$a1, $at, PT_LEFT
	addiu	$a0, $at, PT_TOP_LEFT
	jal	Torch_Subset7
	addiu	$a1, $at, PT_LEFT

	lh	$v1, (TORCH_RING0 + PT_TOP_LEFT)($at)
	jal	Torch_Subset3
	lh	$t0, (TORCH_RING0 + PT_TOP + 2)($at)
	addiu	$a0, $at, PT_TOP_LEFT
	jal	Torch_Subset5
	addiu	$a1, $at, PT_TOP
	addiu	$a0, $at, PT_TOP_LEFT
	jal	Torch_Subset8
	addiu	$a1, $at, PT_TOP

.Ltorch_next_particle:
	addiu	$t9, $t9, -1
	blez	$t9, .Ltorch_epilogue
	lw	$s1, 0($s1)
	bgez	$zero, .Ltorch_particle_check
	nop

.Ltorch_next_viewport:
	lw	$s1, SPAD_FIRST_PART($at)
	addiu	$s2, $s2, 272
	bgtz	$s4, .Ltorch_viewport_loop
	addiu	$s4, $s4, -1

.Ltorch_epilogue:
	sw	$v0, 12($s3)
	lw	$ra, SPAD_SAVE_RA($at)
	lw	$fp, SPAD_SAVE_FP($at)
	lw	$sp, SPAD_SAVE_SP($at)
	lw	$gp, SPAD_SAVE_GP($at)
	lw	$s7, SPAD_SAVE_S7($at)
	lw	$s6, SPAD_SAVE_S6($at)
	lw	$s5, SPAD_SAVE_S5($at)
	lw	$s4, SPAD_SAVE_S4($at)
	lw	$s3, SPAD_SAVE_S3($at)
	lw	$s2, SPAD_SAVE_S2($at)
	lw	$s1, SPAD_SAVE_S1($at)
	lw	$s0, SPAD_SAVE_S0($at)
	jr	$ra
	nop
.end	Torch_Main
.size	Torch_Main, . - Torch_Main

# Build cardinal ring corners (left=t3, right=t4, top=t5, bottom=t6) from center (a0,a1) and half-extents (t4,t6).
.section .Torch_Subset1, "ax", @progbits
.align 2
.globl	Torch_Subset1
.ent	Torch_Subset1
.type	Torch_Subset1, @function
Torch_Subset1:
	subu	$t3, $a0, $t4
	addu	$t4, $a0, $t4
	andi	$t3, $t3, 0xffff
	andi	$t4, $t4, 0xffff
	or	$t3, $t3, $v1
	or	$t4, $t4, $v1
	sra	$t6, $t6, 16
	subu	$t5, $a1, $t6
	addu	$t6, $a1, $t6
	sll	$t5, $t5, 16
	sll	$t6, $t6, 16
	or	$t5, $t5, $a0
	jr	$ra
	or	$t6, $t6, $a0
.end	Torch_Subset1
.size	Torch_Subset1, . - Torch_Subset1

# Store cardinal + GTE-projected diagonal ring corners into TorchRingScratch at $a3.
.section .Torch_Subset2, "ax", @progbits
.align 2
.globl	Torch_Subset2
.ent	Torch_Subset2
.type	Torch_Subset2, @function
Torch_Subset2:
	mfc2	$t2, $14
	sw	$t3, PT_LEFT($a3)
	sw	$t4, PT_RIGHT($a3)
	sw	$t5, PT_TOP($a3)
	sw	$t6, PT_BOTTOM($a3)
	andi	$t1, $t2, 0xffff
	sra	$t2, $t2, 16
	TORCH_STORE_DIAG_CORNER subu, subu, PT_TOP_LEFT
	TORCH_STORE_DIAG_CORNER addu, subu, PT_TOP_RIGHT
	TORCH_STORE_DIAG_CORNER subu, addu, PT_BOTTOM_LEFT
	addu	$v1, $a0, $t1
	addu	$t0, $a1, $t2
	andi	$v1, $v1, 0xffff
	sll	$t0, $t0, 16
	or	$v1, $v1, $t0
	jr	$ra
	sw	$v1, PT_BOTTOM_RIGHT($a3)
.end	Torch_Subset2
.size	Torch_Subset2, . - Torch_Subset2

# Compute framebuffer tpage word and tileUBase ($s7) from anchor point (v1=x, t0=y).
.section .Torch_Subset3, "ax", @progbits
.align 2
.globl	Torch_Subset3
.ent	Torch_Subset3
.type	Torch_Subset3, @function
Torch_Subset3:
	addiu	$s7, $zero, 0
	TORCH_CLAMP_SCREEN_UV subset3
	andi	$v1, $v1, 0x3ff
	srl	$v1, $v1, 6
	sll	$s7, $v1, 6
	andi	$t0, $t0, 0x100
	srl	$t0, $t0, 4
	or	$v1, $v1, $t0
	ori	$v1, $v1, 0x100
	jr	$ra
	sh	$v1, SPAD_TPAGE($at)
.end	Torch_Subset3
.size	Torch_Subset3, . - Torch_Subset3

.section .Torch_Subset4, "ax", @progbits
.align 2
.globl	Torch_Subset4
.ent	Torch_Subset4
.type	Torch_Subset4, @function
Torch_Subset4:
	TORCH_EMIT_FT3_BODY subset4, TORCH_RING2, TORCH_RING2, TORCH_RING1, TORCH_RING1
.end	Torch_Subset4
.size	Torch_Subset4, . - Torch_Subset4

.section .Torch_Subset5, "ax", @progbits
.align 2
.globl	Torch_Subset5
.ent	Torch_Subset5
.type	Torch_Subset5, @function
Torch_Subset5:
	TORCH_EMIT_FT3_BODY subset5, TORCH_RING2, TORCH_RING1, TORCH_RING1, TORCH_RING2
.end	Torch_Subset5
.size	Torch_Subset5, . - Torch_Subset5

.section .Torch_Subset6, "ax", @progbits
.align 2
.globl	Torch_Subset6
.ent	Torch_Subset6
.type	Torch_Subset6, @function
Torch_Subset6:
	TORCH_EMIT_FT3_BODY subset6, TORCH_RING1, TORCH_RING1, TORCH_RING2, TORCH_RING2
.end	Torch_Subset6
.size	Torch_Subset6, . - Torch_Subset6

.section .Torch_Subset7, "ax", @progbits
.align 2
.globl	Torch_Subset7
.ent	Torch_Subset7
.type	Torch_Subset7, @function
Torch_Subset7:
	TORCH_EMIT_FT4_BODY subset7, TORCH_RING0, TORCH_RING2, TORCH_RING2, TORCH_RING0, TORCH_RING1, TORCH_RING1
.end	Torch_Subset7
.size	Torch_Subset7, . - Torch_Subset7

.section .Torch_Subset8, "ax", @progbits
.align 2
.globl	Torch_Subset8
.ent	Torch_Subset8
.type	Torch_Subset8, @function
Torch_Subset8:
	TORCH_EMIT_FT4_BODY subset8, TORCH_RING0, TORCH_RING2, TORCH_RING1, TORCH_RING0, TORCH_RING1, TORCH_RING2
.end	Torch_Subset8
.size	Torch_Subset8, . - Torch_Subset8

.section .Torch_Subset9, "ax", @progbits
.align 2
.globl	Torch_Subset9
.ent	Torch_Subset9
.type	Torch_Subset9, @function
Torch_Subset9:
	TORCH_EMIT_FT4_BODY subset9, TORCH_RING1, TORCH_RING0, TORCH_RING0, TORCH_RING2, TORCH_RING0, TORCH_RING0
.end	Torch_Subset9
.size	Torch_Subset9, . - Torch_Subset9
