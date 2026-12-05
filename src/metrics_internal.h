#ifndef NM_METRICS_INTERNAL_H
#define NM_METRICS_INTERNAL_H

/* metrics.c - evaluation sets and population metrics (MET-01, MET-02).
 *
 * Evaluation never samples: every episode set below is an exhaustive,
 * position-balanced enumeration, so all conditions, seeds and generations are
 * scored on exactly the same games. Nothing here mutates a population or
 * touches a training RNG stream.
 */
#include "neuromorph_contracts.h"

/* Per target: 8 x 7 ordered distractor pairs x 3 target positions = 168. */
#define NM_EVAL_PER_TARGET_ALL 168u
/* Per training target with training-only distractors: 5 x 4 x 3 = 60. */
#define NM_EVAL_PER_TARGET_TRAIN 60u

#define NM_EVAL_TRAIN_COUNT (6u * NM_EVAL_PER_TARGET_TRAIN)  /* 360  */
#define NM_EVAL_SEEN_COUNT (6u * NM_EVAL_PER_TARGET_ALL)     /* 1008 */
#define NM_EVAL_HELDOUT_COUNT (3u * NM_EVAL_PER_TARGET_ALL)  /* 504  */

typedef enum
{
    NM_EVAL_TRAIN = 0,   /* training targets, training-only distractors   */
    NM_EVAL_SEEN = 1,    /* training targets, distractors from all nine   */
    NM_EVAL_HELDOUT = 2  /* held-out (diagonal) targets, all-nine distractors */
} NMEvalSet;

typedef enum
{
    NM_PAIRS_WITHIN = 0,  /* speaker and listener in the same 4-agent group (24 ordered pairs) */
    NM_PAIRS_BETWEEN = 1, /* different groups (32 ordered pairs) */
    NM_PAIRS_ALL = 2      /* every ordered pair of distinct agents (56) */
} NMPairSet;

/* Fills `out` (capacity >= NM_EVAL_SEEN_COUNT) and returns the episode count,
   or 0 for an invalid set / NULL. */
size_t nm_build_eval_set(NMEvalSet set, NMEpisode *out, size_t capacity);

/* Exact expected accuracy of one speaker/listener pair on one episode when
   each message symbol is independently replaced with probability p by one of
   the other three symbols (the game.c channel). Enumerates all 16 received
   messages, so there is no Monte-Carlo error. Tie rule matches nm_play_game.
   Returns NAN on invalid input. */
double nm_expected_episode_accuracy(const NMGenome *speaker,
                                    const NMGenome *listener,
                                    const NMEpisode *episode, float p);

/* Mean expected accuracy over every ordered pair in `pairs` and every episode
   in `episodes`. Returns NAN on invalid input. */
double nm_population_accuracy(const NMPopulation *population, NMPairSet pairs,
                              const NMEpisode *episodes, size_t count,
                              float test_noise);

/* Each agent's deterministic message for all nine concepts (index color*3+shape). */
void nm_population_lexicon(const NMPopulation *population,
                           NMMessage lexicon[NM_AGENTS][9]);

/* Fraction of (unordered agent pair, concept) cells with identical messages. */
double nm_message_agreement(const NMMessage lexicon[NM_AGENTS][9], NMPairSet pairs);

/* Attribute-slot alignment proxy for one agent's lexicon:
   max((NMI(M1,C)+NMI(M2,S))/2, (NMI(M1,S)+NMI(M2,C))/2), NMI(X,Y)=I(X;Y)/H(Y),
   over the nine concepts. 1 = each slot fully determines one attribute;
   0 = slots carry no attribute information (e.g. a collapsed language). */
double nm_attribute_slot_alignment(const NMMessage lexicon9[9]);

/* Mean over agents of nm_attribute_slot_alignment. */
double nm_population_alignment(const NMMessage lexicon[NM_AGENTS][9]);

/* Mean number of distinct messages an agent uses across the nine concepts
   (1 = fully collapsed, 9 = one message per concept). */
double nm_mean_distinct_messages(const NMMessage lexicon[NM_AGENTS][9]);

/* Post-hoc diagnostic (DECISIONS D-17): fraction of (agent, held-out concept)
   cells whose message is identical to that agent's message for at least one
   training concept. Such a held-out target is indistinguishable, for any
   listener, from that training concept. */
double nm_heldout_collision_rate(const NMMessage lexicon[NM_AGENTS][9]);

#endif
