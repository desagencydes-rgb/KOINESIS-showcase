<div align="center">

<img src="assets/readme/hero.svg" width="100%" alt="KOINESIS: eight evolving neural agents orbit a rotating sphere and trade two-symbol messages. A C11 research simulation of emergent communication.">

<br>

<a href="#the-question"><b>The question</b></a>&nbsp;&nbsp;·&nbsp;&nbsp;<a href="#one-round-of-the-game"><b>The game</b></a>&nbsp;&nbsp;·&nbsp;&nbsp;<a href="#the-world-and-the-design"><b>The design</b></a>&nbsp;&nbsp;·&nbsp;&nbsp;<a href="#what-happened"><b>Results</b></a>&nbsp;&nbsp;·&nbsp;&nbsp;<a href="#quick-start"><b>Quick start</b></a>

<br>

<img src="assets/readme/stats.svg" width="100%" alt="8 agents, 9 concepts, 381 floats per genome, 20,000 generations, 20 runs, 840 of 840 metric rows reproduced bit-identically.">

</div>

<br>

## The question

> **How does population mixing interact with communication noise to affect shared conventions, and generalisation to unseen concepts, in populations of evolving neural agents?**

KOINESIS (formerly NEUROMORPH) is a C11 research simulation. It studies how communication conventions emerge in a small population of neuro-evolving agents. Eight agents play a referential game. Agents are trained only by mutation and selection, with no backpropagation.

**Interactive version.** Open [`site/index.html`](site/index.html) in a browser (it works straight from a clone, no server needed). It runs the 20 evolved populations live through a JavaScript port of `brain.c`, `game.c` and `metrics.c`: pick two agents and a concept, turn up the channel noise, and watch the real networks fire. `node site/verify.mjs` checks the port against `summary.csv` for all 20 runs.

New to the project? Start with [`docs/WALKTHROUGH.md`](docs/WALKTHROUGH.md): a guided tour of running it, the code and the results. Results, including negative ones, are in [`docs/RESULTS.md`](docs/RESULTS.md).

<br>

## One round of the game

<img src="assets/readme/game.svg" width="100%" alt="Animated replay of two real games from the recorded demo. Round 1: agent 0 sees a green triangle, says CB, agent 2 hears CB and correctly picks the green triangle. Round 2: agent 6 sees the held-out green square, says AC, channel noise turns it into DD, and agent 5 wrongly picks the red square.">

- A **sender** network sees a concept (colour × shape) and emits two symbols from {A, B, C, D}.
- The message may be corrupted by channel noise.
- A **receiver** network scores three candidate concepts and picks one.

Both rounds above are replayed from [`results/logs/demo_transcript.txt`](results/logs/demo_transcript.txt): one familiar concept that arrives intact, and one held-out concept that the channel corrupts.

<br>

## The world and the design

<p align="center">
  <img src="assets/readme/world.svg" width="49%" alt="A 3 by 3 board of colour by shape concepts rotating in 3D. The diagonal concepts red circle, green square and blue triangle are held out.">
  <img src="assets/readme/conditions.svg" width="49%" alt="The 2 by 2 design: restricted or mixed partners, crossed with training noise 0.00 or 0.10, with all-pairs message agreement for each condition.">
</p>

Three of the nine concepts are held out and never appear during training; they are used to test generalisation. Four conditions cross **partner topology** with **training noise**:

| Code | Partners | Training noise |
|---|---|---|
| RC | restricted: fixed groups {0–3}, {4–7} | 0.00 |
| RN | restricted | 0.10 |
| MC | mixed: any other agent | 0.00 |
| MN | mixed | 0.10 |

<br>

## What happened

<img src="assets/readme/results.svg" width="100%" alt="Learning curves from the 20-run sweep. Within-group training accuracy rises to between 0.79 and 0.90 in every condition. Held-out accuracy stays near chance, one third, in every condition. Interaction delta is plus 0.02 plus or minus 0.12.">

**Headline results (20 runs, [`docs/RESULTS.md`](docs/RESULTS.md)).** Agents learn the familiar concepts: within-group training accuracy is 0.79–0.90 per condition. Mixing partners raises population-wide agreement in every paired seed. Held-out accuracy stays near chance (0.35–0.37) in every condition, so the hypothesised mixing × noise interaction (Δ ≈ +0.02 ± 0.12) could not be detected. The preregistered 120-generation budget learned nothing.

