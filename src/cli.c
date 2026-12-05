/* cli.c - command-line entry point (FR-07, ENG/REL).
 *
 * C11 command-line interface with hand-written argument parsing (no getopt).
 * Builds with Clang on macOS and GCC/MinGW on Windows. The only platform-specific code in this file is the _WIN32 block
 * in main() that puts stdout/stderr in binary mode (pipeline.c has the other
 * one, for CPU time).
 */
#include "pipeline_internal.h"
#include "demo_internal.h"
#include "brain_internal.h"
#include "metrics_internal.h"
#include "experiment_internal.h"
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#define KOINESIS_VERSION "1.0.0-integration"

typedef enum { MODE_RUN, MODE_SWEEP, MODE_DEMO, MODE_BASELINES, MODE_INSPECT } Mode;

static void usage(FILE *f)
{
    fprintf(f,
            "KOINESIS " KOINESIS_VERSION " - emergent communication in neuro-evolving C agents\n"
            "\n"
            "Usage:\n"
            "  koinesis [options]                    one logged training run\n"
            "  koinesis --sweep --out-dir DIR        RC/RN/MC/MN x 5 seeds -> DIR/*.csv\n"
            "  koinesis --demo [options]             narrated terminal demonstration\n"
            "  koinesis --baselines [--out FILE]     oracle / chance / untrained baselines\n"
            "  koinesis --inspect FILE               lexicon + held-out diagnostics of a --save file\n"
            "\n"
            "Options:\n"
            "  --topology restricted|mixed   partner topology            (default mixed)\n"
            "  --train-noise P               training channel noise 0..1 (default 0)\n"
            "  --seed N                      run seed, 0..4294967295     (default 42)\n"
            "  --generations N               generations                 (default 20000)\n"
            "  --games N                     evaluation games per role   (default 64)\n"
            "  --init-scale X                initial genes in [-X, X]    (default 0.5)\n"
            "  --log-every N                 log every N generations, 0 = first/last only (default 1000)\n"
            "  --out FILE                    CSV in the experiment.c schema (run / baselines)\n"
            "  --detail FILE                 extended per-generation metrics CSV (run)\n"
            "  --save FILE                   write final genomes as text (run)\n"
            "  --seeds a,b,c,d,e             five distinct sweep seeds    (default 101,102,103,104,105)\n"
            "  --quiet                       no progress output\n"
            "  --help, --version\n"
            "\n"
            "Example (directive smoke test):\n"
            "  koinesis --topology mixed --train-noise 0.10 --seed 42 --generations 2 --out smoke.csv\n");
}

static bool parse_u32(const char *s, uint32_t *out)
{
    if (s == NULL || *s == '\0' || *s == '-' || *s == '+')
    {
        return false;
    }
    char *end = NULL;
    errno = 0;
    unsigned long long v = strtoull(s, &end, 10);
    if (errno != 0 || *end != '\0' || v > UINT32_MAX)
    {
        return false;
    }
    *out = (uint32_t)v;
    return true;
}

static bool parse_float(const char *s, float lo, float hi, float *out)
{
    if (s == NULL || *s == '\0')
    {
        return false;
    }
    char *end = NULL;
    errno = 0;
    double v = strtod(s, &end);
    if (errno != 0 || *end != '\0' || !(v >= (double)lo && v <= (double)hi))
    {
        return false;
    }
    *out = (float)v;
    return true;
}

static bool parse_seeds(const char *s, uint32_t seeds[NM_SWEEP_SEEDS])
{
    char buf[128];
    if (s == NULL || strlen(s) >= sizeof buf)
    {
        return false;
    }
    strcpy(buf, s);
    unsigned n = 0;
    char *tok = strtok(buf, ",");
    while (tok != NULL)
    {
        if (n >= NM_SWEEP_SEEDS || !parse_u32(tok, &seeds[n]))
        {
            return false;
        }
        n++;
        tok = strtok(NULL, ",");
    }
    if (n != NM_SWEEP_SEEDS)
    {
        return false;
    }
    for (unsigned i = 0; i < n; i++)
    {
        for (unsigned j = i + 1; j < n; j++)
        {
            if (seeds[i] == seeds[j])
            {
                return false;
            }
        }
    }
    return true;
}

