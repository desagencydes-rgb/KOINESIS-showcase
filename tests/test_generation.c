#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/evolution_internal.h"

#define TEST_GAMES 2u
#define CASES_PER_AGENT (2u * TEST_GAMES)
#define CALLS_PER_AGENT (3u * CASES_PER_AGENT)

static NMPopulation original;
static NMPopulation expected_winners;
static NMPopulation *live_population;

static size_t game_calls;
static size_t partner_calls;
static size_t episode_calls;

static bool all_ties;
static size_t invalid_game_at;
static size_t failed_episode_at;

static uint8_t partners[NM_AGENTS][CASES_PER_AGENT];
static NMEpisode saved_episodes[CASES_PER_AGENT];
static uint64_t saved_noise[CASES_PER_AGENT];

static void assert_same_population(
    const NMPopulation *a, const NMPopulation *b)
{
    for (size_t i = 0; i < NM_AGENTS; i++)
    {
        assert(a->agent[i].id == b->agent[i].id);

        for (size_t j = 0; j < NM_GENOME_PARAMS; j++)
        {
            assert(a->agent[i].genome.gene[j] ==
                   b->agent[i].genome.gene[j]);
        }
    }
}

/* Controlled partner sampler: not Hiba's production implementation. */
bool nm_sample_partner(
    NMRng *rng, NMTopology topology,
    uint8_t agent_index, uint8_t *partner_index)
{
    uint8_t choices[7];
    uint32_t count = 0;

    assert(agent_index < NM_AGENTS);

    for (uint8_t i = 0; i < NM_AGENTS; i++)
    {
        if (i != agent_index &&
            (topology == NM_MIXED || i / 4 == agent_index / 4))
        {
            choices[count++] = i;
        }
    }

    uint32_t index;
    assert(nm_rng_bounded(rng, count, &index));

    *partner_index = choices[index];
    partners[agent_index][partner_calls % CASES_PER_AGENT] =
        *partner_index;

    partner_calls++;
    return true;
}

/* Controlled training episodes. */
bool nm_sample_episode(
    NMRng *rng, NMTargetSplit split, NMEpisode *output)
{
    assert(split == NM_TARGET_TRAIN);

    if (episode_calls++ == failed_episode_at)
    {
        return false;
    }

    output->candidates[0] = (NMConcept){0, 1};
    output->candidates[1] = (NMConcept){1, 2};
    output->candidates[2] = (NMConcept){2, 0};

    uint32_t target;
    assert(nm_rng_bounded(rng, NM_CANDIDATES, &target));
    output->target_index = (uint8_t)target;

    return true;
}

/* Controlled outcomes; also inspect how evolution calls the game. */
NMGameResult nm_play_game(
    const NMGenome *speaker,
    const NMGenome *listener,
    const NMEpisode *episode,
    float channel_noise,
    NMRng *rng)
{
    size_t call = game_calls++;
    size_t agent = call / CALLS_PER_AGENT;
    size_t trial = (call / CASES_PER_AGENT) % 3;
    size_t position = call % CASES_PER_AGENT;

    assert(agent < NM_AGENTS);
    assert(channel_noise == 0.1f);

    /* No population update may occur during evaluation. */
    assert_same_population(live_population, &original);

    const NMGenome *partner =
        (position % 2 == 0) ? listener : speaker;

    const NMGenome *candidate =
        (position % 2 == 0) ? speaker : listener;

    const NMGenome *expected_partner =
        &original.agent[partners[agent][position]].genome;

    assert(memcmp(partner, expected_partner, sizeof(*partner)) == 0);

    /* All three trials must reuse episodes and initial noise states. */
    if (trial == 0)
    {
        saved_episodes[position] = *episode;
        saved_noise[position] = rng->state;
    }
    else
    {
        assert(rng->state == saved_noise[position]);
        assert(episode->target_index ==
               saved_episodes[position].target_index);

        for (size_t i = 0; i < NM_CANDIDATES; i++)
        {
            assert(episode->candidates[i].color ==
                   saved_episodes[position].candidates[i].color);

            assert(episode->candidates[i].shape ==
                   saved_episodes[position].candidates[i].shape);
        }
    }

    if (trial == 1 && position == 0)
    {
        expected_winners.agent[agent].genome = *candidate;
    }

    /* Simulate consumption of the local noise state. */
    (void)nm_rng_next_u32(rng);

    if (call == invalid_game_at)
    {
        return (NMGameResult){NM_CANDIDATES, false};
    }

    /* Child 1 wins every game, unless testing parent tie preference. */
    bool correct = !all_ties && trial == 1;

    uint8_t chosen = correct
        ? episode->target_index
        : (uint8_t)((episode->target_index + 1) % NM_CANDIDATES);

    return (NMGameResult){chosen, correct};
}

