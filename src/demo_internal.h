#ifndef NM_DEMO_INTERNAL_H
#define NM_DEMO_INTERNAL_H

#include "pipeline_internal.h"

/* Prints a narrated single run to stdout. Returns false on any engine error. */
bool nm_run_demo(const NMRunSpec *spec);

/* Loads a population saved with --save and prints its lexicon and the
   held-out collision diagnostic (DECISIONS D-17). The last line is
   "csv,<file>,collision_rate,acc_colliding,n_colliding,acc_noncolliding,
   n_noncolliding,distinct,alignment,agree_within". */
bool nm_inspect_population(const char *path);

#endif
