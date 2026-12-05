/* INT-01 / INT-02 / T09 / T10 / T11 / T12: integrated pipeline.
   Link: tests/test_pipeline.c src/pipeline.c src/experiment.c src/metrics.c
         src/evolution.c src/brain.c src/game.c src/data.c src/rng.c */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../src/evolution_internal.h"
#include "../src/experiment_internal.h"
#include "../src/pipeline_internal.h"

static bool same_population(const NMPopulation *a, const NMPopulation *b)
{
    return memcmp(a, b, sizeof *a) == 0;
}

static NMRunSpec make_spec(NMTopology t, float noise, uint32_t seed, uint32_t gens,
                           uint32_t log_every)
{
    NMRunSpec s;
    memset(&s, 0, sizeof s);
    s.config = (NMConfig){t, noise, seed, gens, 16};
    s.initial_scale = 0.5f;
    s.log_every = log_every;
    strcpy(s.run_id, "test");
    return s;
}

/* Logged runs follow exactly the nm_run_training trajectory, with or
   without per-generation evaluation. */
static void test_logging_is_read_only(void)
{
    for (int t = 0; t < 2; t++)
    {
        NMRunSpec s = make_spec((NMTopology)t, t ? 0.1f : 0.0f, 77, 30, 1);
        NMPopulation reference, logged, unlogged;
        NMRunResult r1, r2;

        assert(nm_run_training(&s.config, s.initial_scale, &reference));
        assert(nm_run_logged(&s, NULL, NULL, &r1, &logged, NULL, NULL));
        s.log_every = 0;
        assert(nm_run_logged(&s, NULL, NULL, &r2, &unlogged, NULL, NULL));

        assert(same_population(&reference, &logged));
        assert(same_population(&reference, &unlogged));
        assert(memcmp(&r1.final, &r2.final, sizeof r1.final) == 0);
    }
    printf("T10/T11: logging and evaluation leave the training trajectory unchanged\n");
}

/* T10: same seed, same CSV bytes (timing column excluded by zeroing). */
static void test_reproducible_csv(void)
{
    char a[8192], b[8192];
    for (int rep = 0; rep < 2; rep++)
    {
        NMRunSpec s = make_spec(NM_RESTRICTED, 0.1f, 5, 12, 4);
        FILE *f = tmpfile();
        assert(f != NULL);
        NMRunResult r;
        assert(nm_detail_write_header(f));
        assert(nm_run_logged(&s, NULL, f, &r, NULL, NULL, NULL));
        rewind(f);
        size_t n = fread(rep ? b : a, 1, 8191, f);
        (rep ? b : a)[n] = '\0';
        fclose(f);
        /* rows: header + (gen 0, 4, 8, 12) x 2 test channels */
        size_t lines = 0;
        for (size_t i = 0; i < n; i++)
        {
            lines += (rep ? b : a)[i] == '\n';
        }
        assert(lines == 1 + 4 * 2);
    }
    /* Strip the train_cpu_ms column (second to last) before comparing. */
    char *rows[2] = {a, b};
    char clean[2][8192];
    for (int k = 0; k < 2; k++)
    {
        size_t o = 0;
        char *line = rows[k];
        while (*line)
        {
            char *nl = strchr(line, '\n');
            size_t len = (size_t)(nl - line);
            char *last = NULL, *second = NULL;
            for (size_t i = 0; i < len; i++)
            {
                if (line[i] == ',')
                {
                    second = last;
                    last = line + i;
                }
            }
            size_t keep = second ? (size_t)(second - line) : len;
            memcpy(clean[k] + o, line, keep);
            o += keep;
            if (second)
            {
                memcpy(clean[k] + o, last, (size_t)(nl - last));
                o += (size_t)(nl - last);
            }
            clean[k][o++] = '\n';
            line = nl + 1;
        }
        clean[k][o] = '\0';
    }
    assert(strcmp(clean[0], clean[1]) == 0);

    /* A different seed gives a different population. */
    NMPopulation p1, p2;
    NMRunSpec s1 = make_spec(NM_MIXED, 0.0f, 1, 3, 0), s2 = make_spec(NM_MIXED, 0.0f, 2, 3, 0);
    NMRunResult r;
    assert(nm_run_logged(&s1, NULL, NULL, &r, &p1, NULL, NULL));
    assert(nm_run_logged(&s2, NULL, NULL, &r, &p2, NULL, NULL));
    assert(!same_population(&p1, &p2));
    printf("T10: identical seed reproduces CSV metrics; different seed differs\n");
}

/* T11: the episode sampler used by evolution never shows a held-out concept. */
static void test_training_isolation(void)
{
    NMRng rng;
    nm_rng_seed(&rng, 3);
    for (int i = 0; i < 200000; i++)
    {
        NMEpisode e;
        assert(nm_sample_episode(&rng, NM_TARGET_TRAIN, &e));
        for (unsigned k = 0; k < NM_CANDIDATES; k++)
        {
            assert(nm_is_training_concept(e.candidates[k]));
        }
    }
    printf("T11: 200000 training episodes contain no held-out concept\n");
}

/* T09: four conditions share every setting except topology and noise, and
   the same seed gives the same generation-0 population in all four. */
