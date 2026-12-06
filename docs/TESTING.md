# Testing and verification report

**Environment:** Apple M1 Pro, macOS 27.0.1 (arm64), Apple clang 21.0.0, 2026-12-04; logs re-run on 2026-12-05 at commit `5062e6c` (after Aya's GCC-compatibility casts).
**Evidence:** `results/logs/test_log.txt` (`make test`) and `results/logs/sanitize_log.txt` (`make sanitize`). Both logs were produced by actually running the commands. The final clean-clone rebuild (at `ceada10`, the same code as the final commit) is recorded in `results/logs/clean_rebuild_log.txt`.

## Baseline before integration (aya_branch @ 18e72a3)

All 8 pre-existing test programs were compiled with `-std=c11 -Wall -Wextra -Wpedantic` against their natural link sets:

| Test | Result |
|---|---|
| test_rng, test_data, test_partner, test_evolution_isolated, test_generation, test_experiment | built with 0 warnings; passed |
| test_game, test_evolution | **link failure:** `nm_sender_message` and `nm_receiver_score` undefined (`brain.c` missing) |

No executable, Makefile, CLI or metrics module existed.

## Build checks

| Check | Command | Result |
|---|---|---|
| Directive build | `cc -std=c11 -Wall -Wextra -Wpedantic -Werror -Iinclude src/*.c -lm -o koinesis` | builds, 0 warnings |
| Directive smoke run | `./koinesis --topology mixed --train-noise 0.10 --seed 42 --generations 2 --out smoke.csv` | exit 0; 4 CSV rows (generations 0 and 2 × two test channels) |
| Makefile build | `make` (`-O2 -Werror`) | builds, 0 warnings |
| CLI error handling | unknown option, `--train-noise 2`, `--sweep` with no directory | exit code 2 with a message |

## Unit and integration tests (`make test`: 11 programs, all pass)

| Program | Owner | What it verifies | Spec IDs |
|---|---|---|---|
| test_rng | Aya | Known SplitMix64 outputs; seed 0 valid; repeatability; uniform in [0,1); bounded range, invalid input and rejection path | RNG-01, RNG-02 |
| test_data | Hiba | 6/3 split; one-hot encoding; TRAIN episodes use training candidates only; held-out and ALL validity; target-position balance; invalid input; reproducibility | GAME-01, T01, T02 |
| test_partner | Hiba | Restricted stays within the group and mixed covers the other 7; never self; invalid input preserves state; uniformity; reproducibility | PART-01, RNG-02 |
| test_game | Hiba | p=0 is the identity; p=1 changes both symbols; replacements stay in range; observed rate ≈ 10%; invalid input preserves state; reproducibility | GAME-02, T05 |
| test_brain | Rayane | All-zero weights give zero logits, a (0,0) message and score 0; hand-computed outputs from single weights at specific genome offsets (genes 0, 72+3, 168, 180–187, 196, 348, 356+11, 368, 380); invalid input yields symbol 4 / NAN; random genomes at ±3 give finite (\|s\|≤39), deterministic, candidate-order-independent scores; oracle wins 1,512/1,512 clean episodes through `nm_play_game` | NN-01, T03, T04, T08 |
| test_evolution | Aya | Copy leaves the parent intact; rate 0 changes nothing; rate 1 stays within bounds; clamping | EVO-01, T06 |
| test_evolution_isolated | Aya | With mocks: initialisation, copy, mutation, clamping, selection, fitness formula, candidate evaluation on identical cases and noise states, partner eligibility | EVO-01..03, T07 |
| test_generation | Aya | With mocks: fairness (same cases for parent and offspring), winners, synchronous update, parent tie preference, public wrapper | EVO-04, T07 |
| test_experiment | Aya | With mocks: stream continuity over generations, repeatability, zero-generation run, failure handling, CSV header/order/escaping, the 20-config schedule, the interaction formula | EXP-02, MET-02 (Δ), T12 |
| test_metrics | Rayane | Eval set sizes (360/1,008/504), distinctness, exact position balance, TRAIN set free of held-out concepts; oracle = 1.0; zero genome = exactly 1/3; random listener ≈ 1/3; exact clean accuracy equals `nm_play_game` on 56,448 games; exact noisy accuracy matches 201,600-game Monte Carlo (\|diff\| ≤ 0.0003); alignment = 1 / 1 / 0 for compositional / swapped / collapsed lexicons and 0.369 for holistic; agreement on toy lexicons | MET-01, MET-02, T08 |
| test_pipeline | Rayane | A logged run is bit-identical to `nm_run_training`, with or without per-generation evaluation; same seed gives identical CSV metrics and a different seed differs; 200,000 TRAIN episodes contain no held-out concept; four conditions share budgets and generation-0 populations per seed; invalid run specs are rejected; config hash is stable | INT-02, T09, T10, T11, T12 |

## Sanitizers and memory

| Check | Result |
|---|---|
| `make sanitize`: all 11 test programs rebuilt with `-fsanitize=address,undefined -fno-sanitize-recover=undefined` | all pass, no reports |
| Sanitized executable: a 25-generation restricted/noisy run with both CSVs; demo; baselines; save + `--inspect` (population loader); a 3-generation sweep with aggregation | all exit 0, no reports |
| `leaks --atExit` (macOS): run with `--save`, `--inspect`, `--demo`, `--baselines`, `--sweep` | `0 leaks for 0 total leaked bytes` in all five (`results/logs/leaks_log.txt`) |

LeakSanitizer is not supported on Apple arm64, which is why macOS `leaks` was used instead.

## Reproducibility checks at full scale

- **Pilot:** 8 runs repeated through the committed CLI reproduce the scratch-harness training accuracies to every printed digit (`results/pilot/README.md`).
- **Main sweep:** all 20 runs were re-executed as independent processes with `--save` (`scripts/reproduce_and_inspect.sh`). All **840 / 840** metric rows (20 runs × 21 logged generations × 2 test channels, excluding the CPU-time column) are identical to the sweep's `detail.csv` (`results/main_g20000/repro/reproduction_check.txt`).
- **After Aya's GCC casts (PRs #1, #2):** baselines, the full demo and a fresh MN-s105 run (42/42 rows) are identical to the committed outputs, CPU time aside (`results/logs/post_gcc_fix_regression.txt`). The casts change types only, not behaviour.
- **Demo:** each narrated game is cross-checked inside the program against `nm_play_game` from the same RNG state. The demo exits with an error on any mismatch, and the recorded transcript ended with exit code 0.

## Not verified

| Item | Reason |
|---|---|
| Windows / MinGW / GCC: full test suite, sanitizers, experiments (INT-03) | No Windows machine or GCC toolchain was available here (`/usr/bin/gcc` on this Mac is Clang). Aya reported in [PR #1](https://github.com/desagencydes-rgb/KOINESIS/pull/1) that, after she added explicit `const` array-pointer casts to `demo.c` and `pipeline.c` for strict GCC C11, the application builds on Windows with `-Wall -Wextra -Wpedantic -Werror`, a two-generation smoke run writes its CSV, and the pipeline tests pass. Her follow-up PR #2 applied the same fix to `tests/test_metrics.c`, with no verification stated. Neither build log is stored in this repository, and the full `make test`, sanitizers and experiments on Windows/GCC are not recorded. |
| Cross-platform bit-identical results | Not promised (NFR-04) |
| Reviewer sign-off by Aya and Hiba on the integration branch (Definition of Done, item 5) | Partial: `main` is pushed and Aya has built it and merged fixes into it, but no explicit sign-off is recorded |