static void reset_test(NMPopulation *population)
{
    *population = original;
    expected_winners = original;
    live_population = population;

    game_calls = 0;
    partner_calls = 0;
    episode_calls = 0;

    all_ties = false;
    invalid_game_at = SIZE_MAX;
    failed_episode_at = SIZE_MAX;
}

static NMEvolutionStreams fresh_streams(void)
{
    NMRng master;
    NMEvolutionStreams streams;

    nm_rng_seed(&master, 42);
    nm_seed_evolution_streams(&streams, &master);

    return streams;
}

int main(void)
{
    NMEvolutionStreams streams = fresh_streams();

    assert(nm_initialize_population(&original, &streams, 0.1f));

    NMConfig config = {
        .topology = NM_MIXED,
        .train_noise = 0.1f,
        .seed = 42,
        .generations = 1,
        .evaluation_games_per_role = TEST_GAMES
    };

    NMPopulation population;
    NMPopulation first_result;

    /* Both topologies; repeat each run with identical streams. */
    for (size_t topology = 0; topology < 2; topology++)
    {
        config.topology = (NMTopology)topology;

        for (size_t repeat = 0; repeat < 2; repeat++)
        {
            reset_test(&population);
            streams = fresh_streams();

            assert(nm_evolve_generation_with_streams(
                &population, &config, &streams));

            assert(game_calls == NM_AGENTS * CALLS_PER_AGENT);
            assert(partner_calls == NM_AGENTS * CASES_PER_AGENT);
            assert(episode_calls == NM_AGENTS * CASES_PER_AGENT);

            assert_same_population(&population, &expected_winners);

            if (repeat == 0)
            {
                first_result = population;
            }
            else
            {
                assert_same_population(&population, &first_result);
            }
        }
    }

    printf("Generation fairness, winners and repeatability passed.\n");

    /* All equal scores must retain every parent. */
    reset_test(&population);
    streams = fresh_streams();
    all_ties = true;

    assert(nm_evolve_generation_with_streams(
        &population, &config, &streams));

    assert_same_population(&population, &original);
    printf("Parent tie preference passed.\n");

    /* Failure after earlier agents were evaluated: no partial update. */
    reset_test(&population);
    streams = fresh_streams();
    invalid_game_at = CALLS_PER_AGENT + 1;

    assert(!nm_evolve_generation_with_streams(
        &population, &config, &streams));

    assert_same_population(&population, &original);
    printf("Invalid game preserves population.\n");

    reset_test(&population);
    streams = fresh_streams();
    failed_episode_at = CASES_PER_AGENT + 1;

    assert(!nm_evolve_generation_with_streams(
        &population, &config, &streams));

    assert_same_population(&population, &original);
    printf("Episode failure preserves population.\n");

    /* Public wrapper must also perform a valid generation. */
    reset_test(&population);
    NMRng master;
    nm_rng_seed(&master, 42);

    assert(nm_evolve_generation(&population, &config, &master));
    assert_same_population(&population, &expected_winners);

    printf("Public wrapper passed.\n");
    printf("All generation tests passed!\n");

    return 0;
}