#include <common.h>

static void RenderBucket_GteMulLightMatrixColumns(u32 *m0, u32 *m1, u32 *m2, u32 *m3, u32 *m4)
{
	// NOTE(aalhendi): The retail kernel consumes and returns t3-t7, not five
	// pointers. Snapshot all inputs before the call, then keep ordered stores
	// for the native pointer interface's potentially aliased output words.
#ifdef CTR_NATIVE
	MATH_MulLightMatrix_r11r12r13r14r15(m0, m1, m2, m3, m4);
#else
	register u32 word0 CTR_PSX_REGISTER("$11") = *m0;
	register u32 word1 CTR_PSX_REGISTER("$12") = *m1;
	register u32 word2 CTR_PSX_REGISTER("$13") = *m2;
	register u32 word3 CTR_PSX_REGISTER("$14") = *m3;
	register u32 word4 CTR_PSX_REGISTER("$15") = *m4;
	__asm__ volatile(".set\tnoreorder\n\tjal MATH_MulLightMatrix_r11r12r13r14r15\n\tnop\n\t.set\treorder"
	                 : "+r"(word0), "+r"(word1), "+r"(word2), "+r"(word3), "+r"(word4)
	                 :
	                 : "$3", "$8", "$9", "$31", "memory");
	*m0 = word0;
	*m1 = word1;
	*m2 = word2;
	*m3 = word3;
	*m4 = word4;
#endif
}
