/* metrics.c - evaluation sets, accuracy, agreement and alignment (MET-01, MET-02).
 *
 * Accuracy under a noisy test channel is computed exactly rather than by
 * sampling: for a sent message m, the received message m' has probability
 *     P(m'|m) = prod_p [ m'_p == m_p ? (1-p) : p/3 ],
 * and the listener's choice for each of the 16 possible m' is deterministic.
 * Expected accuracy = sum over m' of P(m'|m) * [choice(m') == target].
 * This removes evaluation sampling error and needs no evaluation RNG.
 */
#include "metrics_internal.h"
#include <math.h>

#define NM_MESSAGES (NM_VOCAB_SIZE * NM_VOCAB_SIZE) /* 16 */
#define NM_CONCEPTS (NM_COLORS * NM_SHAPES)          /* 9  */

static NMConcept concept_of(unsigned id)
{
    NMConcept c = {(uint8_t)(id / NM_SHAPES), (uint8_t)(id % NM_SHAPES)};
    return c;
}

static unsigned id_of(NMConcept c)
{
    return (unsigned)c.color * NM_SHAPES + c.shape;
}

static NMMessage message_of(unsigned index)
{
    NMMessage m = {{(uint8_t)(index / NM_VOCAB_SIZE), (uint8_t)(index % NM_VOCAB_SIZE)}};
    return m;
}

static unsigned index_of(NMMessage m)
{
    return (unsigned)m.symbol[0] * NM_VOCAB_SIZE + m.symbol[1];
}

static bool message_valid(NMMessage m)
{
    return m.symbol[0] < NM_VOCAB_SIZE && m.symbol[1] < NM_VOCAB_SIZE;
}

/* Probability that `sent` arrives as `received` through the game.c channel. */
static double transition_probability(NMMessage sent, NMMessage received, float p)
{
    double prob = 1.0;

    for (unsigned k = 0; k < NM_MESSAGE_LENGTH; k++)
    {
        prob *= (sent.symbol[k] == received.symbol[k])
                    ? (1.0 - (double)p)
                    : (double)p / (double)(NM_VOCAB_SIZE - 1u);
    }

    return prob;
}

/* Same rule as nm_play_game: highest score, ties -> lowest index.
   Returns NM_CANDIDATES if any score is not finite. */
static unsigned choose(const float scores[NM_CANDIDATES])
{
    unsigned best = 0;

    for (unsigned i = 0; i < NM_CANDIDATES; i++)
    {
        if (!isfinite(scores[i]))
        {
            return NM_CANDIDATES;
        }
    }

    for (unsigned i = 1; i < NM_CANDIDATES; i++)
    {
        if (scores[i] > scores[best])
        {
            best = i;
        }
    }

    return best;
}

size_t nm_build_eval_set(NMEvalSet set, NMEpisode *out, size_t capacity)
{
    if (out == NULL ||
        (set != NM_EVAL_TRAIN && set != NM_EVAL_SEEN && set != NM_EVAL_HELDOUT))
    {
        return 0;
    }

    size_t needed = (set == NM_EVAL_TRAIN)  ? NM_EVAL_TRAIN_COUNT
                    : (set == NM_EVAL_SEEN) ? NM_EVAL_SEEN_COUNT
                                            : NM_EVAL_HELDOUT_COUNT;
    if (capacity < needed)
    {
        return 0;
    }

    size_t n = 0;

    for (unsigned t = 0; t < NM_CONCEPTS; t++)
    {
        bool target_is_train = nm_is_training_concept(concept_of(t));

        if ((set == NM_EVAL_HELDOUT) == target_is_train)
        {
            continue;
        }

        for (unsigned d1 = 0; d1 < NM_CONCEPTS; d1++)
        {
            for (unsigned d2 = 0; d2 < NM_CONCEPTS; d2++)
            {
                if (d1 == t || d2 == t || d1 == d2)
                {
                    continue;
                }
                if (set == NM_EVAL_TRAIN &&
                    (!nm_is_training_concept(concept_of(d1)) ||
                     !nm_is_training_concept(concept_of(d2))))
                {
                    continue;
                }

                for (unsigned pos = 0; pos < NM_CANDIDATES; pos++)
                {
                    NMEpisode *e = &out[n++];
                    e->target_index = (uint8_t)pos;
                    e->candidates[pos] = concept_of(t);
                    e->candidates[(pos + 1) % NM_CANDIDATES] = concept_of(d1);
                    e->candidates[(pos + 2) % NM_CANDIDATES] = concept_of(d2);
                }
            }
        }
    }

    return n;
}

