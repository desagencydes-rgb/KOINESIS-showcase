# KOINESIS delivery manifest and checklist

- **Branch:** `main`, the final-work branch on GitHub. It contains all of `aya_branch` @ `18e72a3` (which includes all of `hiba_branch`) plus the integration commits, which were made on the local branch the integration branch. `aya_branch` and `hiba_branch` are untouched.
- **Date:** 2026-12-04 (integration); finalised 2026-12-05 after merging Aya's GCC-compatibility PRs #1 and #2.
- **Environment:** Apple M1 Pro, macOS 27.0.1, Apple clang 21.0.0.
- **File hashes:** `results/MANIFEST_SHA256.txt`. It records the hashes and the commit they were taken from.

## 1. Verified deliverables (executed in this environment)

| Deliverable | Location | Verification evidence |
|---|---|---|
| Integrated C11 executable | `src/*.c`, `include/`, `Makefile` → `koinesis` | The directive build command with `-Werror` gives 0 warnings. A clean clone at `ceada10` (same code as the final commit) rebuilds it, passes `make test`, and reproduces the baselines, the 120-generation sweep and run MN-s105 exactly (`results/logs/clean_rebuild_log.txt`). |
| Neural sender/receiver | `src/brain.c` | `test_brain`: offsets, fixed weights, ties, finite scores, oracle 1512/1512 |
| Game, noise, episodes, partners (Hiba) | `src/data.c`, `src/game.c` | `test_data`, `test_partner`, `test_game` pass, unchanged from Hiba's commits |
| RNG, evolution, experiment, CSV (Aya) | `src/rng.c`, `src/evolution.c`, `src/experiment.c` | `test_rng`, `test_evolution*`, `test_generation`, `test_experiment` pass, unchanged from Aya's commits |
| Metrics and evaluation | `src/metrics.c` | `test_metrics`: exact vs Monte Carlo, toy lexicons, balanced sets |
| Pipeline, CLI, demo | `src/pipeline.c`, `src/cli.c`, `src/demo.c` | `test_pipeline`: logging is read-only, reproducibility, leakage, fairness |
| Test suite | `tests/`, `make test` | 11/11 programs pass at `5062e6c` (`results/logs/test_log.txt`) |
| Sanitizers and leaks | `make sanitize`, `leaks` | Clean at `5062e6c`, including the population loader and `--inspect`. 0 leaks in 5 modes (`results/logs/sanitize_log.txt`, `results/logs/leaks_log.txt`). |
| GCC-compat casts change no behaviour | `results/logs/post_gcc_fix_regression.txt` | After Aya's casts: baselines identical, full demo identical, and a fresh MN-s105 20,000-generation run matches all 42 committed rows (CPU time aside). |
| Baselines | `results/baselines.csv` | Regenerated identically from a clean clone |
| Preregistered 120-generation sweep (failed gate) | `results/protocol_default_g120/` | Regenerated identically from a clean clone |
| Budget pilot | `results/pilot/` | Reproduces the scratch-harness values exactly |
| **Main experiment** (4 × 5 × 20,000 gen) | `results/main_g20000/{runs,detail,summary,conditions,interaction}.csv` | 840/840 rows reproduced by independent re-runs (`repro/reproduction_check.txt`). One run was re-executed from a clean clone and is identical. |
| Saved final populations and diagnostics | `results/main_g20000/repro/populations/`, `diagnostics.csv` | Load is checked by `test_pipeline`; inspect output is committed |
| Benchmark | `results/benchmark/` | `scripts/benchmark.sh` was run |
| Demonstration | `./koinesis --demo …`, `results/logs/demo_transcript.txt` | A real transcript (exit 0), re-recorded at `5062e6c`. Each narrated game is cross-checked against the engine. It is identical to the earlier recording at `574b22a` apart from CPU-time figures. |
| Documentation | `README.md`, `DECISIONS.md`, `docs/` | Commands in the README and Makefile were executed in the clean-clone validation. Tables are generated from CSVs. |

## 2. Documents

| Required output | File |
|---|---|
| README: install, build, run, troubleshooting | `README.md` |
| Guided walkthrough for presenters (start here) | `docs/WALKTHROUGH.md` |
| Architecture, ownership, interfaces | `docs/ARCHITECTURE.md` |
| Mathematics of the networks and evolution | `docs/METHODS.md` |
| Algorithms, data structures, complexity, benchmarks | `docs/ALGORITHMS.md` |
| Methodology and protocol | `docs/PROTOCOL.md` |
| Results and limitations | `docs/RESULTS.md`, `docs/results_tables.md` |
| Testing and verification report | `docs/TESTING.md` |
| Presentation outline, demo script, shot list, defence Q&A | `docs/PRESENTATION.md` |
| Decision log | `DECISIONS.md` |

## 5. Reproduction commands

```bash
git switch main
make && make test && make sanitize
make smoke
make baselines
make pilot-default
make experiments                       # about 17 min
sh scripts/reproduce_and_inspect.sh 4  # about 6 min
sh scripts/results_tables.sh > docs/results_tables.md
python3 scripts/paired_comparisons.py > results/main_g20000/paired_comparisons.txt
sh scripts/benchmark.sh
./koinesis --demo --topology mixed --train-noise 0.10 --seed 42 --generations 20000
```
