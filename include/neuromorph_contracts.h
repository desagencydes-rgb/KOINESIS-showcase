#ifndef NEUROMORPH_CONTRACTS_H
#define NEUROMORPH_CONTRACTS_H

/* NEUROMORPH research-engine API draft, frozen for implementation review.
   C11: do not add implementations to this header. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NM_AGENTS 8u
#define NM_COLORS 3u
#define NM_SHAPES 3u
#define NM_CANDIDATES 3u
#define NM_MESSAGE_LENGTH 2u
#define NM_VOCAB_SIZE 4u
#define NM_SENDER_PARAMS 188u
#define NM_RECEIVER_PARAMS 193u
#define NM_GENOME_PARAMS (NM_SENDER_PARAMS + NM_RECEIVER_PARAMS)

typedef struct { uint8_t color; uint8_t shape; } NMConcept;
typedef struct { uint8_t symbol[NM_MESSAGE_LENGTH]; } NMMessage;
typedef struct {
    NMConcept candidates[NM_CANDIDATES];
    uint8_t target_index;
} NMEpisode;
typedef struct { float gene[NM_GENOME_PARAMS]; } NMGenome;
typedef struct { uint32_t id; NMGenome genome; } NMAgent;
typedef struct { NMAgent agent[NM_AGENTS]; } NMPopulation;
typedef struct { uint64_t state; } NMRng;
typedef enum { NM_RESTRICTED = 0, NM_MIXED = 1 } NMTopology;
/* Specifies target split; evaluation distractors use all nine concepts. */
typedef enum { NM_TARGET_TRAIN = 0, NM_TARGET_HELDOUT = 1, NM_TARGET_ALL = 2 } NMTargetSplit;
typedef struct {
    NMTopology topology;
    float train_noise;
    uint32_t seed;
    uint32_t generations;
    uint32_t evaluation_games_per_role;
} NMConfig;
typedef struct { uint8_t chosen_index; bool correct; } NMGameResult;

/* RNG: deterministic for identical build/seed; no global state. */
void nm_rng_seed(NMRng *rng, uint64_t seed);
uint32_t nm_rng_next_u32(NMRng *rng);
float nm_rng_uniform(NMRng *rng);
bool nm_rng_bounded(NMRng *rng, uint32_t bound, uint32_t *out);

/* Data and sampling: train targets have color != shape; heldout targets color == shape.
   TRAIN episodes: candidates only train. HELDOUT / ALL episodes: candidates all nine. */
bool nm_is_training_concept(NMConcept concept);
void nm_encode_concept(NMConcept concept, float output[6]);
bool nm_sample_episode(NMRng *rng, NMTargetSplit target_split, NMEpisode *output);
bool nm_sample_partner(NMRng *rng, NMTopology topology,
                       uint8_t agent_index, uint8_t *partner_index);

/* Neural interfaces: sender emits two discrete symbols;
   listener scores a single candidate, called three times per episode. */
void nm_sender_message(const NMGenome *genome, NMConcept target, NMMessage *output);
float nm_receiver_score(const NMGenome *genome, NMMessage message, NMConcept candidate);

/* Communication: replace each symbol by a different vocabulary symbol
   with independent probability p. Returns false for invalid args. */
bool nm_corrupt_message(NMRng *rng, NMMessage *message, float p);

/* A game is deterministic given the supplied RNG state and validated inputs. */
NMGameResult nm_play_game(const NMGenome *speaker,
                          const NMGenome *listener,
                          const NMEpisode *episode,
                          float channel_noise,
                          NMRng *rng);

/* Genome operations must not mutate their const parent arguments. */
void nm_copy_genome(NMGenome *dst, const NMGenome *src);
void nm_mutate_genome(NMGenome *dst, const NMGenome *src, NMRng *rng,
                      float mutation_rate, float mutation_step);

/* Evolution compares parent and two candidates against frozen partners,
   same evaluation cases per candidate, then updates synchronously. */
bool nm_evolve_generation(NMPopulation *population, const NMConfig *config,
                           NMRng *rng);

#endif
