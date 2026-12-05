
#include <assert.h>
#include <stdio.h>
#include "../include/neuromorph_contracts.h"

int main(void)
{
    NMRng rng;
    uint8_t partner;

    // Test 1: Restricted topology
    nm_rng_seed(&rng, 42);

    for (uint32_t agent = 0; agent < NM_AGENTS; agent++)
    {
        for (int n = 0; n < 1000; n++)
        {
            assert(nm_sample_partner(&rng, NM_RESTRICTED,
                                     (uint8_t)agent, &partner));

            assert(partner != agent);
            assert(partner < NM_AGENTS);
            assert(partner / 4u == agent / 4u);
        }
    }

    printf("Test 1 passed: Restricted topology\n");

    // Test 2: Mixed topology
    nm_rng_seed(&rng, 42);

    for (uint32_t agent = 0; agent < NM_AGENTS; agent++)
    {
        for (int n = 0; n < 1000; n++)
        {
            assert(nm_sample_partner(&rng, NM_MIXED,
                                     (uint8_t)agent, &partner));

            assert(partner != agent);
            assert(partner < NM_AGENTS);
        }
    }

    printf("Test 2 passed: Mixed topology\n");

    // Test 3: Invalid arguments preserve state
    nm_rng_seed(&rng, 42);
    partner = 99;

    uint64_t saved_state = rng.state;

    assert(!nm_sample_partner(NULL, NM_MIXED, 0, &partner));
    assert(!nm_sample_partner(&rng, NM_MIXED, 0, NULL));
    assert(!nm_sample_partner(&rng, NM_MIXED, 8, &partner));
    assert(!nm_sample_partner(&rng, (NMTopology)99, 0, &partner));

    assert(partner == 99);
    assert(rng.state == saved_state);

    printf("Test 3 passed: Invalid arguments preserve state\n");

    // Test 4: Partner selection distribution
    nm_rng_seed(&rng, 123);

    int counts[NM_AGENTS] = {0};

    for (int n = 0; n < 70000; n++)
    {
        assert(nm_sample_partner(&rng, NM_MIXED, 0, &partner));
        counts[partner]++;
    }

    assert(counts[0] == 0);

    for (uint32_t i = 1; i < NM_AGENTS; i++)
    {
        assert(counts[i] > 9500);
        assert(counts[i] < 10500);
    }

    printf("Test 4 passed: Partner selection reasonably uniform\n");

    // Test 5: Restricted partner distribution
    nm_rng_seed(&rng, 123);

    int restricted_counts[NM_AGENTS] = {0};

    for (int n = 0; n < 30000; n++)
    {
        assert(nm_sample_partner(
            &rng, NM_RESTRICTED, 0, &partner));

        restricted_counts[partner]++;
    }

    assert(restricted_counts[0] == 0);

    for (uint32_t i = 1; i < 4; i++)
    {
        assert(restricted_counts[i] > 9500);
        assert(restricted_counts[i] < 10500);
    }

    for (uint32_t i = 4; i < NM_AGENTS; i++)
    {
        assert(restricted_counts[i] == 0);
    }

    printf("Test 5 passed: Restricted partners reasonably uniform\n");

    // Test 6: Same seed produces identical partner selections
    NMRng rng1, rng2;
    uint8_t partner1, partner2;

    nm_rng_seed(&rng1, 42);
    nm_rng_seed(&rng2, 42);

    for (int n = 0; n < 1000; n++)
    {
        assert(nm_sample_partner(
            &rng1, NM_MIXED, 3, &partner1));

        assert(nm_sample_partner(
            &rng2, NM_MIXED, 3, &partner2));

        assert(partner1 == partner2);
    }

    assert(rng1.state == rng2.state);

    printf("Test 6 passed: Partner selection reproducible\n");

    printf("\nAll partner selection tests passed!\n");

    return 0;
}
