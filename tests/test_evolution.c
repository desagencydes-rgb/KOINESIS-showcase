#include <assert.h>
#include <stdio.h>
#include "neuromorph_contracts.h"

int main(void)
{
    NMGenome parent;
    NMGenome copy;

    for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
    {
        parent.gene[i] = (float)i;
    }

    nm_copy_genome(&copy, &parent);

    for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
    {
        assert(copy.gene[i] == parent.gene[i]);
        assert(parent.gene[i] == (float)i);
    }

    copy.gene[0] = -99.0f;
    assert(parent.gene[0] == 0.0f);

    printf("Genome copy tests passed!\n");

    /* Test: mutation rate 0 must produce an unchanged copy. */
    NMRng rng;
    nm_rng_seed(&rng, 42);

    NMGenome mutated;

    for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
    {
        parent.gene[i] = 0.5f;
    }

    nm_mutate_genome(&mutated, &parent, &rng, 0.0f, 0.15f);

    for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
    {
        assert(mutated.gene[i] == 0.5f);
        assert(parent.gene[i] == 0.5f);
    }

    printf("Zero-rate mutation test passed!\n");

    for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
    {
        parent.gene[i] = 0.0f;
    }

    nm_rng_seed(&rng, 42);
    nm_mutate_genome(&mutated, &parent, &rng, 1.0f, 0.15f);

    for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
    {
        assert(mutated.gene[i] >= -0.15f);
        assert(mutated.gene[i] <= 0.15f);
        assert(parent.gene[i] == 0.0f);
    }

    printf("Full-rate mutation bounds test passed!\n");

    for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
    {
        parent.gene[i] = (i % 2 == 0) ? 3.0f : -3.0f;
    }

    nm_rng_seed(&rng, 123);
    nm_mutate_genome(&mutated, &parent, &rng, 1.0f, 0.15f);

    for (size_t i = 0; i < NM_GENOME_PARAMS; i++)
    {
        assert(mutated.gene[i] >= -3.0f);
        assert(mutated.gene[i] <= 3.0f);
        assert(parent.gene[i] == ((i % 2 == 0) ? 3.0f : -3.0f));
    }

    printf("Boundary mutation test passed!\n");


    return 0;
}