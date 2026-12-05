#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "../src/experiment_internal.h"
#include "../src/evolution_internal.h"
#include <string.h>

/* Controlled evolution substitutes; rng.c remains real. */
static size_t seed_calls;
static size_t initialization_calls;
static size_t generation_calls;
static size_t fail_generation;
static bool fail_initialization;

static NMEvolutionStreams expected_streams;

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

static void seed_fields(NMEvolutionStreams *s, NMRng *master)
{
    nm_rng_seed(&s->initialization, nm_rng_next_u32(master));
    nm_rng_seed(&s->partners, nm_rng_next_u32(master));
    nm_rng_seed(&s->episodes, nm_rng_next_u32(master));
    nm_rng_seed(&s->noise, nm_rng_next_u32(master));
    nm_rng_seed(&s->mutation, nm_rng_next_u32(master));
}

void nm_seed_evolution_streams(
    NMEvolutionStreams *streams, NMRng *master)
{
    seed_calls++;
    seed_fields(streams, master);
}

bool nm_initialize_population(
    NMPopulation *population,
    NMEvolutionStreams *streams,
    float scale)
{
    initialization_calls++;
    assert(streams->initialization.state ==
           expected_streams.initialization.state);

    if (fail_initialization)
    {
        return false;
    }

    (void)nm_rng_next_u32(&streams->initialization);
    (void)nm_rng_next_u32(&expected_streams.initialization);

    for (size_t i = 0; i < NM_AGENTS; i++)
    {
        population->agent[i].id = (uint32_t)i;

        for (size_t j = 0; j < NM_GENOME_PARAMS; j++)
        {
            population->agent[i].genome.gene[j] = scale;
        }
    }

    return true;
}

bool nm_evolve_generation_with_streams(
    NMPopulation *population,
    const NMConfig *config,
    NMEvolutionStreams *streams)
{
    (void)config;

    /* Every stream must continue from its previous state. */
    assert(streams->initialization.state ==
           expected_streams.initialization.state);
    assert(streams->partners.state == expected_streams.partners.state);
    assert(streams->episodes.state == expected_streams.episodes.state);
    assert(streams->noise.state == expected_streams.noise.state);
    assert(streams->mutation.state == expected_streams.mutation.state);

    size_t current = generation_calls++;

    if (current == fail_generation)
    {
        return false;
    }

    assert(nm_rng_next_u32(&streams->partners) ==
           nm_rng_next_u32(&expected_streams.partners));
    assert(nm_rng_next_u32(&streams->episodes) ==
           nm_rng_next_u32(&expected_streams.episodes));
    assert(nm_rng_next_u32(&streams->noise) ==
           nm_rng_next_u32(&expected_streams.noise));
    assert(nm_rng_next_u32(&streams->mutation) ==
           nm_rng_next_u32(&expected_streams.mutation));

    population->agent[0].genome.gene[0] += 1.0f;
    return true;
}

static void reset_test(uint32_t seed)
{
    seed_calls = 0;
    initialization_calls = 0;
    generation_calls = 0;
    fail_generation = SIZE_MAX;
    fail_initialization = false;

    NMRng master;
    nm_rng_seed(&master, seed);
    seed_fields(&expected_streams, &master);
}

