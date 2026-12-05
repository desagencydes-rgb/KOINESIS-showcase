/* brain.c - sender and receiver neural networks (NN-01, NN-02).
 *
 * Both networks are small fully connected MLPs read directly out of one
 * 381-float genome; nothing is allocated and nothing is cached.
 *
 *   sender   : concept one-hot (6) -> tanh hidden (12) -> 8 linear logits
 *              symbol[p] = argmax over logits[4p .. 4p+3], ties -> lowest
 *   receiver : [message one-hot (8) | candidate one-hot (6)] -> tanh (12) -> 1
 *
 * Error convention: invalid input makes the sender emit the out-of-range
 * symbol NM_VOCAB_SIZE and the receiver return NAN. nm_corrupt_message and
 * nm_play_game already reject both, so a bad call surfaces as the game's
 * invalid-result sentinel instead of silently producing a plausible answer.
 */
#include "brain_internal.h"
#include <math.h>

_Static_assert(NM_S_B2 + NM_SENDER_OUTPUTS == NM_SENDER_PARAMS,
               "sender layout must fill exactly NM_SENDER_PARAMS genes");
_Static_assert(NM_R_B2 + 1u == NM_GENOME_PARAMS,
               "receiver layout must end at the last genome gene");
_Static_assert(NM_R_W1 == NM_SENDER_PARAMS,
               "receiver segment must start right after the sender");

static bool concept_valid(NMConcept c)
{
    return c.color < NM_COLORS && c.shape < NM_SHAPES;
}

/* out[j] = tanh(b[j] + sum_i W[j][i] * in[i]) for a row-major W. */
static void dense_tanh(const float *weights, const float *bias,
                       const float *in, unsigned n_in,
                       float *out, unsigned n_out)
{
    for (unsigned j = 0; j < n_out; j++)
    {
        float sum = bias[j];
        const float *row = weights + (size_t)j * n_in;

        for (unsigned i = 0; i < n_in; i++)
        {
            sum += row[i] * in[i];
        }

        out[j] = tanhf(sum);
    }
}

bool nm_sender_logits(const NMGenome *genome, NMConcept target,
                      float logits[NM_SENDER_OUTPUTS])
{
    if (genome == NULL || logits == NULL || !concept_valid(target))
    {
        return false;
    }

    const float *g = genome->gene;
    float input[NM_CONCEPT_FEATURES];
    float hidden[NM_HIDDEN];

    nm_encode_concept(target, input);
    dense_tanh(g + NM_S_W1, g + NM_S_B1, input, NM_CONCEPT_FEATURES,
               hidden, NM_HIDDEN);

    /* Output layer is linear: logits are compared, never squashed. */
    for (unsigned k = 0; k < NM_SENDER_OUTPUTS; k++)
    {
        float sum = g[NM_S_B2 + k];
        const float *row = g + NM_S_W2 + (size_t)k * NM_HIDDEN;

        for (unsigned j = 0; j < NM_HIDDEN; j++)
        {
            sum += row[j] * hidden[j];
        }

        logits[k] = sum;
    }

    return true;
}

void nm_sender_message(const NMGenome *genome, NMConcept target,
                       NMMessage *output)
{
    if (output == NULL)
    {
        return;
    }

    float logits[NM_SENDER_OUTPUTS];

    if (!nm_sender_logits(genome, target, logits))
    {
        for (unsigned p = 0; p < NM_MESSAGE_LENGTH; p++)
        {
            output->symbol[p] = (uint8_t)NM_VOCAB_SIZE; /* invalid marker */
        }
        return;
    }

    for (unsigned p = 0; p < NM_MESSAGE_LENGTH; p++)
    {
        const float *group = logits + p * NM_VOCAB_SIZE;
        unsigned best = 0;

        /* Strict '>' keeps the lowest index on ties. */
        for (unsigned s = 1; s < NM_VOCAB_SIZE; s++)
        {
            if (group[s] > group[best])
            {
                best = s;
            }
        }

        output->symbol[p] = (uint8_t)best;
    }
}

float nm_receiver_score(const NMGenome *genome, NMMessage message,
                        NMConcept candidate)
{
    if (genome == NULL || !concept_valid(candidate))
    {
        return NAN;
    }

    for (unsigned p = 0; p < NM_MESSAGE_LENGTH; p++)
    {
        if (message.symbol[p] >= NM_VOCAB_SIZE)
        {
            return NAN;
        }
    }

    const float *g = genome->gene;
    float input[NM_RECEIVER_INPUTS] = {0.0f};
    float hidden[NM_HIDDEN];

    for (unsigned p = 0; p < NM_MESSAGE_LENGTH; p++)
    {
        input[p * NM_VOCAB_SIZE + message.symbol[p]] = 1.0f;
    }
    nm_encode_concept(candidate, input + NM_SENDER_OUTPUTS);

    dense_tanh(g + NM_R_W1, g + NM_R_B1, input, NM_RECEIVER_INPUTS,
               hidden, NM_HIDDEN);

    float score = g[NM_R_B2];

    for (unsigned j = 0; j < NM_HIDDEN; j++)
    {
        score += g[NM_R_W2 + j] * hidden[j];
    }

    return score;
}

void nm_build_oracle_genome(NMGenome *genome)
{
    if (genome == NULL)
    {
        return;
    }

    for (unsigned i = 0; i < NM_GENOME_PARAMS; i++)
    {
        genome->gene[i] = 0.0f;
    }

    float *g = genome->gene;

    /* Sender: hidden unit f copies concept feature f (f < 6). Logit c of
       group 0 reads colour unit c; logit s of group 1 reads shape unit 3+s.
       Symbol 3 gets a negative bias so it is never the argmax. */
    for (unsigned f = 0; f < NM_CONCEPT_FEATURES; f++)
    {
        g[NM_S_W1 + f * NM_CONCEPT_FEATURES + f] = 3.0f;
    }
    for (unsigned v = 0; v < 3u; v++)
    {
        g[NM_S_W2 + v * NM_HIDDEN + v] = 3.0f;
        g[NM_S_W2 + (NM_VOCAB_SIZE + v) * NM_HIDDEN + (3u + v)] = 3.0f;
    }
    g[NM_S_B2 + 3u] = -1.0f;
    g[NM_S_B2 + NM_VOCAB_SIZE + 3u] = -1.0f;

    /* Receiver: unit v (v < 3) fires when symbol 0 == v AND candidate colour
       == v; unit 3+v does the same for symbol 1 and shape. With weights 1.5
       and bias -2.25 the unit is tanh(+0.75) when both match and at most
       tanh(-0.75) otherwise, so the target (two matches) always outscores a
       distinct distractor (at most one match). */
    for (unsigned v = 0; v < 3u; v++)
    {
        unsigned colour_unit = v;
        unsigned shape_unit = 3u + v;

        g[NM_R_W1 + colour_unit * NM_RECEIVER_INPUTS + v] = 1.5f;
        g[NM_R_W1 + colour_unit * NM_RECEIVER_INPUTS + NM_SENDER_OUTPUTS + v] = 1.5f;
        g[NM_R_B1 + colour_unit] = -2.25f;

        g[NM_R_W1 + shape_unit * NM_RECEIVER_INPUTS + NM_VOCAB_SIZE + v] = 1.5f;
        g[NM_R_W1 + shape_unit * NM_RECEIVER_INPUTS + NM_SENDER_OUTPUTS + 3u + v] = 1.5f;
        g[NM_R_B1 + shape_unit] = -2.25f;

        g[NM_R_W2 + colour_unit] = 1.0f;
        g[NM_R_W2 + shape_unit] = 1.0f;
    }
}
