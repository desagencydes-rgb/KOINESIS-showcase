# KOINESIS

KOINESIS (formerly NEUROMORPH) is a C11 research simulation. It studies how communication conventions emerge in a small population of neuro-evolving agents.

**Research question.** How does population mixing interact with communication noise to affect shared conventions, and generalisation to unseen concepts, in populations of evolving neural agents?

Eight agents play a referential game.

- A **sender** network sees a concept (colour × shape) and emits two symbols from {A, B, C, D}.
- The message may be corrupted by channel noise.
- A **receiver** network scores three candidate concepts and picks one.

Agents are trained only by mutation and selection, with no backpropagation. Three of the nine concepts are held out and never appear during training; they are used to test generalisation. Four conditions cross **partner topology** with **training noise**:

| Code | Partners | Training noise |
|---|---|---|
| RC | restricted: fixed groups {0–3}, {4–7} | 0.00 |
| RN | restricted | 0.10 |
| MC | mixed: any other agent | 0.00 |
| MN | mixed | 0.10 |

**Headline results (20 runs, `docs/RESULTS.md`).** Agents learn the familiar concepts: within-group training accuracy is 0.79–0.90 per condition. Mixing partners raises population-wide agreement in 9 of 10 paired comparisons. Held-out accuracy stays near chance (0.35–0.37) in every condition, so the hypothesised mixing × noise interaction (Δ ≈ +0.02 ± 0.12) could not be detected. The preregistered 120-generation budget learned nothing.

Results, including negative ones, are in [`docs/RESULTS.md`](docs/RESULTS.md). The academic report is being revised and is not included in this showcase snapshot. See [report status](docs/REPORT.md).

This showcase contains a source snapshot with a new Git history. Historical commit identifiers in the technical records refer to the original development history, which is not included here.

## Requirements

