/* MET-01 / MET-02 / T02 / T08 / T11: evaluation sets and metrics.
   Link: tests/test_metrics.c src/metrics.c src/brain.c src/game.c src/data.c src/rng.c */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "../src/brain_internal.h"
#include "../src/metrics_internal.h"

static NMEpisode buffer[NM_EVAL_SEEN_COUNT];

static bool same_concept(NMConcept a, NMConcept b)
{
    return a.color == b.color && a.shape == b.shape;
}

static void test_eval_sets(void)
{
    const NMEvalSet sets[3] = {NM_EVAL_TRAIN, NM_EVAL_SEEN, NM_EVAL_HELDOUT};
    const size_t expected[3] = {360, 1008, 504};

    for (unsigned k = 0; k < 3; k++)
    {
        size_t n = nm_build_eval_set(sets[k], buffer, NM_EVAL_SEEN_COUNT);
        assert(n == expected[k]);

        size_t position_count[3] = {0, 0, 0};
        for (size_t e = 0; e < n; e++)
        {
            const NMEpisode *ep = &buffer[e];
            assert(ep->target_index < 3);
            position_count[ep->target_index]++;
            NMConcept t = ep->candidates[ep->target_index];

            for (unsigned i = 0; i < 3; i++)
            {
                assert(ep->candidates[i].color < 3 && ep->candidates[i].shape < 3);
                for (unsigned j = i + 1; j < 3; j++)
                {
                    assert(!same_concept(ep->candidates[i], ep->candidates[j]));
                }
                /* TRAIN set must never show a held-out concept anywhere. */
                if (sets[k] == NM_EVAL_TRAIN)
                {
                    assert(nm_is_training_concept(ep->candidates[i]));
                }
            }
            if (sets[k] == NM_EVAL_HELDOUT)
            {
                assert(t.color == t.shape);
            }
            else
            {
                assert(t.color != t.shape);
            }
        }
        assert(position_count[0] == n / 3 && position_count[1] == n / 3 &&
               position_count[2] == n / 3);
    }

    assert(nm_build_eval_set(NM_EVAL_SEEN, buffer, 10) == 0);
    assert(nm_build_eval_set((NMEvalSet)7, buffer, NM_EVAL_SEEN_COUNT) == 0);
    assert(nm_build_eval_set(NM_EVAL_SEEN, NULL, NM_EVAL_SEEN_COUNT) == 0);
    printf("Eval sets: sizes 360/1008/504, distinct, balanced, split-respecting\n");
}

static void fill_population(NMPopulation *p, const NMGenome *g)
{
    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        p->agent[a].id = a;
        p->agent[a].genome = *g;
    }
}

static void random_population(NMPopulation *p, uint64_t seed, float scale)
{
    NMRng rng;
    nm_rng_seed(&rng, seed);
    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        p->agent[a].id = a;
        for (unsigned i = 0; i < NM_GENOME_PARAMS; i++)
        {
            p->agent[a].genome.gene[i] = (2.0f * nm_rng_uniform(&rng) - 1.0f) * scale;
        }
    }
}

static void test_baselines(void)
{
    NMPopulation pop;
    NMGenome g;

    /* Oracle: 100% clean on every set and pair set. */
    nm_build_oracle_genome(&g);
    fill_population(&pop, &g);
    for (int s = 0; s < 3; s++)
    {
        size_t n = nm_build_eval_set((NMEvalSet)s, buffer, NM_EVAL_SEEN_COUNT);
        for (int ps = 0; ps < 3; ps++)
        {
            assert(nm_population_accuracy(&pop, (NMPairSet)ps, buffer, n, 0.0f) == 1.0);
        }
    }

    /* Zero genome: one message, all scores tie, listener always picks
       index 0. Balanced positions make accuracy exactly 1/3. */
    for (unsigned i = 0; i < NM_GENOME_PARAMS; i++)
    {
        g.gene[i] = 0.0f;
    }
    fill_population(&pop, &g);
    size_t n = nm_build_eval_set(NM_EVAL_HELDOUT, buffer, NM_EVAL_SEEN_COUNT);
    assert(fabs(nm_population_accuracy(&pop, NM_PAIRS_ALL, buffer, n, 0.0f) - 1.0 / 3.0) < 1e-12);
    assert(fabs(nm_population_accuracy(&pop, NM_PAIRS_ALL, buffer, n, 0.1f) - 1.0 / 3.0) < 1e-12);

    /* Uniform random listener: Monte-Carlo chance level. */
    NMRng rng;
    nm_rng_seed(&rng, 99);
    size_t hits = 0, trials = 0;
    for (int rep = 0; rep < 200; rep++)
    {
        for (size_t e = 0; e < n; e++)
        {
            uint32_t pick;
            assert(nm_rng_bounded(&rng, 3, &pick));
            hits += (pick == buffer[e].target_index);
            trials++;
        }
    }
    double chance = (double)hits / (double)trials;
    assert(fabs(chance - 1.0 / 3.0) < 0.005);
    printf("Baselines: oracle clean = 1.0, zero-genome = 1/3 exactly, random listener = %.4f\n", chance);
}

