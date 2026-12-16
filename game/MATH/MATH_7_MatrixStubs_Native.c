static inline u32 MATH_Matrix_NegLowWord(u32 value)
{
	return (0u - value) & 0xffff;
}

static inline u32 MATH_Matrix_NegHighWord(u32 value)
{
	return MATH_Matrix_NegLowWord(value) << 0x10;
}

void LIGHT_MATRIX_SET_r11r12r13r14r15(u32 r0, u32 r1, u32 r2, u32 r3, u32 r4)
{
	// NOTE(aalhendi): Retail inputs are t3/t4/t5/t6/t7 and writes GTE regs 8-12.
	CTC2(r0, 8);
	CTC2(r1, 9);
	CTC2(r2, 10);
	CTC2(r3, 11);
	CTC2(r4, 12);
}

static void MATH_Matrix_StoreWords(void *m, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4)
{
	CTR_WriteU32At(m, 0x0, r0);
	CTR_WriteU32At(m, 0x4, r1);
	CTR_WriteU32At(m, 0x8, r2);
	CTR_WriteU32At(m, 0xc, r3);
	CTR_WriteU32At(m, 0x10, r4);
}

static void MATH_Matrix_MulIfNonZero(s32 angle, u32 *r0, u32 *r1, u32 *r2, u32 *r3, u32 *r4, s32 axis)
{
	u32 sine;
	u32 cosine;

	if (angle == 0)
	{
		return;
	}

	TRIG_AngleSinCos_r16r17r18_duplicate(angle, &sine, &cosine);

	if (axis == 0)
	{
		*r0 = FP_ONE;
		*r1 = 0;
		*r2 = MATH_Matrix_NegHighWord(sine) | cosine;
		*r3 = sine << 0x10;
		*r4 = cosine;
	}
	else if (axis == 1)
	{
		*r0 = cosine;
		*r1 = sine;
		*r2 = FP_ONE;
		*r3 = MATH_Matrix_NegLowWord(sine);
		*r4 = cosine;
	}
	else
	{
		*r0 = MATH_Matrix_NegHighWord(sine) | cosine;
		*r1 = sine << 0x10;
		*r2 = cosine;
		*r3 = 0;
		*r4 = FP_ONE;
	}

	MATH_MulRotMatrix_r11r12r13r14r15(r0, r1, r2, r3, r4);
}

void ConvertRotToMatrix_InverseTranspose_NoRotY(MATRIX *m, const SVec3 *rot)
{
	u32 sine;
	u32 cosine;
	u32 r0;
	u32 r1;
	u32 r2;
	u32 r3 = 0;
	u32 r4 = FP_ONE;

	TRIG_AngleSinCos_r16r17r18_duplicate((s32)rot->z, &sine, &cosine);
	r0 = MATH_Matrix_NegHighWord(sine) | cosine;
	r1 = sine << 0x10;
	r2 = cosine;
	MATRIX_SET_r11r12r13r14r15(r0, r1, r2, r3, r4);

	MATH_Matrix_MulIfNonZero((s32)rot->x, &r0, &r1, &r2, &r3, &r4, 0);
	MATH_Matrix_StoreWords(m, r0, r1, r2, r3, r4);
}

static void MATH_Matrix_InverseTransposeBody(MATRIX *m, s32 rotX, s32 rotZ, s32 rotY)
{
	u32 sine;
	u32 cosine;
	u32 r0;
	u32 r1;
	u32 r2;
	u32 r3 = 0;
	u32 r4 = FP_ONE;

	TRIG_AngleSinCos_r16r17r18_duplicate(rotZ, &sine, &cosine);
	r0 = MATH_Matrix_NegHighWord(sine) | cosine;
	r1 = sine << 0x10;
	r2 = cosine;
	MATRIX_SET_r11r12r13r14r15(r0, r1, r2, r3, r4);

	MATH_Matrix_MulIfNonZero(rotX, &r0, &r1, &r2, &r3, &r4, 0);
	MATH_Matrix_MulIfNonZero(rotY, &r0, &r1, &r2, &r3, &r4, 1);
	MATH_Matrix_StoreWords(m, r0, r1, r2, r3, r4);
}

