#include <common.h>

// NOTE(aalhendi): MIPS O32 variadic arguments are stored sequentially in 4-byte
// stack slots starting right after fmt. Reading through a volatile cursor keeps
// ap at 544($sp) so each argument pop matches retail's lw/addiu/sw sequence.
typedef char *psx_va_list;
#define PSX_VA_START(ap, last) ((ap) = (psx_va_list) & (last) + ((sizeof(last) + 3) & ~3))
#define PSX_VA_POP(ap, type, out) \
	do                            \
	{                             \
		psx_va_list _vp = (ap);   \
		(out) = *(type *)_vp;     \
		(ap) = _vp + 4;           \
	} while (0)

struct PsxFmtSpec
{
	u8 flags;
	s8 sign;
	u16 pad2;
	s32 width;
	s32 prec;
};

union PsxFmtSpecWords
{
	struct PsxFmtSpec s;
	u32 w[3];
};

extern const u32 psxFmtDefault[3];
#if !defined(CTR_NATIVE)
extern void *memchr(const void *s, int c, size_t n);
#endif

static inline u32 psxFmtBit(u32 flags, u32 shift)
{
	// NOTE(aalhendi): Retail PsyQ GCC 2.6.3 tests format-specifier bitfields
	// via srl $v0, flags, shift; andi $v0, $v0, 1 rather than folding into a
	// single shifted-mask andi.
	register u32 sh CTR_PSX_REGISTER("$2") = flags >> shift;

	CTR_PSX_KEEP_VALUE(sh);
	return sh & 1u;
}