/* p = 0 exact accuracy must equal the real game outcome, episode by episode. */
static void test_clean_matches_game(void)
{
    NMPopulation pop;
    random_population(&pop, 5, 1.5f);
    size_t n = nm_build_eval_set(NM_EVAL_SEEN, buffer, NM_EVAL_SEEN_COUNT);
    NMRng rng;
    nm_rng_seed(&rng, 1);

    size_t wins = 0, games = 0;
    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        for (unsigned b = 0; b < NM_AGENTS; b++)
        {
            if (a == b)
            {
                continue;
            }
            for (size_t e = 0; e < n; e++)
            {
                NMGameResult r = nm_play_game(&pop.agent[a].genome, &pop.agent[b].genome,
                                              &buffer[e], 0.0f, &rng);
                assert(r.chosen_index < NM_CANDIDATES);
                double x = nm_expected_episode_accuracy(&pop.agent[a].genome,
                                                        &pop.agent[b].genome, &buffer[e], 0.0f);
                assert(x == (r.correct ? 1.0 : 0.0));
                wins += r.correct;
                games++;
            }
        }
    }
    double acc = nm_population_accuracy(&pop, NM_PAIRS_ALL, buffer, n, 0.0f);
    assert(fabs(acc - (double)wins / (double)games) < 1e-12);
    printf("Clean exact accuracy matches nm_play_game on %zu games\n", games);
}

/* Exact noisy expectation agrees with Monte-Carlo play through game.c. */
static void test_noisy_matches_monte_carlo(void)
{
    NMPopulation pop;
    NMGenome oracle;
    nm_build_oracle_genome(&oracle);
    fill_population(&pop, &oracle);
    random_population(&pop, 11, 1.5f);
    pop.agent[0].genome = oracle;
    pop.agent[1].genome = oracle;

    size_t n = nm_build_eval_set(NM_EVAL_HELDOUT, buffer, NM_EVAL_SEEN_COUNT);
    const unsigned pairs[3][2] = {{0, 1}, {2, 3}, {4, 6}};

    for (unsigned k = 0; k < 3; k++)
    {
        const NMGenome *s = &pop.agent[pairs[k][0]].genome;
        const NMGenome *l = &pop.agent[pairs[k][1]].genome;
        double exact = 0.0;
        for (size_t e = 0; e < n; e++)
        {
            exact += nm_expected_episode_accuracy(s, l, &buffer[e], 0.1f);
        }
        exact /= (double)n;

        NMRng rng;
        nm_rng_seed(&rng, 1234 + k);
        size_t wins = 0, games = 0;
        for (int rep = 0; rep < 400; rep++)
        {
            for (size_t e = 0; e < n; e++)
            {
                NMGameResult r = nm_play_game(s, l, &buffer[e], 0.1f, &rng);
                wins += r.correct;
                games++;
            }
        }
        double mc = (double)wins / (double)games;
        /* 201,600 games: standard error < 0.0012 */
        assert(fabs(exact - mc) < 0.006);
        printf("  pair %u->%u  exact=%.4f  monte-carlo=%.4f\n", pairs[k][0], pairs[k][1], exact, mc);
    }

    /* Population routine equals the per-episode routine. */
    double sum = 0.0;
    size_t cnt = 0;
    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        for (unsigned b = 0; b < NM_AGENTS; b++)
        {
            if (a == b || (a / 4) != (b / 4))
            {
                continue;
            }
            for (size_t e = 0; e < n; e++)
            {
                sum += nm_expected_episode_accuracy(&pop.agent[a].genome, &pop.agent[b].genome,
                                                    &buffer[e], 0.1f);
                cnt++;
            }
        }
    }
    assert(fabs(sum / (double)cnt -
                nm_population_accuracy(&pop, NM_PAIRS_WITHIN, buffer, n, 0.1f)) < 1e-12);

    /* Oracle with noise is strictly below 1 and above chance. */
    NMPopulation op;
    fill_population(&op, &oracle);
    double on = nm_population_accuracy(&op, NM_PAIRS_ALL, buffer, n, 0.1f);
    assert(on < 1.0 && on > 0.81);
    printf("Noisy exact accuracy matches Monte-Carlo; oracle at p=0.1 = %.4f\n", on);

    assert(isnan(nm_population_accuracy(&op, NM_PAIRS_ALL, buffer, n, 1.5f)));
    assert(isnan(nm_population_accuracy(NULL, NM_PAIRS_ALL, buffer, n, 0.0f)));
    assert(isnan(nm_expected_episode_accuracy(&oracle, &oracle, NULL, 0.0f)));
}