static void test_condition_fairness(void)
{
    NMConfig base = {NM_RESTRICTED, 0.0f, 0, 7, 16};
    uint32_t seeds[5] = {11, 12, 13, 14, 15};
    NMConfig configs[20];
    assert(nm_build_experiment_configs(&base, seeds, configs));

    for (unsigned s = 0; s < 5; s++)
    {
        NMRunResult r0;
        NMRunSpec ref = make_spec(configs[s].topology, configs[s].train_noise, seeds[s], 0, 0);
        assert(nm_run_logged(&ref, NULL, NULL, &r0, NULL, NULL, NULL));

        for (unsigned c = 0; c < 4; c++)
        {
            const NMConfig *k = &configs[c * 5 + s];
            assert(k->seed == seeds[s]);
            assert(k->generations == base.generations);
            assert(k->evaluation_games_per_role == base.evaluation_games_per_role);
            assert(k->topology == (c < 2 ? NM_RESTRICTED : NM_MIXED));
            assert(k->train_noise == ((c % 2) ? 0.10f : 0.0f));

            NMRunSpec sp = make_spec(k->topology, k->train_noise, k->seed, 0, 0);
            NMRunResult r;
            assert(nm_run_logged(&sp, NULL, NULL, &r, NULL, NULL, NULL));
            /* Generation-0 metrics depend only on the seed. */
            assert(memcmp(&r.initial[0], &r0.initial[0], sizeof r.initial[0]) == 0);
        }
    }
    printf("T09: budgets matched; seed pairs identical initial populations across conditions\n");
}

static void test_invalid_and_hash(void)
{
    NMRunResult r;
    NMRunSpec s = make_spec(NM_MIXED, 0.0f, 1, 1, 0);
    s.config.evaluation_games_per_role = 0;
    assert(!nm_run_logged(&s, NULL, NULL, &r, NULL, NULL, NULL));
    s = make_spec(NM_MIXED, 1.5f, 1, 1, 0);
    assert(!nm_run_logged(&s, NULL, NULL, &r, NULL, NULL, NULL));
    s = make_spec((NMTopology)9, 0.0f, 1, 1, 0);
    assert(!nm_run_logged(&s, NULL, NULL, &r, NULL, NULL, NULL));
    s = make_spec(NM_MIXED, 0.0f, 1, 1, 0);
    s.initial_scale = 0.0f;
    assert(!nm_run_logged(&s, NULL, NULL, &r, NULL, NULL, NULL));
    s = make_spec(NM_MIXED, 0.0f, 1, 1, 0);
    s.run_id[0] = '\0';
    assert(!nm_run_logged(&s, NULL, NULL, &r, NULL, NULL, NULL));
    assert(!nm_run_logged(NULL, NULL, NULL, &r, NULL, NULL, NULL));

    char h1[17], h2[17], h3[17];
    NMRunSpec a = make_spec(NM_MIXED, 0.1f, 1, 10, 0), b = a;
    nm_config_hash(&a, h1);
    nm_config_hash(&b, h2);
    b.config.seed = 2;
    nm_config_hash(&b, h3);
    assert(strlen(h1) == 16 && strcmp(h1, h2) == 0 && strcmp(h1, h3) != 0);

    assert(strcmp(nm_condition_code(NM_RESTRICTED, 0.0f), "RC") == 0);
    assert(strcmp(nm_condition_code(NM_RESTRICTED, 0.1f), "RN") == 0);
    assert(strcmp(nm_condition_code(NM_MIXED, 0.0f), "MC") == 0);
    assert(strcmp(nm_condition_code(NM_MIXED, 0.1f), "MN") == 0);
    printf("Invalid run specs rejected; config hash stable and seed-sensitive\n");
}

static void test_save_load_roundtrip(void)
{
    NMRunSpec s = make_spec(NM_MIXED, 0.1f, 21, 5, 0);
    NMPopulation p, q;
    NMRunResult r;
    assert(nm_run_logged(&s, NULL, NULL, &r, &p, NULL, NULL));

    const char *path = "test_pipeline_population.tmp"; /* removed below */
    assert(nm_save_population(path, &p));
    assert(nm_load_population(path, &q));
    assert(same_population(&p, &q)); /* %.9g round-trips float exactly */

    FILE *f = fopen(path, "w");
    assert(f != NULL);
    fprintf(f, "0 1 2 3\n"); /* truncated file */
    fclose(f);
    assert(!nm_load_population(path, &q));
    f = fopen(path, "w");
    fprintf(f, "0");
    for (unsigned i = 0; i < NM_GENOME_PARAMS; i++)
    {
        fprintf(f, " %d", i == 7 ? 9 : 0); /* gene outside [-3, 3] */
    }
    fclose(f);
    assert(!nm_load_population(path, &q));
    remove(path);
    assert(!nm_load_population("/nonexistent/koinesis.txt", &q));
    printf("Population save/load round-trips exactly; malformed files rejected\n");
}

int main(void)
{
    test_save_load_roundtrip();
    test_logging_is_read_only();
    test_reproducible_csv();
    test_training_isolation();
    test_condition_fairness();
    test_invalid_and_hash();
    printf("All pipeline tests passed!\n");
    return 0;
}
