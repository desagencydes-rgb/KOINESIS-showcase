/* pipeline.c - logged runs and the 2x2 x 5-seed sweep (INT-02, EXP-02 glue).
 *
 * Uses Aya's evolution internals (stream seeding, initialisation, one
 * generation) and experiment.c's CSV writer / config builder / interaction
 * calculation without modifying them. Evaluation is read-only: it takes a
 * const population and never touches the five training RNG streams.
 */
#include "pipeline_internal.h"
#include "evolution_internal.h"
#include "experiment_internal.h"
#include "metrics_internal.h"
#include <inttypes.h>
#include <math.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

/* Process CPU time in milliseconds (DECISIONS D-14). C11 clock() is process
 * CPU time on macOS and Linux, but elapsed wall time on Windows, so Windows
 * reads the process's user + kernel time instead. */
static double cpu_time_ms(void)
{
#ifdef _WIN32
    FILETIME created, exited, kernel, user;
    if (GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user))
    {
        ULARGE_INTEGER k, u;
        k.LowPart = kernel.dwLowDateTime;
        k.HighPart = kernel.dwHighDateTime;
        u.LowPart = user.dwLowDateTime;
        u.HighPart = user.dwHighDateTime;
        return (double)(k.QuadPart + u.QuadPart) / 10000.0; /* 100 ns units */
    }
#endif
    return 1000.0 * (double)clock() / (double)CLOCKS_PER_SEC;
}

/* Fixed by evolution.c; recorded in the config hash for traceability. */
#define NM_MUTATION_RATE_TEXT "0.05"
#define NM_MUTATION_STEP_TEXT "0.15"
#define NM_EVAL_VERSION "exhaustive-v1"

const char *nm_condition_code(NMTopology topology, float train_noise)
{
    bool noisy = train_noise > 0.0f;

    if (topology == NM_RESTRICTED)
    {
        return noisy ? "RN" : "RC";
    }
    return noisy ? "MN" : "MC";
}

void nm_config_hash(const NMRunSpec *spec, char out[17])
{
    char text[256];
    uint64_t h = UINT64_C(14695981039346656037); /* FNV-1a 64 */

    if (spec == NULL || out == NULL)
    {
        return;
    }

    snprintf(text, sizeof text,
             "koinesis-v1|topology=%d|train_noise=%.9g|seed=%" PRIu32
             "|generations=%" PRIu32 "|games=%" PRIu32 "|init=%.9g|mut=%s/%s|eval=%s",
             (int)spec->config.topology, (double)spec->config.train_noise,
             spec->config.seed, spec->config.generations,
             spec->config.evaluation_games_per_role, (double)spec->initial_scale,
             NM_MUTATION_RATE_TEXT, NM_MUTATION_STEP_TEXT, NM_EVAL_VERSION);

    for (const char *p = text; *p != '\0'; p++)
    {
        h ^= (unsigned char)*p;
        h *= UINT64_C(1099511628211);
    }

    snprintf(out, 17, "%016" PRIx64, h);
}

