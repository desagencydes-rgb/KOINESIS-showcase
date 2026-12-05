#ifndef NM_EXPERIMENT_INTERNAL_H
#define NM_EXPERIMENT_INTERNAL_H

#include "neuromorph_contracts.h"
#include <stdio.h>

typedef struct
{
    const char *run_id;
    uint32_t seed;
    NMTopology topology;
    float train_noise;
    float test_noise;
    uint32_t generation;

    double train_accuracy;
    double seen_accuracy;
    double unseen_accuracy;
    double global_message_agreement;
    double within_group_agreement;
    double between_group_agreement;
    double attribute_slot_alignment;

    double elapsed_ms;
    const char *config_hash;
} NMExperimentRow;

bool nm_run_training(
    const NMConfig *config,
    float initial_scale,
    NMPopulation *output);

bool nm_csv_write_header(FILE *file);
bool nm_csv_write_row(FILE *file, const NMExperimentRow *row);

bool nm_build_experiment_configs(
    const NMConfig *base,
    const uint32_t seeds[5],
    NMConfig configs[20]);

bool nm_calculate_interaction(
    double rc, double rn, double mc, double mn,
    double *output);

#endif