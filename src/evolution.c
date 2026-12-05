#include "neuromorph_contracts.h"
#include <stdlib.h>
#include "evolution_internal.h"

typedef struct
{
    NMEpisode episode;
    size_t partner_index;
    NMRng noise_rng;
} NMEvaluationCase;

void nm_copy_genome(NMGenome *dst, const NMGenome *src)
{
    for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
    {
        dst->gene[i] = src->gene[i];
    }
}

void nm_mutate_genome(NMGenome *dst, const NMGenome *src,
                      NMRng *rng, float mutation_rate,
                      float mutation_step)
{
    nm_copy_genome(dst, src);

    for (size_t i = 0; i<NM_GENOME_PARAMS; i++){
        if (nm_rng_uniform(rng) < mutation_rate)
        {
            float change = (2.0f * nm_rng_uniform(rng) - 1.0f) * mutation_step;
            dst->gene[i] += change;

            if (dst->gene[i] > 3.0f ){
                dst->gene[i] = 3.0f;
            }
            else if (dst->gene[i] < -3.0f)
            {
                dst->gene[i] = -3.0f;
            }

        }
    }
}

static size_t nm_best_candidate(const float fitness[3])
{
    size_t best = 0;

    for (size_t i=1; i<3; i++){
        if (fitness[i] > fitness[best]){
            best = i;
        }
    }

    return best;
}


static void nm_initialize_genome(NMGenome *genome,
                                 NMRng *rng,
                                 float scale)
{
    for (size_t i = 0; i <NM_GENOME_PARAMS; i++){
        genome->gene[i] = (2.0f * nm_rng_uniform(rng) - 1.0f) * scale;
    }

}

bool nm_initialize_population(
    NMPopulation *population,
    NMEvolutionStreams *streams,
    float scale)
{
    if (population == NULL || streams == NULL ||
        !(scale > 0.0f && scale <= 3.0f))
    {
        return false;
    }

    for (size_t i = 0; i < NM_AGENTS; i++)
    {
        population->agent[i].id = (uint32_t)i;

        nm_initialize_genome(&population->agent[i].genome, &streams->initialization, scale);
    }

    return true;
}

static void nm_select_genome(NMGenome *dst,
                              const NMGenome trials[3],
                              const float fitness[3])
{
    size_t best = nm_best_candidate(fitness);

    nm_copy_genome(dst, &trials[best]);
}

static float nm_fitness_from_wins(size_t speaker_wins,
                                  size_t listener_wins,
                                  size_t games_per_role)
{
    float speaker_accuracy = (float)speaker_wins / games_per_role;
    float listener_accuracy = (float)listener_wins / games_per_role;
    return 0.5f * speaker_accuracy + 0.5f * listener_accuracy;
}

static bool nm_evaluate_candidate(
    const NMGenome *candidate,
    const NMPopulation *snapshot,
    const NMEvaluationCase speaker_cases[],
    const NMEvaluationCase listener_cases[],
    size_t games_per_role,
    float channel_noise,
    float *fitness_out)
{
    if (fitness_out == NULL || games_per_role == 0)
    {
        return false;
    }

    size_t speaker_wins = 0;
    size_t listener_wins = 0;

    for (size_t i = 0; i < games_per_role ; i++){
        const NMEvaluationCase *speaker_case = &speaker_cases[i];
        NMRng speaker_rng = speaker_case->noise_rng;

        NMGameResult speaker_result = nm_play_game(
            candidate,
            &snapshot->agent[speaker_case->partner_index].genome,
            &speaker_case->episode,
            channel_noise,
            &speaker_rng);

        if (speaker_result.chosen_index >= NM_CANDIDATES)
        {
            return false;
        }

        if (speaker_result.correct){
            speaker_wins++;
        }

        const NMEvaluationCase *listener_case = &listener_cases[i];
        NMRng listener_rng = listener_case->noise_rng;

        NMGameResult listener_result = nm_play_game(&snapshot->agent[listener_case->partner_index].genome,
            candidate,
            &listener_case->episode,
            channel_noise,
            &listener_rng);

        if (listener_result.chosen_index >= NM_CANDIDATES)
        {
            return false;
        }

        if (listener_result.correct){
            listener_wins++;
        }
    }

    *fitness_out = nm_fitness_from_wins(
        speaker_wins, listener_wins, games_per_role);

    return true;
}

static bool nm_partner_allowed(size_t agent_index,
                                size_t partner_index,
                                NMTopology topology)
{
    if (agent_index >= NM_AGENTS || partner_index >= NM_AGENTS)
    {
        return false;
    }

    if (agent_index == partner_index)
    {
        return false;
    }

    if (topology == NM_MIXED)
    {
        return true;
    }

    if (topology == NM_RESTRICTED)
    {
        return (agent_index / 4) == (partner_index / 4);
    }

    return false;
}

