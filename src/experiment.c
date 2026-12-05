#include "neuromorph_contracts.h"
#include "evolution_internal.h"
#include "experiment_internal.h"
#include <stdio.h>
#include <math.h>
#include <inttypes.h>

bool nm_run_training(
    const NMConfig *config,
    float initial_scale,
    NMPopulation *output)
{
    if (config == NULL || output == NULL)
    {
        return false;
    }

    if (config->evaluation_games_per_role == 0 ||
        (config->topology != NM_RESTRICTED &&
         config->topology != NM_MIXED) ||
        !(config->train_noise >= 0.0f &&
          config->train_noise <= 1.0f) ||
        !(initial_scale > 0.0f && initial_scale <= 3.0f))
    {
        return false;
    }

    NMRng master;
    NMEvolutionStreams streams;
    NMPopulation population;

    nm_rng_seed(&master, config->seed);

    nm_seed_evolution_streams(&streams, &master);

    if (!nm_initialize_population(
        &population, &streams, initial_scale))
    {
        return false;
    }

    for (uint32_t generation = 0;
        generation < config->generations;
        generation++)
    {
        if (!nm_evolve_generation_with_streams(
            &population, config, &streams)) {
                return false;
            }
    }

    *output = population;
    return true;
}

bool nm_csv_write_header(FILE *file)
{
    if (file == NULL)
    {
        return false;
    }

    int result = fprintf(
        file,
        "run_id,seed,topology,train_noise,test_noise,generation,"
        "train_accuracy,seen_accuracy,unseen_accuracy,"
        "global_message_agreement,within_group_agreement,"
        "between_group_agreement,attribute_slot_alignment,"
        "elapsed_ms,config_hash\n");

    return result >= 0;
}

static bool nm_csv_write_text(FILE *file, const char *text)
{
    if (fputc('"', file) == EOF)
    {
        return false;
    }

    for (size_t i = 0; text[i] != '\0'; i++)
    {
        /* Double any quotation mark inside the text. */
        if (text[i] == '"')
        {
            if (fputc('"', file) == EOF)
            {
                return false;
            }
        }

        if (fputc(text[i], file) == EOF)
        {
            return false;
        }
    }

    return fputc('"', file) != EOF;
}

bool nm_csv_write_row(FILE *file, const NMExperimentRow *row){
    if (file == NULL || row == NULL){
        return false;
    }

    if (row->run_id == NULL || row->config_hash == NULL)
    {
        return false;
    }

    if (row->run_id[0] == '\0' || row->config_hash[0] == '\0')
    {
        return false;
    }

    if (row->topology != NM_RESTRICTED &&
        row->topology != NM_MIXED)
    {
        return false;
    }

    if (!(row->train_noise >= 0.0f && row->train_noise <= 1.0f) ||
        !(row->test_noise >= 0.0f && row->test_noise <= 1.0f))
    {
        return false;
    }

    if (!isfinite(row->elapsed_ms) || row->elapsed_ms < 0.0)
    {
        return false;
    }

    const double metrics[] = {
        row->train_accuracy,
        row->seen_accuracy,
        row->unseen_accuracy,
        row->global_message_agreement,
        row->within_group_agreement,
        row->between_group_agreement,
        row->attribute_slot_alignment
    };

    for (size_t i = 0; i < sizeof(metrics) / sizeof(metrics[0]); i++)
    {
        if (!isnan(metrics[i]) &&
            !(metrics[i] >= 0.0 && metrics[i] <= 1.0))
        {
            return false;
        }
    }

    if (!nm_csv_write_text(file, row->run_id))
    {
        return false;
    }

    const char *topology =
        (row->topology == NM_RESTRICTED) ? "restricted" : "mixed";

    /* Columns 2-6: seed, topology, noise settings, generation. */
    if (fprintf(
            file,
            ",%" PRIu32 ",%s,%.9g,%.9g,%" PRIu32,
            row->seed,
            topology,
            (double)row->train_noise,
            (double)row->test_noise,
            row->generation) < 0)
    {
        return false;
    }

    /* Columns 7-13: metrics; NAN becomes an empty cell. */
    for (size_t i = 0; i < sizeof(metrics) / sizeof(metrics[0]); i++)
    {
        if (fputc(',', file) == EOF)
        {
            return false;
        }

        if (!isnan(metrics[i]))
        {
            if (fprintf(file, "%.17g", metrics[i]) < 0)
            {
                return false;
            }
        }
    }

    /* Column 14: elapsed time. */
    if (fprintf(file, ",%.17g,", row->elapsed_ms) < 0)
    {
        return false;
    }

    /* Column 15: configuration hash. */
    if (!nm_csv_write_text(file, row->config_hash))
    {
        return false;
    }

    return fputc('\n', file) != EOF;
}

bool nm_build_experiment_configs(
    const NMConfig *base,
    const uint32_t seeds[5],
    NMConfig configs[20])
{
    if (base == NULL || seeds == NULL || configs == NULL)
    {
        return false;
    }

    if (base->evaluation_games_per_role == 0)
    {
        return false;
    }

    /* Reject repeated seeds before modifying the output. */
    for (size_t i = 0; i < 5; i++)
    {
        for (size_t j = i + 1; j < 5; j++)
        {
            if (seeds[i] == seeds[j])
            {
                return false;
            }
        }
    }

    size_t index = 0;

    for (size_t topology = 0; topology < 2; topology++)
    {
        for (size_t noise = 0; noise < 2; noise++)
        {
            for (size_t seed = 0; seed < 5; seed++)
            {
                configs[index] = *base;

                configs[index].topology = (NMTopology)topology;
                configs[index].train_noise = (noise == 0) ? 0.0f : 0.10f;
                configs[index].seed = seeds[seed];

                index++;
            }
        }
    }

    return true;
}

bool nm_calculate_interaction(
    double rc, double rn, double mc, double mn,
    double *output)
{
    if (output == NULL)
    {
        return false;
    }

    const double accuracies[] = {rc, rn, mc, mn};

    for (size_t i = 0; i < 4; i++)
    {
        if (!(accuracies[i] >= 0.0 && accuracies[i] <= 1.0))
        {
            return false;
        }
    }

    *output = (mn - rn) - (mc - rc);

    return true;
}