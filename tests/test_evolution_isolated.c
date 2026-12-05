#include <assert.h>
#include <stdio.h>
#include "neuromorph_contracts.h"

/* Controlled RNG used only by this test executable. */
static float random_values[2 * NM_GENOME_PARAMS];
static size_t random_count;
static size_t random_position;

float nm_rng_uniform(NMRng *rng)
{
    (void)rng;
    assert(random_position < random_count);
    return random_values[random_position++];
}

static void reset_random(void)
{
    random_count = 0;
    random_position = 0;
}

static void add_random(float value)
{
    assert(value >= 0.0f && value < 1.0f);
    assert(random_count < 2 * NM_GENOME_PARAMS);
    random_values[random_count++] = value;
}

/* Expectations for four controlled game calls. */
static const NMGenome *expected_speakers[4];
static const NMGenome *expected_listeners[4];
static const NMEpisode *expected_episodes[4];
static uint64_t expected_noise_states[4];
static size_t game_call;

NMGameResult nm_play_game(
    const NMGenome *speaker,
    const NMGenome *listener,
    const NMEpisode *episode,
    float channel_noise,
    NMRng *rng)
{
    static const bool outcomes[4] = {true, true, false, true};

    assert(game_call < 4);
    assert(speaker == expected_speakers[game_call]);
    assert(listener == expected_listeners[game_call]);
    assert(episode == expected_episodes[game_call]);
    assert(channel_noise == 0.1f);
    assert(rng->state == expected_noise_states[game_call]);

    NMGameResult result = {
        .chosen_index = 0,
        .correct = outcomes[game_call]
    };

    /* Simulate the game consuming randomness. */
    rng->state++;
    game_call++;

    return result;
}

static bool sample_should_fail;
static size_t sample_calls;

void nm_rng_seed(NMRng *rng, uint64_t seed)
{
    rng->state = seed;
}

bool nm_sample_episode(
    NMRng *rng,
    NMTargetSplit target_split,
    NMEpisode *output)
{
    assert(rng != NULL);
    assert(output != NULL);
    assert(target_split == NM_TARGET_TRAIN);

    sample_calls++;

    if (sample_should_fail)
    {
        return false;
    }

    output->candidates[0] = (NMConcept){0, 1};
    output->candidates[1] = (NMConcept){1, 2};
    output->candidates[2] = (NMConcept){2, 0};
    output->target_index = 0;
    rng->state++;

    return true;
}

/* Controlled integer generator for isolated tests only. */
uint32_t nm_rng_next_u32(NMRng *rng)
{
    rng->state++;
    return (uint32_t)rng->state;
}

/* Deterministic valid partner for isolated tests only. */
bool nm_sample_partner(
    NMRng *rng,
    NMTopology topology,
    uint8_t agent_index,
    uint8_t *partner_index)
{
    if (rng == NULL || partner_index == NULL ||
        agent_index >= NM_AGENTS ||
        (topology != NM_RESTRICTED && topology != NM_MIXED))
    {
        return false;
    }

    if (topology == NM_RESTRICTED)
    {
        uint8_t group_start = (uint8_t)((agent_index / 4) * 4);

        *partner_index = (uint8_t)(
            group_start + (agent_index - group_start + 1) % 4);
    }
    else
    {
        *partner_index = (uint8_t)((agent_index + 1) % NM_AGENTS);
    }

    rng->state++;
    return true;
}

#include "../src/evolution.c"

