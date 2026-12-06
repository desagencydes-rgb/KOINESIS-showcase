# KOINESIS walkthrough: understand it, run it, defend it

This is a guided tour for a team member who has to present and defend the project. Read it top to bottom once (about 30 minutes) with a terminal open. Every number here comes from files in `results/`. The other documents go deeper; §7 says which one answers which question.

---

## 1. The idea in five sentences

1. Eight small neural-network agents play a **referential game**. A *sender* sees a concept such as "green triangle" and sends a two-letter message such as `CB`; a *receiver* hears the message and must pick that concept out of three candidates.
2. Nobody tells the agents what any letter means. They improve only by **mutation and selection**: random weight changes are kept if they win more games. There is no backpropagation.
3. Three of the nine concepts (the diagonal: red circle, green square, blue triangle) are **held out**. They never appear during training, so we can ask whether the invented "language" works for combinations the agents have never seen. That is a test of compositional generalisation.
4. We compare **four conditions**, a 2 × 2 design. **Restricted** partners (two fixed groups of four) versus **mixed** partners (anyone), each with either a **clean** channel or a **noisy** one (10 % of symbols are replaced at random).
5. The research question is whether mixing and noise *interact* to make the language more general. The measure is Δ = (MN − RN) − (MC − RC) on held-out accuracy.

## 2. Run it yourself (10 minutes)

From the repository root on `main`:

```bash
make
```

```bash
make test
```

```bash
./koinesis --baselines
```

```bash
./koinesis --demo --topology mixed --train-noise 0.10 --seed 42 --generations 20000
```

```bash
./koinesis --inspect results/main_g20000/repro/populations/MN-s105.txt
```

What to expect:

- **`make`:** builds `koinesis` with `-Werror`. No output beyond the compiler line means 0 warnings.
- **`make test`:** builds and runs 11 test programs and ends with `ALL 11 TEST PROGRAMS PASSED`.
- **`--baselines`:** prints reference accuracies (§5). These are the floors and ceilings every result is compared with.
- **`--demo`:** a narrated, complete run of one condition (MN, seed 42) in about 50 s. It is explained section by section in §3.
- **`--inspect`:** loads a saved final population and prints its "dictionary", plus the post-hoc collision diagnostic (DECISIONS D-17).

Optional, slower:

- `make sanitize` (a few minutes): everything under AddressSanitizer and UndefinedBehaviorSanitizer.
- `make experiments` (about 17 minutes): the full 4 × 5 × 20,000-generation experiment. It rewrites `results/main_g20000/`; check the result with `git diff --stat` afterwards. Only the CPU-time columns should change.

A tiny run you can read completely:

```bash
./koinesis --topology restricted --train-noise 0.10 --seed 1 --generations 100 --games 8 --log-every 50 --out /tmp/tiny.csv && cat /tmp/tiny.csv
```

## 3. Reading the demo output, section by section

The committed copy is `results/logs/demo_transcript.txt`.

| Section | What it shows | What to say about it |
|---|---|---|
| **1) World** | The 3 × 3 concept grid, with the diagonal marked HELD-OUT | "Held-out concepts are never a target or a candidate during evolution." `test_pipeline` checks this over 200,000 sampled training episodes. |
| **2) Agents** | Each genome is 381 floats: a sender net 6→12→8 and a receiver net 14→12→1 | The sender's 8 outputs are two groups of 4 logits; argmax in each group gives one letter. The receiver gets the message (8 one-hot inputs) plus a candidate (6 inputs) and outputs a score. The highest score wins. |
| **3) Engine sanity check** | A *hand-wired* genome scores 1.000 on held-out concepts | This proves the network shape **can** represent a perfectly compositional language (letter 1 = colour, letter 2 = shape). So failing to generalise is a learning result, not an architecture limit. At noise 0.10 the ceiling falls to about 0.91. |
| **4) Generation 0** | Random genomes' messages | Messages are arbitrary, accuracy is about 0.33 (chance with 3 candidates), and agreement between agents is near 0. |
| **5) Evolution** | Training and held-out accuracy every 1,000 generations | Training accuracy climbs from 0.34 to 0.86. Held-out accuracy wanders around chance (0.28–0.45) and ends at 0.32. **This is the main result in miniature.** |
| **6) Final lexicon** | Each agent's message for each concept after evolution | Agreement rose (all pairs 0.23). Agents converge on some shared words, for example `AB` for green triangle in agents 4–6. But held-out columns often reuse a training concept's word. |
| **7) Sample games** | Six real games, step by step, with receiver scores | The first three are training targets and correct. The last three are held-out targets: noise is visible (`AC` → `DD`), and so are wrong picks. Each narrated game is re-played through the real engine (`nm_play_game`), and the program aborts if the two disagree. |
| **8) Measured result** | Exact accuracies at generation 0 and at the end | Train 0.344 → 0.856, held-out 0.338 → 0.323. "One run is a demonstration, not evidence"; the evidence is the 20-run sweep. |

