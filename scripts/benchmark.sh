#!/bin/sh
# BENCH-01: CPU time per generation as a function of games per role (E),
# plus peak resident memory. Writes results/benchmark/benchmark.csv.
# Usage: sh scripts/benchmark.sh   (after `make`)
# Windows: run from Git Bash after `mingw32-make`, as `CC=gcc sh scripts/benchmark.sh`.
# Peak memory is only measured on macOS; the column is left empty elsewhere.
set -eu
BIN=./koinesis
OUT=results/benchmark
GENS=500
mkdir -p "$OUT"
printf 'games_per_role,generations,train_cpu_ms,ms_per_generation,max_rss_bytes\n' > "$OUT/benchmark.csv"
for E in 8 16 32 64 128 256; do
  "$BIN" --topology mixed --seed 7 --generations "$GENS" --games "$E" --log-every 0 \
         --quiet --out "$OUT/run_E$E.csv"
  # last row, test_noise 0.1 and 0 share elapsed_ms; take column 14
  ms=$(tail -n 1 "$OUT/run_E$E.csv" | awk -F, '{print $14}')
  rss=""
  if [ "$(uname)" = "Darwin" ]; then
    rss=$(/usr/bin/time -l "$BIN" --topology mixed --seed 7 --generations 50 --games "$E" \
          --log-every 0 --quiet 2>&1 >/dev/null | awk '/maximum resident set size/ {print $1}')
  fi
  per=$(awk -v t="$ms" -v g="$GENS" 'BEGIN {printf "%.4f", t / g}')
  printf '%s,%s,%s,%s,%s\n' "$E" "$GENS" "$ms" "$per" "$rss" >> "$OUT/benchmark.csv"
  rm -f "$OUT/run_E$E.csv"
done
{
  echo "machine: $(uname -sm)"
  if [ "$(uname)" = "Darwin" ]; then sysctl -n machdep.cpu.brand_string; sw_vers -productVersion; fi
  "${CC:-cc}" --version | head -n 1
  echo "build: make (-std=c11 -O2)"
} > "$OUT/environment.txt"
cat "$OUT/benchmark.csv"