int main(void)
{
    NMConfig config = {
        .topology = NM_MIXED,
        .train_noise = 0.1f,
        .seed = 42,
        .generations = 3,
        .evaluation_games_per_role = 2
    };

    NMPopulation output = {0};
    NMPopulation first_result;

    /* Initialize once and execute exactly three generations. */
    reset_test(config.seed);

    assert(nm_run_training(&config, 0.125f, &output));
    assert(seed_calls == 1);
    assert(initialization_calls == 1);
    assert(generation_calls == 3);
    assert(output.agent[0].genome.gene[0] == 3.125f);

    first_result = output;
    printf("Generation count and stream continuity passed.\n");

    /* Repeatability. */
    reset_test(config.seed);

    assert(nm_run_training(&config, 0.125f, &output));
    assert_same_population(&output, &first_result);
    printf("Repeatability passed.\n");

    /* Zero generations returns the initialized population. */
    reset_test(config.seed);
    config.generations = 0;

    assert(nm_run_training(&config, 0.125f, &output));
    assert(initialization_calls == 1);
    assert(generation_calls == 0);
    assert(output.agent[0].genome.gene[0] == 0.125f);
    printf("Zero-generation run passed.\n");

    /* Initialization failure leaves caller output unchanged. */
    NMPopulation saved = output;
    reset_test(config.seed);
    fail_initialization = true;

    assert(!nm_run_training(&config, 0.125f, &output));
    assert(generation_calls == 0);
    assert_same_population(&output, &saved);

    /* A later generation failure also preserves caller output. */
    reset_test(config.seed);
    config.generations = 3;
    fail_generation = 1;

    assert(!nm_run_training(&config, 0.125f, &output));
    assert(generation_calls == 2);
    assert_same_population(&output, &saved);
    printf("Failure handling passed.\n");

    /* Invalid inputs must be rejected before initialization. */
    reset_test(config.seed);

    assert(!nm_run_training(NULL, 0.125f, &output));
    assert(!nm_run_training(&config, 0.125f, NULL));
    assert(!nm_run_training(&config, 0.0f, &output));
    assert(!nm_run_training(&config, NAN, &output));

    config.train_noise = NAN;
    assert(!nm_run_training(&config, 0.125f, &output));
    config.train_noise = 0.1f;

    config.evaluation_games_per_role = 0;
    assert(!nm_run_training(&config, 0.125f, &output));

    assert(seed_calls == 0);
    assert(initialization_calls == 0);
    assert(generation_calls == 0);
    assert_same_population(&output, &saved);

    printf("Invalid inputs passed.\n");

    /* CSV tests use a temporary file, automatically removed on close. */
    FILE *csv = tmpfile();
    assert(csv != NULL);

    NMExperimentRow row = {
        .run_id = "run,\"A\"",
        .seed = 42,
        .topology = NM_RESTRICTED,
        .train_noise = 0.125f,
        .test_noise = 0.25f,
        .generation = 3,
        .train_accuracy = 0.5,
        .seen_accuracy = 0.625,
        .unseen_accuracy = 0.75,
        .global_message_agreement = 1.0,
        .within_group_agreement = 1.0,
        .between_group_agreement = 0.5,
        .attribute_slot_alignment = NAN,
        .elapsed_ms = 12.5,
        .config_hash = "abc"
    };

    assert(nm_csv_write_header(csv));
    assert(nm_csv_write_row(csv, &row));
    assert(fflush(csv) == 0);
    assert(fseek(csv, 0, SEEK_SET) == 0);

    char line[1024];

    const char *expected_header =
        "run_id,seed,topology,train_noise,test_noise,generation,"
        "train_accuracy,seen_accuracy,unseen_accuracy,"
        "global_message_agreement,within_group_agreement,"
        "between_group_agreement,attribute_slot_alignment,"
        "elapsed_ms,config_hash\n";

    assert(fgets(line, sizeof(line), csv) != NULL);
    assert(strcmp(line, expected_header) == 0);

    const char *expected_row =
        "\"run,\"\"A\"\"\",42,restricted,0.125,0.25,3,"
        "0.5,0.625,0.75,1,1,0.5,,12.5,\"abc\"\n";

    assert(fgets(line, sizeof(line), csv) != NULL);
    assert(strcmp(line, expected_row) == 0);

    assert(fclose(csv) == 0);
    printf("CSV header, column order, escaping and missing metric passed.\n");

    /* Invalid rows must be rejected before writing anything. */
    csv = tmpfile();
    assert(csv != NULL);

    assert(!nm_csv_write_header(NULL));
    assert(!nm_csv_write_row(NULL, &row));
    assert(!nm_csv_write_row(csv, NULL));

    row.train_accuracy = 1.5;
    assert(!nm_csv_write_row(csv, &row));
    row.train_accuracy = 0.5;

    row.elapsed_ms = INFINITY;
    assert(!nm_csv_write_row(csv, &row));
    row.elapsed_ms = 12.5;

    row.run_id = NULL;
    assert(!nm_csv_write_row(csv, &row));

    assert(ftell(csv) == 0);
    assert(fclose(csv) == 0);

    printf("CSV invalid-input tests passed.\n");

    /* Example seeds for testing, not the final research seed list. */
    const uint32_t seeds[5] = {0, 7, 42, 123, UINT32_MAX};

    NMConfig base = {
        .topology = NM_MIXED,
        .train_noise = 0.1f,
        .seed = 999,
        .generations = 120,
        .evaluation_games_per_role = 32
    };

    NMConfig configs[20];

    assert(nm_build_experiment_configs(&base, seeds, configs));

    for (size_t condition = 0; condition < 4; condition++)
    {
        NMTopology expected_topology =
            (condition < 2) ? NM_RESTRICTED : NM_MIXED;

        float expected_noise =
            (condition % 2 == 0) ? 0.0f : 0.10f;

        for (size_t seed = 0; seed < 5; seed++)
        {
            size_t index = condition * 5 + seed;

            assert(configs[index].topology == expected_topology);
            assert(configs[index].train_noise == expected_noise);
            assert(configs[index].seed == seeds[seed]);
            assert(configs[index].generations == 120);
            assert(configs[index].evaluation_games_per_role == 32);
        }
    }

    /* Building the schedule must not alter the base configuration. */
    assert(base.topology == NM_MIXED);
    assert(base.train_noise == 0.1f);
    assert(base.seed == 999);
    assert(base.generations == 120);
    assert(base.evaluation_games_per_role == 32);

    printf("Four-condition, five-seed schedule passed.\n");

    /* Invalid inputs must leave existing output unchanged. */
    NMConfig saved_configs[20];

    for (size_t i = 0; i < 20; i++)
    {
        saved_configs[i] = configs[i];
    }

    const uint32_t repeated_seeds[5] = {1, 2, 3, 4, 1};

    assert(!nm_build_experiment_configs(NULL, seeds, configs));
    assert(!nm_build_experiment_configs(&base, NULL, configs));
    assert(!nm_build_experiment_configs(&base, seeds, NULL));
    assert(!nm_build_experiment_configs(
        &base, repeated_seeds, configs));

    base.evaluation_games_per_role = 0;
    assert(!nm_build_experiment_configs(&base, seeds, configs));

    for (size_t i = 0; i < 20; i++)
    {
        assert(configs[i].topology == saved_configs[i].topology);
        assert(configs[i].train_noise == saved_configs[i].train_noise);
        assert(configs[i].seed == saved_configs[i].seed);
        assert(configs[i].generations == saved_configs[i].generations);
        assert(configs[i].evaluation_games_per_role ==
            saved_configs[i].evaluation_games_per_role);
    }

    printf("Schedule invalid-input tests passed.\n");

    double interaction;

    /* Positive, zero and negative interactions. */
    assert(nm_calculate_interaction(
        0.5, 0.25, 0.75, 0.75, &interaction));
    assert(interaction == 0.25);

    assert(nm_calculate_interaction(
        0.25, 0.5, 0.5, 0.75, &interaction));
    assert(interaction == 0.0);

    assert(nm_calculate_interaction(
        0.25, 0.5, 0.75, 0.5, &interaction));
    assert(interaction == -0.5);

    /* Extreme valid results. */
    assert(nm_calculate_interaction(
        1.0, 0.0, 0.0, 1.0, &interaction));
    assert(interaction == 2.0);

    assert(nm_calculate_interaction(
        0.0, 1.0, 1.0, 0.0, &interaction));
    assert(interaction == -2.0);

    /* Invalid calls must preserve the previous output. */
    interaction = 99.0;

    assert(!nm_calculate_interaction(
        -0.1, 0.5, 0.5, 0.5, &interaction));
    assert(!nm_calculate_interaction(
        0.5, 1.1, 0.5, 0.5, &interaction));
    assert(!nm_calculate_interaction(
        0.5, 0.5, NAN, 0.5, &interaction));
    assert(!nm_calculate_interaction(
        0.5, 0.5, 0.5, INFINITY, &interaction));
    assert(!nm_calculate_interaction(
        0.5, 0.5, 0.5, 0.5, NULL));

    assert(interaction == 99.0);

    printf("Interaction calculation tests passed.\n");

    printf("All training-loop tests passed!\n");

    return 0;
}