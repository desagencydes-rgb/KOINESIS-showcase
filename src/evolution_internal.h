#ifndef NM_EVOLUTION_INTERNAL_H
#define NM_EVOLUTION_INTERNAL_H

#include "neuromorph_contracts.h"

typedef struct
{
    NMRng initialization;
    NMRng partners;
    NMRng episodes;
    NMRng noise;
    NMRng mutation;
} NMEvolutionStreams;

bool nm_evolve_generation_with_streams(
    NMPopulation *population,
    const NMConfig *config,
    NMEvolutionStreams *streams);

void nm_seed_evolution_streams(
    NMEvolutionStreams *streams,
    NMRng *master);

bool nm_initialize_population(
    NMPopulation *population,
    NMEvolutionStreams *streams,
    float scale);

#endif