bool nm_evaluate_population(const NMPopulation *population, float test_noise,
                            uint32_t generation, NMEvalRecord *out)
{
    if (population == NULL || out == NULL)
    {
        return false;
    }

    NMEpisode train[NM_EVAL_TRAIN_COUNT];
    NMEpisode seen[NM_EVAL_SEEN_COUNT];
    NMEpisode held[NM_EVAL_HELDOUT_COUNT];
    size_t nt = nm_build_eval_set(NM_EVAL_TRAIN, train, NM_EVAL_TRAIN_COUNT);
    size_t ns = nm_build_eval_set(NM_EVAL_SEEN, seen, NM_EVAL_SEEN_COUNT);
    size_t nh = nm_build_eval_set(NM_EVAL_HELDOUT, held, NM_EVAL_HELDOUT_COUNT);

    if (nt == 0 || ns == 0 || nh == 0)
    {
        return false;
    }

    NMEvalRecord r;
    memset(&r, 0, sizeof r);
    r.generation = generation;
    r.test_noise = test_noise;

    r.train_within = nm_population_accuracy(population, NM_PAIRS_WITHIN, train, nt, test_noise);
    r.seen_within = nm_population_accuracy(population, NM_PAIRS_WITHIN, seen, ns, test_noise);
    r.unseen_within = nm_population_accuracy(population, NM_PAIRS_WITHIN, held, nh, test_noise);
    r.train_all = nm_population_accuracy(population, NM_PAIRS_ALL, train, nt, test_noise);
    r.seen_all = nm_population_accuracy(population, NM_PAIRS_ALL, seen, ns, test_noise);
    r.unseen_all = nm_population_accuracy(population, NM_PAIRS_ALL, held, nh, test_noise);
    r.seen_between = nm_population_accuracy(population, NM_PAIRS_BETWEEN, seen, ns, test_noise);
    r.unseen_between = nm_population_accuracy(population, NM_PAIRS_BETWEEN, held, nh, test_noise);

    NMMessage lexicon[NM_AGENTS][9];
    nm_population_lexicon(population, lexicon);
    r.agree_all = nm_message_agreement(
        (const NMMessage (*)[9])lexicon, NM_PAIRS_ALL);

    r.agree_within = nm_message_agreement(
        (const NMMessage (*)[9])lexicon, NM_PAIRS_WITHIN);

    r.agree_between = nm_message_agreement(
        (const NMMessage (*)[9])lexicon, NM_PAIRS_BETWEEN);

    r.alignment = nm_population_alignment(
        (const NMMessage (*)[9])lexicon);

    r.distinct_messages = nm_mean_distinct_messages(
        (const NMMessage (*)[9])lexicon);
    const double check[] = {r.train_within, r.seen_within, r.unseen_within,
                            r.train_all, r.seen_all, r.unseen_all,
                            r.seen_between, r.unseen_between, r.agree_all,
                            r.agree_within, r.agree_between, r.alignment,
                            r.distinct_messages};
    for (size_t i = 0; i < sizeof check / sizeof check[0]; i++)
    {
        if (isnan(check[i]))
        {
            return false;
        }
    }

    *out = r;
    return true;
}

bool nm_detail_write_header(FILE *file)
{
    if (file == NULL)
    {
        return false;
    }
    return fprintf(file,
                   "run_id,condition,seed,topology,train_noise,test_noise,generation,"
                   "games_per_role,initial_scale,"
                   "train_within,seen_within,unseen_within,"
                   "train_all,seen_all,unseen_all,seen_between,unseen_between,"
                   "agree_all,agree_within,agree_between,alignment,distinct_messages,"
                   "train_cpu_ms,config_hash\n") >= 0;
}

static bool write_detail_row(FILE *file, const NMRunSpec *spec,
                             const NMEvalRecord *r, double cpu_ms,
                             const char *hash)
{
    const NMConfig *c = &spec->config;

    return fprintf(file,
                   "%s,%s,%" PRIu32 ",%s,%.9g,%.9g,%" PRIu32 ",%" PRIu32 ",%.9g,"
                   "%.10g,%.10g,%.10g,%.10g,%.10g,%.10g,%.10g,%.10g,"
                   "%.10g,%.10g,%.10g,%.10g,%.10g,%.3f,%s\n",
                   spec->run_id, nm_condition_code(c->topology, c->train_noise), c->seed,
                   c->topology == NM_RESTRICTED ? "restricted" : "mixed",
                   (double)c->train_noise, (double)r->test_noise, r->generation,
                   c->evaluation_games_per_role, (double)spec->initial_scale,
                   r->train_within, r->seen_within, r->unseen_within,
                   r->train_all, r->seen_all, r->unseen_all,
                   r->seen_between, r->unseen_between,
                   r->agree_all, r->agree_within, r->agree_between,
                   r->alignment, r->distinct_messages, cpu_ms, hash) >= 0;
}

static bool write_runs_row(FILE *file, const NMRunSpec *spec,
                           const NMEvalRecord *r, double cpu_ms,
                           const char *hash)
{
    NMExperimentRow row = {
        .run_id = spec->run_id,
        .seed = spec->config.seed,
        .topology = spec->config.topology,
        .train_noise = spec->config.train_noise,
        .test_noise = r->test_noise,
        .generation = r->generation,
        .train_accuracy = r->train_within,
        .seen_accuracy = r->seen_within,
        .unseen_accuracy = r->unseen_within,
        .global_message_agreement = r->agree_all,
        .within_group_agreement = r->agree_within,
        .between_group_agreement = r->agree_between,
        .attribute_slot_alignment = r->alignment,
        .elapsed_ms = cpu_ms,
        .config_hash = hash,
    };
    return nm_csv_write_row(file, &row);
}

