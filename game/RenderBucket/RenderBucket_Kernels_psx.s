# Matching-only NTSC-U 926 RenderBucket inner primitive and water-split kernels.
# Native builds use the portable C implementation in game/RenderBucket/RenderBucket_QueueExecute.c.
# NOTE(aalhendi): Original hand-written MIPS/GTE kernels. $at holds the PS1
# scratchpad base (0x1f800000), $v0 is the PrimMem cursor, $t3 is the OT entry
# or command lane, ($t6,$t7,$s0) hold vertex RGB colors, $s5 is the writer
# callback, and water-split helpers pass continuations in $a0 and $a3.

.set noreorder
.set noat

# PS1 scratchpad layout (base in $at = 0x1f800000), matching RenderBucketExecuteScratch
.equ RB_SPAD_INST_FLAGS,        0x24
.equ RB_SPAD_DEPTH_MAC0,        0x2c
.equ RB_SPAD_ACTIVE_OT,         0x38
.equ RB_SPAD_PRIMARY_OT,        0x3c
.equ RB_SPAD_SECONDARY_OT,      0x40
.equ RB_SPAD_SPEC_LIGHT_X,      0x48
.equ RB_SPAD_REFL_MASK,         0x4c
.equ RB_SPAD_TEXTURE_PTR,       0x50
.equ RB_SPAD_SAVED_TEX_PTR,     0x54
.equ RB_SPAD_TEMP_TEX_UV0,      0x60
.equ RB_SPAD_TEMP_TEX_UV1,      0x64
.equ RB_SPAD_TEMP_TEX_UV2,      0x68
.equ RB_SPAD_SAVED_RA_OUTER,    0x84
.equ RB_SPAD_SAVED_RA_INTERP,   0x88

# Water-split 24-byte clipped vertex slots in scratchpad (0x90..0x107)
# Slot layout: +0x00=x(s16), +0x02=y(s16), +0x04=z(s32), +0x08=rgb(u32),
#              +0x0c=uv(u16), +0x0e=planeDist(s16), +0x10=SXY(u32), +0x14=SZ(u32)
.equ RB_VTX0,                   0x90
.equ RB_VTX1,                   0xa8
.equ RB_VTX2,                   0xc0
.equ RB_VTX_CLIP0,              0xd8
.equ RB_VTX_CLIP1,              0xf0
.equ RB_SPAD_REFL_SIDE_FLAG,    0x108
.equ RB_SPAD_GHOST_ALPHA,       0x120
.equ RB_SPAD_GHOST_COLOR,       0x124

# Shared specular-lit metallic shading prefix for KeyRelicToken and RenderBucket_DrawInstPrim_ReflectiveMetallic.
.macro RB_KEY_RELIC_SHADE_PREFIX tag
	c2	0x1400006
	sll	$t1, $t3, 2
	lw	$t3, RB_SPAD_DEPTH_MAC0($at)
	lw	$a1, RB_SPAD_ACTIVE_OT($at)
	srl	$t3, $t3, 17
	sll	$t3, $t3, 2
	addu	$t3, $t3, $a1
	lh	$a1, RB_SPAD_INST_FLAGS($at)
	lw	$a2, RB_SPAD_TEXTURE_PTR($at)
	mfc2	$t2, $24
	xor	$t1, $a1, $t1
	xor	$t2, $t2, $t1
	bgez	$t2, .L\tag\()_front_ot
	swc2	$12, 8($v0)
	addiu	$t3, $t3, 4
.L\tag\()_front_ot:
	swc2	$13, 16($v0)
	swc2	$14, 24($v0)
	sll	$v1, $t6, 24
	sra	$v1, $v1, 19
	mtc2	$v1, $9
	srl	$v1, $t6, 8
	sll	$v1, $v1, 24
	sra	$v1, $v1, 19
	mtc2	$v1, $10
	srl	$v1, $t6, 16
	sll	$v1, $v1, 24
	sra	$v1, $v1, 19
	mtc2	$v1, $11
	nop
	nop
	c2	0x4de012
	mfc2	$v1, $9
	mfc2	$t0, $11
	addiu	$v1, $v1, 4096
	sll	$t1, $v1, 1
	addu	$v1, $v1, $t1
	sll	$t1, $t1, 1
	addu	$v1, $v1, $t1
	addiu	$v1, $v1, 8192
	bgez	$t2, .L\tag\()_ir0_ready
	srl	$v1, $v1, 4
	srl	$v1, $v1, 1
.L\tag\()_ir0_ready:
	sra	$t0, $t0, 3
	mtc2	$v1, $8
	lui	$t1, %hi(RenderBucket_brightnessTable)
	addiu	$t1, $t1, %lo(RenderBucket_brightnessTable)
	c2	0x780010
	bgez	$t0, .L\tag\()_abs_spec
	nop
	subu	$t0, $zero, $t0