<br>

## Watch it learn

<img src="assets/readme/terminal.svg" width="100%" alt="Terminal replay of the recorded demo run: training accuracy climbs from 0.344 to 0.856 over 20,000 generations while held-out accuracy ends at 0.323, near chance.">

The replay above is the recorded `make demo` run (condition MN, seed 42). One run is a demonstration, not evidence: the 20-run sweep is in [`results/`](results/). A narrated overview video is in [`video/koinesis_overview.mp4`](video/koinesis_overview.mp4).

<br>

## Quick start

### Requirements

- A C11 compiler: Clang (macOS, Xcode Command Line Tools) or GCC (Linux, or MinGW-w64 on Windows).
- The C standard library and `libm`. There are no other dependencies: no ML libraries or network access.
- `make` is optional. Every target has a one-line compiler equivalent below.

### Build

```bash
make
```

Or the one-line build from the integration directive:

```bash
cc -std=c11 -Wall -Wextra -Wpedantic -Werror -Iinclude src/*.c -lm -o koinesis
```

Add `-O2` for experiment speed: the Makefile does this, and runs are about 4× slower without it.

**Windows (GCC/MinGW-w64; build reported by Aya, see Limitations):**

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude src/*.c -lm -o koinesis.exe
```

Or `mingw32-make EXE=.exe`. Use `koinesis.exe` in place of `./koinesis` in the commands below. Create output folders with `mkdir results\main_g20000`.

### Test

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

### Run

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
include/neuromorph_contracts.h   frozen shared API (Rayane, team-ratified)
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
docs/              architecture, methods, protocol, results, testing, presentation
DECISIONS.md       every deviation and analysis definition, with reasons
docs/WALKTHROUGH.md  start here: guided tour for presenters
assets/readme/     animated README figures, generated from results/ by scripts/readme_assets/
site/              interactive landing page: open site/index.html (sim.js ports the C networks)
```

The README figures and `site/data.js` are generated from committed output. To rebuild them: `python3 -m pip install fonttools`, then `python3 scripts/readme_assets/build.py`.

## Troubleshooting

| Symptom | Cause / fix |
|---|---|
| `Undefined symbols: _nm_sender_message` | You are on a teammate branch without `src/brain.c`. Use `main`. |
| Duplicate symbol errors when building a test | The test was linked against `src/*.c`. Use `make test`: some tests define mock versions of library functions. |
| `cannot open DIR/runs.csv for writing` | Create the output directory first: `mkdir -p DIR`. |
| `invalid or missing value for --train-noise` | Values must lie in [0, 1]. Seeds and generations must be non-negative integers. |
| Experiments are very slow | You built without optimisation. Use `make` (`-O2`) instead of the bare one-line command. |
| Different numbers on another machine | Bit-identical floats across platforms are not promised (baseline NFR-04). Results are reproducible on the same build and platform. |

## Limitations (short)

- Learning needed 20,000 generations. The preregistered 120 generations stayed at chance (DECISIONS D-03, D-04).
- There are 5 seeds per condition: results are exploratory, and no significance tests are reported.
- Held-out accuracy on the diagonal split is a limited proxy for compositional generalisation, not proof of it.
- All tests, sanitizer runs and experiments in `results/` used Apple Clang 21 on macOS 27 (arm64). Aya reported in [PR #1](https://github.com/desagencydes-rgb/KOINESIS/pull/1) that, after she added explicit `const` array-pointer casts to `demo.c` and `pipeline.c` for strict GCC C11, the application builds on Windows with `-Wall -Wextra -Wpedantic -Werror`, a two-generation smoke run writes its CSV, and the pipeline tests pass. Her follow-up PR #2 applied the same fix to `tests/test_metrics.c`, with no verification stated. Neither build log is stored in this repository, and the full `make test`, sanitizers and experiments on Windows/GCC are not recorded.

<br>

<img src="assets/readme/footer.svg" width="100%" alt="No backprop. No libraries. Just mutation, selection, and eight agents trying to be understood. Rayane, Aya, Hiba.">