static void run_progress(const NMRunSpec *spec, const NMEvalRecord *clean,
                         double cpu_ms, void *user)
{
    (void)spec;
    (void)user;
    printf("gen %6" PRIu32 "  train %.3f  seen %.3f  held-out %.3f  agree %.2f  align %.2f  cpu %.1f s\n",
           clean->generation, clean->train_within, clean->seen_within, clean->unseen_within,
           clean->agree_all, clean->alignment, cpu_ms / 1000.0);
    fflush(stdout);
}

static int run_baselines(const char *out_path, uint32_t seed, float init_scale)
{
    NMEpisode sets[3][NM_EVAL_SEEN_COUNT];
    size_t n[3];
    static const char *set_names[3] = {"train", "seen", "heldout"};
    for (int s = 0; s < 3; s++)
    {
        n[s] = nm_build_eval_set((NMEvalSet)s, sets[s], NM_EVAL_SEEN_COUNT);
        if (n[s] == 0)
        {
            return 1;
        }
    }

    NMPopulation oracle_pop, zero_pop, untrained;
    NMGenome oracle;
    nm_build_oracle_genome(&oracle);
    for (unsigned a = 0; a < NM_AGENTS; a++)
    {
        oracle_pop.agent[a].id = a;
        oracle_pop.agent[a].genome = oracle;
        zero_pop.agent[a].id = a;
        for (unsigned i = 0; i < NM_GENOME_PARAMS; i++)
        {
            zero_pop.agent[a].genome.gene[i] = 0.0f;
        }
    }
    /* Untrained population = generation 0 of a run with this seed. */
    {
        NMRunSpec spec;
        memset(&spec, 0, sizeof spec);
        spec.config = (NMConfig){NM_MIXED, 0.0f, seed, 0, 1};
        spec.initial_scale = init_scale;
        strcpy(spec.run_id, "untrained");
        NMRunResult r;
        if (!nm_run_logged(&spec, NULL, NULL, &r, &untrained, NULL, NULL))
        {
            return 1;
        }
    }

    FILE *out = NULL;
    if (out_path != NULL)
    {
        out = fopen(out_path, "wb");
        if (out == NULL)
        {
            fprintf(stderr, "koinesis: cannot open %s\n", out_path);
            return 1;
        }
        fprintf(out, "baseline,eval_set,pairs,test_noise,episodes,accuracy,method\n");
    }

    printf("Baselines (exact expected accuracy over exhaustive evaluation sets)\n");
    printf("%-26s %-8s %8s %8s\n", "baseline", "set", "p=0", "p=0.10");

    const struct { const char *name; const NMPopulation *pop; const char *method; } rows[3] = {
        {"oracle_handwired", &oracle_pop, "exact"},
        {"zero_genome_ties", &zero_pop, "exact"},
        {"untrained_gen0", &untrained, "exact"},
    };
    for (unsigned b = 0; b < 3; b++)
    {
        for (int s = 0; s < 3; s++)
        {
            double a0 = nm_population_accuracy(rows[b].pop, NM_PAIRS_ALL, sets[s], n[s], 0.0f);
            double a1 = nm_population_accuracy(rows[b].pop, NM_PAIRS_ALL, sets[s], n[s], NM_EVAL_NOISE);
            printf("%-26s %-8s %8.4f %8.4f\n", rows[b].name, set_names[s], a0, a1);
            if (out != NULL)
            {
                fprintf(out, "%s,%s,all,0,%zu,%.10g,%s\n", rows[b].name, set_names[s], n[s], a0, rows[b].method);
                fprintf(out, "%s,%s,all,0.1,%zu,%.10g,%s\n", rows[b].name, set_names[s], n[s], a1, rows[b].method);
            }
        }
    }

    /* Uniform random listener, Monte-Carlo with a fixed seed. */
    NMRng rng;
    nm_rng_seed(&rng, seed);
    for (int s = 0; s < 3; s++)
    {
        size_t hits = 0, total = 0;
        for (int rep = 0; rep < 1000; rep++)
        {
            for (size_t e = 0; e < n[s]; e++)
            {
                uint32_t pick;
                if (!nm_rng_bounded(&rng, NM_CANDIDATES, &pick))
                {
                    return 1;
                }
                hits += pick == sets[s][e].target_index;
                total++;
            }
        }
        double acc = (double)hits / (double)total;
        printf("%-26s %-8s %8.4f %8s\n", "random_listener", set_names[s], acc, "(same)");
        if (out != NULL)
        {
            fprintf(out, "random_listener,%s,n/a,any,%zu,%.10g,monte_carlo_%zu_draws_seed_%" PRIu32 "\n",
                    set_names[s], n[s], acc, total, seed);
        }
    }

    if (out != NULL && fclose(out) != 0)
    {
        return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
#ifdef _WIN32
    /* Windows text-mode streams turn "\n" into "\r\n". Write LF only, so
     * redirected output (e.g. --inspect > file) is byte-identical to macOS
     * and Linux. Output files are opened with "wb" for the same reason. */
    (void)_setmode(_fileno(stdout), _O_BINARY);
    (void)_setmode(_fileno(stderr), _O_BINARY);
#endif
    Mode mode = MODE_RUN;
    NMRunSpec spec;
    memset(&spec, 0, sizeof spec);
    spec.config.topology = NM_MIXED;
    spec.config.train_noise = 0.0f;
    spec.config.seed = 42;
    spec.config.generations = 20000;
    spec.config.evaluation_games_per_role = 64;
    spec.initial_scale = NM_DEFAULT_INIT_SCALE;
    spec.log_every = 1000;

    const char *out = NULL, *detail = NULL, *save = NULL, *out_dir = NULL, *inspect = NULL;
    uint32_t seeds[NM_SWEEP_SEEDS] = {101, 102, 103, 104, 105};
    bool quiet = false, noise_given = false;

    for (int i = 1; i < argc; i++)
    {
        const char *a = argv[i];
        const char *v = (i + 1 < argc) ? argv[i + 1] : NULL;
        bool ok = true, takes_value = true;

        if (strcmp(a, "--help") == 0 || strcmp(a, "-h") == 0)
        {
            usage(stdout);
            return 0;
        }
        else if (strcmp(a, "--version") == 0)
        {
            printf("koinesis " KOINESIS_VERSION "\n");
            return 0;
        }
        else if (strcmp(a, "--sweep") == 0) { mode = MODE_SWEEP; takes_value = false; }
        else if (strcmp(a, "--demo") == 0) { mode = MODE_DEMO; takes_value = false; }
        else if (strcmp(a, "--baselines") == 0) { mode = MODE_BASELINES; takes_value = false; }
        else if (strcmp(a, "--quiet") == 0) { quiet = true; takes_value = false; }
        else if (strcmp(a, "--topology") == 0)
        {
            if (v != NULL && strcmp(v, "restricted") == 0) spec.config.topology = NM_RESTRICTED;
            else if (v != NULL && strcmp(v, "mixed") == 0) spec.config.topology = NM_MIXED;
            else ok = false;
        }
        else if (strcmp(a, "--train-noise") == 0)
        {
            ok = parse_float(v, 0.0f, 1.0f, &spec.config.train_noise);
            noise_given = true;
        }
        else if (strcmp(a, "--seed") == 0) ok = parse_u32(v, &spec.config.seed);
        else if (strcmp(a, "--generations") == 0) ok = parse_u32(v, &spec.config.generations);
        else if (strcmp(a, "--games") == 0)
        {
            ok = parse_u32(v, &spec.config.evaluation_games_per_role) &&
                 spec.config.evaluation_games_per_role > 0 &&
                 spec.config.evaluation_games_per_role <= 100000;
        }
        else if (strcmp(a, "--init-scale") == 0)
        {
            ok = parse_float(v, 1e-6f, 3.0f, &spec.initial_scale);
        }
        else if (strcmp(a, "--log-every") == 0) ok = parse_u32(v, &spec.log_every);
        else if (strcmp(a, "--out") == 0) { out = v; ok = v != NULL; }
        else if (strcmp(a, "--detail") == 0) { detail = v; ok = v != NULL; }
        else if (strcmp(a, "--save") == 0) { save = v; ok = v != NULL; }
        else if (strcmp(a, "--out-dir") == 0) { out_dir = v; ok = v != NULL; }
        else if (strcmp(a, "--inspect") == 0) { mode = MODE_INSPECT; inspect = v; ok = v != NULL; }
        else if (strcmp(a, "--seeds") == 0) ok = parse_seeds(v, seeds);
        else
        {
            fprintf(stderr, "koinesis: unknown option '%s' (try --help)\n", a);
            return 2;
        }

        if (!ok)
        {
            fprintf(stderr, "koinesis: invalid or missing value for %s%s%s\n", a,
                    v ? ": " : "", v ? v : "");
            return 2;
        }
        if (takes_value)
        {
            i++;
        }
    }

    switch (mode)
    {
    case MODE_BASELINES:
        return run_baselines(out, spec.config.seed, spec.initial_scale);

    case MODE_INSPECT:
        return nm_inspect_population(inspect) ? 0 : 1;

    case MODE_DEMO:
        snprintf(spec.run_id, sizeof spec.run_id, "demo-%s-s%" PRIu32,
                 nm_condition_code(spec.config.topology, spec.config.train_noise), spec.config.seed);
        if (spec.log_every == 0 || spec.log_every > spec.config.generations / 10u)
        {
            spec.log_every = spec.config.generations >= 10u ? spec.config.generations / 10u : 1u;
        }
        if (!nm_run_demo(&spec))
        {
            fprintf(stderr, "koinesis: demo failed\n");
            return 1;
        }
        return 0;

    case MODE_SWEEP:
        if (out_dir == NULL)
        {
            fprintf(stderr, "koinesis: --sweep needs --out-dir DIR (an existing directory)\n");
            return 2;
        }
        if (noise_given)
        {
            fprintf(stderr, "koinesis: note: --train-noise is ignored by --sweep (uses 0 and 0.10)\n");
        }
        if (!quiet)
        {
            fprintf(stderr, "Sweep: 4 conditions x 5 seeds, %" PRIu32 " generations, %" PRIu32
                            " games/role, init scale %.3g -> %s/\n",
                    spec.config.generations, spec.config.evaluation_games_per_role,
                    (double)spec.initial_scale, out_dir);
        }
        if (!nm_run_sweep(&spec.config, spec.initial_scale, spec.log_every, seeds, out_dir, !quiet))
        {
            fprintf(stderr, "koinesis: sweep failed\n");
            return 1;
        }
        if (!quiet)
        {
            fprintf(stderr, "Sweep complete.\n");
        }
        return 0;

    case MODE_RUN:
    default:
        break;
    }

    snprintf(spec.run_id, sizeof spec.run_id, "%s-s%" PRIu32,
             nm_condition_code(spec.config.topology, spec.config.train_noise), spec.config.seed);

    FILE *runs = NULL, *det = NULL;
    if (out != NULL && ((runs = fopen(out, "wb")) == NULL || !nm_csv_write_header(runs)))
    {
        fprintf(stderr, "koinesis: cannot write %s\n", out);
        return 1;
    }
    if (detail != NULL && ((det = fopen(detail, "wb")) == NULL || !nm_detail_write_header(det)))
    {
        fprintf(stderr, "koinesis: cannot write %s\n", detail);
        if (runs) fclose(runs);
        return 1;
    }

    if (!quiet)
    {
        printf("KOINESIS run %s: topology=%s train_noise=%.2f seed=%" PRIu32
               " generations=%" PRIu32 " games/role=%" PRIu32 "\n",
               spec.run_id, spec.config.topology == NM_RESTRICTED ? "restricted" : "mixed",
               (double)spec.config.train_noise, spec.config.seed, spec.config.generations,
               spec.config.evaluation_games_per_role);
    }

    NMRunResult result;
    NMPopulation final_pop;
    bool ok = nm_run_logged(&spec, runs, det, &result, &final_pop,
                            quiet ? NULL : run_progress, NULL);

    if (runs != NULL && fclose(runs) != 0) ok = false;
    if (det != NULL && fclose(det) != 0) ok = false;
    if (ok && save != NULL && !nm_save_population(save, &final_pop))
    {
        fprintf(stderr, "koinesis: cannot write %s\n", save);
        ok = false;
    }
    if (!ok)
    {
        fprintf(stderr, "koinesis: run failed\n");
        return 1;
    }
    if (!quiet)
    {
        printf("final: train %.3f | held-out clean %.3f, noisy(0.10) %.3f | config %s\n",
               result.final[0].train_within, result.final[0].unseen_within,
               result.final[1].unseen_within, result.config_hash);
    }
    return 0;
}
