# Technical presentation, demonstration and defence guide

## A. Slide outline (12–15 minutes)

| # | Slide | Content | Evidence to show |
|---|---|---|---|
| 1 | Title | KOINESIS: emergent communication in neuro-evolving C agents. Team, roles, date. | — |
| 2 | Question | RQ; H1–H3; "a null result is acceptable" | `docs/PROTOCOL.md` |
| 3 | The game | 9 concepts, 6 train / 3 held-out (diagonal); 2 symbols × 4 letters; 3 candidates; chance = 1/3 | Demo section 1 |
| 4 | Agents | 381-gene genome; sender 6→12→8 with argmax per slot; receiver 14→12→1 scores each candidate | `docs/METHODS.md` §2–3 |
| 5 | Evolution | (1+2) ES per agent, frozen partners, identical cases, parent wins ties, synchronous update; no crossover, no gene sharing | `docs/METHODS.md` §5–6 |
| 6 | Design | 2×2: restricted/mixed × noise 0/0.10; 5 paired seeds; matched budgets | `docs/PROTOCOL.md` |
| 7 | Engineering | Module map and ownership; 11 test programs; ASan/UBSan; exact noisy evaluation | `docs/ARCHITECTURE.md`, `docs/TESTING.md` |
| 8 | Learning gate | 120 generations stayed at chance, so the budget was raised to 20,000 × 64 using training accuracy only | `results/protocol_default_g120`, `results/pilot` |
| 9 | Results: familiar concepts | Training and seen accuracy per condition | `docs/RESULTS.md` table 1 |
| 10 | Results: held-out | Primary outcome, plus Δ with paired-seed spread | `docs/RESULTS.md` tables 2–3 |
| 11 | Conventions | Agreement within and between groups; alignment against the generation-0 floor | `docs/RESULTS.md` table 4 |
| 12 | Why no generalisation? | 71% of held-out messages reuse a training message, *but* novel messages are decoded no better (0.352 vs 0.371). Both sender and receiver fail to extrapolate. This is a post-hoc diagnostic. | `docs/RESULTS.md` §5, demo section 6 |
| 13 | Complexity and performance | O(G·N·(K+1)·E·P); measured ms per generation against E | `docs/ALGORITHMS.md` |
| 14 | Limitations | Budget, n = 5, diagonal split, single platform | `docs/RESULTS.md` §6 |
| 15 | Team contributions | Module responsibilities and Git collaboration | `docs/ARCHITECTURE.md` |

## B. Live demonstration

**Command** (about 1 minute on an M1 Pro):

```bash
make && ./koinesis --demo --topology mixed --train-noise 0.10 --seed 42 --generations 20000
```

For a 10-second fallback, if time is short, add `--generations 3000`. Say clearly that this is a shortened run and that accuracy will be lower.

A pre-recorded, genuine transcript of the full command is in `results/logs/demo_transcript.txt`.

### Presenter script (what to say at each printed section)

1. **Header and world.** "Nine concepts. The diagonal (red circle, green square, blue triangle) is held out. The agents never see those concepts during evolution, not even as wrong answers."
2. **Agents.** "Each agent is a 381-number genome with two small networks. We hard-code no meanings."
3. **Oracle check.** "Before trusting learning, we check the engine. A hand-wired genome that sends (colour, shape) scores 100% on a clean channel and 91% at 10% noise. This verifies the game, not the learning."
4. **Generation 0.** "The random genomes have about 8% message agreement and near-chance accuracy."
5. **Evolution.** "Only mutation and selection. Training accuracy rises slowly, from 0.34 to about 0.86. Held-out accuracy (right column) does not follow it."
6. **Final lexicon.** Point to one agent row: "Agent 0 uses `DB` for red circle\*, red square *and* red triangle, so here the held-out concept is indistinguishable from familiar ones. Across all 20 runs, about 71% of held-out messages are reused like this. Where the message *is* new, listeners still do no better, so reuse is not the whole story."
7. **Sample games.** These are narrated step by step, and each game is cross-checked against the engine's own `nm_play_game`. Show one noise corruption.
8. **Measured result.** "One run is a demonstration. The evidence is the 20-run sweep."

