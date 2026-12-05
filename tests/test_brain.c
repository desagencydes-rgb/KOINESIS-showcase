/* NN-01 / NN-02 / T03 / T04 / T08: sender and receiver networks.
   Link: tests/test_brain.c src/brain.c src/game.c src/data.c src/rng.c */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "../src/brain_internal.h"

static void zero_genome(NMGenome *g)
{
    for (unsigned i = 0; i < NM_GENOME_PARAMS; i++)
    {
        g->gene[i] = 0.0f;
    }
}

static bool near(float a, float b)
{
    return fabsf(a - b) < 1e-6f;
}

static void test_zero_weights(void)
{
    NMGenome g;
    zero_genome(&g);

    float logits[NM_SENDER_OUTPUTS];
    assert(nm_sender_logits(&g, (NMConcept){2, 1}, logits));
    for (unsigned k = 0; k < NM_SENDER_OUTPUTS; k++)
    {
        assert(logits[k] == 0.0f);
    }

    /* All logits tie -> lowest symbol in both positions. */
    NMMessage m;
    nm_sender_message(&g, (NMConcept){2, 1}, &m);
    assert(m.symbol[0] == 0 && m.symbol[1] == 0);

    float s = nm_receiver_score(&g, (NMMessage){{3, 2}}, (NMConcept){1, 0});
    assert(s == 0.0f);
    printf("T03 zero-weight sender/receiver passed\n");
}

static void test_sender_offsets(void)
{
    NMGenome g;
    zero_genome(&g);

    /* Output biases alone choose symbols: group 0 -> 2, group 1 -> 1. */
    g.gene[NM_S_B2 + 2] = 1.0f;
    g.gene[NM_S_B2 + 4 + 1] = 0.5f;
    NMMessage m;
    nm_sender_message(&g, (NMConcept){0, 1}, &m);
    assert(m.symbol[0] == 2 && m.symbol[1] == 1);

    /* Path colour0 -> hidden 0 -> logit 7 (group 1, symbol 3).
       W1[0][0] is gene 0, W2[7][0] is gene 84 + 7*12 = 168. */
    zero_genome(&g);
    g.gene[NM_S_W1 + 0] = 1.0f;
    g.gene[NM_S_W2 + 7 * NM_HIDDEN + 0] = 2.0f;
    assert(NM_S_W2 + 7 * NM_HIDDEN == 168u);

    float logits[NM_SENDER_OUTPUTS];
    assert(nm_sender_logits(&g, (NMConcept){0, 2}, logits));
    assert(near(logits[7], 2.0f * tanhf(1.0f)));
    for (unsigned k = 0; k < 7; k++)
    {
        assert(logits[k] == 0.0f);
    }
    nm_sender_message(&g, (NMConcept){0, 2}, &m);
    assert(m.symbol[0] == 0 && m.symbol[1] == 3);

    /* Colour 1 never reaches hidden 0, so the logit stays 0. */
    assert(nm_sender_logits(&g, (NMConcept){1, 2}, logits));
    assert(logits[7] == 0.0f);

    /* Hidden bias: gene 72 + 3 drives hidden 3 for every input. */
    zero_genome(&g);
    g.gene[NM_S_B1 + 3] = 0.5f;
    g.gene[NM_S_W2 + 1 * NM_HIDDEN + 3] = 1.0f;
    assert(nm_sender_logits(&g, (NMConcept){2, 2}, logits));
    assert(near(logits[1], tanhf(0.5f)));
    printf("NN-01 sender genome offsets passed\n");
}

static void test_receiver_offsets(void)
{
    NMGenome g;
    zero_genome(&g);

    /* Output bias is the last gene. */
    g.gene[380] = 0.7f;
    assert(near(nm_receiver_score(&g, (NMMessage){{1, 1}}, (NMConcept){0, 0}),
                0.7f));

    /* Candidate colour 0 (input 8) -> hidden 0 -> output weight 1. */
    zero_genome(&g);
    g.gene[NM_R_W1 + 0 * NM_RECEIVER_INPUTS + 8] = 1.0f;
    g.gene[NM_R_W2 + 0] = 1.0f;
    assert(NM_R_W1 + 8 == 196u && NM_R_W2 == 368u);
    assert(near(nm_receiver_score(&g, (NMMessage){{0, 0}}, (NMConcept){0, 2}),
                tanhf(1.0f)));
    assert(nm_receiver_score(&g, (NMMessage){{0, 0}}, (NMConcept){1, 2}) == 0.0f);

    /* Message symbol 1 == 2 is input 4 + 2 = 6; hidden unit 11, bias used. */
    zero_genome(&g);
    g.gene[NM_R_W1 + 11 * NM_RECEIVER_INPUTS + 6] = 1.0f;
    g.gene[NM_R_B1 + 11] = -0.25f;
    g.gene[NM_R_W2 + 11] = 2.0f;
    assert(NM_R_W1 + 11 * NM_RECEIVER_INPUTS + 6 == 348u);
    assert(near(nm_receiver_score(&g, (NMMessage){{3, 2}}, (NMConcept){1, 1}),
                2.0f * tanhf(0.75f)));
    assert(near(nm_receiver_score(&g, (NMMessage){{3, 1}}, (NMConcept){1, 1}),
                2.0f * tanhf(-0.25f)));
    printf("NN-01 receiver genome offsets passed\n");
}