## 4. How the code works: one game, one generation, one experiment

### 4.1 One game: `nm_play_game` in [src/game.c:52](../src/game.c)

1. Validate the inputs: noise is in [0, 1], candidates are distinct and in range.
2. The sender computes the message: `nm_sender_message` in [src/brain.c:82](../src/brain.c). Encode the concept as 6 one-hot inputs, apply the hidden tanh layer of 12, then 8 logits; take the argmax of logits 0–3 for letter 1 and of 4–7 for letter 2. Ties go to the lowest index.
3. The channel corrupts the message: `nm_corrupt_message` in [src/game.c:5](../src/game.c). Each letter is replaced, with probability *p*, by one of the *other* three letters.
4. The receiver scores each of the 3 candidates: `nm_receiver_score` in [src/brain.c:119](../src/brain.c). The highest score is chosen, and the first candidate wins ties.
5. The result is `{chosen_index, correct}`.

The genome layout (offsets 0, 72, 84, 180 | 188, 356, 368, 380) is fixed in `brain.c` and checked by `_Static_assert` and `test_brain`.

### 4.2 One generation: `nm_evolve_generation_with_streams` in [src/evolution.c:226](../src/evolution.c)

1. **Freeze a snapshot** of the current population. Everyone is evaluated against the same partners.
2. For each agent, make **two mutants** (`nm_mutate_genome`, [src/evolution.c:20](../src/evolution.c)). Each gene changes with probability 0.05 by a uniform step in [−0.15, 0.15], then is clamped to ±3.
3. Evaluate the parent and both mutants on **identical cases**: the same 64 episodes as sender, the same 64 as receiver, the same partners and the same noise seeds (`nm_evaluate_candidate`, [src/evolution.c:107](../src/evolution.c)). Fitness = ½ · sender accuracy + ½ · receiver accuracy.
4. Keep the best of the three, with the **parent winning ties** (`nm_best_candidate`). This is a "(1+2) evolution strategy".
5. Replace all 8 agents **at the same time** (synchronous update).

Partners come from `nm_sample_partner` ([src/data.c:139](../src/data.c)). **Restricted** draws only from your own group of four; **mixed** draws from any of the other seven agents.

### 4.3 Randomness: [src/rng.c](../src/rng.c)

SplitMix64 with explicit state; no global `rand()`. Five independent streams (initialisation, partners, episodes, noise, mutation) are derived from one master seed. Same seed, same build, same results, bit for bit. `nm_rng_bounded` uses rejection sampling, so `% n` has no bias.

### 4.4 One experiment: [src/pipeline.c](../src/pipeline.c), [src/experiment.c](../src/experiment.c)

- `nm_run_training` (Aya, `experiment.c:8`) is the plain training loop.
- `nm_run_logged` (`pipeline.c:218`) runs the same loop and evaluates every `--log-every` generations. `test_pipeline` proves logging is **read-only**: the final population is bit-identical to `nm_run_training`.
- `nm_run_sweep` (`pipeline.c:380`) runs 4 conditions × 5 seeds (101–105). It writes `runs.csv`, `detail.csv`, `summary.csv`, `conditions.csv` and `interaction.csv`, and computes Δ with Aya's `nm_calculate_interaction`.

