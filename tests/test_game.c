
#include <assert.h>
#include <stdio.h>
#include "../include/neuromorph_contracts.h"

int main(void)
{
    NMRng rng;
    NMMessage message;

    // Test 1: No noise
    nm_rng_seed(&rng, 42);
    message = (NMMessage){{2, 1}};

    assert(nm_corrupt_message(&rng, &message, 0.0f));
    assert(message.symbol[0] == 2);
    assert(message.symbol[1] == 1);

    printf("Test 1 passed: p=0 preserves message\n");

    // Test 2: Maximum noise
    nm_rng_seed(&rng, 42);
    message = (NMMessage){{2, 1}};

    assert(nm_corrupt_message(&rng, &message, 1.0f));
    assert(message.symbol[0] != 2);
    assert(message.symbol[1] != 1);

    assert(message.symbol[0] < NM_VOCAB_SIZE);
    assert(message.symbol[1] < NM_VOCAB_SIZE);

    printf("Test 2 passed: p=1 changes both symbols\n");

    // Test 3: Invalid probability
    nm_rng_seed(&rng, 42);
    message = (NMMessage){{2, 1}};

    assert(!nm_corrupt_message(&rng, &message, -0.1f));
    assert(!nm_corrupt_message(&rng, &message, 1.1f));

    printf("Test 3 passed: Invalid probabilities rejected\n");

    // Test 4: Invalid message symbols
    message = (NMMessage){{4, 1}};

    assert(!nm_corrupt_message(&rng, &message, 0.1f));

    printf("Test 4 passed: Invalid symbols rejected\n");

    // Test 5: Invalid pointers
    message = (NMMessage){{2, 1}};

    assert(!nm_corrupt_message(NULL, &message, 0.1f));
    assert(!nm_corrupt_message(&rng, NULL, 0.1f));

    printf("Test 5 passed: Invalid pointers rejected\n");

    // Test 6: Statistical noise behavior
    nm_rng_seed(&rng, 42);

    int changed_first = 0;
    int changed_second = 0;
    const int trials = 100000;

    for (int i = 0; i < trials; i++)
    {
        message = (NMMessage){{2, 1}};

        assert(nm_corrupt_message(&rng, &message, 0.10f));

        if (message.symbol[0] != 2)
        {
            changed_first++;
        }

        if (message.symbol[1] != 1)
        {
            changed_second++;
        }
    }

    float rate_first = (float)changed_first / trials;
    float rate_second = (float)changed_second / trials;

    assert(rate_first > 0.09f && rate_first < 0.11f);
    assert(rate_second > 0.09f && rate_second < 0.11f);

    printf("Test 6 passed: Noise rates approximately 10%%\n");

    // Test 7: Invalid input preserves message and RNG
    nm_rng_seed(&rng, 42);
    message = (NMMessage){{2, 1}};

    uint64_t saved_state = rng.state;

    assert(!nm_corrupt_message(&rng, &message, -0.1f));
    assert(message.symbol[0] == 2);
    assert(message.symbol[1] == 1);
    assert(rng.state == saved_state);

    message = (NMMessage){{4, 1}};

    assert(!nm_corrupt_message(&rng, &message, 0.1f));
    assert(message.symbol[0] == 4);
    assert(message.symbol[1] == 1);
    assert(rng.state == saved_state);

    printf("Test 7 passed: Invalid inputs preserve state\n");

    // Test 8: Same seed produces identical corrupted messages
    NMRng rng1, rng2;

    nm_rng_seed(&rng1, 42);
    nm_rng_seed(&rng2, 42);

    for (int i = 0; i < 1000; i++)
    {
        NMMessage message1 = {{2, 1}};
        NMMessage message2 = {{2, 1}};

        assert(nm_corrupt_message(&rng1, &message1, 0.10f));
        assert(nm_corrupt_message(&rng2, &message2, 0.10f));

        assert(message1.symbol[0] == message2.symbol[0]);
        assert(message1.symbol[1] == message2.symbol[1]);
    }

    assert(rng1.state == rng2.state);

    printf("Test 8 passed: Noise is reproducible\n");


    printf("\nAll GAME-03 tests passed!\n");

    return 0;
}
