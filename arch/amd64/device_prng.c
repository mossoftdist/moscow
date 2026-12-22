/* Build a private kernel instance of the USSR standard XRP generator. */
#include "../../../prng64_xrp32.c"

__attribute__((section(".text.entry")))
uint64_t device_prng(unsigned initialize, uint64_t seed)
{
    if (initialize)
        seed_xrp32(seed);
    else
        return prng64_xrp32();
    return 0;
}
