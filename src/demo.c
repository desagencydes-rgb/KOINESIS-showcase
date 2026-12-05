/* demo.c - terminal demonstration (DEMO-01).
 *
 * Everything printed is computed live by the real modules. Sample games are
 * displayed step by step and then cross-checked against nm_play_game with an
 * identical RNG state, so the narration cannot drift from the engine.
 * The demo uses its own RNG (seed ^ constant); training streams are untouched.
 */
#include "demo_internal.h"
#include "brain_internal.h"
#include "evolution_internal.h"
#include "metrics_internal.h"
#include <inttypes.h>
#include <math.h>
#include <stdio.h>

static const char *COLOURS[3] = {"red", "green", "blue"};
static const char *SHAPES[3] = {"circle", "square", "triangle"};

static void concept_name(NMConcept c, char *buf, size_t n)
{
    snprintf(buf, n, "%s %s", COLOURS[c.color], SHAPES[c.shape]);
}

static void message_text(NMMessage m, char out[3])
{
    out[0] = (char)('A' + m.symbol[0]);
    out[1] = (char)('A' + m.symbol[1]);
    out[2] = '\0';
}

static void print_lexicon(const NMPopulation *p)
{
    NMMessage lex[NM_AGENTS][9];
    nm_population_lexicon(p, lex);

    printf("            concept: ");
    for (unsigned c = 0; c < 9; c++)
    {
        printf(" %c%c%s", "RGB"[c / 3], "cst"[c % 3], (c / 3 == c % 3) ? "*" : " ");
    }
    printf("   (* = held-out)\n");
    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        printf("   agent %u (group %u):  ", a, a / 4);
        for (unsigned c = 0; c < 9; c++)
        {
            char t[3];
            message_text(lex[a][c], t);
            printf(" %s  ", t);
        }
        printf("\n");
    }
    printf("   message agreement: all pairs %.2f | within groups %.2f | between groups %.2f\n",
           nm_message_agreement((const NMMessage (*)[9])lex, NM_PAIRS_ALL), nm_message_agreement((const NMMessage (*)[9])lex, NM_PAIRS_WITHIN),
           nm_message_agreement((const NMMessage (*)[9])lex, NM_PAIRS_BETWEEN));
    printf("   attribute-slot alignment (proxy, 0..1): %.2f | distinct messages per agent: %.1f of 9\n",
           nm_population_alignment((const NMMessage (*)[9])lex), nm_mean_distinct_messages((const NMMessage (*)[9])lex));
}

static void bar(double v, char out[21])
{
    int n = (int)(v * 20.0 + 0.5);
    for (int i = 0; i < 20; i++)
    {
        out[i] = i < n ? '#' : '.';
    }
    out[20] = '\0';
}

static void demo_progress(const NMRunSpec *spec, const NMEvalRecord *clean,
                          double cpu_ms, void *user)
{
    (void)spec;
    (void)user;
    char b1[21], b2[21];
    bar(clean->train_within, b1);
    bar(clean->unseen_within, b2);
    printf("   gen %6" PRIu32 "  train [%s] %.3f   held-out [%s] %.3f   %6.1f s\n",
           clean->generation, b1, clean->train_within, b2, clean->unseen_within,
           cpu_ms / 1000.0);
    fflush(stdout);
}

/* Narrate one game, then confirm nm_play_game agrees from the same RNG state. */
static bool show_game(const NMPopulation *p, unsigned speaker, unsigned listener,
                      const NMEpisode *e, float noise, NMRng *rng)
{
    NMRng replay = *rng;
    const NMGenome *sg = &p->agent[speaker].genome;
    const NMGenome *lg = &p->agent[listener].genome;
    NMConcept target = e->candidates[e->target_index];
    char name[40], sent_t[3], recv_t[3];

    NMMessage sent, received;
    nm_sender_message(sg, target, &sent);
    received = sent;
    if (!nm_corrupt_message(rng, &received, noise))
    {
        return false;
    }
    message_text(sent, sent_t);
    message_text(received, recv_t);
    concept_name(target, name, sizeof name);

    printf("   agent %u sees \"%s\"%s -> says %s", speaker, name,
           nm_is_training_concept(target) ? "" : " (HELD-OUT)", sent_t);
    if (sent.symbol[0] != received.symbol[0] || sent.symbol[1] != received.symbol[1])
    {
        printf(" -> channel noise -> agent %u hears %s\n", listener, recv_t);
    }
    else
    {
        printf(" -> agent %u hears %s\n", listener, recv_t);
    }

    unsigned best = 0;
    float scores[NM_CANDIDATES];
    for (unsigned i = 0; i < NM_CANDIDATES; i++)
    {
        scores[i] = nm_receiver_score(lg, received, e->candidates[i]);
        if (scores[i] > scores[best])
        {
            best = i;
        }
    }
    for (unsigned i = 0; i < NM_CANDIDATES; i++)
    {
        concept_name(e->candidates[i], name, sizeof name);
        printf("      candidate %u: %-16s score %+7.3f%s\n", i, name, (double)scores[i],
               i == best ? "  <- chosen" : "");
    }
    bool correct = best == e->target_index;
    printf("      result: %s\n", correct ? "CORRECT" : "wrong");

    NMGameResult check = nm_play_game(sg, lg, e, noise, &replay);
    if (check.chosen_index != best || check.correct != correct)
    {
        printf("      !! narration disagrees with nm_play_game\n");
        return false;
    }
    return true;
}

