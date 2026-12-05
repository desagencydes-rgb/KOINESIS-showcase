# System architecture

## Module graph

```mermaid
flowchart LR
  cli[cli.c] --> pipeline[pipeline.c]
  cli --> demo[demo.c]
  demo --> pipeline
  pipeline --> experiment[experiment.c]
  pipeline --> evolution[evolution.c]
  pipeline --> metrics[metrics.c]
  evolution --> game[game.c]
  evolution --> data[data.c]
  evolution --> rng[rng.c]
  metrics --> brain[brain.c]
  metrics --> data
  game --> brain
  game --> rng
  data --> rng
  brain --> data
```

`data.c` provides `nm_encode_concept`, which `brain.c` uses. `pipeline.c` is the glue: it sits between Aya's evolution and experiment code and the Lead's metrics code, without modifying either.

## Ownership and provenance

Ownership follows the Final Integration Directive (KNS-ENG-DIR-01 v2.0, §3). The table records commit identities from the original development history. Those commits are not part of this showcase repository.

| File | Directive owner | Committed by | Status on `integration/lead` |
|---|---|---|---|
| `include/neuromorph_contracts.h` | Lead (contract), team-ratified | aya815 | Unchanged. Includes both directive §4 declarations. |
| `src/rng.c` | Aya | aya815 (`a9bbf7e`) | Unchanged. Tested (RNG-01/02). |
| `src/evolution.c`, `evolution_internal.h` | Aya | aya815 (`a33b415`…`d4b4903`) | Unchanged. Tested with mocks and with the real modules. |
| `src/experiment.c`, `experiment_internal.h` | Aya | aya815 (`ddcc2c0`, `6dc8039`, `18e72a3`) | Unchanged. Used by `pipeline.c`. |
| `src/data.c` | Hiba | Hiba TOUJJINT (`57f4dc1`) | Unchanged. Tested (GAME-01/02, PART-01). |
| `src/game.c` | Hiba | Hiba TOUJJINT (`f96961f`) | Unchanged. Its tests now link because `brain.c` exists. |
| `src/brain.c`, `brain_internal.h` | Technical Lead | RAYANE EL HADI (C.S.F) (`e8e8f46`) | New. |
| `src/metrics.c`, `metrics_internal.h` | Lead (MET-01); Aya to contribute MET-02 under review | RAYANE EL HADI (C.S.F) (`2ec0a38`) | New. MET-02 alignment was not in Aya's pushed work and was implemented here. |
| `src/pipeline.c`, `src/demo.c`, `src/cli.c`, `Makefile` | Lead (cli/build), Aya+Lead (pipeline), Hiba (DEMO-01) | RAYANE EL HADI (C.S.F) (`e5ac5e7`) | New. |
| `tests/test_{rng,evolution,evolution_isolated,generation,experiment}.c` | Aya | aya815 | Unchanged. |
| `tests/test_{data,partner,game}.c` | Hiba | Hiba TOUJJINT | Unchanged. |
| `tests/test_{brain,metrics,pipeline}.c` | Lead | RAYANE EL HADI (C.S.F) | New. |

## Public interface (frozen header)

| Function | Owner | Contract |
|---|---|---|
| `nm_rng_seed / next_u32 / uniform / bounded` | Aya | SplitMix64, explicit state. Uniform output is `(u32>>8)/2^24` in [0,1). Bounded sampling uses rejection, and returns false (leaving state untouched) for NULL or bound 0. |
| `nm_is_training_concept`, `nm_encode_concept` | Hiba | A concept is a training concept when colour ≠ shape. Encoding is 6-d one-hot (3 colour + 3 shape). |
| `nm_sample_episode` | Hiba | 3 distinct candidates, one target. TRAIN uses training-only candidates; HELDOUT/ALL draw candidates from all nine. |
| `nm_sample_partner` | Hiba | Restricted topology picks from the other 3 group members. Mixed picks from the other 7 agents. Never self; invalid input leaves state unchanged. |
| `nm_sender_message`, `nm_receiver_score` | Lead | See [METHODS.md](METHODS.md). Invalid input gives symbol 4 / NAN (DECISIONS D-02). |
| `nm_corrupt_message` | Hiba | With probability p per symbol, replace the symbol uniformly with one of the other three. |
| `nm_play_game` | Hiba | Sender → channel → receiver argmax (ties go to the lowest index). Invalid input returns `{NM_CANDIDATES, false}`. |
| `nm_copy_genome`, `nm_mutate_genome`, `nm_evolve_generation` | Aya | Per-gene mutation with p = 0.05, step U[−0.15, 0.15], clamped to ±3. Synchronous (1+2) selection; the parent wins ties. |

## Internal interfaces added on the integration branch

| Header | Functions | Purpose |
|---|---|---|
| `brain_internal.h` | genome offset macros, `nm_sender_logits`, `nm_build_oracle_genome` | Single source of truth for the 381-gene layout. The oracle is a diagnostic. |
| `metrics_internal.h` | `nm_build_eval_set`, `nm_expected_episode_accuracy`, `nm_population_accuracy`, `nm_population_lexicon`, `nm_message_agreement`, `nm_attribute_slot_alignment`, `nm_population_alignment`, `nm_mean_distinct_messages` | Read-only evaluation |
| `pipeline_internal.h` | `nm_run_logged`, `nm_run_sweep`, `nm_evaluate_population`, `nm_config_hash`, `nm_save_population` | Orchestration and CSV aggregation |
| `demo_internal.h` | `nm_run_demo` | Terminal demonstration |

## Data ownership and state

- **Genomes** live in `NMPopulation` by value (8 × 381 floats ≈ 12 KB). `nm_evolve_generation_with_streams` copies the population into a frozen `snapshot`. It evaluates trial genomes against that snapshot and writes the winners into `next_population`. It then assigns the result back. No partner sees a partially updated population.
- **RNG.** There is no global state. Each run seeds a master SplitMix64 from the run seed and derives five streams, in order: initialisation, partners, episodes, noise, mutation (directive §4). Evaluation uses no RNG: noisy accuracy is computed exactly. The demo's sample games use a separate RNG seeded with `seed ^ 0xD3E0`.
- **Heap.** Only `evolution.c` allocates: two arrays of `games` evaluation cases per generation, freed on every path. Everything else uses the stack or static storage, and the largest stack frame is about 13 KB in `nm_evaluate_population`.
- **I/O.** Only `experiment.c` (CSV row writer), `pipeline.c`, `demo.c` and `cli.c` perform I/O. Neural, game and evolution code never touches files.

## Run workflow

```mermaid
flowchart TD
  A[CLI: seed, topology, noise, budget] --> B[master RNG -> 5 streams]
  B --> C[initialise 8 genomes U-0.5,0.5]
  C --> D{generation g}
  D --> E[for each agent: sample 64 speaker + 64 listener cases<br/>partner by topology, TRAIN episode, noise seed]
  E --> F[parent + 2 mutants play the SAME cases vs frozen snapshot]
  F --> G[fitness = 0.5 speaker acc + 0.5 listener acc; keep best, parent wins ties]
  G --> H[synchronous population update]
  H --> D
  D -- every 1000 gens and final --> I[read-only evaluation: exhaustive sets, p=0 and p=0.10]
  I --> J[runs.csv / detail.csv]
  J --> K[sweep aggregation: summary, conditions, interaction]
```