.L\tag\()_abs_spec:
	addiu	$t0, $t0, -384
	bltz	$t0, .L\tag\()_spec_zero
	addiu	$v1, $zero, 0
	addiu	$v1, $t0, -128
	bltz	$v1, .L\tag\()_spec_load
	addu	$t0, $t1, $t0
	addiu	$t0, $t1, 127
.L\tag\()_spec_load:
	lbu	$v1, 0($t0)
.L\tag\()_spec_zero:
	mfc2	$t0, $22
	bgez	$t2, .L\tag\()_spec_applied
	srl	$t1, $t0, 8
	srl	$v1, $v1, 3
.L\tag\()_spec_applied:
	srl	$a1, $t0, 16
	andi	$t0, $t0, 0xff
	andi	$t1, $t1, 0xff
	andi	$a1, $a1, 0xff
	addu	$t0, $t0, $v1
	addu	$t1, $t1, $v1
	addu	$a1, $a1, $v1
	addiu	$v1, $a1, -255
	blez	$v1, .L\tag\()_clamp_g
	sll	$a1, $a1, 16
	lui	$a1, 0x00ff
.L\tag\()_clamp_g:
	addiu	$v1, $t1, -255
	blez	$v1, .L\tag\()_clamp_r
	sll	$t1, $t1, 8
	ori	$t1, $zero, 0xff00
.L\tag\()_clamp_r:
	addiu	$v1, $t0, -255
	blez	$v1, .L\tag\()_pack_rgb
	or	$t1, $t1, $a1
	addiu	$t0, $zero, 255
.L\tag\()_pack_rgb:
	or	$t1, $t1, $t0
	lw	$a1, 4($a2)
	lui	$t0, 0x0060
	and	$v1, $t0, $a1
.endm

# Shared POLY_FT3 emit and tail-branch to RenderBucket_DrawInstPrim_Normal (.Lrb_normal_link).
.macro RB_KEY_RELIC_EMIT_FT3
	or	$v1, $v1, $t1
	or	$t0, $t0, $a1
	sw	$v1, 4($v0)
	lw	$v1, 0($a2)
	lw	$t1, 8($a2)
	sw	$v1, 12($v0)
	sw	$t0, 20($v0)
	sw	$t1, 28($v0)
	lui	$t0, 0x0700
	bgez	$zero, rbNormalLink
	addiu	$t1, $zero, 32
	jr	$ra
	nop
.endm

# 3-vertex plane-distance sign dispatch shared by Unknown_8006b4c8 and Unknown_8006d094.
.macro RB_WATER_SPLIT_DISPATCH_SIGN tag, all_neg_lbl, all_pos_lbl, case0_lbl, case1_lbl, case2_lbl
	sw	$ra, RB_SPAD_SAVED_RA_OUTER($at)
	lh	$v1, (RB_VTX2 + 14)($at)
	lh	$t0, (RB_VTX1 + 14)($at)
	lh	$t1, (RB_VTX0 + 14)($at)
	bgez	$v1, .L\tag\()_v2_pos
	addiu	$v1, $at, RB_VTX_CLIP0
	bgez	$t0, .L\tag\()_v2neg_v1pos
	addiu	$t0, $at, RB_VTX0
	bltz	$t1, \all_neg_lbl
	lw	$t2, RB_SPAD_PRIMARY_OT($at)
	bgez	$zero, \case0_lbl
	lw	$s4, RB_SPAD_SECONDARY_OT($at)
.L\tag\()_v2neg_v1pos:
	bgez	$t1, .L\tag\()_v2neg_v1pos_v0pos
	lw	$t2, RB_SPAD_PRIMARY_OT($at)
	bgez	$zero, \case1_lbl
	lw	$s4, RB_SPAD_SECONDARY_OT($at)
.L\tag\()_v2neg_v1pos_v0pos:
	lw	$t2, RB_SPAD_SECONDARY_OT($at)
	bgez	$zero, \case2_lbl
	lw	$s4, RB_SPAD_PRIMARY_OT($at)
.L\tag\()_v2_pos:
	bgez	$t0, .L\tag\()_v2pos_v1pos
	addiu	$t0, $at, RB_VTX0
	bgez	$t1, .L\tag\()_v2pos_v1neg_v0pos
	lw	$t2, RB_SPAD_PRIMARY_OT($at)
	bgez	$zero, \case2_lbl
	lw	$s4, RB_SPAD_SECONDARY_OT($at)
.L\tag\()_v2pos_v1neg_v0pos:
	lw	$t2, RB_SPAD_SECONDARY_OT($at)
	bgez	$zero, \case1_lbl
	lw	$s4, RB_SPAD_PRIMARY_OT($at)
.L\tag\()_v2pos_v1pos:
	bgez	$t1, \all_pos_lbl
	lw	$t2, RB_SPAD_SECONDARY_OT($at)
	lw	$s4, RB_SPAD_PRIMARY_OT($at)
.endm