double nm_expected_episode_accuracy(const NMGenome *speaker,
                                    const NMGenome *listener,
                                    const NMEpisode *episode, float p)
{
    if (speaker == NULL || listener == NULL || episode == NULL ||
        episode->target_index >= NM_CANDIDATES || !(p >= 0.0f && p <= 1.0f))
    {
        return NAN;
    }

    NMMessage sent;
    nm_sender_message(speaker, episode->candidates[episode->target_index], &sent);
    if (!message_valid(sent))
    {
        return NAN;
    }

    double expected = 0.0;

    for (unsigned r = 0; r < NM_MESSAGES; r++)
    {
        NMMessage received = message_of(r);
        double prob = transition_probability(sent, received, p);

        if (prob == 0.0)
        {
            continue;
        }

        float scores[NM_CANDIDATES];
        for (unsigned i = 0; i < NM_CANDIDATES; i++)
        {
            scores[i] = nm_receiver_score(listener, received, episode->candidates[i]);
        }

        unsigned c = choose(scores);
        if (c == NM_CANDIDATES)
        {
            return NAN;
        }
        if (c == episode->target_index)
        {
            expected += prob;
        }
    }

    return expected;
}

static bool pair_in_set(unsigned a, unsigned b, NMPairSet pairs)
{
    if (a == b)
    {
        return false;
    }

    bool same_group = (a / 4u) == (b / 4u);

    switch (pairs)
    {
    case NM_PAIRS_WITHIN:
        return same_group;
    case NM_PAIRS_BETWEEN:
        return !same_group;
    case NM_PAIRS_ALL:
        return true;
    default:
        return false;
    }
}

double nm_population_accuracy(const NMPopulation *population, NMPairSet pairs,
                              const NMEpisode *episodes, size_t count,
                              float test_noise)
{
    if (population == NULL || episodes == NULL || count == 0 ||
        !(test_noise >= 0.0f && test_noise <= 1.0f) ||
        (pairs != NM_PAIRS_WITHIN && pairs != NM_PAIRS_BETWEEN && pairs != NM_PAIRS_ALL))
    {
        return NAN;
    }

    /* Networks are deterministic, so tabulate every sender output and every
       receiver score once; the episode loop then only does lookups. */
    NMMessage sent[NM_AGENTS][NM_CONCEPTS];
    float score[NM_AGENTS][NM_MESSAGES][NM_CONCEPTS]; /* 4.6 KB on the stack */
    double transition[NM_MESSAGES][NM_MESSAGES];

    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        const NMGenome *g = &population->agent[a].genome;

        for (unsigned c = 0; c < NM_CONCEPTS; c++)
        {
            nm_sender_message(g, concept_of(c), &sent[a][c]);
            if (!message_valid(sent[a][c]))
            {
                return NAN;
            }
        }
        for (unsigned m = 0; m < NM_MESSAGES; m++)
        {
            for (unsigned c = 0; c < NM_CONCEPTS; c++)
            {
                score[a][m][c] = nm_receiver_score(g, message_of(m), concept_of(c));
            }
        }
    }

    for (unsigned s = 0; s < NM_MESSAGES; s++)
    {
        for (unsigned r = 0; r < NM_MESSAGES; r++)
        {
            transition[s][r] = transition_probability(message_of(s), message_of(r), test_noise);
        }
    }

    double total = 0.0;
    size_t games = 0;

    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        for (unsigned b = 0; b < NM_AGENTS; b++)
        {
            if (!pair_in_set(a, b, pairs))
            {
                continue;
            }

            for (size_t e = 0; e < count; e++)
            {
                const NMEpisode *ep = &episodes[e];
                if (ep->target_index >= NM_CANDIDATES)
                {
                    return NAN;
                }

                unsigned ids[NM_CANDIDATES];
                for (unsigned i = 0; i < NM_CANDIDATES; i++)
                {
                    if (ep->candidates[i].color >= NM_COLORS ||
                        ep->candidates[i].shape >= NM_SHAPES)
                    {
                        return NAN;
                    }
                    ids[i] = id_of(ep->candidates[i]);
                }

                unsigned s = index_of(sent[a][ids[ep->target_index]]);
                double acc = 0.0;

                for (unsigned r = 0; r < NM_MESSAGES; r++)
                {
                    if (transition[s][r] == 0.0)
                    {
                        continue;
                    }
                    float sc[NM_CANDIDATES];
                    for (unsigned i = 0; i < NM_CANDIDATES; i++)
                    {
                        sc[i] = score[b][r][ids[i]];
                    }
                    unsigned c = choose(sc);
                    if (c == NM_CANDIDATES)
                    {
                        return NAN;
                    }
                    if (c == ep->target_index)
                    {
                        acc += transition[s][r];
                    }
                }

                total += acc;
                games++;
            }
        }
    }

    return games ? total / (double)games : NAN;
}

void nm_population_lexicon(const NMPopulation *population,
                           NMMessage lexicon[NM_AGENTS][9])
{
    if (population == NULL || lexicon == NULL)
    {
        return;
    }

    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        for (unsigned c = 0; c < NM_CONCEPTS; c++)
        {
            nm_sender_message(&population->agent[a].genome, concept_of(c), &lexicon[a][c]);
        }
    }
}

