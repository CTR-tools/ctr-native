struct Pair
{
    int a;
    int b;
};

int pub_init = 7;
int pub_zero = 0;
int pub_uninit;
static int stat_init = 11;
static int stat_uninit;
const int pub_ro_small = 9;
const int pub_ro_big[4] = {1, 2, 3, 4};
int pub_big_init[4] = {5, 6, 7, 8};
int pub_big_uninit[4];
struct Pair pub_pair_init = {10, 20};
struct Pair pub_pair_uninit;
const struct Pair pub_pair_ro = {30, 40};
int pub_custom __attribute__((section(".custom.keep"))) = 42;

int fn_a(int x)
{
    static int local_state;
    local_state += x + pub_init + stat_init + pub_ro_small + pub_pair_init.a;
    return local_state + pub_ro_big[0] + pub_big_init[0] + pub_pair_ro.b + pub_custom;
}

int fn_b(int x)
{
    static int local_state;
    local_state += x + pub_zero + pub_uninit + stat_uninit + pub_big_uninit[0] + pub_pair_uninit.a;
    return local_state;
}