# 3-case water-split triangle clipper + GTE/color restore epilogue.
.macro RB_WATER_SPLIT_THREE_CASES tag, save_fn, interp_op, interp_arg, new_v1_fn, new_t0_fn, split_v1_fn, split_t0_fn
.L\tag\()_case0:
	jal	\save_fn
	sw	$t2, RB_SPAD_ACTIVE_OT($at)
	\interp_op	\interp_arg
	addiu	$t1, $at, RB_VTX1
	addiu	$v1, $at, RB_VTX_CLIP1
	\interp_op	\interp_arg
	addiu	$t1, $at, RB_VTX2
	addiu	$v1, $at, RB_VTX2
	addiu	$t0, $at, RB_VTX_CLIP1
	jal	\new_v1_fn
	addiu	$t1, $at, RB_VTX_CLIP0
	addiu	$v1, $at, RB_VTX1
	jal	\split_v1_fn
	addiu	$t0, $at, RB_VTX2
	sw	$s4, RB_SPAD_ACTIVE_OT($at)
	addiu	$v1, $at, RB_VTX_CLIP1
	jal	\split_t0_fn
	addiu	$t0, $at, RB_VTX0
	bgez	$zero, .L\tag\()_restore
	lw	$t6, (RB_VTX0 + 8)($at)
.L\tag\()_case1:
	jal	\save_fn
	sw	$t2, RB_SPAD_ACTIVE_OT($at)
	\interp_op	\interp_arg
	addiu	$t1, $at, RB_VTX1
	addiu	$v1, $at, RB_VTX_CLIP1
	\interp_op	\interp_arg
	addiu	$t0, $at, RB_VTX2
	addiu	$v1, $at, RB_VTX2
	addiu	$t0, $at, RB_VTX0
	jal	\new_t0_fn
	addiu	$t1, $at, RB_VTX_CLIP0
	addiu	$v1, $at, RB_VTX_CLIP1
	jal	\split_t0_fn
	addiu	$t0, $at, RB_VTX2
	sw	$s4, RB_SPAD_ACTIVE_OT($at)
	addiu	$v1, $at, RB_VTX1
	jal	\split_v1_fn
	addiu	$t0, $at, RB_VTX_CLIP1
	bgez	$zero, .L\tag\()_restore
	lw	$t6, (RB_VTX0 + 8)($at)
.L\tag\()_case2:
	jal	\save_fn
	sw	$t2, RB_SPAD_ACTIVE_OT($at)
	\interp_op	\interp_arg
	addiu	$t1, $at, RB_VTX2
	addiu	$v1, $at, RB_VTX_CLIP1
	\interp_op	\interp_arg
	addiu	$t0, $at, RB_VTX1
	addiu	$v1, $at, RB_VTX1
	addiu	$t0, $at, RB_VTX_CLIP1
	jal	\new_v1_fn
	addiu	$t1, $at, RB_VTX_CLIP0
	addiu	$v1, $at, RB_VTX0
	jal	\split_v1_fn
	addiu	$t0, $at, RB_VTX1
	sw	$s4, RB_SPAD_ACTIVE_OT($at)
	addiu	$v1, $at, RB_VTX_CLIP1
	jal	\split_t0_fn
	addiu	$t0, $at, RB_VTX2
	lw	$t6, (RB_VTX0 + 8)($at)
.L\tag\()_restore:
	lwc2	$12, (RB_VTX0 + 16)($at)
	lwc2	$17, (RB_VTX0 + 20)($at)
	lwc2	$13, (RB_VTX1 + 16)($at)
	lwc2	$18, (RB_VTX1 + 20)($at)
	lwc2	$14, (RB_VTX2 + 16)($at)
	lw	$a2, RB_SPAD_SAVED_TEX_PTR($at)
	lwc2	$19, (RB_VTX2 + 20)($at)
	sw	$a2, RB_SPAD_TEXTURE_PTR($at)
	lw	$ra, RB_SPAD_SAVED_RA_OUTER($at)
	lw	$t7, (RB_VTX1 + 8)($at)
	jr	$ra
	lw	$s0, (RB_VTX2 + 8)($at)
.endm

# Save original GTE SXY/SZ, colors, and scratchpad UVs before triangle splitting.
.macro RB_WATER_SPLIT_SAVE_TRI tag
	lw	$a2, RB_SPAD_TEXTURE_PTR($at)
	swc2	$12, (RB_VTX0 + 16)($at)
	swc2	$17, (RB_VTX0 + 20)($at)
	swc2	$13, (RB_VTX1 + 16)($at)
	swc2	$18, (RB_VTX1 + 20)($at)
	swc2	$14, (RB_VTX2 + 16)($at)
	swc2	$19, (RB_VTX2 + 20)($at)
	sw	$t6, (RB_VTX0 + 8)($at)
	sw	$t7, (RB_VTX1 + 8)($at)
	sw	$s0, (RB_VTX2 + 8)($at)
	beq	$a2, $zero, .L\tag\()_no_tex
	sw	$a2, RB_SPAD_SAVED_TEX_PTR($at)
	lw	$t2, 0($a2)
	lw	$a1, 4($a2)
	sw	$t2, RB_SPAD_TEMP_TEX_UV0($at)
	sh	$t2, (RB_VTX0 + 12)($at)
	lw	$t2, 8($a2)
	sw	$a1, RB_SPAD_TEMP_TEX_UV1($at)
	sh	$a1, (RB_VTX1 + 12)($at)
	sw	$t2, RB_SPAD_TEMP_TEX_UV2($at)
	sh	$t2, (RB_VTX2 + 12)($at)
	addiu	$a2, $at, RB_SPAD_TEMP_TEX_UV0
	sw	$a2, RB_SPAD_TEXTURE_PTR($at)