bool nm_run_demo(const NMRunSpec *spec)
{
    if (spec == NULL)
    {
        return false;
    }
    const NMConfig *c = &spec->config;

    printf("==============================================================\n");
    printf(" KOINESIS - evolving a shared code between 8 neural agents\n");
    printf("==============================================================\n");
    printf("Condition %s: %s partners, training channel noise %.2f, seed %" PRIu32 "\n",
           nm_condition_code(c->topology, c->train_noise),
           c->topology == NM_RESTRICTED ? "restricted (groups 0-3 | 4-7)" : "mixed (any other agent)",
           (double)c->train_noise, c->seed);
    printf("Budget: %" PRIu32 " generations, %" PRIu32 " games per role per candidate, (1+2) mutation ES\n\n",
           c->generations, c->evaluation_games_per_role);

    printf("1) World: 9 concepts = 3 colours x 3 shapes\n");
    for (uint8_t col = 0; col < 3; col++)
    {
        printf("   %-6s", COLOURS[col]);
        for (uint8_t sh = 0; sh < 3; sh++)
        {
            NMConcept k = {col, sh};
            printf("  %-9s:%s", SHAPES[sh], nm_is_training_concept(k) ? "train   " : "HELD-OUT");
        }
        printf("\n");
    }
    printf("   Held-out concepts are never a target or a candidate during evolution.\n\n");

    printf("2) Agents: 8 genomes x 381 floats. Sender 6->12->8 picks 2 symbols from {A,B,C,D};\n");
    printf("   receiver 14->12->1 scores each of 3 candidates. No meanings are hard-coded.\n\n");

    NMGenome oracle;
    nm_build_oracle_genome(&oracle);
    NMPopulation op;
    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        op.agent[a].id = a;
        op.agent[a].genome = oracle;
    }
    NMEpisode held[NM_EVAL_HELDOUT_COUNT];
    size_t nh = nm_build_eval_set(NM_EVAL_HELDOUT, held, NM_EVAL_HELDOUT_COUNT);
    printf("3) Engine sanity check: a HAND-WIRED oracle genome (not learned) scores\n");
    printf("   %.3f on held-out games over a clean channel, %.3f at noise 0.10.\n\n",
           nm_population_accuracy(&op, NM_PAIRS_ALL, held, nh, 0.0f),
           nm_population_accuracy(&op, NM_PAIRS_ALL, held, nh, NM_EVAL_NOISE));

    NMRng master;
    NMEvolutionStreams streams;
    NMPopulation initial;
    nm_rng_seed(&master, c->seed);
    nm_seed_evolution_streams(&streams, &master);
    if (!nm_initialize_population(&initial, &streams, spec->initial_scale))
    {
        return false;
    }
    printf("4) Generation 0 (random genomes): messages each agent sends per concept\n");
    print_lexicon(&initial);
    printf("\n5) Evolution (accuracy of within-group pairs, clean channel; chance = 0.333)\n");

    NMRunResult result;
    NMPopulation final_pop;
    if (!nm_run_logged(spec, NULL, NULL, &result, &final_pop, demo_progress, NULL))
    {
        return false;
    }

    printf("\n6) Final generation: messages each agent sends per concept\n");
    print_lexicon(&final_pop);

    printf("\n7) Sample games (noise %.2f channel; demo RNG separate from training)\n",
           (double)NM_EVAL_NOISE);
    NMRng demo_rng;
    nm_rng_seed(&demo_rng, (uint64_t)c->seed ^ UINT64_C(0xD3E0));
    NMEpisode seen[NM_EVAL_SEEN_COUNT];
    size_t ns = nm_build_eval_set(NM_EVAL_SEEN, seen, NM_EVAL_SEEN_COUNT);
    for (unsigned k = 0; k < 6; k++)
    {
        uint32_t pick, sp, ls;
        bool heldout = k >= 3;
        if (!nm_rng_bounded(&demo_rng, (uint32_t)(heldout ? nh : ns), &pick) ||
            !nm_rng_bounded(&demo_rng, NM_AGENTS, &sp) ||
            !nm_rng_bounded(&demo_rng, 3, &ls))
        {
            return false;
        }
        /* listener: another member of the speaker's group */
        unsigned group = sp / 4u, slot = 0, listener = 0;
        for (unsigned a = group * 4u; a < group * 4u + 4u; a++)
        {
            if (a == sp)
            {
                continue;
            }
            if (slot++ == ls)
            {
                listener = a;
            }
        }
        if (k == 3)
        {
            printf("   --- held-out targets (never seen during evolution) ---\n");
        }
        if (!show_game(&final_pop, sp, listener, heldout ? &held[pick] : &seen[pick],
                       NM_EVAL_NOISE, &demo_rng))
        {
            return false;
        }
    }

    const NMEvalRecord *f0 = &result.final[0];
    const NMEvalRecord *f1 = &result.final[1];
    const NMEvalRecord *i0 = &result.initial[0];
    printf("\n8) Measured result for this one run (exhaustive evaluation sets)\n");
    printf("                           gen 0     final(clean)  final(noise 0.10)\n");
    printf("   train-target games     %6.3f     %6.3f        %6.3f\n", i0->train_within, f0->train_within, f1->train_within);
    printf("   seen targets, 9 cands  %6.3f     %6.3f        %6.3f\n", i0->seen_within, f0->seen_within, f1->seen_within);
    printf("   HELD-OUT targets       %6.3f     %6.3f        %6.3f\n", i0->unseen_within, f0->unseen_within, f1->unseen_within);
    printf("   held-out, all pairs    %6.3f     %6.3f        %6.3f\n", i0->unseen_all, f0->unseen_all, f1->unseen_all);
    printf("   (within-group pairs unless stated; chance = 0.333; training CPU %.1f s)\n",
           result.train_cpu_ms / 1000.0);
    printf("   One run is a demonstration, not evidence: see results/ for the 20-run sweep.\n");
    return true;
}

