#include <common.h>

#ifdef CTR_NATIVE
#include "AnimateQuadVertex_Native.c"
#else

// NOTE(aalhendi): The scenery kernel passes its angle in s3 to the retail
// trig provider, receives sine/cosine in s1/s2, and keeps its return in s4.
// Packed xy addition intentionally keeps retail carry/OR behavior, and the
// GTE result writes all four color bytes, including their packet padding.
__asm__(".section .AnimateQuadVertex,\"ax\",@progbits\n"
        ".align 2\n"
        ".ent\tAnimateQuadVertex\n"
        ".set\tnoreorder\n"
        ".globl AnimateQuadVertex\n"
        "AnimateQuadVertex:\n"
        "andi $v1,$t5,1\n"
        "beqz $v1,AnimateQuad_Return\n"
        "srl $t5,$t5,1\n"
        "move $s4,$ra\n"
        "lw $s7,8($a2)\n"
        "lw $t7,0($a2)\n"
        "lw $s5,4($a2)\n"
        "sra $s0,$s7,16\n"
        "andi $s3,$s0,0x3fff\n"
        "jal TRIG_AngleSinCos_r19r17r18\n"
        "addu $s3,$s3,$a0\n"
        "bgez $s0,.LAnimateQuadVertexColor\n"
        "srl $s6,$s5,16\n"
        "sll $s6,$s6,16\n"
        "sra $v1,$s1,7\n"
        "addu $s5,$s5,$v1\n"
        "sra $v1,$s2,7\n"
        "addu $s7,$s7,$v1\n"
        "or $s5,$s5,$s6\n"
        "sw $s5,0($t7)\n"
        "sh $s7,4($t7)\n"
        ".LAnimateQuadVertexColor:\n"
        "andi $v1,$s0,0x4000\n"
        "beqz $v1,.LAnimateQuadVertexReturn\n"
        "addiu $v1,$s1,0x1000\n"
        "sra $v1,$v1,2\n"
        "mtc2 $v1,$8\n"
        "lwc2 $6,12($a2)\n"
        "nop\n"
        "nop\n"
        "cop2 0x0780010\n"
        "swc2 $22,8($t7)\n"
        "swc2 $22,12($t7)\n"
        ".LAnimateQuadVertexReturn:\n"
        "jr $s4\n"
        "nop\n"
        ".end AnimateQuadVertex\n"
        ".set\treorder\n"
        ".text\n");

#endif
