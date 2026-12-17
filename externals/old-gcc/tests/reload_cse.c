extern void sink4(int a, int b, int c, int d);
extern volatile int mmio;

void reload_cse_dup_args(int a, int b)
{
	sink4(a, b, 7, 7);
}

int reload_cse_effects(int x)
{
	int v = mmio;
	sink4(v, x, 0, 0);
	mmio = v + 1;
	return v;
}
