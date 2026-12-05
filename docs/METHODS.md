# Mathematical methods

All quantities below correspond directly to code. The file and function are given for each.

## 1. Concepts and split (`data.c`)

A concept is a pair (c, s) with c, s ∈ {0, 1, 2}: three colours and three shapes, nine concepts in all. It is encoded as a 6-dimensional one-hot vector

  x(c, s) = e_c ⊕ e_s ∈ {0, 1}^6.

- **Training targets:** the 6 concepts with c ≠ s.
- **Held-out targets:** the diagonal (0,0), (1,1), (2,2).

Every individual colour and shape value appears in training. Only these three *combinations* are unseen.

## 2. Sender network (`brain.c: nm_sender_logits, nm_sender_message`)

Genes g[0..187]. W₁ ∈ ℝ^{12×6} is stored at g[0..71] row-major, b₁ at g[72..83], W₂ ∈ ℝ^{8×12} at g[84..179] and b₂ at g[180..187].

  h = tanh(W₁ x + b₁) ∈ (−1, 1)^{12}
  z = W₂ h + b₂ ∈ ℝ^8

The message has two symbols, each the argmax over its own block of four logits:

  m_p = argmin{ k ∈ {0..3} : z_{4p+k} = max_j z_{4p+j} },  p ∈ {0, 1}

Taking the smallest index among maxima makes ties break toward the lowest symbol. The sender therefore maps the 9 concepts into 16 possible messages. Nothing in the architecture says which slot should carry which attribute.

## 3. Receiver network (`brain.c: nm_receiver_score`)

Genes g[188..380]. U₁ ∈ ℝ^{12×14} is at g[188..355], c₁ at g[356..367], u₂ ∈ ℝ^{12} at g[368..379] and c₂ at g[380].

The input is the received message as two one-hot blocks, followed by the candidate encoding:

  v(m, k) = e_{m₀} ⊕ e_{m₁} ⊕ x(k) ∈ {0, 1}^{14}
  score(m, k) = u₂ · tanh(U₁ v + c₁) + c₂

The same weights score each of the three candidates independently. The choice is

  ĵ = argmin{ j : score(m, k_j) = max_i score(m, k_i) },

the smallest index among maxima (`game.c`). Because each candidate is scored on its own, the receiver cannot learn position shortcuts: permuting the candidates permutes the choice (`test_brain` T04).

Parameter count: (6·12 + 12 + 12·8 + 8) + (14·12 + 12 + 12 + 1) = 188 + 193 = **381**. This is checked at compile time with `_Static_assert`.

**Bound.** |score| ≤ |c₂| + Σ|u₂ⱼ| ≤ 3 + 12·3 = 39, because genes are clamped to [−3, 3] and |tanh| < 1. Scores are therefore always finite, and `test_brain` asserts this on random genomes at the clamp limit.

## 4. Noisy channel (`game.c: nm_corrupt_message`)

Each symbol is replaced independently with probability p, by a value drawn uniformly from the other three symbols. The transition probability from sent message m to received message m′ is

  P(m′ | m) = ∏_{p=0}^{1} [ (1−p)·𝟙(m′_p = m_p) + (p/3)·𝟙(m′_p ≠ m_p) ].

At p = 0.10, a message arrives intact with probability 0.81.

## 5. Referential game and fitness (`game.c`, `evolution.c`)

In one game, the speaker sees the target k_t, emits m, and the channel delivers m′. The listener then picks ĵ among three distinct candidates. The game succeeds if ĵ = t.

For agent i in one generation, the evolution code first draws E = 64 *speaker cases* and E = 64 *listener cases*. Each case has a partner (drawn by topology), a TRAIN episode and a noise seed. Every trial genome θ ∈ {parent, mutant₁, mutant₂} then plays the **same** cases against the **same frozen** partner genomes, replaying the same noise draws:

  F(θ) = ½ · (1/E) Σ_{e} 𝟙[speaker θ wins case e] + ½ · (1/E) Σ_{e} 𝟙[listener θ wins case e]

## 6. Mutation and selection (`evolution.c`)

Each gene of a mutant is updated independently with probability r = 0.05:

  g′_k = clamp( g_k + δ_k, −3, 3 ),  δ_k ~ U[−0.15, 0.15]