/* Evaluate both test channels and emit rows. */
static bool log_point(const NMRunSpec *spec, const NMPopulation *population,
                      uint32_t generation, double cpu_ms, const char *hash,
                      FILE *runs_csv, FILE *detail_csv, NMEvalRecord out[2],
                      NMProgressFn progress, void *user)
{
    const float channels[2] = {0.0f, NM_EVAL_NOISE};

    for (unsigned k = 0; k < 2; k++)
    {
        if (!nm_evaluate_population(population, channels[k], generation, &out[k]))
        {
            return false;
        }
        if (runs_csv != NULL && !write_runs_row(runs_csv, spec, &out[k], cpu_ms, hash))
        {
            return false;
        }
        if (detail_csv != NULL && !write_detail_row(detail_csv, spec, &out[k], cpu_ms, hash))
        {
            return false;
        }
    }

    if (progress != NULL)
    {
        progress(spec, &out[0], cpu_ms, user);
    }
    return true;
}

bool nm_run_logged(const NMRunSpec *spec, FILE *runs_csv, FILE *detail_csv,
                   NMRunResult *result, NMPopulation *final_population,
                   NMProgressFn progress, void *user)
{
    if (spec == NULL || result == NULL)
    {
        return false;
    }

    const NMConfig *config = &spec->config;

    /* Same validation as nm_run_training. */
    if (config->evaluation_games_per_role == 0 ||
        (config->topology != NM_RESTRICTED && config->topology != NM_MIXED) ||
        !(config->train_noise >= 0.0f && config->train_noise <= 1.0f) ||
        !(spec->initial_scale > 0.0f && spec->initial_scale <= 3.0f) ||
        spec->run_id[0] == '\0')
    {
        return false;
    }

    NMRng master;
    NMEvolutionStreams streams;
    NMPopulation population;

    nm_rng_seed(&master, config->seed);
    nm_seed_evolution_streams(&streams, &master);
    if (!nm_initialize_population(&population, &streams, spec->initial_scale))
    {
        return false;
    }

    memset(result, 0, sizeof *result);
    nm_config_hash(spec, result->config_hash);

    double cpu_ms = 0.0;

    if (!log_point(spec, &population, 0, cpu_ms, result->config_hash,
                   runs_csv, detail_csv, result->initial, progress, user))
    {
        return false;
    }
    result->final[0] = result->initial[0];
    result->final[1] = result->initial[1];

    for (uint32_t g = 1; g <= config->generations; g++)
    {
        double start = cpu_time_ms();
        bool ok = nm_evolve_generation_with_streams(&population, config, &streams);
        cpu_ms += cpu_time_ms() - start;

        if (!ok)
        {
            return false;
        }

        bool is_final = (g == config->generations);
        bool scheduled = spec->log_every != 0 && g % spec->log_every == 0;

        if (is_final || scheduled)
        {
            if (!log_point(spec, &population, g, cpu_ms, result->config_hash,
                           runs_csv, detail_csv, result->final, progress, user))
            {
                return false;
            }
        }
    }

    result->train_cpu_ms = cpu_ms;
    if (final_population != NULL)
    {
        *final_population = population;
    }
    return true;
}

/* ---------- sweep and aggregation ---------- */

typedef double (*NMField)(const NMEvalRecord *r);

static double f_train_within(const NMEvalRecord *r) { return r->train_within; }
static double f_seen_within(const NMEvalRecord *r) { return r->seen_within; }
static double f_unseen_within(const NMEvalRecord *r) { return r->unseen_within; }
static double f_unseen_all(const NMEvalRecord *r) { return r->unseen_all; }
static double f_unseen_between(const NMEvalRecord *r) { return r->unseen_between; }
static double f_seen_all(const NMEvalRecord *r) { return r->seen_all; }
static double f_agree_all(const NMEvalRecord *r) { return r->agree_all; }
static double f_agree_within(const NMEvalRecord *r) { return r->agree_within; }
static double f_agree_between(const NMEvalRecord *r) { return r->agree_between; }
static double f_alignment(const NMEvalRecord *r) { return r->alignment; }
static double f_distinct(const NMEvalRecord *r) { return r->distinct_messages; }