static bool nm_prepare_evaluation_case(
    NMEvaluationCase *output,
    size_t agent_index,
    size_t partner_index,
    NMTopology topology,
    NMRng *episode_rng,
    uint64_t noise_seed)
{
    if (output == NULL || episode_rng == NULL)
    {
        return false;
    }

    if (!nm_partner_allowed(agent_index, partner_index, topology))
    {
        return false;
    }

    if (!nm_sample_episode(
            episode_rng, NM_TARGET_TRAIN, &output->episode))
    {
        return false;
    }

    output->partner_index = partner_index;
    nm_rng_seed(&output->noise_rng, noise_seed);

    return true;
}

bool nm_evolve_generation_with_streams(
        NMPopulation *population,
        const NMConfig *config,
        NMEvolutionStreams *streams)
{
    if (population == NULL || config == NULL || streams == NULL)
    {
        return false;
    }

    if (config->evaluation_games_per_role == 0 ||
        (config->topology != NM_RESTRICTED &&
        config->topology != NM_MIXED) ||
        !(config->train_noise >= 0.0f && config->train_noise <= 1.0f))
    {
        return false;
    }

    NMPopulation snapshot = *population;

    NMPopulation next_population = snapshot;

    size_t games = config->evaluation_games_per_role;

    if (games > SIZE_MAX / sizeof(NMEvaluationCase))
    {
        return false;
    }

    NMEvaluationCase *speaker_cases =
        malloc(games * sizeof(*speaker_cases));

    NMEvaluationCase *listener_cases =
        malloc(games * sizeof(*listener_cases));

    if (speaker_cases == NULL || listener_cases == NULL)
    {
        free(speaker_cases);
        free(listener_cases);
        return false;
    }
    for (size_t agent_index = 0; agent_index < NM_AGENTS; agent_index++)
    {
        NMGenome trials[3];
        float fitness[3];

        nm_copy_genome(&trials[0], &snapshot.agent[agent_index].genome);

        for (size_t case_index = 0; case_index < games; case_index++)
        {
            uint8_t speaker_partner;
            uint8_t listener_partner;
            uint64_t speaker_noise_seed = nm_rng_next_u32(&streams->noise);
            uint64_t listener_noise_seed = nm_rng_next_u32(&streams->noise);

            if (!nm_sample_partner(
                    &streams->partners,
                    config->topology,
                    (uint8_t)agent_index,
                    &speaker_partner))
            {
                free(speaker_cases);
                free(listener_cases);
                return false;
            }

            if (!nm_sample_partner(
                    &streams->partners,
                    config->topology,
                    (uint8_t)agent_index,
                    &listener_partner))
            {
                free(speaker_cases);
                free(listener_cases);
                return false;
            }

            if (!nm_prepare_evaluation_case(
                    &speaker_cases[case_index],
                    agent_index,
                    speaker_partner,
                    config->topology,
                    &streams->episodes,
                    speaker_noise_seed))
            {
                free(speaker_cases);
                free(listener_cases);
                return false;
            }

            if (!nm_prepare_evaluation_case(
                    &listener_cases[case_index],
                    agent_index,
                    listener_partner,
                    config->topology,
                    &streams->episodes,
                    listener_noise_seed))
            {
                free(speaker_cases);
                free(listener_cases);
                return false;
            }

        }

        nm_mutate_genome(
            &trials[1], &trials[0],
            &streams->mutation, 0.05f, 0.15f);

        nm_mutate_genome(
            &trials[2], &trials[0],
            &streams->mutation, 0.05f, 0.15f);

        for (size_t trial_index = 0; trial_index < 3; trial_index++)
        {
            if (!nm_evaluate_candidate(
                    &trials[trial_index],
                    &snapshot,
                    speaker_cases,
                    listener_cases,
                    games,
                    config->train_noise,
                    &fitness[trial_index]))
            {
                free(speaker_cases);
                free(listener_cases);
                return false;
            }
        }

        nm_select_genome(
            &next_population.agent[agent_index].genome,
            trials,
            fitness);
    }

    *population = next_population;

    free(speaker_cases);
    free(listener_cases);

    return true;
}

void nm_seed_evolution_streams(
    NMEvolutionStreams *streams,
    NMRng *master)
{
    nm_rng_seed(
        &streams->initialization,
        nm_rng_next_u32(master));

    nm_rng_seed(
        &streams->partners,
        nm_rng_next_u32(master));

    nm_rng_seed(
        &streams->episodes,
        nm_rng_next_u32(master));

    nm_rng_seed(
        &streams->noise,
        nm_rng_next_u32(master));

    nm_rng_seed(
        &streams->mutation,
        nm_rng_next_u32(master));
}

bool nm_evolve_generation(
    NMPopulation *population,
    const NMConfig *config,
    NMRng *rng)
{
    if (population == NULL || config == NULL || rng == NULL)
    {
        return false;
    }

    if (config->evaluation_games_per_role == 0 ||
        (config->topology != NM_RESTRICTED &&
         config->topology != NM_MIXED) ||
        !(config->train_noise >= 0.0f &&
          config->train_noise <= 1.0f))
    {
        return false;
    }

    NMEvolutionStreams streams;
    nm_seed_evolution_streams(&streams, rng);

    return nm_evolve_generation_with_streams(population, config, &streams);
}
