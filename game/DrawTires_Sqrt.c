#include <common.h>

#ifdef CTR_NATIVE
s32 DrawTires_SquareRoot0(s32 radicand)
{
	return SquareRoot0_stub(radicand);
}
#else
// NOTE(aalhendi): The wheel renderers pass s5 and consume s6, preserving t2
// and their live t3-t5 vectors across this entry. It clobbers s1-s3 and s5,
// plus GTE LZCS/LZCR; this is not a normal C-call ABI on the retail target.
__asm__(".section .DrawTires_SquareRoot0,\"ax\",@progbits\n"
        ".align 2\n"
        ".ent\tDrawTires_SquareRoot0\n"
        ".set\tnoreorder\n"
        ".globl DrawTires_SquareRoot0\n"
        "DrawTires_SquareRoot0:\n"
        "mtc2 $s5,$30\n"
        "beq $s5,$zero,.Ltire_sqrt_zero\n"
        "addiu $s6,$zero,0\n"
        "mfc2 $s3,$31\n"
        "addiu $s1,$zero,0\n"
        "andi $s3,$s3,0x1e\n"
        "sllv $s5,$s5,$s3\n"
        "bgez $zero,.Ltire_sqrt_test\n"
        "xori $s3,$s3,0x1e\n"
        ".Ltire_sqrt_loop:\n"
        "srl $s2,$s5,30\n"
        "or $s1,$s1,$s2\n"
        "sll $s2,$s6,2\n"
        "addiu $s2,$s2,1\n"
        "sll $s6,$s6,1\n"
        "subu $s2,$s1,$s2\n"
        "bltz $s2,.Ltire_sqrt_failed\n"
        "sll $s5,$s5,2\n"
        "addiu $s6,$s6,1\n"
        "sll $s1,$s2,2\n"
        ".Ltire_sqrt_test:\n"
        "bgez $s3,.Ltire_sqrt_loop\n"
        "addiu $s3,$s3,-2\n"
        "jr $ra\n"
        ".Ltire_sqrt_failed:\n"
        "sll $s1,$s1,2\n"
        "bgez $s3,.Ltire_sqrt_loop\n"
        "addiu $s3,$s3,-2\n"
        ".Ltire_sqrt_zero:\n"
        "jr $ra\n"
        "nop\n"
        ".end DrawTires_SquareRoot0\n"
        ".set\treorder\n"
        ".text\n");
#endif
