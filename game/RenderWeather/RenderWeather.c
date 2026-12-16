#include <common.h>
#include "RenderWeather_common.h"

#ifdef CTR_NATIVE
#include "RenderWeather_Native.c"
#else
// NOTE(aalhendi): This entry has ordinary stack arguments, but owns scratch
// 0x00..0x3f and repurposes sp/gp for RNG state between its register saves.
// Its signed trig call uses s0 -> s1/s2, not an ordinary C call ABI.
// The repeated RNG text includes the observed RTPT scheduling point.
// clang-format off
#define RW_RNG_BYTE(reg, pipe) \
	"sll $v1,$s1,24\n" \
	"srl $s1,$s1,8\n" pipe \
	"addu " reg ",$s0,$s1\n" \
	"srl $s0,$s0,8\n" \
	"or $s0,$s0,$v1\n" \
	"srl $v1,$s0,8\n" \
	"addu " reg "," reg ",$v1\n" \
	"sll " reg "," reg ",24\n" \
	"or $s1,$s1," reg "\n"

#define RW_NEXT_RNG(pipe) \
	RW_RNG_BYTE("$t9", pipe) RW_RNG_BYTE("$gp", "") RW_RNG_BYTE("$sp", "") \
	"sra $t9,$t9,21\n" "sra $gp,$gp,5\n" "andi $t9,$t9,0xffff\n"

