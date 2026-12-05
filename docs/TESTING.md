# Testing and verification report

**Environment:** Apple M1 Pro, macOS 27.0.1 (arm64), Apple clang 21.0.0, 2026-12-04.
**Evidence:** `results/logs/test_log.txt` (`make test`) and `results/logs/sanitize_log.txt` (`make sanitize`). Both logs were produced by actually running the commands. The final clean-tree rebuild is recorded in `results/logs/clean_rebuild_log.txt`.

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
| test_brain | Lead | All-zero weights give zero logits, a (0,0) message and score 0; hand-computed outputs from single weights at specific genome offsets (genes 0, 72+3, 168, 180–187, 196, 348, 356+11, 368, 380); invalid input yields symbol 4 / NAN; random genomes at ±3 give finite (\|s\|≤39), deterministic, candidate-order-independent scores; oracle wins 1,512/1,512 clean episodes through `nm_play_game` | NN-01, T03, T04, T08 |
| test_evolution | Aya | Copy leaves the parent intact; rate 0 changes nothing; rate 1 stays within bounds; clamping | EVO-01, T06 |
| test_evolution_isolated | Aya | With mocks: initialisation, copy, mutation, clamping, selection, fitness formula, candidate evaluation on identical cases and noise states, partner eligibility | EVO-01..03, T07 |
| test_generation | Aya | With mocks: fairness (same cases for parent and offspring), winners, synchronous update, parent tie preference, public wrapper | EVO-04, T07 |
| test_experiment | Aya | With mocks: stream continuity over generations, repeatability, zero-generation run, failure handling, CSV header/order/escaping, the 20-config schedule, the interaction formula | EXP-02, MET-02 (Δ), T12 |
| test_metrics | Lead | Eval set sizes (360/1,008/504), distinctness, exact position balance, TRAIN set free of held-out concepts; oracle = 1.0; zero genome = exactly 1/3; random listener ≈ 1/3; exact clean accuracy equals `nm_play_game` on 56,448 games; exact noisy accuracy matches 201,600-game Monte Carlo (\|diff\| ≤ 0.0003); alignment = 1 / 1 / 0 for compositional / swapped / collapsed lexicons and 0.369 for holistic; agreement on toy lexicons | MET-01, MET-02, T08 |
| test_pipeline | Lead | A logged run is bit-identical to `nm_run_training`, with or without per-generation evaluation; same seed gives identical CSV metrics and a different seed differs; 200,000 TRAIN episodes contain no held-out concept; four conditions share budgets and generation-0 populations per seed; invalid run specs are rejected; config hash is stable | INT-02, T09, T10, T11, T12 |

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
- **Demo:** each narrated game is cross-checked inside the program against `nm_play_game` from the same RNG state. The demo exits with an error on any mismatch, and the recorded transcript ended with exit code 0.

## Windows evidence reviewed during integration, 2026-12-05

The `windows-support` branch at `bcd2cb7` supplies four logs under `results/logs/`. They identify Windows 11 x86-64, MinGW-w64 GCC 16.2.0 (WinLibs/UCRT) and llvm-mingw Clang 23.1.6. These are committed execution records; this merge review runs on macOS and cannot independently certify that Windows environment.

| Evidence | Recorded result | Scope |
|---|---|---|
| `windows_validation_log.txt` | Strict build with no warnings, smoke run, baselines, inspect output, result tables and paired comparisons | Git Bash / MinGW; recorded command summaries |
| `windows_test_log.txt` | All 11 test programs pass, exit 0 | `mingw32-make test` |
| `windows_sanitize_log.txt` | All 11 tests and application scenarios complete; no reports, exit 0 | `mingw32-make sanitize CC=clang` |
| `windows_reproduction_log.txt` | 20 full runs compared with macOS; one Windows run repeated with matching metrics and population | A comparison excerpt and summary, not the complete Windows CSV/population dataset |

The branch supplies a PowerShell build entry point, but no committed log demonstrates its native PowerShell test or sanitizer runs. Earlier prose claimed both entry points passed; this review narrows the claim to the available Git Bash evidence. The original validation environment had Smart App Control disabled. That is a property of the recorded environment, not a recommended installation step.

