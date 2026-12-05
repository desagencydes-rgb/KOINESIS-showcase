#!/bin/sh
# Re-runs each of the 20 main-sweep runs independently with --save. It then
# (1) checks that every metric row is bit-identical to the sweep's detail.csv
# (T10 at full scale; the train_cpu_ms column is excluded), and
# (2) writes the post-hoc held-out collision diagnostics (DECISIONS D-17).
# Usage: sh scripts/reproduce_and_inspect.sh [jobs]   (after `make experiments`)
# Completed re-runs (population file present) are not repeated; delete
# results/main_g20000/repro to start over.
set -eu
BIN=./koinesis
SWEEP=results/main_g20000
OUT=$SWEEP/repro
JOBS=${1:-4}
GENS=20000
GAMES=64
mkdir -p "$OUT/populations"

run_one() { # code topology noise seed; skipped if already complete
  if [ -s "$OUT/populations/$1-s$4.txt" ]; then return 0; fi
  "$BIN" --topology "$2" --train-noise "$3" --seed "$4" --generations "$GENS" --games "$GAMES" \
         --log-every 1000 --quiet --detail "$OUT/detail_$1-s$4.csv" \
         --save "$OUT/populations/$1-s$4.txt"
}

n=0
for spec in "RC restricted 0" "RN restricted 0.10" "MC mixed 0" "MN mixed 0.10"; do
  set -- $spec
  for seed in 101 102 103 104 105; do
    run_one "$1" "$2" "$3" "$seed" &
    n=$((n + 1))
    if [ $((n % JOBS)) -eq 0 ]; then wait; fi
  done
done
wait

# Compare all columns except train_cpu_ms (column 23 of detail.csv).
strip() { awk -F, 'BEGIN{OFS=","} {$23=""; print}' "$@"; }
strip "$SWEEP/detail.csv" | tail -n +2 | sort > "$OUT/.sweep_rows"
for f in "$OUT"/detail_*.csv; do strip "$f" | tail -n +2; done | sort > "$OUT/.repro_rows"
if cmp -s "$OUT/.sweep_rows" "$OUT/.repro_rows"; then
  echo "REPRODUCED: $(wc -l < "$OUT/.repro_rows" | tr -d ' ') metric rows identical to $SWEEP/detail.csv" | tee "$OUT/reproduction_check.txt"
else
  echo "MISMATCH between sweep and independent re-runs" | tee "$OUT/reproduction_check.txt"
  diff "$OUT/.sweep_rows" "$OUT/.repro_rows" | head -20 | tee -a "$OUT/reproduction_check.txt"
fi
rm -f "$OUT/.sweep_rows" "$OUT/.repro_rows"

printf 'run_id,condition,seed,collision_rate,heldout_acc_colliding,n_colliding,heldout_acc_noncolliding,n_noncolliding,distinct_messages,alignment,agree_within\n' > "$SWEEP/diagnostics.csv"
for f in "$OUT"/populations/*.txt; do
  id=$(basename "$f" .txt)
  "$BIN" --inspect "$f" > "$OUT/inspect_$id.txt"
  grep '^csv,' "$OUT/inspect_$id.txt" | awk -F, -v id="$id" 'BEGIN{OFS=","} {split(id, p, "-s"); print id, p[1], p[2], $3, $4, $5, $6, $7, $8, $9, $10}' >> "$SWEEP/diagnostics.csv"
done
cat "$SWEEP/diagnostics.csv"