/* Post-hoc inspection of a saved population (DECISIONS D-17). */
bool nm_inspect_population(const char *path)
{
    NMPopulation p;
    if (!nm_load_population(path, &p))
    {
        fprintf(stderr, "koinesis: cannot read population file %s\n", path);
        return false;
    }

    NMMessage lex[NM_AGENTS][9];
    nm_population_lexicon(&p, lex);
    printf("Population %s\n", path);
    print_lexicon(&p);

    /* Held-out accuracy (clean, within-group pairs) split by whether the
       speaker's message for the target collides with one of its own
       training-concept messages. */
    NMEpisode held[NM_EVAL_HELDOUT_COUNT];
    size_t nh = nm_build_eval_set(NM_EVAL_HELDOUT, held, NM_EVAL_HELDOUT_COUNT);
    double sum[2] = {0.0, 0.0};
    unsigned cnt[2] = {0, 0};
    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        for (unsigned b = 0; b < NM_AGENTS; b++)
        {
            if (a == b || a / 4u != b / 4u)
            {
                continue;
            }
            for (size_t e = 0; e < nh; e++)
            {
                NMConcept t = held[e].candidates[held[e].target_index];
                unsigned tid = (unsigned)t.color * 3u + t.shape;
                bool collides = false;
                for (unsigned c = 0; c < 9; c++)
                {
                    if (c / 3u != c % 3u &&
                        lex[a][c].symbol[0] == lex[a][tid].symbol[0] &&
                        lex[a][c].symbol[1] == lex[a][tid].symbol[1])
                    {
                        collides = true;
                    }
                }
                double acc = nm_expected_episode_accuracy(&p.agent[a].genome, &p.agent[b].genome,
                                                          &held[e], 0.0f);
                if (isnan(acc))
                {
                    return false;
                }
                sum[collides] += acc;
                cnt[collides]++;
            }
        }
    }

    double rate = nm_heldout_collision_rate((const NMMessage (*)[9])lex);
    printf("   held-out messages identical to a training-concept message (same agent): %.3f\n", rate);
    printf("   held-out accuracy (clean channel, within-group pairs) by target message:\n");
    if (cnt[1])
    {
        printf("      colliding:     %.3f over %u games\n", sum[1] / cnt[1], cnt[1]);
    }
    if (cnt[0])
    {
        printf("      non-colliding: %.3f over %u games\n", sum[0] / cnt[0], cnt[0]);
    }
    printf("csv,%s,%.6f,%.6f,%u,%.6f,%u,%.6f,%.6f,%.6f\n", path, rate,
           cnt[1] ? sum[1] / cnt[1] : NAN, cnt[1], cnt[0] ? sum[0] / cnt[0] : NAN, cnt[0],
           nm_mean_distinct_messages((const NMMessage (*)[9])lex), nm_population_alignment((const NMMessage (*)[9])lex),
           nm_message_agreement((const NMMessage (*)[9])lex, NM_PAIRS_WITHIN));
    return true;
}