static void set_lexicon(NMMessage lex[9], int kind)
{
    for (unsigned c = 0; c < 9; c++)
    {
        unsigned col = c / 3, sh = c % 3;
        switch (kind)
        {
        case 0: /* compositional (color, shape) */
            lex[c] = (NMMessage){{(uint8_t)col, (uint8_t)sh}};
            break;
        case 1: /* compositional, slots swapped */
            lex[c] = (NMMessage){{(uint8_t)sh, (uint8_t)col}};
            break;
        case 2: /* collapsed */
            lex[c] = (NMMessage){{1, 2}};
            break;
        default: /* holistic: concept id written in base 4 */
            lex[c] = (NMMessage){{(uint8_t)(c / 4), (uint8_t)(c % 4)}};
            break;
        }
    }
}

static void test_alignment_and_agreement(void)
{
    NMMessage lex[NM_AGENTS][9];

    set_lexicon(lex[0], 0);
    assert(fabs(nm_attribute_slot_alignment(lex[0]) - 1.0) < 1e-12);
    set_lexicon(lex[0], 1);
    assert(fabs(nm_attribute_slot_alignment(lex[0]) - 1.0) < 1e-12);
    set_lexicon(lex[0], 2);
    assert(nm_attribute_slot_alignment(lex[0]) == 0.0);
    set_lexicon(lex[0], 3);
    double holistic = nm_attribute_slot_alignment(lex[0]);
    assert(holistic > 0.0 && holistic < 0.75);
    lex[0][4] = (NMMessage){{4, 0}};
    assert(isnan(nm_attribute_slot_alignment(lex[0])));

    /* Group 0 compositional, group 1 swapped: identical within groups,
       agreeing between groups only on the 3 diagonal concepts. */
    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        set_lexicon(lex[a], a < 4 ? 0 : 1);
    }
    assert(nm_message_agreement((const NMMessage (*)[9])lex, NM_PAIRS_WITHIN) == 1.0);
    assert(fabs(nm_message_agreement((const NMMessage (*)[9])lex, NM_PAIRS_BETWEEN) - 1.0 / 3.0) < 1e-12);
    assert(fabs(nm_message_agreement((const NMMessage (*)[9])lex, NM_PAIRS_ALL) - (12.0 + 16.0 / 3.0) / 28.0) < 1e-12);
    assert(fabs(nm_population_alignment((const NMMessage (*)[9])lex) - 1.0) < 1e-12);
    assert(nm_mean_distinct_messages((const NMMessage (*)[9])lex) == 9.0);

    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        set_lexicon(lex[a], 2);
    }
    assert(nm_message_agreement((const NMMessage (*)[9])lex, NM_PAIRS_ALL) == 1.0); /* agreement without information */
    assert(nm_population_alignment((const NMMessage (*)[9])lex) == 0.0);
    assert(nm_mean_distinct_messages((const NMMessage (*)[9])lex) == 1.0);
    printf("Alignment: compositional=1, swapped=1, collapsed=0, holistic=%.3f; agreement toys pass\n",
           holistic);

    /* Held-out collision diagnostic: compositional codes give every diagonal
       concept its own message; a collapsed code collides everywhere. */
    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        set_lexicon(lex[a], 0);
    }
    assert(nm_heldout_collision_rate((const NMMessage (*)[9])lex) == 0.0);
    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        set_lexicon(lex[a], 2);
    }
    assert(nm_heldout_collision_rate((const NMMessage (*)[9])lex) == 1.0);
    /* One agent maps (1,1) onto its message for (1,0): 1 of 24 cells. */
    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        set_lexicon(lex[a], 0);
    }
    lex[3][4] = lex[3][3];
    assert(fabs(nm_heldout_collision_rate((const NMMessage (*)[9])lex) - 1.0 / 24.0) < 1e-12);
    printf("Held-out collision rate: 0 compositional, 1 collapsed, 1/24 single collision\n");
}

int main(void)
{
    test_eval_sets();
    test_baselines();
    test_clean_matches_game();
    test_noisy_matches_monte_carlo();
    test_alignment_and_agreement();
    printf("All metrics tests passed!\n");
    return 0;
}