static void test_invalid_inputs(void)
{
    NMGenome g;
    zero_genome(&g);
    NMMessage m;

    nm_sender_message(&g, (NMConcept){3, 0}, &m);
    assert(m.symbol[0] == NM_VOCAB_SIZE && m.symbol[1] == NM_VOCAB_SIZE);
    nm_sender_message(NULL, (NMConcept){0, 0}, &m);
    assert(m.symbol[0] == NM_VOCAB_SIZE);
    nm_sender_message(&g, (NMConcept){0, 0}, NULL); /* must not crash */

    assert(isnan(nm_receiver_score(NULL, (NMMessage){{0, 0}}, (NMConcept){0, 0})));
    assert(isnan(nm_receiver_score(&g, (NMMessage){{4, 0}}, (NMConcept){0, 0})));
    assert(isnan(nm_receiver_score(&g, (NMMessage){{0, 0}}, (NMConcept){0, 3})));

    float logits[NM_SENDER_OUTPUTS];
    assert(!nm_sender_logits(&g, (NMConcept){0, 3}, logits));
    printf("Invalid neural inputs rejected\n");
}

/* Random genomes at the clamp limit: scores finite, deterministic, and
   independent of where the candidate sits in the episode (T04). */
static void test_random_finite_and_order_free(void)
{
    NMRng rng;
    nm_rng_seed(&rng, 7);

    for (int trial = 0; trial < 200; trial++)
    {
        NMGenome g;
        for (unsigned i = 0; i < NM_GENOME_PARAMS; i++)
        {
            g.gene[i] = (2.0f * nm_rng_uniform(&rng) - 1.0f) * 3.0f;
        }

        for (uint8_t c = 0; c < 3; c++)
        {
            for (uint8_t s = 0; s < 3; s++)
            {
                NMMessage m1, m2;
                nm_sender_message(&g, (NMConcept){c, s}, &m1);
                nm_sender_message(&g, (NMConcept){c, s}, &m2);
                assert(m1.symbol[0] == m2.symbol[0] && m1.symbol[1] == m2.symbol[1]);
                assert(m1.symbol[0] < NM_VOCAB_SIZE && m1.symbol[1] < NM_VOCAB_SIZE);

                float a = nm_receiver_score(&g, m1, (NMConcept){c, s});
                float b = nm_receiver_score(&g, m1, (NMConcept){c, s});
                assert(isfinite(a) && a == b);
                /* |score| <= |b2| + sum|w2| <= 3 + 12*3 */
                assert(fabsf(a) <= 39.0f);
            }
        }

        /* Permuting candidates permutes the choice, not the scores. */
        NMEpisode e = {{{0, 1}, {1, 2}, {2, 2}}, 1};
        NMEpisode p = {{{2, 2}, {0, 1}, {1, 2}}, 2};
        NMRng r1, r2;
        nm_rng_seed(&r1, 1);
        nm_rng_seed(&r2, 1);
        NMGameResult x = nm_play_game(&g, &g, &e, 0.0f, &r1);
        NMGameResult y = nm_play_game(&g, &g, &p, 0.0f, &r2);
        assert(x.chosen_index < NM_CANDIDATES && y.chosen_index < NM_CANDIDATES);
        const uint8_t map[3] = {1, 2, 0}; /* index in e -> index in p */
        float sx[3];
        for (unsigned i = 0; i < 3; i++)
        {
            NMMessage m;
            nm_sender_message(&g, e.candidates[e.target_index], &m);
            sx[i] = nm_receiver_score(&g, m, e.candidates[i]);
        }
        bool tie = (sx[0] == sx[1]) || (sx[0] == sx[2]) || (sx[1] == sx[2]);
        if (!tie)
        {
            assert(map[x.chosen_index] == y.chosen_index);
            assert(x.correct == y.correct);
        }
    }
    printf("T04 finite, deterministic, order-independent scores passed\n");
}

/* T08: oracle through the real game must solve every possible episode on a
   clean channel: 9 targets x 3 positions x ordered distractor pairs. */
static void test_oracle(void)
{
    NMGenome oracle;
    nm_build_oracle_genome(&oracle);

    for (uint8_t c = 0; c < 3; c++)
    {
        for (uint8_t s = 0; s < 3; s++)
        {
            NMMessage m;
            nm_sender_message(&oracle, (NMConcept){c, s}, &m);
            assert(m.symbol[0] == c && m.symbol[1] == s);
        }
    }

    unsigned games = 0;
    NMRng rng;
    nm_rng_seed(&rng, 0);

    for (unsigned t = 0; t < 9; t++)
    {
        for (unsigned d1 = 0; d1 < 9; d1++)
        {
            for (unsigned d2 = 0; d2 < 9; d2++)
            {
                if (d1 == t || d2 == t || d1 == d2)
                {
                    continue;
                }
                for (uint8_t pos = 0; pos < 3; pos++)
                {
                    NMEpisode e;
                    unsigned ids[3];
                    ids[pos] = t;
                    ids[(pos + 1) % 3] = d1;
                    ids[(pos + 2) % 3] = d2;
                    for (unsigned i = 0; i < 3; i++)
                    {
                        e.candidates[i] = (NMConcept){(uint8_t)(ids[i] / 3), (uint8_t)(ids[i] % 3)};
                    }
                    e.target_index = pos;
                    NMGameResult r = nm_play_game(&oracle, &oracle, &e, 0.0f, &rng);
                    assert(r.correct);
                    games++;
                }
            }
        }
    }
    assert(games == 9u * 8u * 7u * 3u);
    printf("T08 oracle solved %u/%u clean episodes\n", games, games);
}

int main(void)
{
    test_zero_weights();
    test_sender_offsets();
    test_receiver_offsets();
    test_invalid_inputs();
    test_random_finite_and_order_free();
    test_oracle();
    printf("All brain tests passed!\n");
    return 0;
}