.L\tag\()_no_tex:
	jr	$ra
	nop
.endm

# Project the 2 clipped vertices via RTPT, reload clipped triangle into GTE, and jump to writer/gate.
.macro RB_WATER_SPLIT_EMIT_NEW_TRI tag, dist_reg, exit_insn:vararg
	lwc2	$2, RB_VTX_CLIP1($at)
	lwc2	$3, (RB_VTX_CLIP1 + 4)($at)
	lwc2	$4, RB_VTX_CLIP0($at)
	lwc2	$5, (RB_VTX_CLIP0 + 4)($at)
	lw	$a2, RB_SPAD_TEXTURE_PTR($at)
	lw	$t6, 8($v1)
	c2	0x280030
	lw	$t7, 8($t0)
	beq	$a2, $zero, .L\tag\()_no_uv
	lw	$s0, 8($t1)
	lh	$t2, 12($v1)
	lh	$a1, 12($t0)
	lh	$a2, 12($t1)
	sh	$t2, RB_SPAD_TEMP_TEX_UV0($at)
	sh	$a1, RB_SPAD_TEMP_TEX_UV1($at)
	sh	$a2, RB_SPAD_TEMP_TEX_UV2($at)
.L\tag\()_no_uv:
	swc2	$13, (RB_VTX_CLIP1 + 16)($at)
	swc2	$18, (RB_VTX_CLIP1 + 20)($at)
	swc2	$14, (RB_VTX_CLIP0 + 16)($at)
	swc2	$19, (RB_VTX_CLIP0 + 20)($at)
	lwc2	$12, 16($v1)
	lwc2	$17, 20($v1)
	lwc2	$13, 16($t0)
	lwc2	$18, 20($t0)
	\exit_insn
	lh	$t0, 14(\dist_reg)
.endm

# Reload 2 vertices for a split sub-triangle (optionally reloading $s0 from RB_VTX_CLIP0+8).
.macro RB_WATER_SPLIT_EMIT_SPLIT_TRI tag, reload_s0, dist_reg, exit_insn:vararg
	lw	$a2, RB_SPAD_TEXTURE_PTR($at)
	lwc2	$12, 16($v1)
	lwc2	$17, 20($v1)
	lwc2	$13, 16($t0)
	lwc2	$18, 20($t0)
	lw	$t6, 8($v1)
	lw	$t7, 8($t0)
	beq	$a2, $zero, .L\tag\()_no_uv
.if \reload_s0
	lw	$s0, (RB_VTX_CLIP0 + 8)($at)
	lh	$t2, 12($v1)
.else
	lh	$t2, 12($v1)
.endif
	lh	$a1, 12($t0)
	sh	$t2, RB_SPAD_TEMP_TEX_UV0($at)
	sh	$a1, RB_SPAD_TEMP_TEX_UV1($at)
.L\tag\()_no_uv:
	\exit_insn
	lh	$t0, 14(\dist_reg)
.endm

# Linearly interpolate one vertex attribute: dst[off] = t0[off] + (((t1[off] - t0[off]) * a1) >> 16).
.macro RB_LERP_CHANNEL load_op, store_op, off, tail_jr=0, delay_slot:vararg
	\load_op	$t2, (\off)($t0)
	\load_op	$a2, (\off)($t1)
.ifnb \delay_slot
	\delay_slot
.else
	nop
.endif
	subu	$a2, $a2, $t2
	mult	$a2, $a1
	mflo	$a2
	sra	$a2, $a2, 16
	addu	$a2, $a2, $t2
.if \tail_jr
	jr	$ra
	\store_op	$a2, (\off)($v1)
.else
	\store_op	$a2, (\off)($v1)
.endif
.endm

# Dim packed 24-bit RGB in \reg to 75% (0.5x + 0.25x using 0x007f7f7f mask in $v1).
.macro RB_DIM_RGB_3_4 reg
	srl	$t1, \reg, 1
	and	$t1, $t1, $v1
	srl	\reg, $t1, 1
	and	\reg, \reg, $v1
	addu	\reg, \reg, $t1
.endm

# Offset packed GTE SXY X-coordinate by +3 pixels (with optional load-delay insn).
.macro RB_SHIFT_GTE_SXY_X gte_reg, mid_insn:vararg
	mfc2	$t0, \gte_reg