static const struct
{
    const char *name;
    NMField get;
    bool unit_interval;
} METRICS[] = {
    {"train_within", f_train_within, true},
    {"seen_within", f_seen_within, true},
    {"unseen_within", f_unseen_within, true},
    {"seen_all", f_seen_all, true},
    {"unseen_all", f_unseen_all, true},
    {"unseen_between", f_unseen_between, true},
    {"agree_all", f_agree_all, true},
    {"agree_within", f_agree_within, true},
    {"agree_between", f_agree_between, true},
    {"alignment", f_alignment, true},
    {"distinct_messages", f_distinct, false},
};
#define NM_METRIC_COUNT (sizeof METRICS / sizeof METRICS[0])

static void stats(const double *v, size_t n, double *mean, double *sd,
                  double *min, double *max)
{
    double s = 0.0;
    *min = v[0];
    *max = v[0];
    for (size_t i = 0; i < n; i++)
    {
        s += v[i];
        if (v[i] < *min) *min = v[i];
        if (v[i] > *max) *max = v[i];
    }
    *mean = s / (double)n;
    double ss = 0.0;
    for (size_t i = 0; i < n; i++)
    {
        ss += (v[i] - *mean) * (v[i] - *mean);
    }
    *sd = n > 1 ? sqrt(ss / (double)(n - 1)) : 0.0;
}

static FILE *open_in(const char *dir, const char *name)
{
    char path[1024];
    int n = snprintf(path, sizeof path, "%s/%s", dir, name);
    if (n < 0 || (size_t)n >= sizeof path)
    {
        return NULL;
    }
    FILE *f = fopen(path, "wb");
    if (f == NULL)
    {
        fprintf(stderr, "koinesis: cannot open %s for writing (does the directory exist?)\n", path);
    }
    return f;
}

static void sweep_progress(const NMRunSpec *spec, const NMEvalRecord *clean,
                           double cpu_ms, void *user)
{
    (void)user;
    if (clean->generation == spec->config.generations)
    {
        fprintf(stderr, "  %-8s gen %6" PRIu32 "  train %.3f  seen %.3f  held-out %.3f  (%.1f s cpu)\n",
                spec->run_id, clean->generation, clean->train_within, clean->seen_within,
                clean->unseen_within, cpu_ms / 1000.0);
    }
}