### 4.5 Measurement: [src/metrics.c](../src/metrics.c)

- **Exhaustive evaluation sets, not samples** (`nm_build_eval_set`, line 83). *Train* has 360 episodes (training targets, training distractors). *Seen* has 1,008 (training targets, any distractors). *Held-out* has 504 (diagonal targets, any distractors).
- **Exact noisy accuracy** (`nm_expected_episode_accuracy`, line 140). Instead of simulating noise randomly, it enumerates all 16 possible received messages with their probabilities. This gives an exact expected accuracy, with no Monte Carlo error. `test_metrics` checks it against a Monte Carlo estimate.
- **Pair sets.** *Within-group* pairs are the primary measure, because they exist in every condition: a restricted agent never trained with the other group, so judging it on those pairs would be unfair (DECISIONS D-07). All-pairs and between-group results are reported too.
- **Agreement** (line 339): the fraction of (agent pair, concept) cases where both agents send the same message.
- **Alignment** (line 427): how well slot 1 predicts colour and slot 2 predicts shape, using normalised mutual information. 1 = perfectly compositional. Random lexicons already score about 0.34, so it is a *proxy*.

### 4.6 Entry points: [src/cli.c](../src/cli.c), [src/demo.c](../src/demo.c)

`main` (`cli.c:245`) parses options and dispatches to a single run, `--sweep`, `--demo`, `--baselines` or `--inspect`. Bad arguments exit with code 2 and a message. `./koinesis --help` lists everything.

### 4.7 Who wrote what

