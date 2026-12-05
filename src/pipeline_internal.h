#ifndef NM_PIPELINE_INTERNAL_H
#define NM_PIPELINE_INTERNAL_H

/* pipeline.c - integration glue between evolution.c, metrics.c and
 * experiment.c's CSV writer (INT-02, EXP-02 orchestration).
 *
 * A logged run follows exactly the same RNG path as nm_run_training: the five
 * training streams are seeded from the run seed and evaluation never draws
 * from them, so logging cannot change the evolved population.
 */
#include "neuromorph_contracts.h"
#include <stdio.h>

#define NM_DEFAULT_INIT_SCALE 0.5f
#define NM_EVAL_NOISE 0.10f
#define NM_SWEEP_SEEDS 5u

typedef struct
{
    NMConfig config;
    float initial_scale;
    uint32_t log_every; /* 0: log only generation 0 and the final generation */
    char run_id[32];
} NMRunSpec;

/* Population metrics at one generation, for one test channel. */
typedef struct
{
    uint32_t generation;
    float test_noise;
    double train_within, seen_within, unseen_within; /* primary pair set */
    double train_all, seen_all, unseen_all;
    double seen_between, unseen_between;
    double agree_all, agree_within, agree_between;
    double alignment;
    double distinct_messages;
} NMEvalRecord;

typedef struct
{
    NMEvalRecord initial[2]; /* [0] clean test channel, [1] p = 0.10 */
    NMEvalRecord final[2];
    double train_cpu_ms;
    char config_hash[17];
} NMRunResult;

typedef void (*NMProgressFn)(const NMRunSpec *spec, const NMEvalRecord *clean,
                             double cpu_ms, void *user);

const char *nm_condition_code(NMTopology topology, float train_noise);

void nm_config_hash(const NMRunSpec *spec, char out[17]);

bool nm_evaluate_population(const NMPopulation *population, float test_noise,
                            uint32_t generation, NMEvalRecord *out);

bool nm_detail_write_header(FILE *file);

/* Runs one seeded training run, writing one row per logged generation and
   test channel to each non-NULL CSV. `final_population` and `progress` may
   be NULL. */
bool nm_run_logged(const NMRunSpec *spec, FILE *runs_csv, FILE *detail_csv,
                   NMRunResult *result, NMPopulation *final_population,
                   NMProgressFn progress, void *user);

/* Runs the 2x2 design (RC, RN, MC, MN) x 5 seeds with identical budgets and
   writes runs.csv, detail.csv, summary.csv, conditions.csv and
   interaction.csv into out_dir (which must already exist). */
bool nm_run_sweep(const NMConfig *base, float initial_scale, uint32_t log_every,
                  const uint32_t seeds[NM_SWEEP_SEEDS], const char *out_dir,
                  bool verbose);

/* Writes the eight genomes as text (one agent per line). */
bool nm_save_population(const char *path, const NMPopulation *population);

/* Reads a file written by nm_save_population. Returns false on any format
   error, a gene outside [-3, 3], or a non-finite value. */
bool nm_load_population(const char *path, NMPopulation *population);

#endif