### Portability changes

Output files use binary mode and Windows standard streams use `_O_BINARY`, preventing automatic CRLF translation. `.gitattributes` keeps text checkouts in LF form. Windows CPU timing uses user plus kernel time from `GetProcessTimes`; Microsoft documents that its CRT [`clock()` measures elapsed wall time](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/clock?view=msvc-170). The Makefile selects GCC and `.exe` on Windows and uses `$(MAKE)` for recursive calls. PowerShell has a separate entry point; hash generation supports both `shasum` and `sha256sum`.

The Makefile's test targets also depend on the implementation sources after this review, so changing C code causes test executables to rebuild. The per-test link lists remain unchanged, including mock-based tests.

### Cross-platform reproduction

The recorded comparison contains **15 matching complete metric traces**, **16 matching final populations**, and **744/840 matching metric rows**, excluding CPU time. These are different quantities: MN-s103 has two differing evaluation rows at one generation, although its final population matches.

| Run | Differing rows, out of 42 | First differing generation |
|---|---|---|
| RN-s104 | 36 | 3,000 |
| RN-s105 | 28 | 7,000 |
| RN-s102 | 16 | 13,000 |
| MN-s104 | 14 | 14,000 |
| MN-s103 | 2 | 6,000; final population matches |
| Other 15 runs | 0 | — |

The 120-generation comparison matches the recorded metrics except for alignment differences of up to 2.22e-16 and CPU timing. Floating-point sensitivity is consistent with the longer-run divergence, but the supplied logs do not isolate a specific library function or instruction as the cause. No promise of cross-platform bit identity is made.

| Final clean-channel summary | macOS CSVs | Windows log |
|---|---|---|
| Held-out condition means | 0.352–0.373 | 0.354–0.370 |
| Paired interaction mean ± SD | +0.019 ± 0.120 | +0.014 ± 0.112 |
| Positive interaction seeds | 3/5 | 2/5 |
| Mixing raises agreement | 9/10 comparisons | 9/10 comparisons |
| Training gate | 17/20 runs | 18/20 runs |

The qualitative interpretation remains exploratory: familiar concepts are learned more reliably than held-out ones, and no reliable interaction is established. Windows statistics above are transcribed from its committed log, not recalculated from a complete Windows dataset. The primary committed experiment CSVs and populations remain the macOS originals.

## Fresh integration checks on macOS

The integrated code was checked on Apple M1 Pro, macOS 27.0.1 arm64, Apple Clang 21.0.0 on 2026-12-05. These checks do not execute the `_WIN32` code paths.

- Strict build and all 11 test executables passed (`results/logs/merge_macos_test_log.txt`).
- AddressSanitizer and UndefinedBehaviorSanitizer checks passed (`results/logs/merge_macos_sanitize_log.txt`).
- The PowerShell 7.7.0 script entry point built and ran all 11 tests with Apple Clang on macOS (`results/logs/merge_powershell_macos_log.txt`). This checks script parsing, Makefile-variable expansion and test orchestration; it is not a Windows PowerShell 5.1 run.
- Baseline CSV, inspection of the committed MN-s105 population, generated result tables and paired comparisons matched the committed evidence byte for byte.
- The 120-generation sweep matched all five recorded output files after excluding CPU timing. The 3,000-generation mixed/noisy seed-42 demonstration exited successfully.
- A source-file timestamp change scheduled all 11 test executables for rebuild. The Makefile's Windows dry run selected `gcc` and the `.exe` suffix.

See `results/logs/merge_review_summary.txt` for the checked commands and limits.

## Remaining verification limits

- Native Windows PowerShell 5.1 execution of the integrated script has no committed verification log.
- No new Windows execution or full 20-run sweep was performed during this macOS merge review.
- Linux GCC and Windows leak checking remain unverified. ASan/UBSan success does not establish absence of every defect.
- The complete Windows CSVs and populations were not supplied, so the Windows aggregate statistics cannot be independently recalculated here.
- Reviewer sign-off by Aya and Hiba remains pending; publishing a branch does not establish their review.