.ifnb \mid_insn
	\mid_insn
.else
	nop
.endif
	andi	$t1, $t0, 0xffff
	and	$t0, $t0, $v1
	addiu	$t1, $t1, 3
	andi	$t1, $t1, 0xffff
	or	$t0, $t0, $t1
	mtc2	$t0, \gte_reg
.endm

# ---------------------------------------------------------------------------
# Block 0: RenderBucket_DrawInstPrim_KeyRelicToken (0x8006ae90..0x8006b030)
# ---------------------------------------------------------------------------
.section .RenderBucket_DrawInstPrim_KeyRelicToken, "ax", @progbits
.align 2
.globl	RenderBucket_DrawInstPrim_KeyRelicToken
.ent	RenderBucket_DrawInstPrim_KeyRelicToken
.type	RenderBucket_DrawInstPrim_KeyRelicToken, @function
RenderBucket_DrawInstPrim_KeyRelicToken:
	RB_KEY_RELIC_SHADE_PREFIX key_relic
	bne	$v1, $zero, .Lkey_relic_emit
	lui	$v1, 0x2400
	bltz	$t2, .Lkey_relic_emit
	nop
	lui	$t0, 0x0020
	lui	$v1, 0x2600
.Lkey_relic_emit:
	RB_KEY_RELIC_EMIT_FT3
.end	RenderBucket_DrawInstPrim_KeyRelicToken
.size	RenderBucket_DrawInstPrim_KeyRelicToken, . - RenderBucket_DrawInstPrim_KeyRelicToken

# ---------------------------------------------------------------------------
# Block 1: Unknown_8006b4c8 (0x8006b4c8..0x8006b968) — water-split triangle clipper
# ---------------------------------------------------------------------------
.section .Unknown_8006b4c8, "ax", @progbits
.align 2
.globl	Unknown_8006b4c8
.ent	Unknown_8006b4c8
.type	Unknown_8006b4c8, @function
Unknown_8006b4c8:
	RB_WATER_SPLIT_DISPATCH_SIGN b4c8, .Lb4c8_all_neg, .Lb4c8_save_no_tex, .Lb4c8_case0, .Lb4c8_case1, .Lb4c8_case2
	RB_WATER_SPLIT_THREE_CASES b4c8, .Lb4c8_save_tri, jal, .Lb4c8_interp, .Lb4c8_new_v1, .Lb4c8_new_t0, .Lb4c8_split_v1, .Lb4c8_split_t0

.Lb4c8_all_neg:
	sw	$t6, (RB_VTX0 + 8)($at)
	sw	$t7, (RB_VTX1 + 8)($at)
	sw	$s0, (RB_VTX2 + 8)($at)
	jalr	$s5
	sw	$t2, RB_SPAD_ACTIVE_OT($at)
	lw	$ra, RB_SPAD_SAVED_RA_OUTER($at)
	lw	$t6, (RB_VTX0 + 8)($at)
	lw	$t7, (RB_VTX1 + 8)($at)
	jr	$ra
	lw	$s0, (RB_VTX2 + 8)($at)

.Lb4c8_save_tri:
	RB_WATER_SPLIT_SAVE_TRI b4c8_save

.Lb4c8_new_v1:
	RB_WATER_SPLIT_EMIT_NEW_TRI b4c8_new_v1, $v1, bgez $zero, .Lb4c8_gate
.Lb4c8_new_t0:
	RB_WATER_SPLIT_EMIT_NEW_TRI b4c8_new_t0, $t0, bgez $zero, .Lb4c8_gate
.Lb4c8_split_v1:
	RB_WATER_SPLIT_EMIT_SPLIT_TRI b4c8_split_v1, 0, $v1, bgez $zero, .Lb4c8_gate
.Lb4c8_split_t0:
	RB_WATER_SPLIT_EMIT_SPLIT_TRI b4c8_split_t0, 0, $t0, bgez $zero, .Lb4c8_gate

.Lb4c8_interp:
	lw	$t2, 4($t0)
	lw	$a1, 4($t1)
	lh	$a2, 14($t0)
	subu	$a1, $a1, $t2
	sll	$a2, $a2, 16
	lw	$t2, RB_SPAD_TEXTURE_PTR($at)
	div	$zero, $a2, $a1
	beq	$t2, $zero, .Lb4c8_interp_xyz
	mflo	$a1
	RB_LERP_CHANNEL lbu, sb, 12
	RB_LERP_CHANNEL lbu, sb, 13
.Lb4c8_interp_xyz:
	RB_LERP_CHANNEL lh,  sh, 0
	RB_LERP_CHANNEL lh,  sh, 2
	RB_LERP_CHANNEL lbu, sb, 8
	RB_LERP_CHANNEL lbu, sb, 9
	RB_LERP_CHANNEL lbu, sb, 10, 1

