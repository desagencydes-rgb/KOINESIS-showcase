#ifndef NM_BRAIN_INTERNAL_H
#define NM_BRAIN_INTERNAL_H

/* Genome layout for the sender and receiver networks (directive KNS-ENG-DIR-01, s.5).
   brain.c is the single owner of these offsets; other modules include this
   header instead of hard-coding indexes. */
#include "neuromorph_contracts.h"

#define NM_CONCEPT_FEATURES 6u
#define NM_HIDDEN 12u
#define NM_SENDER_OUTPUTS (NM_MESSAGE_LENGTH * NM_VOCAB_SIZE)            /* 8 */
#define NM_RECEIVER_INPUTS (NM_SENDER_OUTPUTS + NM_CONCEPT_FEATURES)    /* 14 */

/* Sender 6 -> 12 -> 8 */
#define NM_S_W1 0u    /* 12 x 6 row-major, [0, 72)   */
#define NM_S_B1 72u   /* 12,               [72, 84)  */
#define NM_S_W2 84u   /* 8 x 12 row-major, [84, 180) */
#define NM_S_B2 180u  /* 8,                [180, 188)*/

/* Receiver 14 -> 12 -> 1 */
#define NM_R_W1 188u  /* 12 x 14 row-major, [188, 356) */
#define NM_R_B1 356u  /* 12,                [356, 368) */
#define NM_R_W2 368u  /* 1 x 12,            [368, 380) */
#define NM_R_B2 380u  /* 1,                 [380]      */

/* Raw sender logits, used by the demo to show what the network "prefers".
   Returns false on NULL arguments or an invalid concept. */
bool nm_sender_logits(const NMGenome *genome, NMConcept target,
                      float logits[NM_SENDER_OUTPUTS]);

/* Hand-wired diagnostic genome (QA-01 / T08 oracle, never used for training):
   sender emits (color, shape); receiver scores attribute matches. Through a
   clean channel it must solve every episode. */
void nm_build_oracle_genome(NMGenome *genome);

#endif