int sprintf(char *buf, const char *fmt, ...)
{
	char numBuf[512];
	union PsxFmtSpecWords specU;
	volatile psx_va_list ap;
	s32 outLen;
	// NOTE(aalhendi): Pin the current format character in $a1 and the work
	// buffer cursor in $s1 across the format loop matching retail libapi.
	register s32 ch CTR_PSX_REGISTER("$5");
	register s8 *p CTR_PSX_REGISTER("$17");
	s32 len;

	PSX_VA_START(ap, fmt);
	outLen = 0;
	ch = *(const s8 *)fmt;
	if (ch != '\0')
	{
		// NOTE(aalhendi): Hoist ASCII character constants ('-', '+', ' ', '0')
		// into $s7, $s6, $s5, and $s3 ahead of the format loop matching retail.
		register s32 chMinus CTR_PSX_REGISTER("$23") = '-';
		register s32 chPlus CTR_PSX_REGISTER("$22") = '+';
		register s32 chSpace CTR_PSX_REGISTER("$21") = ' ';
		register s32 chZero CTR_PSX_REGISTER("$19") = '0';

		CTR_PSX_KEEP_VALUE(chMinus);
		CTR_PSX_KEEP_VALUE(chPlus);
		CTR_PSX_KEEP_VALUE(chSpace);
		CTR_PSX_KEEP_VALUE(chZero);
		do
		{
			if (ch != '%')
			{
				goto emit_literal;
			}
			{
				// NOTE(aalhendi): Copy the 12-byte default format specifier
				// through $a1/$v0/$v1/$a0 instead of GCC 2.8.1's $t0-$t3
				// block-move temporaries.
				register const u32 *def CTR_PSX_REGISTER("$5") = psxFmtDefault;
				register u32 w0 CTR_PSX_REGISTER("$2") = def[0];
				register u32 w1 CTR_PSX_REGISTER("$3") = def[1];
				register u32 w2 CTR_PSX_REGISTER("$4") = def[2];

				CTR_PSX_ORDER_VALUES(w0, w1);
				CTR_PSX_ORDER_VALUES(w1, w2);
				specU.w[0] = w0;
				specU.w[1] = w1;
				specU.w[2] = w2;
				CTR_PSX_MEMORY_BARRIER();
			}
			{
				// NOTE(aalhendi): Hoist '#' into $v1 across the flag-scan loop
				// matching retail libapi.
				register s32 chHash CTR_PSX_REGISTER("$3") = '#';
				const s8 *f;

				CTR_PSX_KEEP_VALUE(chHash);
				for (;;)
				{
					f = (const s8 *)fmt;
					fmt = (const char *)(f + 1);
					ch = f[1];
					if (ch == chMinus)
					{
						specU.w[0] |= 1u;
					}
					else if (ch == chPlus)
					{
						specU.w[0] |= 2u;
					}
					else if (ch == chSpace)
					{
						specU.s.sign = (s8)ch;
					}
					else if (ch == chHash)
					{
						specU.w[0] |= 4u;
					}
					else if (ch == chZero)
					{
						specU.w[0] |= 8u;
					}
					else
					{
						break;
					}
				}
				if (ch == '*')
				{
					s32 w;

					PSX_VA_POP(ap, s32, w);
					specU.s.width = w;
					if (w < 0)
					{
						specU.s.width = -w;
						specU.w[0] |= 1u;
					}
					fmt = (const char *)(f + 2);
					ch = f[2];
				}
				else
				{
					while ((u32)(ch - '0') < 10u)
					{
						specU.s.width = specU.s.width * 10 + (ch - '0');
						ch = *(const s8 *)(++fmt);
					}
				}
			}
			if (ch == '.')
			{
				const s8 *f = (const s8 *)fmt;

				fmt = (const char *)(f + 1);
				ch = f[1];
				if (ch == '*')
				{
					s32 pr;
					const s8 *f2;

					PSX_VA_POP(ap, s32, pr);
					// NOTE(aalhendi): Compute f + 2 ahead of storing prec so
					// addiu precedes sw $v1, 536($sp) matching retail.
					f2 = f + 2;
					CTR_PSX_KEEP_VALUE(f2);
					specU.s.prec = pr;
					fmt = (const char *)f2;
					ch = f[2];
				}
				else
				{
					while ((u32)(ch - '0') < 10u)
					{
						specU.s.prec = specU.s.prec * 10 + (ch - '0');
						ch = *(const s8 *)(++fmt);
					}
				}
				if (specU.s.prec >= 0)
				{
					specU.w[0] |= 0x10u;
				}
			}
			{
				u32 fl = specU.w[0];

				p = (s8 *)(numBuf + sizeof(numBuf));
				if ((fl & 1u) != 0)
				{
					specU.w[0] = fl & ~8u;
				}
			}
		next_conv:
		{
			// NOTE(aalhendi): Pin the integer conversion value in $a0
			// across %d/%i/%u/%o/%x/%X matching retail libapi.
			register u32 uval CTR_PSX_REGISTER("$4");

			switch (ch)
			{
			case 'h':
				specU.w[0] |= 0x20u;
				ch = *(const s8 *)(++fmt);
				goto next_conv;
			case 'l':
				specU.w[0] |= 0x40u;
				ch = *(const s8 *)(++fmt);
				goto next_conv;
			case 'L':
				specU.w[0] |= 0x80u;
				ch = *(const s8 *)(++fmt);
				goto next_conv;
			case 'd':
			case 'i':
			{
				register s32 val CTR_PSX_REGISTER("$4");
				u32 flags;

				PSX_VA_POP(ap, s32, val);
				flags = specU.w[0];
				if (psxFmtBit(flags, 5) != 0)
				{
					// NOTE(aalhendi): Stage the 16-bit sign-extension shift
					// in $v0 so sll fills the branch delay slot without
					// clobbering $a0.
					register s32 sh CTR_PSX_REGISTER("$2") = (s32)((u32)val << 16);

					val = sh >> 16;
				}
				if (val < 0)
				{
					uval = 0u - (u32)val;
					specU.s.sign = (s8)chMinus;
				}
				else
				{
					uval = (u32)val;
					if (psxFmtBit(flags, 1) != 0)
					{
						specU.s.sign = (s8)chPlus;
					}
				}
				goto format_dec;
			}
			case 'u':
			{
				PSX_VA_POP(ap, u32, uval);
				if (psxFmtBit(specU.w[0], 5) != 0)
				{
					uval &= 0xffffu;
				}
				specU.s.sign = '\0';
			format_dec:
			{
				u32 flags = specU.w[0];

				if (psxFmtBit(flags, 4) == 0)
				{
					if (psxFmtBit(flags, 3) != 0)
					{
						s32 w = specU.s.width;

						specU.s.prec = w;
						if (specU.s.sign != '\0')
						{
							specU.s.prec = w - 1;
						}
					}
					if (specU.s.prec <= 0)
					{
						specU.s.prec = 1;
					}
				}
			}
				len = 0;
				while (uval != 0)
				{
					// NOTE(aalhendi): Pin quotient ($v1) and digit ($v0) so
					// sb fills the loop-back delay slot matching retail.
					register u32 q CTR_PSX_REGISTER("$3") = uval / 10u;
					register u32 rem CTR_PSX_REGISTER("$2");

					--p;
					len++;
					rem = (uval - q * 10u) + '0';
					CTR_PSX_KEEP_VALUE(rem);
					uval = q;
					*p = (s8)rem;
				}
				while (len < specU.s.prec)
				{
					*--p = (s8)chZero;
					len++;
				}
				if (specU.s.sign != '\0')
				{
					*--p = specU.s.sign;
					len++;
				}
				break;
			}
			case 'o':
			{
				u32 flags;

				PSX_VA_POP(ap, u32, uval);
				flags = specU.w[0];
				if (psxFmtBit(flags, 5) != 0)
				{
					uval &= 0xffffu;
				}
				if (psxFmtBit(flags, 4) == 0)
				{
					if (psxFmtBit(flags, 3) != 0)
					{
						specU.s.prec = specU.s.width;
					}
					if (specU.s.prec <= 0)
					{
						specU.s.prec = 1;
					}
				}
				len = 0;
				while (uval != 0)
				{
					*--p = (s8)((uval & 7u) + '0');
					uval >>= 3;
					len++;
				}
				if (psxFmtBit(specU.w[0], 2) != 0 && len != 0 && *p != chZero)
				{
					*--p = (s8)chZero;
					len++;
				}
				while (len < specU.s.prec)
				{
					*--p = (s8)chZero;
					len++;
				}
				break;
			}
			case 'p':
				specU.s.prec = 8;
				specU.w[0] |= 0x50u;
				/* fallthrough */
			case 'X':
			{
				// NOTE(aalhendi): Pin the hex digit table in $a3, width in
				// $a2, and the alt-prefix adjusted precision in $v0 ($2)
				// matching retail libapi.
				register const char *digits CTR_PSX_REGISTER("$7") = "0123456789ABCDEF";
				u32 flags;

				goto format_hex;
			case 'x':
				digits = "0123456789abcdef";
			format_hex:
				PSX_VA_POP(ap, u32, uval);
				flags = specU.w[0];
				if (psxFmtBit(flags, 5) != 0)
				{
					uval &= 0xffffu;
				}
				if (psxFmtBit(flags, 4) == 0)
				{
					if (psxFmtBit(flags, 3) != 0)
					{
						u32 hasAlt = psxFmtBit(flags, 2);
						register s32 w CTR_PSX_REGISTER("$6") = specU.s.width;

						specU.s.prec = w;
						if (hasAlt != 0)
						{
							register s32 w2 CTR_PSX_REGISTER("$2") = w - 2;

							specU.s.prec = w2;
						}
					}
					if (specU.s.prec <= 0)
					{
						specU.s.prec = 1;
					}
				}
				len = 0;
				while (uval != 0)
				{
					*--p = (s8)digits[uval & 0xfu];
					uval >>= 4;
					len++;
				}
				while (len < specU.s.prec)
				{
					*--p = (s8)chZero;
					len++;
				}
				if (psxFmtBit(specU.w[0], 2) != 0)
				{
					*--p = (s8)ch;
					*--p = (s8)chZero;
					len += 2;
				}
				break;
			}
			case 'c':
			{
				// NOTE(aalhendi): Load ap into $v0 and place li $s0, 1 in
				// its load-delay slot matching retail; little-endian byte 0
				// of the 4-byte promoted int slot holds the character.
				register psx_va_list vp CTR_PSX_REGISTER("$2");
				u8 cval;

				--p;
				vp = ap;
				CTR_PSX_KEEP_VALUE(vp);
				len = 1;
				CTR_PSX_ORDER_VALUES(vp, len);
				cval = *(u8 *)vp;
				*p = (s8)cval;
				ap = vp + 4;
				break;
			}
			case 's':
			{
				// NOTE(aalhendi): Interleave loading flags ($v1) into ap's
				// ($v0) load-delay slot and advance ap before testing flags.
				register psx_va_list vp CTR_PSX_REGISTER("$2") = ap;
				register u32 flags CTR_PSX_REGISTER("$3");

				CTR_PSX_KEEP_VALUE(vp);
				flags = specU.w[0];
				CTR_PSX_ORDER_VALUES(vp, flags);
				p = *(s8 **)vp;
				vp += 4;
				ap = vp;
				CTR_PSX_ORDER_VALUES(vp, flags);
				if (psxFmtBit(flags, 2) != 0)
				{
					u32 hasP = psxFmtBit(flags, 4);

					len = (u8)*p++;
					if (hasP != 0 && specU.s.prec < len)
					{
						len = specU.s.prec;
					}
				}
				else if (psxFmtBit(flags, 4) == 0)
				{
					len = (s32)strlen((const char *)p);
				}
				else
				{
					s8 *q = (s8 *)memchr(p, 0, (size_t)specU.s.prec);

					if (q != NULL)
					{
						len = (s32)(q - p);
					}
					else
					{
						len = specU.s.prec;
					}
				}
				break;
			}
			case 'n':
			{
				// NOTE(aalhendi): Interleave loading flags ($v1) into ap's
				// ($v0) load-delay slot and advance ap before testing flags.
				register psx_va_list vp CTR_PSX_REGISTER("$2") = ap;
				register u32 flags CTR_PSX_REGISTER("$3");

				CTR_PSX_KEEP_VALUE(vp);
				flags = specU.w[0];
				CTR_PSX_ORDER_VALUES(vp, flags);
				p = *(s8 **)vp;
				vp += 4;
				ap = vp;
				CTR_PSX_ORDER_VALUES(vp, flags);
				if (psxFmtBit(flags, 5) != 0)
				{
					*(s16 *)(void *)p = (s16)outLen;
				}
				else
				{
					*(s32 *)(void *)p = outLen;
				}
				goto next_char;
			}
			default:
				if (ch != '%')
				{
					goto done;
				}
			emit_literal:
				buf[outLen++] = (char)ch;
				goto next_char;
			}
		}
			if (len < specU.s.width && (specU.w[0] & 1u) == 0)
			{
				while (len < specU.s.width)
				{
					buf[outLen++] = (char)chSpace;
					specU.s.width--;
				}
			}
			memmove(buf + outLen, p, (size_t)len);
			outLen += len;
			while (len < specU.s.width)
			{
				buf[outLen++] = (char)chSpace;
				len++;
			}
		next_char:
			ch = *(const s8 *)(++fmt);
		} while (ch != '\0');
	}
done:
	buf[outLen] = '\0';
	return outLen;
}

#undef PSX_VA_START
#undef PSX_VA_POP
