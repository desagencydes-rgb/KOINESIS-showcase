# Algorithms, data structures and complexity

Notation:

| Symbol | Meaning | Value |
|---|---|---|
| N | agents | 8 |
| P | genome length | 381 |
| H | hidden units | 12 |
| K | offspring per agent | 2 (so K+1 = 3 trial genomes) |
| E | games per role per trial | 64 |
| G | generations | 20,000 |
| C | candidates | 3 |
| V | vocabulary size | 4 (V² = 16 messages) |
| Q | concepts | 9 |

## Data structures

| Structure | Representation | Size | Why it suffices |
|---|---|---|---|
| `NMGenome` | `float gene[381]`, contiguous | 1,524 B | Flat array indexed by fixed offsets: no pointers, trivially copyable, cache-friendly |
| `NMPopulation` | `NMAgent agent[8]` by value | ~12 KB | The snapshot copy for synchronous update is one struct assignment |
| `NMEpisode` | 3 `NMConcept` + target index | 7 B | Fixed size, so no allocation |
| `NMRng` | one `uint64_t` | 8 B | SplitMix64 state, passed explicitly; five independent streams per run |
| Evaluation cases | 2 heap arrays of E `NMEvaluationCase` per generation | 2E × ~24 B | The only heap use, freed on every path |
| Evaluation sets | stack arrays of 360 / 1,008 / 504 episodes | ~13 KB | Built by enumeration in O(Q³) |
| Score table (metrics) | `float[8][16][9]` | 4.6 KB | Caches every receiver output once per population |
| Partner topology | arithmetic on the agent index (`i/4 == j/4`) | O(1) | An adjacency policy on 8 nodes, so no graph library is needed |

We deliberately use no trees, hash tables, sorting or graph search, because the problem has none of the structure that would require them. Selection is a linear max over 3 fitness values (`nm_best_candidate`). Rejection sampling (`nm_rng_bounded`) has expected iterations < 2 for any bound, and for bounds ≤ 9 the threshold `(2³²−b) mod b` is negligible.

## Time complexity

| Operation | Cost | Notes |
|---|---|---|
| Sender forward pass | O(6H + 8H) = O(H) ≈ 168 MAC + 12 tanh | Fixed layer sizes, so this is Θ(P_sender) |
| Receiver forward pass | O(14H + H) ≈ 180 MAC + 12 tanh | Run C = 3 times per game |
| One game | O(P) | 1 sender + 3 receiver passes, plus O(1) noise |
| Trial fitness | O(2E · P) | E speaker games + E listener games |
| One generation | O(N (K+1) · 2E · P) | 8 × 3 × 128 = 3,072 games, ~2.6 M MACs |
| Whole run | O(G N (K+1) E P) | 6.1 × 10⁷ games for the main budget |
| Mutation | O(P) per mutant | 2 uniform draws per mutated gene |
| Evaluation, one population | O(N V² Q P) tabulation + O(pairs · episodes · V²) lookups | ~1,200 network passes, plus ≤ 56 × 1,008 × 16 ≈ 9 × 10⁵ lookups |
| Eval set construction | O(Q³ C) | 1,872 episodes |

Space is O(NP + E). Episodes for training are generated per generation and discarded. Nothing grows with G.

**Exact noisy evaluation.** Monte Carlo would need M samples per episode for O(1/√M) error. Instead we enumerate all V² = 16 received messages. That costs 16 table lookups per episode and pair, and gives zero sampling error. The tabulation is what makes this affordable: each (listener, message, concept) score is computed once rather than once per episode.

## Measured performance (BENCH-01)

Machine: Apple M1 Pro, macOS 27.0.1, Apple clang 21.0.0, `-std=c11 -O2`, single thread. Source: `results/benchmark/benchmark.csv` and `scripts/benchmark.sh`. Training CPU time comes from `clock()` and excludes evaluation (D-14).

| games per role E | ms per generation | peak RSS |
|---|---|---|
| 8 | 0.374 | 1.79 MB |
| 16 | 0.719 | 1.75 MB |
| 32 | 1.410 | 1.77 MB |
| 64 | 2.737 | 1.77 MB |
| 128 | 5.379 | 1.77 MB |
| 256 | 10.691 | 1.77 MB |

Each doubling of E doubles the time per generation (ratio 1.92–1.99), as the O(N(K+1)·E·P) term predicts. The fitted cost is about 0.042 ms per unit of E. Per game that is 0.042 ms / (8 agents × 3 trials × 2 roles) ≈ 0.87 µs, which is consistent with roughly 750 multiply–adds and 48 `tanhf` calls. Memory does not depend on E at this scale: the 2E evaluation cases are a few KB.

Main experiment: 20 runs × 20,000 generations at E = 64. Total training CPU time was 1,017 s (17.0 min); wall time was 17 min 07 s, single-threaded (sum of `train_cpu_ms` in `results/main_g20000/summary.csv`). This meets NFR-05 (6 GB machines) by a wide margin: peak RSS is about 1–2 MB.

## Why mutation-only evolution needs a large G here

Each generation offers each agent 2 candidate mutants, and the change is accepted only if it does not lower a noisy 128-game fitness estimate. The fitness granularity is 1/128. A beneficial mutation must also be good *against partners that are themselves changing*. Early in a run no shared code exists, so most mutations are neutral, and the ties keep the parent. The search is therefore a slow drift-and-ratchet process. Doubling E from 32 to 64 reduces the fitness noise; in the pilot this was what got the mixed topology over the 80% gate (`results/pilot/README.md`). That is consistent with this explanation, though the pilot does not prove it.