bool nm_run_sweep(const NMConfig *base, float initial_scale, uint32_t log_every,
                  const uint32_t seeds[NM_SWEEP_SEEDS], const char *out_dir,
                  bool verbose)
{
    enum { RUNS = 4 * NM_SWEEP_SEEDS };
    NMConfig configs[RUNS];

    if (base == NULL || seeds == NULL || out_dir == NULL ||
        !nm_build_experiment_configs(base, seeds, configs))
    {
        return false;
    }

    FILE *runs = open_in(out_dir, "runs.csv");
    FILE *detail = open_in(out_dir, "detail.csv");
    FILE *summary = open_in(out_dir, "summary.csv");
    FILE *conditions = open_in(out_dir, "conditions.csv");
    FILE *interaction = open_in(out_dir, "interaction.csv");
    bool ok = runs && detail && summary && conditions && interaction;

    static NMRunSpec specs[RUNS];
    static NMRunResult results[RUNS];

    if (ok)
    {
        ok = nm_csv_write_header(runs) && nm_detail_write_header(detail);
    }

    for (size_t i = 0; ok && i < RUNS; i++)
    {
        NMRunSpec *s = &specs[i];
        memset(s, 0, sizeof *s);
        s->config = configs[i];
        s->initial_scale = initial_scale;
        s->log_every = log_every;
        snprintf(s->run_id, sizeof s->run_id, "%s-s%" PRIu32,
                 nm_condition_code(s->config.topology, s->config.train_noise),
                 s->config.seed);

        ok = nm_run_logged(s, runs, detail, &results[i], NULL,
                           verbose ? sweep_progress : NULL, NULL);
        fflush(runs);
        fflush(detail);
        if (!ok)
        {
            fprintf(stderr, "koinesis: run %s failed\n", s->run_id);
        }
    }

    /* summary.csv: one row per run and test channel; gen-0 values are the
       untrained baseline for the same seed. */
    if (ok)
    {
        ok = fprintf(summary,
                     "run_id,condition,topology,train_noise,seed,test_noise,generations,"
                     "games_per_role,gen0_train_within,gen0_seen_within,gen0_unseen_within,"
                     "train_within,seen_within,unseen_within,seen_all,unseen_all,unseen_between,"
                     "agree_all,agree_within,agree_between,alignment,distinct_messages,"
                     "train_cpu_ms,gate_train_ge_0_80,config_hash\n") >= 0;
    }
    for (size_t i = 0; ok && i < RUNS; i++)
    {
        for (unsigned k = 0; k < 2; k++)
        {
            const NMRunSpec *s = &specs[i];
            const NMEvalRecord *a = &results[i].initial[k];
            const NMEvalRecord *f = &results[i].final[k];
            ok = fprintf(summary,
                         "%s,%s,%s,%.9g,%" PRIu32 ",%.9g,%" PRIu32 ",%" PRIu32 ","
                         "%.10g,%.10g,%.10g,%.10g,%.10g,%.10g,%.10g,%.10g,%.10g,"
                         "%.10g,%.10g,%.10g,%.10g,%.10g,%.3f,%d,%s\n",
                         s->run_id, nm_condition_code(s->config.topology, s->config.train_noise),
                         s->config.topology == NM_RESTRICTED ? "restricted" : "mixed",
                         (double)s->config.train_noise, s->config.seed, (double)f->test_noise,
                         s->config.generations, s->config.evaluation_games_per_role,
                         a->train_within, a->seen_within, a->unseen_within,
                         f->train_within, f->seen_within, f->unseen_within,
                         f->seen_all, f->unseen_all, f->unseen_between,
                         f->agree_all, f->agree_within, f->agree_between,
                         f->alignment, f->distinct_messages, results[i].train_cpu_ms,
                         results[i].final[0].train_within >= 0.80 ? 1 : 0,
                         results[i].config_hash) >= 0;
        }
    }

    /* conditions.csv: final-generation statistics across the five seeds.
       configs[] order is RC, RN, MC, MN with seeds inner (experiment.c). */
    static const char *codes[4] = {"RC", "RN", "MC", "MN"};
    if (ok)
    {
        ok = fprintf(conditions, "condition,test_noise,metric,n,mean,sd,min,max\n") >= 0;
    }
    for (unsigned c = 0; ok && c < 4; c++)
    {
        for (unsigned k = 0; ok && k < 2; k++)
        {
            for (size_t m = 0; ok && m < NM_METRIC_COUNT; m++)
            {
                double v[NM_SWEEP_SEEDS], mean, sd, lo, hi;
                for (unsigned s = 0; s < NM_SWEEP_SEEDS; s++)
                {
                    v[s] = METRICS[m].get(&results[c * NM_SWEEP_SEEDS + s].final[k]);
                }
                stats(v, NM_SWEEP_SEEDS, &mean, &sd, &lo, &hi);
                ok = fprintf(conditions, "%s,%.9g,%s,%u,%.10g,%.10g,%.10g,%.10g\n",
                             codes[c], k ? (double)NM_EVAL_NOISE : 0.0, METRICS[m].name,
                             NM_SWEEP_SEEDS, mean, sd, lo, hi) >= 0;
            }
        }
    }

    /* interaction.csv: Delta = (MN - RN) - (MC - RC). The seed list is shared
       by all four conditions, so seed i gives a paired Delta_i as well as the
       Delta of condition means (computed by experiment.c). */
    if (ok)
    {
        ok = fprintf(interaction,
                     "metric,test_noise,delta_of_means,paired_mean,paired_sd,paired_min,"
                     "paired_max,n_positive,n") >= 0;
        for (unsigned s = 0; ok && s < NM_SWEEP_SEEDS; s++)
        {
            ok = fprintf(interaction, ",delta_seed_%" PRIu32, seeds[s]) >= 0;
        }
        ok = ok && fputc('\n', interaction) != EOF;
    }
    for (size_t m = 0; ok && m < NM_METRIC_COUNT; m++)
    {
        if (!METRICS[m].unit_interval)
        {
            continue;
        }
        for (unsigned k = 0; ok && k < 2; k++)
        {
            double means[4], paired[NM_SWEEP_SEEDS];
            for (unsigned c = 0; c < 4; c++)
            {
                double s = 0.0;
                for (unsigned i = 0; i < NM_SWEEP_SEEDS; i++)
                {
                    s += METRICS[m].get(&results[c * NM_SWEEP_SEEDS + i].final[k]);
                }
                means[c] = s / NM_SWEEP_SEEDS;
            }
            double delta;
            if (!nm_calculate_interaction(means[0], means[1], means[2], means[3], &delta))
            {
                ok = false;
                break;
            }
            unsigned positive = 0;
            for (unsigned i = 0; i < NM_SWEEP_SEEDS; i++)
            {
                double v[4];
                for (unsigned c = 0; c < 4; c++)
                {
                    v[c] = METRICS[m].get(&results[c * NM_SWEEP_SEEDS + i].final[k]);
                }
                if (!nm_calculate_interaction(v[0], v[1], v[2], v[3], &paired[i]))
                {
                    ok = false;
                    break;
                }
                positive += paired[i] > 0.0;
            }
            if (!ok)
            {
                break;
            }
            double pm, psd, plo, phi;
            stats(paired, NM_SWEEP_SEEDS, &pm, &psd, &plo, &phi);
            ok = fprintf(interaction, "%s,%.9g,%.10g,%.10g,%.10g,%.10g,%.10g,%u,%u",
                         METRICS[m].name, k ? (double)NM_EVAL_NOISE : 0.0, delta, pm, psd,
                         plo, phi, positive, NM_SWEEP_SEEDS) >= 0;
            for (unsigned i = 0; ok && i < NM_SWEEP_SEEDS; i++)
            {
                ok = fprintf(interaction, ",%.10g", paired[i]) >= 0;
            }
            ok = ok && fputc('\n', interaction) != EOF;
        }
    }

    FILE *files[5] = {runs, detail, summary, conditions, interaction};
    for (unsigned i = 0; i < 5; i++)
    {
        if (files[i] != NULL && fclose(files[i]) != 0)
        {
            ok = false;
        }
    }
    return ok;
}