- A C11 compiler: Clang (macOS, Xcode Command Line Tools) or GCC (Linux, or MinGW-w64 on Windows; see [Windows](#windows)).
- The C standard library and `libm`. There are no other dependencies: no ML libraries, no network access.
- `make` is optional. Every target has a one-line compiler equivalent below.

## Build

```bash
make
```

Or the one-line build from the integration directive:

```bash
cc -std=c11 -Wall -Wextra -Wpedantic -Werror -Iinclude src/*.c -lm -o koinesis
```

Add `-O2` for experiment speed: the Makefile does this, and runs are about 4× slower without it.

On Windows, see [Windows](#windows) below.

## Test

```bash
make test
```

This builds and runs 11 test programs. Each test links only the modules it exercises. Some of Aya's evolution and experiment tests replace RNG, game or evolution functions with controlled mocks, so **do not link tests against `src/*.c`**. Use the Makefile, or see the `T_*` link lists in it.

```bash
make sanitize
```

This runs every test, a training run, the demo, the baselines and a small sweep under AddressSanitizer and UndefinedBehaviorSanitizer (Clang/GCC on macOS or Linux). On Apple Silicon, LeakSanitizer is unavailable; check leaks with:

```bash
leaks --atExit -- ./koinesis --generations 30 --quiet
```

## Windows

Verified on Windows 11 (x86-64) with MinGW-w64 GCC 16.2 (WinLibs, UCRT) and, for the sanitizers, Clang 23 from llvm-mingw: see `results/logs/windows_*.txt` and `docs/TESTING.md`. The committed Git Bash logs record 11 passing test programs and clean sanitizer runs. The reproduction log reports that 15 complete metric traces and 16 final populations match macOS; 744 of 840 metric rows match (CPU timing excluded). Four runs have different final populations; MN-s103 also has two differing evaluation rows at generation 6,000. The observed differences are consistent with floating-point sensitivity; the exact cause was not isolated. These are recorded branch results, not a fresh Windows run during merge review. Native PowerShell execution remains to be independently verified (see `docs/TESTING.md`).

**Install a compiler** (once), then open a new terminal:

```powershell
winget install --id BrechtSanders.WinLibs.POSIX.UCRT -e
winget install --id MartinStorsjo.LLVM-MinGW.UCRT -e   # only for the sanitizer target
```

**From PowerShell** (no `make` or POSIX shell needed), `scripts\windows\build.ps1` runs the same targets as the Makefile, reading the source and test lists from it:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\windows\build.ps1            # build koinesis.exe
powershell -ExecutionPolicy Bypass -File scripts\windows\build.ps1 test
powershell -ExecutionPolicy Bypass -File scripts\windows\build.ps1 sanitize -CC clang
powershell -ExecutionPolicy Bypass -File scripts\windows\build.ps1 experiments
```

Targets: `all test sanitize smoke baselines pilot-default experiments demo clean`.

**From Git Bash** (installed with Git for Windows), the Makefile and the `scripts/*.sh` files work unchanged. The Makefile picks `gcc` and the `.exe` suffix automatically:

```bash
mingw32-make && mingw32-make test
mingw32-make sanitize CC=clang
sh scripts/reproduce_and_inspect.sh 4
CC=gcc sh scripts/benchmark.sh
```

Notes:

- Use `koinesis.exe` (PowerShell: `.\koinesis.exe`) in place of `./koinesis` in the commands below. In Git Bash, `./koinesis` also works.
- Create output folders with `mkdir results\main_g20000` (PowerShell) before `--sweep`.
- `koinesis.exe` writes LF line endings, like macOS. In Windows PowerShell 5.1, `>` re-encodes program output as UTF-16, so to save `--inspect` or `--demo` output byte-for-byte, redirect in Git Bash or `cmd /c "koinesis.exe --inspect FILE > out.txt"`.
- The repository's `.gitattributes` keeps LF line endings in Windows checkouts. The `.sh` scripts and `results/MANIFEST_SHA256.txt` depend on this.
- `scripts/paired_comparisons.py` needs Python 3.7 or newer (install Python 3 from https://www.python.org/downloads/windows/). On Windows use an installed Python 3 interpreter (`python` or `py -3`); `python3` may resolve to a Microsoft Store alias. Run it from Git Bash so the redirect keeps LF bytes: `python scripts/paired_comparisons.py > results/main_g20000/paired_comparisons.txt`.
- LeakSanitizer is not available on Windows. There is no Windows equivalent of the macOS `leaks` check in this repository.

## Run

| Purpose | Command | Time (M1 Pro, -O2) |
|---|---|---|
| Directive smoke test | `./koinesis --topology mixed --train-noise 0.10 --seed 42 --generations 2 --out smoke.csv` | < 1 s |
| One full run | `./koinesis --topology restricted --train-noise 0.10 --seed 101 --out run.csv --detail detail.csv` | ~55 s |
| Baselines | `make baselines` → `results/baselines.csv` | < 1 s |
| Preregistered defaults (120 gen) | `make pilot-default` → `results/protocol_default_g120/` | ~5 s |
| **Main experiment** (4 conditions × 5 seeds, 20,000 gen) | `make experiments` → `results/main_g20000/` | ~17 min (1,017 s CPU measured) |
| Demonstration | `make demo` | ~1 min |
| Reproduce + post-hoc diagnostics | `sh scripts/reproduce_and_inspect.sh 4` | ~6 min on 4 cores |
| Benchmark | `sh scripts/benchmark.sh` | ~30 s |
| Result tables | `sh scripts/results_tables.sh > docs/results_tables.md` | < 1 s |
| Inspect a saved population | `./koinesis --inspect results/main_g20000/repro/populations/MN-s105.txt` | < 1 s |

The output directory must exist before `--sweep` runs; the Makefile creates it. Run `./koinesis --help` for all options:

```
--topology restricted|mixed   --train-noise P    --seed N         --generations N
--games N (per role)          --init-scale X     --log-every N    --out FILE
--detail FILE                 --save FILE        --seeds a,b,c,d,e  --quiet
--sweep --out-dir DIR         --demo             --baselines
```

Defaults: mixed topology, train noise 0, seed 42, 20,000 generations, 64 games per role, initial scale 0.5, log every 1,000 generations. Sweep seeds are 101–105.

## Output files (`--sweep`)

| File | Rows | Content |
|---|---|---|
| `runs.csv` | run × logged generation × test channel | Aya's 15-column schema from `experiment.c`. `train/seen/unseen_accuracy` are within-group pairs (DECISIONS D-07). |
| `detail.csv` | same | Adds all-pairs and between-group accuracy, distinct messages, games per role and initial scale. |
| `summary.csv` | run × test channel | Generation-0 baseline and final values, CPU time, and the learning-gate flag. |
| `conditions.csv` | condition × test channel × metric | Mean, SD, min and max over the 5 seeds (final generation). |
| `interaction.csv` | metric × test channel | Δ = (MN−RN) − (MC−RC): from condition means and per paired seed. |

Training noise 0.10 is printed as `0.100000001`. That is the exact value of the C `float`, not an error.

## Repository layout

```
include/neuromorph_contracts.h   frozen shared API (Technical Lead, team-ratified)
src/rng.c          SplitMix64 RNG, bounded sampling                    (Aya)
src/data.c         concepts, split, episodes, partner sampling         (Hiba)
src/game.c         noisy channel, referential game                     (Hiba)
src/evolution.c    genome ops, frozen-case fitness, (1+2) generation   (Aya)
src/experiment.c   training loop, CSV writer, 2x2 configs, interaction (Aya)
src/brain.c        sender/receiver MLPs, genome offsets, oracle        (integration branch)
src/metrics.c      evaluation sets, accuracy, agreement, alignment     (integration branch)
src/pipeline.c     logged runs, sweep, aggregation                     (integration branch)
src/demo.c         narrated terminal demonstration                     (integration branch)
src/cli.c          command-line entry point                            (integration branch)
tests/             11 unit/integration test programs
results/           committed CSV outputs and logs
docs/              architecture, methods, protocol, results, testing, report, presentation
DECISIONS.md       every deviation and analysis definition, with reasons
```


## Troubleshooting

| Symptom | Cause / fix |
|---|---|
| `Undefined symbols: _nm_sender_message` | You are on a teammate branch without `src/brain.c`. Use `main`. |
| Duplicate symbol errors when building a test | The test was linked against `src/*.c`. Use `make test`: some tests define mock versions of library functions. |
| `cannot open DIR/runs.csv for writing` | Create the output directory first: `mkdir -p DIR`. |
| `invalid or missing value for --train-noise` | Values must lie in [0, 1]. Seeds and generations must be non-negative integers. |
| Experiments are very slow | You built without optimisation. Use `make` (`-O2`) instead of the bare one-line command. |
| Different numbers on another machine | Bit-identical floats across platforms are not promised (baseline NFR-04). Results are reproducible on the same build and platform. The Windows comparison reports 15 matching full metric traces, 16 matching final populations and 96 differing metric rows out of 840. Floating-point sensitivity is a plausible explanation, not an isolated cause; the reported condition means differ without changing the qualitative conclusions (`results/logs/windows_reproduction_log.txt`). The committed results are the macOS ones. |
| Windows: `'gcc' is not recognized` / `C compiler 'gcc' not found` | Install MinGW-w64 (see [Windows](#windows)) and open a new terminal so `PATH` is refreshed. |
| Windows: `mingw32-make` fails on `mkdir -p` / `set -e` | `make` recipes need a POSIX shell. Run `mingw32-make` from Git Bash, or use `scripts\windows\build.ps1` from PowerShell. |
| Windows: `sh: set: Illegal option -` or `$'\r': command not found` | The checkout has CRLF line endings (cloned before `.gitattributes` existed). Keep the current folder and any local edits; make a fresh clone after the `.gitattributes` update and run the scripts there. |
| Windows: a freshly built `.exe` is "blocked by an application control policy" / "Permission denied" | Windows application-control policy may block a locally compiled executable. Use an approved development environment or ask the device administrator to review the block; do not disable system protection as a build step. |
| Windows: `sanitize` fails to build with gcc | MinGW GCC has no AddressSanitizer. Use clang from llvm-mingw: `build.ps1 sanitize -CC clang` or `mingw32-make sanitize CC=clang`. |
| Windows: output file in PowerShell is UTF-16 / has CRLF | Windows PowerShell 5.1's `>` re-encodes program output. Redirect in Git Bash or with `cmd /c "... > file"`. Files written by `--out`, `--detail`, `--save` and `--sweep` are unaffected. |

## Limitations (short)

- Learning needed 20,000 generations. The preregistered 120 generations stayed at chance (DECISIONS D-03, D-04).
- There are 5 seeds per condition: results are exploratory, and no significance tests are reported.
- Held-out accuracy on the diagonal split is a limited proxy for compositional generalisation, not proof of it.
- Builds and tests were verified with Apple Clang 21 on macOS 27 (arm64) and with MinGW-w64 GCC 16.2 and llvm-mingw Clang 23 on Windows 11 (x86-64). Linux GCC is untested. The committed experiment results were produced on macOS. The Windows log reports 15 matching full metric traces and 16 matching final populations out of 20, with unchanged qualitative conclusions. Native PowerShell execution and Windows leak checking remain unverified by this review (`docs/TESTING.md`).