.Lb4c8_skip_draw:
	jr	$ra
.Lb4c8_gate:
	nop
	bgez	$t0, .Lb4c8_skip_draw
	nop
	jr	$s5
	nop
.end	Unknown_8006b4c8
.size	Unknown_8006b4c8, . - Unknown_8006b4c8

# ---------------------------------------------------------------------------
# Block 2: RenderBucket_DrawInstPrim_ReflectiveMetallic (0x8006c778..0x8006c928) — reflective metallic variant
# ---------------------------------------------------------------------------
.section .RenderBucket_DrawInstPrim_ReflectiveMetallic, "ax", @progbits
.align 2
.globl	RenderBucket_DrawInstPrim_ReflectiveMetallic
.ent	RenderBucket_DrawInstPrim_ReflectiveMetallic
.type	RenderBucket_DrawInstPrim_ReflectiveMetallic, @function
RenderBucket_DrawInstPrim_ReflectiveMetallic:
	RB_KEY_RELIC_SHADE_PREFIX c778
	beq	$v1, $zero, .Lc778_semi_trans
	sll	$v1, $t3, 3
	and	$v1, $v1, $t2
	bgez	$v1, .Lc778_emit
	lui	$v1, 0x2400
	jr	$ra
.Lc778_semi_trans:
	lui	$t0, 0x0020
	bgez	$t2, .Lc778_emit
	lui	$v1, 0x2600
	lui	$t0, 0x0040
.Lc778_emit:
	RB_KEY_RELIC_EMIT_FT3
.end	RenderBucket_DrawInstPrim_ReflectiveMetallic
.size	RenderBucket_DrawInstPrim_ReflectiveMetallic, . - RenderBucket_DrawInstPrim_ReflectiveMetallic

# ---------------------------------------------------------------------------
# Block 3: Reflection water-split clipper, interpolators, tint/shift helpers, Ghost writer
# ---------------------------------------------------------------------------
.section .Unknown_8006d094, "ax", @progbits
.align 2
.globl	Unknown_8006d094
.ent	Unknown_8006d094
.type	Unknown_8006d094, @function
Unknown_8006d094:
	RB_WATER_SPLIT_DISPATCH_SIGN d094, .Ld094_unsplit, .Ld094_unsplit, .Ld094_case0, .Ld094_case1, .Ld094_case2
	RB_WATER_SPLIT_THREE_CASES d094, Unknown_8006d258, jalr, $a3, Unknown_8006d2bc, Unknown_8006d324, Unknown_8006d38c, Unknown_8006d3c8

.Ld094_unsplit:
	sw	$t6, (RB_VTX0 + 8)($at)
	sw	$t7, (RB_VTX1 + 8)($at)
	sw	$s0, (RB_VTX2 + 8)($at)
	sw	$t2, RB_SPAD_ACTIVE_OT($at)
	jalr	$a0
	lh	$t0, (RB_VTX0 + 14)($at)
	lw	$ra, RB_SPAD_SAVED_RA_OUTER($at)
	lw	$t6, (RB_VTX0 + 8)($at)
	lw	$t7, (RB_VTX1 + 8)($at)
	jr	$ra
	lw	$s0, (RB_VTX2 + 8)($at)
.end	Unknown_8006d094
.size	Unknown_8006d094, . - Unknown_8006d094

.section .Unknown_8006d258, "ax", @progbits
.align 2
.globl	Unknown_8006d258
.ent	Unknown_8006d258
.type	Unknown_8006d258, @function
Unknown_8006d258:
	RB_WATER_SPLIT_SAVE_TRI d258_save
.end	Unknown_8006d258
.size	Unknown_8006d258, . - Unknown_8006d258

.section .Unknown_8006d2bc, "ax", @progbits
.align 2
.globl	Unknown_8006d2bc
.ent	Unknown_8006d2bc
.type	Unknown_8006d2bc, @function
Unknown_8006d2bc:
	RB_WATER_SPLIT_EMIT_NEW_TRI d2bc, $v1, jr $a0
.end	Unknown_8006d2bc
.size	Unknown_8006d2bc, . - Unknown_8006d2bc

.section .Unknown_8006d324, "ax", @progbits
.align 2
.globl	Unknown_8006d324
.ent	Unknown_8006d324
.type	Unknown_8006d324, @function
Unknown_8006d324:
	RB_WATER_SPLIT_EMIT_NEW_TRI d324, $t0, jr $a0
.end	Unknown_8006d324
.size	Unknown_8006d324, . - Unknown_8006d324

.section .Unknown_8006d38c, "ax", @progbits
.align 2
.globl	Unknown_8006d38c
.ent	Unknown_8006d38c
.type	Unknown_8006d38c, @function
Unknown_8006d38c:
	RB_WATER_SPLIT_EMIT_SPLIT_TRI d38c, 1, $v1, jr $a0
.end	Unknown_8006d38c
.size	Unknown_8006d38c, . - Unknown_8006d38c

