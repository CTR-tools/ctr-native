/* Standard ECMA-130 / CD-ROM XA Mode 2 raw 2352-byte sector encoder. */

#include <stddef.h>
#include <string.h>

static unsigned int edc_lut[256];
static unsigned char ecc_f_lut[256];
static unsigned char ecc_b_lut[256];
static int tables_initialized = 0;

static void cdxa_init_tables(void)
{
	unsigned int i;
	unsigned int j;

	if (tables_initialized)
	{
		return;
	}
	for (i = 0; i < 256u; i++)
	{
		unsigned int edc = i;
		unsigned int f;

		for (j = 0; j < 8u; j++)
		{
			edc = (edc >> 1) ^ ((edc & 1u) ? 0xd8018001u : 0u);
		}
		edc_lut[i] = edc;

		f = (i << 1) ^ ((i & 0x80u) ? 0x11du : 0u);
		ecc_f_lut[i] = (unsigned char)f;
		ecc_b_lut[(i ^ f) & 0xffu] = (unsigned char)i;
	}
	tables_initialized = 1;
}

static unsigned char to_bcd(unsigned int value)
{
	return (unsigned char)(((value / 10u) << 4) | (value % 10u));
}

static void write_sync_and_header(unsigned char *sec, unsigned int lba)
{
	unsigned int frames = lba + 150u;
	unsigned int minutes = frames / (75u * 60u);
	unsigned int seconds = (frames / 75u) % 60u;
	unsigned int sector = frames % 75u;

	sec[0] = 0x00u;
	memset(sec + 1, 0xff, 10);
	sec[11] = 0x00u;
	sec[12] = to_bcd(minutes);
	sec[13] = to_bcd(seconds);
	sec[14] = to_bcd(sector);
	sec[15] = 0x02u;
}

static void compute_ecc_block(const unsigned char *src, unsigned int major_count, unsigned int minor_count, unsigned int major_mult, unsigned int minor_inc,
                              unsigned char *dst)
{
	unsigned int size = major_count * minor_count;
	unsigned int major;

	for (major = 0; major < major_count; major++)
	{
		unsigned int index = (major >> 1) * major_mult + (major & 1u);
		unsigned char ecc_a = 0u;
		unsigned char ecc_b = 0u;
		unsigned int minor;

		for (minor = 0; minor < minor_count; minor++)
		{
			unsigned char temp = src[index];

			index += minor_inc;
			if (index >= size)
			{
				index -= size;
			}
			ecc_a ^= temp;
			ecc_b ^= temp;
			ecc_a = ecc_f_lut[ecc_a];
		}
		ecc_a = ecc_b_lut[ecc_f_lut[ecc_a] ^ ecc_b];
		dst[major] = ecc_a;
		dst[major + major_count] = (unsigned char)(ecc_a ^ ecc_b);
	}
}

void cdxa_encode_m2f1_batch(unsigned int start_lba, unsigned int count, const unsigned char *subheaders4, const unsigned char *user_data,
                            unsigned char *out_raw)
{
	unsigned int i;
	unsigned char ecc_in[2236];

	cdxa_init_tables();
	ecc_in[0] = 0u;
	ecc_in[1] = 0u;
	ecc_in[2] = 0u;
	ecc_in[3] = 0u;

	for (i = 0; i < count; i++)
	{
		unsigned char *sec = out_raw + ((size_t)i * 2352u);
		const unsigned char *sub = subheaders4 + ((size_t)i * 4u);
		const unsigned char *usr = user_data + ((size_t)i * 2048u);
		unsigned int edc = 0u;
		unsigned int k;

		write_sync_and_header(sec, start_lba + i);
		memcpy(sec + 16, sub, 4);
		memcpy(sec + 20, sub, 4);
		memcpy(sec + 24, usr, 2048);

		for (k = 16u; k < 2072u; k++)
		{
			edc = (edc >> 8) ^ edc_lut[(edc ^ sec[k]) & 0xffu];
		}
		sec[2072] = (unsigned char)(edc & 0xffu);
		sec[2073] = (unsigned char)((edc >> 8) & 0xffu);
		sec[2074] = (unsigned char)((edc >> 16) & 0xffu);
		sec[2075] = (unsigned char)((edc >> 24) & 0xffu);

		memcpy(ecc_in + 4, sec + 16, 2060);
		compute_ecc_block(ecc_in, 86u, 24u, 2u, 86u, sec + 2076);
		memcpy(ecc_in + 2064, sec + 2076, 172);
		compute_ecc_block(ecc_in, 52u, 43u, 86u, 88u, sec + 2248);
	}
}

void cdxa_wrap_2336_batch(unsigned int start_lba, unsigned int count, const unsigned char *raw_2336, unsigned char *out_raw)
{
	unsigned int i;

	for (i = 0; i < count; i++)
	{
		unsigned char *sec = out_raw + ((size_t)i * 2352u);
		const unsigned char *src = raw_2336 + ((size_t)i * 2336u);

		write_sync_and_header(sec, start_lba + i);
		memcpy(sec + 16, src, 2336);
	}
}