bool nm_save_population(const char *path, const NMPopulation *population)
{
    if (path == NULL || population == NULL)
    {
        return false;
    }
    FILE *f = fopen(path, "wb");
    if (f == NULL)
    {
        return false;
    }
    bool ok = fprintf(f, "# KOINESIS population: %u agents x %u genes (sender [0,188), receiver [188,381))\n",
                      NM_AGENTS, NM_GENOME_PARAMS) >= 0;
    for (unsigned a = 0; ok && a < NM_AGENTS; a++)
    {
        ok = fprintf(f, "%" PRIu32, population->agent[a].id) >= 0;
        for (unsigned i = 0; ok && i < NM_GENOME_PARAMS; i++)
        {
            ok = fprintf(f, " %.9g", (double)population->agent[a].genome.gene[i]) >= 0;
        }
        ok = ok && fputc('\n', f) != EOF;
    }
    return fclose(f) == 0 && ok;
}

bool nm_load_population(const char *path, NMPopulation *population)
{
    if (path == NULL || population == NULL)
    {
        return false;
    }
    FILE *f = fopen(path, "r");
    if (f == NULL)
    {
        return false;
    }

    NMPopulation tmp;
    bool ok = true;
    int ch = fgetc(f);

    /* Skip one optional comment line. */
    if (ch == '#')
    {
        while (ch != EOF && ch != '\n')
        {
            ch = fgetc(f);
        }
    }
    else if (ch != EOF)
    {
        ok = ungetc(ch, f) != EOF;
    }

    for (unsigned a = 0; ok && a < NM_AGENTS; a++)
    {
        unsigned long id;
        ok = fscanf(f, "%lu", &id) == 1 && id <= UINT32_MAX;
        tmp.agent[a].id = (uint32_t)id;
        for (unsigned i = 0; ok && i < NM_GENOME_PARAMS; i++)
        {
            float v;
            ok = fscanf(f, "%f", &v) == 1 && isfinite(v) && v >= -3.0f && v <= 3.0f;
            tmp.agent[a].genome.gene[i] = v;
        }
    }

    if (fclose(f) != 0 || !ok)
    {
        return false;
    }
    *population = tmp;
    return true;
}