| Module | Author |
|---|---|
| `rng.c`, `evolution.c`, `experiment.c` and their tests | Aya |
| `data.c`, `game.c` and their tests | Hiba |
| `brain.c`, `metrics.c`, `pipeline.c`, `demo.c`, `cli.c`, `Makefile`, scripts, docs | Integration branch: Rayane |
| Strict-GCC `const` casts in `demo.c`, `pipeline.c` (PR #1) and `test_metrics.c` (PR #2) | Aya |

`git log --format='%h %an %s' -- src/game.c` shows the history of any file.

## 5. The results in plain language

Source: `docs/RESULTS.md` and `docs/results_tables.md`, generated from `results/main_g20000/*.csv`.

**Reference points** (`results/baselines.txt`): chance is 0.333. The hand-wired oracle scores 1.000 on a clean channel and about 0.91 at noise 0.10.

| Finding | Numbers | Strength |
|---|---|---|
| The preregistered budget (120 generations) learned nothing | 0/20 runs passed the learning gate; training accuracy 0.33–0.40 | Clear. The budget was raised to 20,000 generations (D-03, D-04), and that is disclosed. |
| Agents learn the familiar concepts | Within-group training accuracy: RC 0.890, RN 0.895, MC 0.835, MN 0.788 | Clear. 17/20 runs passed the gate. |
| They do **not** generalise to held-out concepts | Held-out within-group: RC 0.367, RN 0.352, MC 0.369, MN 0.373 (chance 0.333) | Clear. This is a negative result. |
| The mixing × noise interaction (H2) | Δ = +0.019 (paired SD 0.120, 3/5 seeds positive) | **Cannot be detected.** With held-out accuracy at chance everywhere, there is nothing for the interaction to act on. |
| Mixing raises population-wide agreement (H1) | Between-group agreement: mixed about 0.23–0.27 vs restricted about 0.06–0.08, 5/5 paired seeds | Supported descriptively (n = 5 per condition, no significance test). |
| Alignment rose only slightly | 0.48–0.52 vs about 0.34 at random | Weak. |
| Exploratory: noise hurts familiar accuracy under mixing | Δ seen-within = −0.085, 0/5 seeds positive | Not preregistered, so it is labelled exploratory (D-18). |
| Post-hoc: is word "collision" the cause? | Non-colliding held-out targets 0.352 vs colliding 0.371 | No: the collision explanation is not supported (D-17). |

**One-sentence summary for the defence:** "The agents reliably invent a working, partly shared code for concepts they train on, mixing makes that code more population-wide, but the code is not compositional enough to transfer to unseen colour–shape combinations, so the interaction we set out to test could not be observed at this scale."

**Do not say:** that it generalises, that any effect is significant, or that anything is a first. Five seeds per condition is exploratory.

## 6. Why you can trust the numbers

| Claim | Evidence |
|---|---|
| Tests pass | `make test` → `results/logs/test_log.txt` (11/11) |
| No memory errors or undefined behaviour | `make sanitize` → `results/logs/sanitize_log.txt`; `leaks` → `results/logs/leaks_log.txt` (0 leaks in 5 modes) |
| Results are reproducible | All 20 runs re-executed independently: 840/840 rows identical (`results/main_g20000/repro/reproduction_check.txt`) |
| A clean clone gives the same files | `results/logs/clean_rebuild_log.txt` |
| Aya's GCC fixes changed nothing | `results/logs/post_gcc_fix_regression.txt` |
| No held-out leakage during training | `test_pipeline`: 200,000 training episodes contain no held-out concept |
| The engine can represent the ideal solution | The oracle scores 1512/1512 (`test_brain`) |
| The files you have match the ones recorded at the final commit | `results/MANIFEST_SHA256.txt` (its header names the commit); check with `grep -v '^#' results/MANIFEST_SHA256.txt \| shasum -a 256 -c` |

## 7. Which document answers which question

| Question | Read |
|---|---|
| How do I build, run and troubleshoot? | `README.md` |
| How are the modules wired together, and who owns what? | `docs/ARCHITECTURE.md` |
| What exactly are the networks, fitness and metrics, mathematically? | `docs/METHODS.md` |
| How fast is it, and what is the complexity? | `docs/ALGORITHMS.md` (time is linear in games per role; 2.74 ms per generation at the default 64 games, from `results/benchmark/benchmark.csv`) |
| What was planned before running, and how was it run? | `docs/PROTOCOL.md` |
| What came out, with limitations? | `docs/RESULTS.md`, `docs/results_tables.md` |
| Why was X done this way, or why did it change? | `DECISIONS.md` (D-01 to D-19) |
| What was tested and what was not? | `docs/TESTING.md` |
| What will I say on stage, and which questions are likely? | `docs/PRESENTATION.md` (slides outline, demo script, Q&A) |
| What is delivered, and what is still open? | `DELIVERY_MANIFEST.md` |

## 8. Self-check before the defence

You should be able to answer these without notes:

1. Why are there 381 genes? Sender: 6·12 + 12 + 12·8 + 8 = 188. Receiver: 14·12 + 12 + 12·1 + 1 = 193. Total 188 + 193 = 381.
2. Why is chance 1/3? There are 3 candidates.
3. Why evaluate within-group pairs? They are the only pairs that train together in *both* topologies (D-07).
4. Why compute noisy accuracy exactly instead of sampling? It removes Monte Carlo noise from comparisons of small differences. There are only 4² = 16 possible received messages, so it is cheap.
5. Why does the parent win ties? A mutant must be strictly better on identical cases to replace its parent, so selection never accepts an untested change by chance (METHODS §6). Determinism itself comes from the seeded RNG streams.
6. Why did 120 generations fail? Each mutant changes about 19 of 381 genes by at most ±0.15, so a (1+2) ES moves slowly. 120 generations left every run at chance. A budget pilot on training accuracy only (`results/pilot/`, D-04) chose 20,000 generations × 64 games.
7. Why is held-out accuracy at chance even though the oracle shows it is possible? Selection only rewards success on the six training concepts, and many non-compositional codes solve those. Senders often reuse a training word for an unseen concept, and even when they produce a new word, receivers cannot interpret it (RESULTS §5). This explanation is consistent with the data but not proven by them.
8. What would you change next? A larger or more diverse training set, pressure towards compositional structure (for example a bottleneck or population turnover), more seeds, and preregistered significance tests.


