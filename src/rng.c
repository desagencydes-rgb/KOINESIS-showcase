#include "neuromorph_contracts.h"

void nm_rng_seed(NMRng *rng, uint64_t seed)
{
    rng->state = seed;

}

uint32_t nm_rng_next_u32(NMRng *rng)
{
    uint64_t z =
        (rng->state += UINT64_C(0x9E3779B97F4A7C15));

    z = (z ^ (z >> 30)) * UINT64_C(0xBF58476D1CE4E5B9);
    z = (z ^ (z >> 27)) * UINT64_C(0x94D049BB133111EB);
    z ^= z >> 31;

    return (uint32_t)(z >> 32);
}

float nm_rng_uniform(NMRng *rng)
{
    return (nm_rng_next_u32(rng) >> 8) / 16777216.0f;
}

bool nm_rng_bounded(NMRng *rng, uint32_t bound, uint32_t *out)
{
    if (rng == NULL || out == NULL || bound == 0)
    {
        return false;
    }

    uint32_t threshold = (uint32_t)(-bound) % bound;
    uint32_t r;

    do
    {
        r = nm_rng_next_u32(rng);
    }
    while (r < threshold);

    *out = r % bound;
    return true;
}