### Screen-recording shot list

| Shot | Duration | Screen | Action |
|---|---|---|---|
| 1 | 10 s | Terminal in the repo root, with `git log --oneline -5` visible | Show the branch and commit |
| 2 | 20 s | `make test` | Let it scroll to `ALL 11 TEST PROGRAMS PASSED` |
| 3 | 10 s | `./koinesis --baselines` | Pause on the oracle and random rows |
| 4 | 70 s | The demo command above | Do not cut the evolution section: it shows real time |
| 5 | 15 s | `column -s, -t < results/main_g20000/conditions.csv \| grep unseen_within` | Show the real condition table |
| 6 | 10 s | `cat results/main_g20000/repro/reproduction_check.txt` | Show the reproducibility proof |

**Recording.** macOS: press Cmd-Shift-5, choose "Record Selected Portion", select the terminal, then use the font size you intend to present with. Windows: Win-Alt-R (Xbox Game Bar), or OBS. Record the real program. Do not splice outputs from different runs, and do not speed up the evolution section without saying so on screen.

## C. Defence preparation: likely questions

| Question | Answer (with source) |
|---|---|
| Why not backpropagation? | It is a project constraint (no gradient methods), and we wanted to study selection-driven convention formation. A sender with argmax is also not differentiable. |
| Why 20,000 generations instead of 120? | 120 stayed at chance in all 20 preregistered runs. We raised the budget based on training accuracy, using pilot seeds only (D-03, D-04). The 120-generation results are still reported. |
| Could held-out data have leaked? | No. Evolution samples only TRAIN episodes, verified with 200k samples. Evaluation is read-only and uses no RNG, and the population is bit-identical with or without logging (`test_pipeline`). No checkpoint is selected. |
| Why within-group pairs as primary? | They are trained partners in all four conditions, so the same 24 pairs are compared everywhere. All-pairs and between-group results are also reported (D-07). |
| Is the noisy accuracy simulated? | No. It is the exact expectation over all 16 received messages, and it matches Monte Carlo to within 0.0003 (`test_metrics`). |
| Does alignment prove compositionality? | No. It is a 9-sample NMI proxy with a floor of about 0.3–0.4 for random lexicons. We report it next to accuracy, and we observe no held-out generalisation. |
| Is Δ significant? | We make no claim. With n = 5 we report the mean, SD, range and sign consistency. |
| What is the complexity? | O(G·N·(K+1)·E·P) time and O(NP + E) memory. The measured cost per generation is linear in E (`docs/ALGORITHMS.md`). |
| What did each member build? | See `docs/ARCHITECTURE.md` for module responsibilities recorded during development. |
| Does it run on Windows? | The committed Windows 11 Git Bash logs record a successful MinGW-w64 build, 11 passing tests and clean llvm-mingw sanitizer checks. 15 complete metric traces and 16 final populations match macOS; 744 of 840 metric rows match (CPU timing excluded). Four runs have different final populations; MN-s103 also has two differing evaluation rows at generation 6,000. Native PowerShell execution still needs independent verification. |
| Then is it reproducible? | Yes on the same platform and build: same seed, same bytes, checked on both macOS and Windows. Across CPU architectures and C libraries, bit-identity is not promised (NFR-04), and we measured how far it holds. |

### Team members should each be able to explain

- **Aya:** SplitMix64 and rejection sampling; why parent and offspring see identical cases and noise states; the synchronous update; the CSV writer; the interaction formula.
- **Hiba:** the split; episode sampling without held-out leakage; the noise channel (p=1 changes both symbols); partner sampling under each topology.
- **Technical Lead:** the genome offsets; forward passes; the tie rules; exact noisy evaluation; the pipeline, and why logging cannot perturb training; the budget decision; the results and their limitations.