About 19 of 381 genes change per mutant. Selection is a per-agent **(1+2) evolution strategy**: the trial with the highest F wins, and the parent wins all ties. All 8 agents are updated synchronously, from a snapshot. There is no crossover and no copying of genomes between agents, so conventions can only spread through selection pressure exerted by partners.

Initial genes: g_k ~ U[−0.5, 0.5] (DECISIONS D-06).

## 7. Evaluation metrics (`metrics.c`)

**Evaluation sets** are exhaustive and position-balanced (DECISIONS D-08). For each target, every ordered pair of distinct distractors and every target position is enumerated:

| set | targets | distractors | episodes |
|---|---|---|---|
| train | 6 training | training only (5·4 ordered pairs) | 6·20·3 = 360 |
| seen | 6 training | any of the other 8 (8·7) | 6·56·3 = 1008 |
| held-out | 3 diagonal | any of the other 8 | 3·56·3 = 504 |

**Exact expected accuracy** of speaker a and listener b on an episode with noise p:

  Acc_{a→b}(e, p) = Σ_{m′ ∈ 16 messages} P(m′ | m_a(k_t)) · 𝟙[ ĵ_b(m′, e) = t ].

At p = 0 this reduces to the game outcome itself. `test_metrics` checks equality with `nm_play_game` on 56,448 games, and agreement with Monte Carlo play at p = 0.1 to within 0.0003. Population accuracy is the mean over episodes and over the ordered pairs of a pair set:

- **within:** same group, 24 ordered pairs. This is primary (DECISIONS D-07).
- **between:** different groups, 32 ordered pairs.
- **all:** 56 ordered pairs.

**Speaker vs. listener accuracy (directive §7).** At population level, each ordered pair (a → b) is counted once with a as speaker and b as listener. Population-level speaker accuracy and listener accuracy are therefore the same number as the pair accuracy reported here. Per-agent role accuracies differ from agent to agent, but are not reported. They can be recovered from the saved final populations in `results/main_g20000/repro/populations/`.

**Message agreement.** The fraction of (unordered pair, concept) cells in which both agents send the identical two-symbol message, over all nine concepts. It is reported within groups (12 pairs), between groups (16) and overall (28).

**Attribute–slot alignment** (a proxy, DECISIONS D-13). For one agent's lexicon over the nine equiprobable concepts, let M₁ and M₂ be the slot symbols and C and S the colour and shape:

  NMI(X, Y) = I(X; Y) / H(Y),  H(Y) = ln 3
  Align = max( [NMI(M₁,C) + NMI(M₂,S)] / 2 , [NMI(M₁,S) + NMI(M₂,C)] / 2 ) ∈ [0, 1]

The population value is the mean over the 8 agents. Reference points from `test_metrics`:

| lexicon | Align |
|---|---|
| compositional (colour, shape) | 1 |
| compositional, slots swapped | 1 |
| collapsed (one message for every concept) | 0 |
| a holistic base-4 code | 0.369 |

Random lexicons score about 0.3–0.4 because the mutual information is estimated from only 9 samples. Generation 0 is the empirical floor.

**Distinct messages.** The number of different messages an agent uses across the 9 concepts. It is 1 when the lexicon has collapsed and 9 when it is fully discriminating.

## 8. Interaction estimate (`experiment.c: nm_calculate_interaction`)

  Δ = (Acc_MN − Acc_RN) − (Acc_MC − Acc_RC)

Δ measures how much the effect of mixing changes when training noise is added. It is computed for each metric and each test channel, from condition means. It is also computed per seed: seed i gives identical initial genomes and stream seeds in all four conditions, so the design is paired (DECISIONS D-12). With n = 5 seeds we report mean, SD, range and the number of positive Δᵢ. We make no significance claim.

## 9. Baselines

| baseline | value | source |
|---|---|---|
| uniform random listener | 1/3 in expectation (Monte Carlo 0.332–0.334) | `results/baselines.csv` |
| all-zero genome (every score ties → index 0) | exactly 1/3, because positions are balanced | `test_metrics` |
| untrained population (generation 0) | per run: `gen0_*` columns in `summary.csv` | `results/main_g20000/summary.csv` |
| hand-wired oracle (slot 1 = colour, slot 2 = shape) | 1.000 clean, 0.9125 held-out at p = 0.10 | `results/baselines.csv` |

The oracle is a correctness check of the engine. It is never used in training.