.section .Unknown_8006d3c8, "ax", @progbits
.align 2
.globl	Unknown_8006d3c8
.ent	Unknown_8006d3c8
.type	Unknown_8006d3c8, @function
Unknown_8006d3c8:
	RB_WATER_SPLIT_EMIT_SPLIT_TRI d3c8, 1, $t0, jr $a0
.end	Unknown_8006d3c8
.size	Unknown_8006d3c8, . - Unknown_8006d3c8

.section .RenderBucket_WaterSplitInterpWhite, "ax", @progbits
.align 2
.globl	RenderBucket_WaterSplitInterpWhite
.ent	RenderBucket_WaterSplitInterpWhite
.type	RenderBucket_WaterSplitInterpWhite, @function
RenderBucket_WaterSplitInterpWhite:
	sw	$ra, RB_SPAD_SAVED_RA_INTERP($at)
	jal	RenderBucket_WaterSplitInterpBase
	nop
	lw	$ra, RB_SPAD_SAVED_RA_INTERP($at)
	addiu	$a2, $zero, 255
	sb	$a2, 8($v1)
	sb	$a2, 9($v1)
	jr	$ra
	sb	$a2, 10($v1)
.end	RenderBucket_WaterSplitInterpWhite
.size	RenderBucket_WaterSplitInterpWhite, . - RenderBucket_WaterSplitInterpWhite

.section .RenderBucket_WaterSplitInterpColor, "ax", @progbits
.align 2
.globl	RenderBucket_WaterSplitInterpColor
.ent	RenderBucket_WaterSplitInterpColor
.type	RenderBucket_WaterSplitInterpColor, @function
RenderBucket_WaterSplitInterpColor:
	sw	$ra, RB_SPAD_SAVED_RA_INTERP($at)
	jal	RenderBucket_WaterSplitInterpBase
	nop
	RB_LERP_CHANNEL lbu, sb, 8, 0, lw $ra, RB_SPAD_SAVED_RA_INTERP($at)
	RB_LERP_CHANNEL lbu, sb, 9
	RB_LERP_CHANNEL lbu, sb, 10, 1
.end	RenderBucket_WaterSplitInterpColor
.size	RenderBucket_WaterSplitInterpColor, . - RenderBucket_WaterSplitInterpColor

.section .RenderBucket_WaterSplitInterpBase, "ax", @progbits
.align 2
.globl	RenderBucket_WaterSplitInterpBase
.ent	RenderBucket_WaterSplitInterpBase
.type	RenderBucket_WaterSplitInterpBase, @function
RenderBucket_WaterSplitInterpBase:
	lh	$t2, 2($t0)
	lh	$a1, 2($t1)
	lh	$a2, 14($t0)
	subu	$a1, $a1, $t2
	sll	$a2, $a2, 16
	lw	$t2, RB_SPAD_TEXTURE_PTR($at)
	div	$zero, $a2, $a1
	beq	$t2, $zero, .Linterp_base_xz
	mflo	$a1
	RB_LERP_CHANNEL lbu, sb, 12
	RB_LERP_CHANNEL lbu, sb, 13
.Linterp_base_xz:
	RB_LERP_CHANNEL lh,  sh, 0
	RB_LERP_CHANNEL lw,  sw, 4, 1
.end	RenderBucket_WaterSplitInterpBase
.size	RenderBucket_WaterSplitInterpBase, . - RenderBucket_WaterSplitInterpBase

.section .RenderBucket_InstSetup_ReflectionTint, "ax", @progbits
.align 2
.globl	RenderBucket_InstSetup_ReflectionTint
.ent	RenderBucket_InstSetup_ReflectionTint
.type	RenderBucket_InstSetup_ReflectionTint, @function
RenderBucket_InstSetup_ReflectionTint:
	lb	$t1, RB_SPAD_SPEC_LIGHT_X($at)
.Ld55c_tint_check:
	bltz	$t0, .Ld55c_dispatch
	lw	$v1, RB_SPAD_REFL_MASK($at)
	srlv	$t6, $t6, $t1
	srlv	$t7, $t7, $t1
	srlv	$s0, $s0, $t1
	and	$t6, $t6, $v1
	and	$t7, $t7, $v1
	and	$s0, $s0, $v1
.Ld55c_dispatch:
	jr	$s5
	nop
	lb	$t1, RB_SPAD_SPEC_LIGHT_X($at)
	bgez	$t0, .Ld55c_ret
	lw	$t0, RB_SPAD_REFL_SIDE_FLAG($at)
	bgez	$zero, .Ld55c_tint_check
	nop
	lb	$t1, RB_SPAD_SPEC_LIGHT_X($at)
	nop
	xor	$t0, $t0, $t1
	bgez	$t0, .Ld55c_dispatch
	nop
.Ld55c_ret:
	jr	$ra
	nop
.end	RenderBucket_InstSetup_ReflectionTint
.size	RenderBucket_InstSetup_ReflectionTint, . - RenderBucket_InstSetup_ReflectionTint

