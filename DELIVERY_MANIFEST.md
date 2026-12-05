# KOINESIS delivery manifest and checklist

- **Branch:** `main` in `KOINESIS-showcase`. This is a source snapshot with a new Git history; the original development branches and history were not imported.
- **Original delivery date:** 2026-12-04.
- **Report status:** The PDF and editable Word report are being revised and are excluded from this snapshot.
- **Environment:** Apple M1 Pro, macOS 27.0.1, Apple clang 21.0.0. Recorded Windows verification: Intel Core i3-8130U, Windows 11 x86-64, MinGW-w64 GCC 16.2.0 and llvm-mingw Clang 23.1.6.
- **File hashes:** `results/MANIFEST_SHA256.txt` covers the current tracked deliverables, excluding itself.

## 1. Verified deliverables (executed in this environment)

| Deliverable | Location | Verification evidence |
|---|---|---|
| Integrated C11 executable | `src/*.c`, `include/`, `Makefile` → `koinesis` | The directive build command with `-Werror` gives 0 warnings. A clean clone rebuilds it (`results/logs/clean_rebuild_log.txt`). |
| Neural sender/receiver | `src/brain.c` | `test_brain`: offsets, fixed weights, ties, finite scores, oracle 1512/1512 |
| Game, noise, episodes, partners (Hiba) | `src/data.c`, `src/game.c` | `test_data`, `test_partner`, `test_game` pass, unchanged from Hiba's commits |
| RNG, evolution, experiment, CSV (Aya) | `src/rng.c`, `src/evolution.c`, `src/experiment.c` | `test_rng`, `test_evolution*`, `test_generation`, `test_experiment` pass, unchanged from Aya's commits |
| Metrics and evaluation | `src/metrics.c` | `test_metrics`: exact vs Monte Carlo, toy lexicons, balanced sets |
| Pipeline, CLI, demo | `src/pipeline.c`, `src/cli.c`, `src/demo.c` | `test_pipeline`: logging is read-only, reproducibility, leakage, fairness |
| Test suite | `tests/`, `make test` | 11/11 programs pass (`results/logs/test_log.txt`) |
| Sanitizers and leaks | `make sanitize`, `leaks` | Clean at the final source, including the population loader and `--inspect`. 0 leaks in 5 modes (`results/logs/sanitize_log.txt`, `results/logs/leaks_log.txt`). |
| Baselines | `results/baselines.csv` | Regenerated identically from a clean clone |
| Preregistered 120-generation sweep (failed gate) | `results/protocol_default_g120/` | Regenerated identically from a clean clone |
| Budget pilot | `results/pilot/` | Reproduces the scratch-harness values exactly |
| **Main experiment** (4 × 5 × 20,000 gen) | `results/main_g20000/{runs,detail,summary,conditions,interaction}.csv` | 840/840 rows reproduced by independent re-runs (`repro/reproduction_check.txt`). One run was re-executed from a clean clone and is identical. |
| Saved final populations and diagnostics | `results/main_g20000/repro/populations/`, `diagnostics.csv` | Load is checked by `test_pipeline`; inspect output is committed |
| Benchmark | `results/benchmark/` | `scripts/benchmark.sh` was run |
| Demonstration | `./koinesis --demo …`, `results/logs/demo_transcript.txt` | A real transcript (exit 0). Each narrated game is cross-checked against the engine. Its header names HEAD `574b22a`; the binary was built from `e5ac5e7`, whose demo code is identical. |
| Documentation | `README.md`, `DECISIONS.md`, `docs/` | Commands in the README and Makefile were executed in the clean-clone validation. Tables are generated from CSVs. |
| **Windows build** (INT-03, NFR-01) | `Makefile`, `scripts/windows/build.ps1`, `.gitattributes` | Committed Git Bash logs record a strict build, 11 passing tests and clean sanitizer runs. 15 complete metric traces and 16 final populations match macOS; 744 of 840 metric rows match (CPU timing excluded). Four runs have different final populations; MN-s103 also has two differing evaluation rows at generation 6,000. The 120-generation sweep has alignment differences up to 2.22e-16. See `docs/TESTING.md` for evidence and remaining checks. |

## 2. Documents

| Required output | File |
|---|---|
| README: install, build, run, troubleshooting | `README.md` |
| Architecture, ownership, interfaces | `docs/ARCHITECTURE.md` |
| Mathematics of the networks and evolution | `docs/METHODS.md` |
| Algorithms, data structures, complexity, benchmarks | `docs/ALGORITHMS.md` |
| Methodology and protocol | `docs/PROTOCOL.md` |
| Results and limitations | `docs/RESULTS.md`, `docs/results_tables.md` |
| Testing and verification report | `docs/TESTING.md` |
| Presentation outline, demo script, shot list, defence Q&A | `docs/PRESENTATION.md` |


| Report status | `docs/REPORT.md` |
| Decision log | `DECISIONS.md` |

## 3. Not done or not verified

| Item | Status | What is needed |
|---|---|---|
| Windows / GCC build (INT-03, NFR-01) | Git Bash build, 11 tests and sanitizer passes are recorded in `results/logs/windows_*.txt`. | PowerShell native execution, Linux GCC and Windows leak checking remain unverified by this review. |
| Screen recording of the demo | **Not made.** Only the text transcript exists. | Follow the shot list in `docs/PRESENTATION.md` §B. |
| Teammate review of the integration branch (Definition of Done, item 5) | Pending | Aya and Hiba review `brain.c`, `metrics.c`, `pipeline.c`, and the MET-02 alignment metric that was assigned to Aya |
| Tag a release (REL-01) | `main` is pushed; no tag has been created yet | After team review: `git tag v1.0 && git push origin v1.0` |
| Slide deck file | Outline only | Build the slides from `docs/PRESENTATION.md` §A |
| PDF/Word report | **Excluded pending revisions.** | Add the revised report after review and check the 15-page limit. |

## 4. Academic-integrity items for the team

1. **Deadline.** The working deadline was **3 December 2026**. This work was done on 4 December. Confirm with the instructor whether a late submission is accepted.
2. **Authorship.** Module responsibilities are retained in `docs/ARCHITECTURE.md`. This showcase does not contain the original development commits.
3. **Claims.** The report claims no successful generalisation, no significant effects, and no world-first result. Keep it that way in the slides.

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

On Windows, in PowerShell (MinGW-w64 GCC on `PATH`; llvm-mingw Clang for `sanitize`):

```powershell
powershell -ExecutionPolicy Bypass -File scripts\windows\build.ps1 test
powershell -ExecutionPolicy Bypass -File scripts\windows\build.ps1 sanitize -CC clang
powershell -ExecutionPolicy Bypass -File scripts\windows\build.ps1 experiments   # about 70 min on a 2-core i3-8130U
```

Or in Git Bash, the `bash` block above with `mingw32-make` in place of `make`, `CC=clang` added to the sanitize line, and `python` in place of `python3`.
