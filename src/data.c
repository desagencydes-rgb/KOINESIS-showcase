
#include "../include/neuromorph_contracts.h"

bool nm_is_training_concept(NMConcept concept)
{
    if (concept.color >= NM_COLORS || concept.shape >= NM_SHAPES)
    {
        return false;
    }

    return concept.color != concept.shape;
}

void nm_encode_concept(NMConcept concept, float output[6])
{
    for (int i = 0; i < 6; i++)
    {
        output[i] = 0.0f;
    }

    if (concept.color >= NM_COLORS || concept.shape >= NM_SHAPES)
    {
        return;
    }

    output[concept.color] = 1.0f;
    output[3 + concept.shape] = 1.0f;
}

bool nm_sample_episode(NMRng *rng, NMTargetSplit target_split,
                       NMEpisode *output)
{
    if (rng == NULL || output == NULL)
    {
        return false;
    }

    if (target_split != NM_TARGET_TRAIN &&
        target_split != NM_TARGET_HELDOUT &&
        target_split != NM_TARGET_ALL)
    {
        return false;
    }

    NMConcept concepts[NM_COLORS * NM_SHAPES];
    int count = 0;

    for (uint32_t color = 0; color < NM_COLORS; color++)
    {
        for (uint32_t shape = 0; shape < NM_SHAPES; shape++)
        {
            NMConcept concept = {(uint8_t)color, (uint8_t)shape};

            if (target_split != NM_TARGET_TRAIN ||
                nm_is_training_concept(concept))
            {
                concepts[count] = concept;
                count++;
            }
        }
    }

    NMConcept target;
    uint32_t index;

    if (target_split == NM_TARGET_HELDOUT)
    {
        if (!nm_rng_bounded(rng, NM_COLORS, &index))
        {
            return false;
        }

        target.color = (uint8_t)index;
        target.shape = (uint8_t)index;
    }
    else
    {
        if (!nm_rng_bounded(rng, (uint32_t)count, &index))
        {
            return false;
        }

        target = concepts[index];
    }

    // Choose the position of the correct target

    uint32_t target_index;

    if (!nm_rng_bounded(rng, NM_CANDIDATES, &target_index))
    {
        return false;
    }

    output->target_index = (uint8_t)target_index;
    output->candidates[target_index] = target;

    // Fill the other positions with distinct concepts

    // Create a list of possible distractors
    NMConcept available[NM_COLORS * NM_SHAPES];
    int available_count = 0;

    for (int i = 0; i < count; i++)
    {
        if (concepts[i].color != target.color ||
            concepts[i].shape != target.shape)
        {
            available[available_count] = concepts[i];
            available_count++;
        }
    }

    // Select two distinct distractors
    for (uint32_t i = 0; i < NM_CANDIDATES; i++)
    {
        if (i == target_index)
        {
            continue;
        }

        uint32_t index;

        if (!nm_rng_bounded(rng, (uint32_t)available_count, &index))
        {
            return false;
        }

        output->candidates[i] = available[index];

        // Remove the selected concept from the available list
        available[index] = available[available_count - 1];
        available_count--;
    }

    return true;
}

bool nm_sample_partner(NMRng *rng, NMTopology topology,
                       uint8_t agent_index, uint8_t *partner_index)
{
    if (rng == NULL || partner_index == NULL ||
        agent_index >= NM_AGENTS ||
        (topology != NM_RESTRICTED && topology != NM_MIXED))
    {
        return false;
    }

    uint8_t eligible[NM_AGENTS - 1];
    uint32_t count = 0;

    for (uint32_t i = 0; i < NM_AGENTS; i++)
    {
        if (i == agent_index)
        {
            continue;
        }

        if (topology == NM_MIXED ||
            i / 4u == agent_index / 4u)
        {
            eligible[count] = (uint8_t)i;
            count++;
        }
    }

    uint32_t index;

    if (!nm_rng_bounded(rng, count, &index))
    {
        return false;
    }

    *partner_index = eligible[index];

    return true;
}