__asm__(".section .RenderWeather,\"ax\",@progbits\n"
	".align 2\n" ".ent\tRenderWeather\n" ".set\tnoreorder\n" ".set\tnoat\n"
	".globl RenderWeather\n" "RenderWeather:\n"
	"lui $at,0x1f80\n"
	"sw $s0,0($at)\n" "sw $s1,4($at)\n" "sw $s2,8($at)\n"
	"sw $s3,12($at)\n" "sw $s4,16($at)\n" "sw $s5,20($at)\n"
	"sw $s6,24($at)\n" "sw $s7,28($at)\n" "sw $gp,32($at)\n"
	"sw $sp,36($at)\n" "sw $s8,40($at)\n" "sw $ra,44($at)\n"
	"lw $s8,16($sp)\n" "ctc2 $zero,$5\n" "ctc2 $zero,$6\n" "ctc2 $zero,$7\n"
	"addiu $a3,$a3,-1\n" "lw $v0,12($a1)\n"
	"lw $t3,40($a0)\n" "lw $t4,44($a0)\n" "lw $t5,48($a0)\n"
	"lw $t6,52($a0)\n" "lw $t7,56($a0)\n"
	"ctc2 $t3,$0\n" "lh $s0,8($a0)\n" "ctc2 $t4,$1\n"
	"ctc2 $t5,$2\n" "ctc2 $t6,$3\n"
	"jal TRIG_AngleSinCos_r16r17r18\n" "ctc2 $t7,$4\n"
	"sra $s2,$s2,2\n" "sra $s1,$s1,2\n"
	"addiu $s2,$s2,1024\n" "addiu $s1,$s1,1024\n"
	"lui $v1,0x400\n" "or $v1,$v1,$s1\n"
	"sw $v1,56($at)\n" "sw $s2,60($at)\n"
	"lh $v1,32($a0)\n" "lh $t0,34($a0)\n" "lw $t1,24($a0)\n"
	"lw $t4,32($a0)\n" "lw $t3,244($a0)\n"
	"sll $v1,$v1,15\n" "sll $t0,$t0,15\n"
	"ctc2 $v1,$24\n" "ctc2 $t0,$25\n" "ctc2 $t1,$26\n"
	"lw $t7,0($a2)\n" "bne $s8,$zero,.Lrw_count_done\n" "lhu $v1,4($a2)\n"
	"lhu $t0,6($a2)\n" "beq $v1,$t7,.Lrw_count_done\n" "subu $t1,$v1,$t7\n"
	"bgez $t1,.Lrw_count_up\n" "addu $t2,$t1,$t0\n"
	"blez $t2,.Lrw_count_store\n" "subu $t7,$t7,$t0\n"
	"bgez $zero,.Lrw_count_store\n" "move $t7,$v1\n"
	".Lrw_count_up:\n" "subu $t2,$t1,$t0\n"
	"bgez $t2,.Lrw_count_store\n" "addu $t7,$t7,$t0\n" "move $t7,$v1\n"
	".Lrw_count_store:\n" "sw $t7,0($a2)\n"
	".Lrw_count_done:\n" "lw $s3,8($a2)\n" "lw $s4,12($a2)\n"
	"lui $t5,0xfffe\n" "ori $t5,$t5,0xffff\n"
	"lui $t6,0x7fe\n" "ori $t6,$t6,0x7ff\n"
	"lw $s7,16($a2)\n" "lw $t8,20($a2)\n" "and $s7,$s7,$t5\n"
	"addu $s5,$s3,$s7\n" "addu $s6,$s4,$t8\n"
	"bne $s8,$zero,.Lrw_scroll_done\n" "and $s5,$s5,$t5\n"
	"sw $s5,8($a2)\n" "sw $s6,12($a2)\n"
	".Lrw_scroll_done:\n" "sra $s7,$s7,1\n" "sra $t8,$t8,1\n" "and $s7,$s7,$t5\n"
	"addu $s3,$s3,$s7\n" "and $s3,$s3,$t5\n" "addu $s4,$s4,$t8\n"
	"lw $v1,0($a0)\n" "lh $t0,4($a0)\n" "lw $t1,24($a2)\n" "lh $t2,28($a2)\n"
	"bne $s8,$zero,.Lrw_camera_done\n" "and $v1,$v1,$t5\n"
	"sw $v1,24($a2)\n" "sh $t0,28($a2)\n"
	".Lrw_camera_done:\n" "subu $t1,$v1,$t1\n" "subu $t2,$t0,$t2\n"
	"sra $s7,$t1,20\n" "sll $s7,$s7,17\n" "sll $t1,$t1,16\n"
	"sra $t1,$t1,19\n" "andi $t1,$t1,0xffff\n" "or $t1,$t1,$s7\n"
	"sra $t2,$t2,3\n" "subu $t1,$v1,$t1\n" "subu $t2,$t0,$t2\n" "and $t1,$t1,$t5\n"
	"subu $s3,$s3,$t1\n" "subu $s5,$s5,$v1\n" "and $s3,$s3,$t5\n" "and $s5,$s5,$t5\n"
	"addu $s3,$s3,$s1\n" "addu $s5,$s5,$s1\n" "and $s3,$s3,$t5\n" "and $s5,$s5,$t5\n"
	"subu $s4,$s4,$t2\n" "subu $s6,$s6,$t0\n" "addu $s4,$s4,$s2\n" "addu $s6,$s6,$s2\n"
	"subu $s7,$s5,$s3\n" "subu $t8,$s6,$s4\n"
	"lw $v1,32($a2)\n" "lw $t0,36($a2)\n" "lw $t1,44($a2)\n" "lw $s2,40($a2)\n"
	"sll $t1,$t1,2\n" "addu $t3,$t3,$t1\n" "lui $t1,0x5200\n" "or $v1,$v1,$t1\n"
	"sw $v1,48($at)\n" "sw $t0,52($at)\n"
	"lui $s0,0x3012\n" "ori $s0,$s0,0x5400\n" "lui $s1,0x4935\n"
	"bgez $zero,.Lrw_rng\n" "ori $s1,$s1,0x83fe\n"
	".Lrw_particle:\n" "or $t0,$t9,$gp\n" "lw $t1,56($at)\n"
	"addu $v1,$t0,$s3\n" "addu $t0,$t0,$s5\n" "and $v1,$v1,$t6\n" "and $t0,$t0,$t6\n"
	"subu $v1,$v1,$t1\n" "subu $t0,$t0,$t1\n" "subu $t1,$t0,$v1\n"
	"bne $t1,$s7,.Lrw_rng\n" "and $v1,$v1,$t5\n" "and $t0,$t0,$t5\n"
	"mtc2 $v1,$0\n" "mtc2 $t0,$2\n" "mtc2 $t0,$4\n"
	"srl $t2,$sp,21\n" "addu $t0,$t2,$s4\n" "addu $t1,$t2,$s6\n"
	"andi $t0,$t0,0x7ff\n" "andi $t1,$t1,0x7ff\n" "subu $t2,$t1,$t0\n"
	"lw $v1,60($at)\n" "bne $t2,$t8,.Lrw_rng\n" "subu $t0,$t0,$v1\n"
	"subu $t1,$t1,$v1\n" "mtc2 $t0,$1\n" "mtc2 $t1,$3\n" "mtc2 $t1,$5\n"
	RW_NEXT_RNG("cop2 0x280030\n")
	"mfc2 $v1,$12\n" "cfc2 $t1,$31\n" "mfc2 $t0,$13\n" "sll $t1,$t1,14\n"
	"bltz $t1,.Lrw_next\n" "and $t1,$v1,$t0\n"
	"subu $v1,$v1,$t4\n" "subu $t0,$t0,$t4\n" "nor $v1,$v1,$t0\n" "or $v1,$v1,$t1\n"
	"bltz $v1,.Lrw_next\n" "sll $v1,$v1,16\n" "bltz $v1,.Lrw_next\n" "lw $v1,48($at)\n"
	"lw $t0,52($at)\n" "sw $v1,4($v0)\n" "sw $t0,12($v0)\n" "lw $t2,0($t3)\n"
	"sll $v1,$v0,8\n" "srl $v1,$v1,8\n" "lui $t1,0x400\n" "or $t2,$t2,$t1\n"
	"sw $t2,0($v0)\n" "swc2 $12,8($v0)\n" "swc2 $13,16($v0)\n" "sw $v1,0($t3)\n"
	"bgez $zero,.Lrw_next\n" "addiu $v0,$v0,20\n"
	".Lrw_rng:\n" RW_NEXT_RNG("")
	".Lrw_next:\n" "bne $t7,$zero,.Lrw_particle\n" "addiu $t7,$t7,-1\n"
	"sw $s2,4($v0)\n" "sw $zero,8($v0)\n" "lw $t2,0($t3)\n"
	"sll $v1,$v0,8\n" "lui $t1,0x200\n" "or $t2,$t2,$t1\n"
	"sw $t2,0($v0)\n" "srl $v1,$v1,8\n" "sw $v1,0($t3)\n"
	"addiu $v0,$v0,12\n" "sw $v0,12($a1)\n"
	"lw $ra,44($at)\n" "lw $s8,40($at)\n" "lw $sp,36($at)\n" "lw $gp,32($at)\n"
	"lw $s7,28($at)\n" "lw $s6,24($at)\n" "lw $s5,20($at)\n" "lw $s4,16($at)\n"
	"lw $s3,12($at)\n" "lw $s2,8($at)\n" "lw $s1,4($at)\n" "lw $s0,0($at)\n"
	"jr $ra\n" "nop\n"
	".end RenderWeather\n" ".set\tat\n" ".set\treorder\n" ".text\n");
#undef RW_RNG_BYTE
#undef RW_NEXT_RNG
// clang-format on
#endif
