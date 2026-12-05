
#include "../include/neuromorph_contracts.h"
#include <math.h>

bool nm_corrupt_message(NMRng *rng, NMMessage *message, float p)
{
    if (rng == NULL || message == NULL)
    {
        return false;
    }

    if (!(p >= 0.0f && p <= 1.0f))
    {
        return false;
    }

    for (uint32_t i = 0; i < NM_MESSAGE_LENGTH; i++)
    {
        if (message->symbol[i] >= NM_VOCAB_SIZE)
        {
            return false;
        }
    }

    // Apply noise independently to each symbol
    for (uint32_t i = 0; i < NM_MESSAGE_LENGTH; i++)
    {
        if (nm_rng_uniform(rng) < p)
        {

            uint8_t original = message->symbol[i];
            // Choose one of the other three symbols
            uint32_t replacement;
            if (!nm_rng_bounded(rng, NM_VOCAB_SIZE - 1u, &replacement))
            {
                return false;
            }

            // Skip the original symbol
            if (replacement >= original)
            {
                replacement++;
            }

            message->symbol[i] = (uint8_t)replacement;
        }
    }

    return true;
}

NMGameResult nm_play_game(const NMGenome *speaker,
                          const NMGenome *listener,
                          const NMEpisode *episode,
                          float channel_noise,
                          NMRng *rng)
{
    NMGameResult result = {NM_CANDIDATES, false};

    if (speaker == NULL || listener == NULL ||
        episode == NULL || rng == NULL)
    {
        return result;
    }

    if (!(channel_noise >= 0.0f && channel_noise <= 1.0f))
    {
        return result;
    }

    if (episode->target_index >= NM_CANDIDATES)
    {
        return result;
    }

    for (uint32_t i = 0; i < NM_CANDIDATES; i++)
    {
        NMConcept candidate = episode->candidates[i];

        if (candidate.color >= NM_COLORS ||
            candidate.shape >= NM_SHAPES)
        {
            return result;
        }

        for (uint32_t j = i + 1; j < NM_CANDIDATES; j++)
        {
            NMConcept other = episode->candidates[j];

            if (candidate.color == other.color &&
                candidate.shape == other.shape)
            {
                return result;
            }
        }
    }
    // Get the target concept
    NMConcept target = episode->candidates[episode->target_index];

    // Generate the speaker's message
    NMMessage message;

    nm_sender_message(speaker, target, &message);

    // Transmit the message through the noisy channel
    if (!nm_corrupt_message(rng, &message, channel_noise))
    {
        return result;
    }

    // Score the first candidate

    float best_score = nm_receiver_score(
        listener, message, episode->candidates[0]);

    // Reject NaN or infinite scores
    if (!isfinite(best_score))
    {
        return result;
    }

    uint8_t best_index = 0;

    // Compare the remaining candidates
    for (uint32_t i = 1; i < NM_CANDIDATES; i++)
    {

        float score = nm_receiver_score(
            listener, message, episode->candidates[i]);

        // Reject invalid neural-network scores
        if (!isfinite(score))
        {
            return result;
        }

        if (score > best_score)

        {
            best_score = score;
            best_index = (uint8_t)i;
        }
    }

    // Store the listener's choice
    result.chosen_index = best_index;

    // Check whether the listener selected the target
    result.correct = (best_index == episode->target_index);

    return result;
}
