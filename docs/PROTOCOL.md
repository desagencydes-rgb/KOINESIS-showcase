# Research methodology and experimental protocol

## Question and hypotheses

**RQ.** How does population mixing interact with communication noise to affect population-wide conventions, and generalisation to unseen combinations of familiar attributes, in small populations of neuro-evolved agents?

| | Statement | Type |
|---|---|---|
| H1 | Mixing partners raises population-wide message agreement relative to fixed subcommunities, if communication is learned at all. | directional, exploratory |
| H2 | The effect of mixing on held-out accuracy differs between clean-trained and noise-trained agents (Δ ≠ 0). | non-directional, primary |
| H3 | Attribute–slot alignment may differ across conditions. Accuracy alone does not establish compositionality. | exploratory |

A null or negative result is a legitimate outcome. The design addresses a focused empirical interaction. **It is not claimed as a world-first result.** Related work studies noise, compositionality and population effects on emergent languages (see the technical baseline, §A1, for the four source papers).

## Design

2 × 2 factorial, between-run:

| Factor | Levels |
|---|---|
| Partner topology | restricted (groups {0–3}, {4–7}; partner drawn from the other 3 in the group) / mixed (partner drawn from the other 7) |
| Training channel noise | 0.00 / 0.10 per symbol |

- **Held constant across conditions:** 8 agents; the 381-gene architecture; initialisation U[−0.5, 0.5]; mutation (r = 0.05, step 0.15, clamp ±3); the (1+2) selection rule; 64 speaker and 64 listener games per trial genome per generation; 20,000 generations; the evaluation sets; and seeds 101–105.
- **Paired seeds:** a seed fixes the five RNG streams and therefore the initial population, in every condition (`test_pipeline` T09).
- **Interaction budget:** the number of games per agent and role is identical. Only the partner distribution differs.

## Procedure

1. **Engine validation** (before any learning claims). This covers the unit tests for split, sampling, noise, partners, networks, mutation and selection. The oracle must reach 100% clean accuracy, and both the zero-genome and random baselines must sit at 1/3 (`make test`, `make baselines`).
2. **Preregistered pilot defaults** were 120 generations at 32 games. They were run for all four conditions with 5 seeds, and the result was chance level (`results/protocol_default_g120`). The learning gate failed (DECISIONS D-03).
3. **Budget selection** used clean-channel *training* accuracy only, on pilot seeds 9001/9002, and settled on 20,000 generations at 64 games (DECISIONS D-04, `results/pilot`). Analysis definitions were then written into DECISIONS.md and committed (`c2dd9f3`) before the main results were inspected.
4. **Main experiment:** `make experiments`, i.e. 4 conditions × seeds 101–105. Every 1,000 generations, both test channels are logged.
5. **Analysis** uses the final generation only (D-11). The primary outcome is held-out accuracy for within-group pairs (D-07), on both clean and noisy test channels. Secondary outcomes are training and seen accuracy, all-pairs and between-group held-out accuracy, agreement (within, between and all), alignment, and distinct messages. The interaction Δ is computed from condition means and from paired seeds (D-12).

## Leakage controls (T11)

- `evolution.c` samples only `NM_TARGET_TRAIN` episodes. These never contain a held-out concept, even as a distractor: `test_data`, plus 200,000 samples in `test_pipeline`.
- Evaluation takes a `const` population, uses no RNG, and runs after selection. `test_pipeline` shows that the evolved population is bit-identical with logging every generation, with no logging, and from `nm_run_training`.
- Budget and initialisation choices were made on training accuracy with pilot seeds. No checkpoint is selected; only the final generation is analysed.

## Statistical treatment

There are five seeds per condition. We report every seed (`summary.csv`), condition mean, SD, minimum and maximum (`conditions.csv`), and Δ with its per-seed distribution (`interaction.csv`). We do not compute p-values: with n = 5 the estimates are exploratory. A sign that is consistent across all 5 paired seeds is described as *consistent in this sample*, not as significant.

## Threats to validity

- **Optimisation budget.** Learning needed about 170× the preregistered generations. The conclusions are conditional on this budget, and different budgets could change the ordering of the conditions.
- **Diagonal split.** The held-out targets share a structure (colour index = shape index). A sender could exploit that regularity, or the split could under-represent other combinations. This is a limited proxy for compositional generalisation (directive §6).
- **Small concept space:** 9 concepts and 16 messages. The alignment proxy is estimated from 9 points and has a non-zero floor.
- **Co-evolution dynamics.** Sender and receiver live in one genome and are selected on a joint fitness. Restricted groups can converge to mutually incompatible codes, so between-group results are reported separately.
- **Causality.** Mixing is the manipulated factor. Agreement is a measured outcome and possibly a mediator; we do not claim that conventions *cause* generalisation.
- **Platform.** Results are reproducible on one build and platform. Bit equality across platforms is not promised.