int main(void)
{
    NMRng rng = {0};
    NMGenome parent;
    NMGenome result;

    /* 1. Initialization: controlled values produce +/-0.125. */
    reset_random();

    for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
    {
        add_random((i % 2 == 0) ? 0.25f : 0.75f);
    }

    nm_initialize_genome(&result, &rng, 0.25f);

    for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
    {
        float expected = (i % 2 == 0) ? -0.125f : 0.125f;
        assert(result.gene[i] == expected);
    }

    printf("Initialization passed.\n");

    /* 2. Copying and independence. */
    nm_copy_genome(&parent, &result);
    nm_copy_genome(&result, &parent);

    for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
    {
        assert(result.gene[i] == parent.gene[i]);
    }

    result.gene[0] = 1.0f;
    assert(parent.gene[0] == -0.125f);

    printf("Copy passed.\n");

    /* 3. Rate 0: no genes change. */
    reset_random();

    for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
    {
        parent.gene[i] = 0.5f;
        add_random(0.5f);
    }

    nm_mutate_genome(&result, &parent, &rng, 0.0f, 0.25f);

    for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
    {
        assert(result.gene[i] == 0.5f);
        assert(parent.gene[i] == 0.5f);
    }

    printf("Zero-rate mutation passed.\n");

    /* 4. Rate 1: every gene receives a known +0.125 change. */
    reset_random();

    for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
    {
        add_random(0.0f);  /* Select this gene. */
        add_random(0.75f); /* Generate +0.125 with step 0.25. */
    }

    nm_mutate_genome(&result, &parent, &rng, 1.0f, 0.25f);

    for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
    {
        assert(result.gene[i] == 0.625f);
        assert(parent.gene[i] == 0.5f);
    }

    printf("Full-rate mutation passed.\n");

    /* 5. Deliberately exceed both boundaries. */
    reset_random();

    for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
    {
        parent.gene[i] = (i % 2 == 0) ? 3.0f : -3.0f;
        add_random(0.0f);
        add_random((i % 2 == 0) ? 0.75f : 0.25f);
    }

    nm_mutate_genome(&result, &parent, &rng, 1.0f, 0.25f);

    for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
    {
        float expected = (i % 2 == 0) ? 3.0f : -3.0f;
        assert(result.gene[i] == expected);
        assert(parent.gene[i] == expected);
    }

    printf("Both clamping boundaries passed.\n");

    /* 6. Selection: all winner positions and tie cases. */
    const float scores[][3] = {
        {0.9f, 0.5f, 0.6f},
        {0.4f, 0.8f, 0.6f},
        {0.4f, 0.6f, 0.8f},
        {0.9f, 0.5f, 0.9f},
        {0.3f, 0.7f, 0.7f},
        {0.5f, 0.5f, 0.5f}
    };
    const size_t expected_winners[] = {0, 1, 2, 0, 1, 0};

    NMGenome trials[3];

    for (size_t candidate = 0; candidate < 3; candidate++)
    {
        for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
        {
            trials[candidate].gene[i] = (float)candidate;
        }
    }

    for (size_t test = 0; test < 6; test++)
    {
        size_t winner = expected_winners[test];
        assert(nm_best_candidate(scores[test]) == winner);

        nm_select_genome(&result, trials, scores[test]);

        for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
        {
            assert(result.gene[i] == (float)winner);
        }
    }

    printf("Selection passed.\n");

    /* Fitness calculation tests. */
    assert(nm_fitness_from_wins(24, 16, 32) == 0.625f);
    assert(nm_fitness_from_wins(0, 0, 32) == 0.0f);
    assert(nm_fitness_from_wins(32, 32, 32) == 1.0f);
    assert(nm_fitness_from_wins(32, 0, 32) == 0.5f);
    assert(nm_fitness_from_wins(0, 32, 32) == 0.5f);

    printf("Fitness calculation passed.\n");

    /* Candidate evaluation test: two games per role. */
    NMPopulation snapshot = {0};
    NMGenome candidate = {0};

    NMEvaluationCase speaker_cases[2] = {0};
    NMEvaluationCase listener_cases[2] = {0};

    speaker_cases[0].partner_index = 1;
    speaker_cases[1].partner_index = 2;
    listener_cases[0].partner_index = 3;
    listener_cases[1].partner_index = 4;

    speaker_cases[0].noise_rng.state = 10;
    listener_cases[0].noise_rng.state = 20;
    speaker_cases[1].noise_rng.state = 30;
    listener_cases[1].noise_rng.state = 40;

    for (size_t i = 0; i < 2; i++)
    {
        size_t s = 2 * i;
        size_t l = s + 1;

        expected_speakers[s] = &candidate;
        expected_listeners[s] =
            &snapshot.agent[speaker_cases[i].partner_index].genome;
        expected_episodes[s] = &speaker_cases[i].episode;
        expected_noise_states[s] = speaker_cases[i].noise_rng.state;

        expected_speakers[l] =
            &snapshot.agent[listener_cases[i].partner_index].genome;
        expected_listeners[l] = &candidate;
        expected_episodes[l] = &listener_cases[i].episode;
        expected_noise_states[l] = listener_cases[i].noise_rng.state;
    }

    /* Repeat to verify that saved RNG states remain reusable. */
    for (size_t repeat = 0; repeat < 2; repeat++)
    {
        game_call = 0;

        float fitness = -1.0f;

        assert(nm_evaluate_candidate(
            &candidate, &snapshot,
            speaker_cases, listener_cases, 2, 0.1f,
            &fitness));

        assert(game_call == 4);
        assert(fitness == 0.75f);
    }

    assert(speaker_cases[0].noise_rng.state == 10);
    assert(listener_cases[0].noise_rng.state == 20);
    assert(speaker_cases[1].noise_rng.state == 30);
    assert(listener_cases[1].noise_rng.state == 40);

    printf("Candidate evaluation passed.\n");

    /* Partner eligibility tests. */
    assert(nm_partner_allowed(1, 3, NM_RESTRICTED));
    assert(nm_partner_allowed(4, 7, NM_RESTRICTED));
    assert(!nm_partner_allowed(3, 4, NM_RESTRICTED));

    assert(nm_partner_allowed(2, 6, NM_MIXED));
    assert(nm_partner_allowed(3, 4, NM_MIXED));

    assert(!nm_partner_allowed(2, 2, NM_MIXED));
    assert(!nm_partner_allowed(2, 2, NM_RESTRICTED));

    assert(!nm_partner_allowed(NM_AGENTS, 0, NM_MIXED));
    assert(!nm_partner_allowed(0, NM_AGENTS, NM_MIXED));
    assert(!nm_partner_allowed(0, 1, (NMTopology)99));

    printf("Partner eligibility passed.\n");

    NMEvaluationCase prepared = {0};
    NMRng episode_rng = {100};

    sample_calls = 0;
    sample_should_fail = false;

    /* Invalid arguments and forbidden partners must not sample. */
    assert(!nm_prepare_evaluation_case(
        NULL, 0, 1, NM_RESTRICTED, &episode_rng, 42));

    assert(!nm_prepare_evaluation_case(
        &prepared, 0, 1, NM_RESTRICTED, NULL, 42));

    assert(!nm_prepare_evaluation_case(
        &prepared, 0, 0, NM_MIXED, &episode_rng, 42));

    assert(!nm_prepare_evaluation_case(
        &prepared, 0, 4, NM_RESTRICTED, &episode_rng, 42));

    assert(sample_calls == 0);
    assert(episode_rng.state == 100);

    /* A sampling failure must be reported. */
    sample_should_fail = true;

    assert(!nm_prepare_evaluation_case(
        &prepared, 0, 1, NM_RESTRICTED, &episode_rng, 42));

    assert(sample_calls == 1);

    /* Successful preparation stores the episode, partner and seed. */
    sample_should_fail = false;

    assert(nm_prepare_evaluation_case(
        &prepared, 0, 1, NM_RESTRICTED, &episode_rng, 42));

    assert(sample_calls == 2);
    assert(prepared.partner_index == 1);
    assert(prepared.noise_rng.state == 42);
    assert(prepared.episode.target_index == 0);

    for (size_t i = 0; i < NM_CANDIDATES; i++)
    {
        assert(prepared.episode.candidates[i].color == i);
        assert(prepared.episode.candidates[i].shape == (i + 1) % 3);
    }

    printf("Evaluation-case preparation passed.\n");

    printf("All isolated tests passed!\n");

    return 0;
}