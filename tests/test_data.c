
#include <stdio.h>
#include <assert.h>
#include "../include/neuromorph_contracts.h"

int main(void)
{
    int training = 0;
    int heldout = 0;

    // Test 1: Check the 9 concepts
    for (int color = 0; color < 3; color++)
    {
        for (int shape = 0; shape < 3; shape++)
        {
            NMConcept concept = {color, shape};

            if (nm_is_training_concept(concept))
                training++;
            else
                heldout++;
        }
    }

    assert(training == 6);
    assert(heldout == 3);

    printf("Test 1 passed: 6 training, 3 held-out\n");

    // Test 2: Check one-hot encoding
    NMConcept concept = {1, 2};
    float output[6];

    nm_encode_concept(concept, output);

    float expected[6] = {0, 1, 0, 0, 0, 1};

    for (int i = 0; i < 6; i++)
    {
        assert(output[i] == expected[i]);
    }
    for (uint32_t color = 0; color < NM_COLORS; color++)
    {
        for (uint32_t shape = 0; shape < NM_SHAPES; shape++)
        {
            NMConcept c = {(uint8_t)color, (uint8_t)shape};
            float encoded[6];

            nm_encode_concept(c, encoded);

            for (uint32_t i = 0; i < 3; i++)
            {
                assert(encoded[i] == (i == color ? 1.0f : 0.0f));
                assert(encoded[3 + i] == (i == shape ? 1.0f : 0.0f));
            }
        }
    }

    printf("Test 2 passed: One-hot encoding correct\n");

    // Test 3: Check invalid concept
    NMConcept invalid = {3, 1};

    assert(nm_is_training_concept(invalid) == false);

    printf("Test 3 passed: Invalid concept rejected\n");

    printf("\nAll GAME-01 tests passed!\n");

    // GAME-02: Episode generation tests

    NMRng rng;
    NMEpisode episode;

    nm_rng_seed(&rng, 42);

    int target_positions[3] = {0, 0, 0};

    // Test 4: Generate 1000 training episodes
    for (int n = 0; n < 1000; n++)
    {
        assert(nm_sample_episode(&rng, NM_TARGET_TRAIN, &episode));

        // Target index must be valid
        assert(episode.target_index < NM_CANDIDATES);

        target_positions[episode.target_index]++;

        // All candidates must belong to training
        for (int i = 0; i < 3; i++)
        {
            assert(nm_is_training_concept(episode.candidates[i]));

            // No duplicate candidates
            for (int j = i + 1; j < 3; j++)
            {
                assert(
                    episode.candidates[i].color != episode.candidates[j].color ||
                    episode.candidates[i].shape != episode.candidates[j].shape);
            }
        }
    }

    printf("Test 4 passed: Training episodes valid\n");

    // Test 5: Check target position distribution
    for (int i = 0; i < 3; i++)
    {
        assert(target_positions[i] > 250);
        assert(target_positions[i] < 420);
    }

    printf("Test 5 passed: Target positions reasonably balanced\n");

    // Test 6: Held-out episodes
    for (int n = 0; n < 1000; n++)
    {
        assert(nm_sample_episode(&rng, NM_TARGET_HELDOUT, &episode));

        assert(episode.target_index < NM_CANDIDATES);

        NMConcept target = episode.candidates[episode.target_index];

        // Target must be held-out
        assert(target.color < NM_COLORS);
        assert(target.shape < NM_SHAPES);
        assert(target.color == target.shape);

        // All candidates must be valid and distinct
        for (int i = 0; i < 3; i++)
        {
            NMConcept c = episode.candidates[i];

            assert(c.color < NM_COLORS);
            assert(c.shape < NM_SHAPES);

            for (int j = i + 1; j < 3; j++)
            {
                assert(
                    c.color != episode.candidates[j].color ||
                    c.shape != episode.candidates[j].shape);
            }
        }
    }

    printf("Test 6 passed: Held-out episodes valid\n");

    // Test 7: ALL split episodes
    for (int n = 0; n < 1000; n++)
    {
        assert(nm_sample_episode(&rng, NM_TARGET_ALL, &episode));

        assert(episode.target_index < NM_CANDIDATES);

        for (int i = 0; i < 3; i++)
        {
            NMConcept c = episode.candidates[i];

            assert(c.color < NM_COLORS);
            assert(c.shape < NM_SHAPES);

            for (int j = i + 1; j < 3; j++)
            {
                assert(
                    c.color != episode.candidates[j].color ||
                    c.shape != episode.candidates[j].shape);
            }
        }
    }

    printf("Test 7 passed: ALL split episodes valid\n");

    // Test 8: Invalid arguments
    assert(!nm_sample_episode(NULL, NM_TARGET_TRAIN, &episode));
    assert(!nm_sample_episode(&rng, NM_TARGET_TRAIN, NULL));
    assert(!nm_sample_episode(&rng, (NMTargetSplit)99, &episode));

    printf("Test 8 passed: Invalid arguments rejected\n");
    // Test 9: Same seed produces identical episodes
    NMRng rng1, rng2;
    NMEpisode episode1, episode2;

    nm_rng_seed(&rng1, 42);
    nm_rng_seed(&rng2, 42);

    for (int n = 0; n < 1000; n++)
    {
        assert(nm_sample_episode(&rng1, NM_TARGET_TRAIN, &episode1));
        assert(nm_sample_episode(&rng2, NM_TARGET_TRAIN, &episode2));

        assert(episode1.target_index == episode2.target_index);

        for (uint32_t i = 0; i < NM_CANDIDATES; i++)
        {
            assert(episode1.candidates[i].color ==
                   episode2.candidates[i].color);

            assert(episode1.candidates[i].shape ==
                   episode2.candidates[i].shape);
        }
    }

    printf("Test 9 passed: Episode generation is reproducible\n");

    printf("\nAll GAME-02 tests passed!\n");

    return 0;
}
