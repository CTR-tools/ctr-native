char short_str[8] = "camera";
const char const_short_str[4] = "DCH";
unsigned char byte_arr[8] = {0, 1, 2, 3, 4, 5, 6, 7};
int small_scalar = 5;
char long_str[12] = "lensflare";

int use_strings(int i)
{
    return short_str[i] + const_short_str[i] + byte_arr[i] + small_scalar + long_str[i];
}