double nm_message_agreement(const NMMessage lexicon[NM_AGENTS][9], NMPairSet pairs)
{
    if (lexicon == NULL)
    {
        return NAN;
    }

    size_t same = 0;
    size_t cells = 0;

    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        for (unsigned b = a + 1; b < NM_AGENTS; b++)
        {
            if (!pair_in_set(a, b, pairs))
            {
                continue;
            }
            for (unsigned c = 0; c < NM_CONCEPTS; c++)
            {
                same += (lexicon[a][c].symbol[0] == lexicon[b][c].symbol[0] &&
                         lexicon[a][c].symbol[1] == lexicon[b][c].symbol[1]);
                cells++;
            }
        }
    }

    return cells ? (double)same / (double)cells : NAN;
}

/* I(X;Y)/H(Y) over the nine equiprobable concepts, X = symbol in `slot`,
   Y = colour (attribute 0) or shape (attribute 1). */
static double nmi_slot_attribute(const NMMessage lexicon9[9], unsigned slot,
                                 unsigned attribute)
{
    double joint[NM_VOCAB_SIZE][3] = {{0.0}};
    double px[NM_VOCAB_SIZE] = {0.0};
    double py[3] = {0.0};
    const double w = 1.0 / (double)NM_CONCEPTS;

    for (unsigned c = 0; c < NM_CONCEPTS; c++)
    {
        unsigned x = lexicon9[c].symbol[slot];
        unsigned y = (attribute == 0) ? c / NM_SHAPES : c % NM_SHAPES;
        joint[x][y] += w;
        px[x] += w;
        py[y] += w;
    }

    double mi = 0.0;
    double hy = 0.0;

    for (unsigned y = 0; y < 3; y++)
    {
        if (py[y] > 0.0)
        {
            hy -= py[y] * log(py[y]);
        }
    }
    for (unsigned x = 0; x < NM_VOCAB_SIZE; x++)
    {
        for (unsigned y = 0; y < 3; y++)
        {
            if (joint[x][y] > 0.0)
            {
                mi += joint[x][y] * log(joint[x][y] / (px[x] * py[y]));
            }
        }
    }

    if (!(hy > 0.0))
    {
        return NAN;
    }

    double nmi = mi / hy;
    /* Guard rounding just outside [0, 1]. */
    if (nmi < 0.0)
    {
        nmi = 0.0;
    }
    if (nmi > 1.0)
    {
        nmi = 1.0;
    }
    return nmi;
}

double nm_attribute_slot_alignment(const NMMessage lexicon9[9])
{
    if (lexicon9 == NULL)
    {
        return NAN;
    }
    for (unsigned c = 0; c < NM_CONCEPTS; c++)
    {
        if (!message_valid(lexicon9[c]))
        {
            return NAN;
        }
    }

    double direct = 0.5 * (nmi_slot_attribute(lexicon9, 0, 0) +
                           nmi_slot_attribute(lexicon9, 1, 1));
    double swapped = 0.5 * (nmi_slot_attribute(lexicon9, 0, 1) +
                            nmi_slot_attribute(lexicon9, 1, 0));

    return direct > swapped ? direct : swapped;
}

double nm_population_alignment(const NMMessage lexicon[NM_AGENTS][9])
{
    if (lexicon == NULL)
    {
        return NAN;
    }

    double sum = 0.0;

    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        double v = nm_attribute_slot_alignment(lexicon[a]);
        if (isnan(v))
        {
            return NAN;
        }
        sum += v;
    }

    return sum / (double)NM_AGENTS;
}

double nm_mean_distinct_messages(const NMMessage lexicon[NM_AGENTS][9])
{
    if (lexicon == NULL)
    {
        return NAN;
    }

    double sum = 0.0;

    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        bool used[NM_MESSAGES] = {false};
        unsigned distinct = 0;

        for (unsigned c = 0; c < NM_CONCEPTS; c++)
        {
            if (!message_valid(lexicon[a][c]))
            {
                return NAN;
            }
            unsigned m = index_of(lexicon[a][c]);
            if (!used[m])
            {
                used[m] = true;
                distinct++;
            }
        }
        sum += distinct;
    }

    return sum / (double)NM_AGENTS;
}

double nm_heldout_collision_rate(const NMMessage lexicon[NM_AGENTS][9])
{
    if (lexicon == NULL)
    {
        return NAN;
    }

    unsigned collisions = 0;
    unsigned cells = 0;

    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        for (unsigned h = 0; h < NM_CONCEPTS; h++)
        {
            if (nm_is_training_concept(concept_of(h)))
            {
                continue;
            }
            bool collides = false;
            for (unsigned t = 0; t < NM_CONCEPTS; t++)
            {
                if (nm_is_training_concept(concept_of(t)) &&
                    index_of(lexicon[a][t]) == index_of(lexicon[a][h]))
                {
                    collides = true;
                }
            }
            collisions += collides;
            cells++;
        }
    }

    return (double)collisions / (double)cells;
}
