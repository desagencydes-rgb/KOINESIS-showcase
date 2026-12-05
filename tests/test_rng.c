#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "neuromorph_contracts.h"

int main(void)
{
    NMRng a;
    NMRng b;

    /* 1. Store seeds unchanged, including zero. */
    nm_rng_seed(&a, 42);
    assert(a.state == 42);

    nm_rng_seed(&a, 0);
    assert(a.state == 0);

    /* Known SplitMix64 output: checks algorithm, not just repeatability. */
    assert(nm_rng_next_u32(&a) == UINT32_C(0xE220A839));
    assert(a.state == UINT64_C(0x9E3779B97F4A7C15));

    printf("Seed and known-output tests passed.\n");

    /* 2. Same seed produces the same sequence. */
    nm_rng_seed(&a, 123);
    nm_rng_seed(&b, 123);

    for (size_t i = 0; i < 10000; i++)
    {
        assert(nm_rng_next_u32(&a) == nm_rng_next_u32(&b));
    }

    printf("Repeatability passed.\n");

    /* 3. Uniform draws follow the required conversion and range. */
    nm_rng_seed(&a, 42);
    nm_rng_seed(&b, 42);

    for (size_t i = 0; i < 10000; i++)
    {
        float value = nm_rng_uniform(&a);
        float expected =
            (nm_rng_next_u32(&b) >> 8) / 16777216.0f;

        assert(isfinite(value));
        assert(value >= 0.0f);
        assert(value < 1.0f);
        assert(value == expected);
    }

    printf("Uniform draws passed.\n");

    /* 4. Invalid bounded calls preserve output and RNG state. */
    nm_rng_seed(&a, 99);
    uint32_t output = 777;
    uint64_t saved_state = a.state;

    assert(!nm_rng_bounded(NULL, 3, &output));
    assert(output == 777);

    assert(!nm_rng_bounded(&a, 0, &output));
    assert(output == 777);
    assert(a.state == saved_state);

    assert(!nm_rng_bounded(&a, 3, NULL));
    assert(a.state == saved_state);

    printf("Invalid-input handling passed.\n");

    /* 5. All successful results remain within their bounds. */
    const uint32_t bounds[] = {
        1, 3, 7, 8, UINT32_C(2147483649), UINT32_MAX
    };

    nm_rng_seed(&a, 42);

    for (size_t j = 0; j < sizeof(bounds) / sizeof(bounds[0]); j++)
    {
        for (size_t i = 0; i < 10000; i++)
        {
            assert(nm_rng_bounded(&a, bounds[j], &output));
            assert(output < bounds[j]);
        }
    }

    printf("Bounded ranges passed.\n");

    /* 6. Bound 1 returns zero but still advances the RNG. */
    nm_rng_seed(&a, 0);
    assert(nm_rng_bounded(&a, 1, &output));
    assert(output == 0);
    assert(a.state == UINT64_C(0x9E3779B97F4A7C15));

    printf("Bound-one behavior passed.\n");

    /* 7. Force rejection before accepting a bounded draw. */
    nm_rng_seed(&a, 0);
    nm_rng_seed(&b, 0);

    /* Skip the first draw in both generators. */
    (void)nm_rng_next_u32(&a);
    (void)nm_rng_next_u32(&b);

    uint32_t rejected1 = nm_rng_next_u32(&b);
    uint32_t rejected2 = nm_rng_next_u32(&b);
    uint32_t accepted = nm_rng_next_u32(&b);

    uint32_t bound = UINT32_C(2147483649);
    uint32_t threshold = (uint32_t)(-bound) % bound;

    assert(rejected1 < threshold);
    assert(rejected2 < threshold);
    assert(accepted >= threshold);

    assert(nm_rng_bounded(&a, bound, &output));
    assert(output == accepted % bound);
    assert(a.state == b.state);

    printf("Rejection sampling passed.\n");
    printf("All RNG tests passed!\n");

    return 0;
}