.section .RenderBucket_InstSetup_DimShiftSxy, "ax", @progbits
.align 2
.globl	RenderBucket_InstSetup_DimShiftSxy
.ent	RenderBucket_InstSetup_DimShiftSxy
.type	RenderBucket_InstSetup_DimShiftSxy, @function
RenderBucket_InstSetup_DimShiftSxy:
	lb	$t1, RB_SPAD_SPEC_LIGHT_X($at)
	lui	$v1, 0x007f
	ori	$v1, $v1, 0x7f7f
	xor	$t0, $t0, $t1
	bltz	$t0, .Ld5b8_dispatch
	srl	$t1, $t6, 1
	and	$t1, $t1, $v1
	srl	$t6, $t1, 1
	and	$t6, $t6, $v1
	addu	$t6, $t6, $t1
	RB_DIM_RGB_3_4 $t7
	RB_DIM_RGB_3_4 $s0
	RB_SHIFT_GTE_SXY_X $12, lui $v1, 0xffff
	RB_SHIFT_GTE_SXY_X $13
	RB_SHIFT_GTE_SXY_X $14
.Ld5b8_dispatch:
	jr	$s5
	nop
.end	RenderBucket_InstSetup_DimShiftSxy
.size	RenderBucket_InstSetup_DimShiftSxy, . - RenderBucket_InstSetup_DimShiftSxy

.section .RenderBucket_DrawInstPrim_Ghost, "ax", @progbits
.align 2
.globl	RenderBucket_DrawInstPrim_Ghost
.ent	RenderBucket_DrawInstPrim_Ghost
.type	RenderBucket_DrawInstPrim_Ghost, @function
RenderBucket_DrawInstPrim_Ghost:
	lw	$t3, RB_SPAD_DEPTH_MAC0($at)
	lw	$a1, RB_SPAD_ACTIVE_OT($at)
	srl	$t3, $t3, 17
	sll	$t3, $t3, 2
	addu	$t3, $t3, $a1
	lw	$t2, RB_SPAD_GHOST_ALPHA($at)
	lw	$a2, RB_SPAD_TEXTURE_PTR($at)
	mtc2	$t6, $20
	mtc2	$t7, $21
	mtc2	$s0, $22
	mtc2	$t2, $8
	beq	$t2, $zero, rbNormalAlphaBypass
	nop
	c2	0x0f8002a
	lui	$t0, 0xe100
	ori	$t0, $t0, 0x0a40
	sw	$t0, 4($v0)
	sw	$zero, 8($v0)
	lw	$v1, RB_SPAD_GHOST_COLOR($at)
	swc2	$12, 16($v0)
	swc2	$13, 20($v0)
	sw	$v1, 12($v0)
	bne	$a2, $zero, .Lghost_textured
	swc2	$14, 24($v0)
	lui	$t0, 0xe100
	ori	$t0, $t0, 0x0a20
	sw	$t0, 28($v0)
	sw	$zero, 32($v0)
	mfc2	$t0, $20
	lui	$v1, 0x3200
	or	$v1, $v1, $t0
	sw	$v1, 36($v0)
	swc2	$12, 40($v0)
	swc2	$21, 44($v0)
	swc2	$13, 48($v0)
	swc2	$22, 52($v0)
	swc2	$14, 56($v0)
	lw	$v1, 0($t3)
	lui	$t0, 0x0e00
	or	$v1, $v1, $t0
	sw	$v1, 0($v0)
	sll	$t2, $v0, 8
	srl	$t2, $t2, 8
	sw	$t2, 0($t3)
	jr	$ra
	addiu	$v0, $v0, 60
.Lghost_textured:
	lw	$t0, 4($a2)
	lui	$v1, 0x0060
	nor	$v1, $v1, $v1
	and	$t0, $t0, $v1
	lui	$v1, 0x0020
	or	$t0, $t0, $v1
	lw	$v1, 0($a2)
	lw	$t1, 8($a2)
	swc2	$12, 32($v0)
	swc2	$13, 44($v0)
	swc2	$14, 56($v0)
	sw	$v1, 36($v0)
	sw	$t0, 48($v0)
	sw	$t1, 60($v0)
	mfc2	$t1, $20
	lui	$v1, 0x3600
	or	$v1, $v1, $t1
	sw	$v1, 28($v0)
	swc2	$21, 40($v0)
	swc2	$22, 52($v0)
	lui	$t0, 0x0f00
	lw	$v1, 0($t3)
	sll	$t2, $v0, 8
	or	$v1, $v1, $t0
	sw	$v1, 0($v0)
	srl	$t2, $t2, 8
	sw	$t2, 0($t3)
	jr	$ra
	addiu	$v0, $v0, 64
.end	RenderBucket_DrawInstPrim_Ghost
.size	RenderBucket_DrawInstPrim_Ghost, . - RenderBucket_DrawInstPrim_Ghost