void ConvertRotToMatrix_InverseTranspose(MATRIX *m, const SVec3 *rot)
{
	MATH_Matrix_InverseTransposeBody(m, (s32)rot->x, (s32)rot->z, (s32)rot->y);
}

void ConvertRotToMatrix(MATRIX *m, const SVec3 *rot)
{
	u32 sine;
	u32 cosine;
	u32 r0;
	u32 r1;
	u32 r2 = FP_ONE;
	u32 r3;
	u32 r4;

	TRIG_AngleSinCos_r16r17r18_duplicate((s32)rot->y, &sine, &cosine);
	r0 = cosine;
	r1 = sine;
	r3 = MATH_Matrix_NegLowWord(sine);
	r4 = cosine;
	MATRIX_SET_r11r12r13r14r15(r0, r1, r2, r3, r4);

	MATH_Matrix_MulIfNonZero((s32)rot->x, &r0, &r1, &r2, &r3, &r4, 0);
	MATH_Matrix_MulIfNonZero((s32)rot->z, &r0, &r1, &r2, &r3, &r4, 2);
	MATH_Matrix_StoreWords(m, r0, r1, r2, r3, r4);
}

void ConvertRotToMatrix_Transpose(MATRIX *m, const SVec3 *rot)
{
	MATH_Matrix_InverseTransposeBody(m, -(s32)rot->x, -(s32)rot->z, -(s32)rot->y);
}

void MatrixRotate(void *dst, MATRIX *src, MATRIX *rot)
{
	u32 r0 = CTR_ReadU32At(src, 0x0);
	u32 r1 = CTR_ReadU32At(src, 0x4);
	u32 r2 = CTR_ReadU32At(src, 0x8);
	u32 r3 = CTR_ReadU32At(src, 0xc);
	u32 r4 = CTR_ReadU32At(src, 0x10);

	MATRIX_SET_r11r12r13r14r15(r0, r1, r2, r3, r4);

	r0 = CTR_ReadU32At(rot, 0x0);
	r1 = CTR_ReadU32At(rot, 0x4);
	r2 = CTR_ReadU32At(rot, 0x8);
	r3 = CTR_ReadU32At(rot, 0xc);
	r4 = CTR_ReadU32At(rot, 0x10);

	MATH_MulRotMatrix_r11r12r13r14r15(&r0, &r1, &r2, &r3, &r4);
	MATH_Matrix_StoreWords(dst, r0, r1, r2, r3, r4);
}

s32 SquareRoot0_stub(s32 value)
{
	u32 shifted;
	s32 leading;
	s32 bit;
	u32 remainder;
	u32 root;

	MTC2((u32)value, 30);
	if (value == 0)
	{
		return 0;
	}

	shifted = (u32)value;
	leading = MFC2(31) & 0x1e;
	shifted <<= leading;

	bit = leading ^ 0x1e;
	remainder = 0;
	root = 0;

	do
	{
		u32 trial;
		u32 nextRemainder;

		remainder |= shifted >> 0x1e;
		trial = (root << 2) + 1;
		root <<= 1;

		nextRemainder = remainder - trial;
		shifted <<= 2;
		if ((s32)nextRemainder >= 0)
		{
			root++;
			remainder = nextRemainder << 2;
		}
		else
		{
			remainder <<= 2;
		}

		bit -= 2;
	} while (bit >= 0);

	return (s32)root;
}

VECTOR *MATH_ApplyMatrixLV_LoadRot(VECTOR *input, VECTOR *output, MATRIX *matrix)
{
	MATRIX_SET_r11r12r13r14r15(CTR_ReadU32At(matrix, 0x0), CTR_ReadU32At(matrix, 0x4), CTR_ReadU32At(matrix, 0x8), CTR_ReadU32At(matrix, 0xc),
	                           CTR_ReadU32At(matrix, 0x10));

	return ApplyMatrixLV_stub(input, output);
}
