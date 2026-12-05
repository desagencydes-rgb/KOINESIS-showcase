"""Paired-seed sign counts from results/main_g20000/summary.csv (stdlib only).
Usage: python3 scripts/paired_comparisons.py > results/main_g20000/paired_comparisons.txt"""
import csv
import sys

# Write LF line endings on Windows too, so redirected output matches macOS.
sys.stdout.reconfigure(newline="\n")

path = sys.argv[1] if len(sys.argv) > 1 else "results/main_g20000/summary.csv"
rows = [r for r in csv.DictReader(open(path)) if float(r["test_noise"]) == 0]
by = {(r["condition"], r["seed"]): r for r in rows}
seeds = sorted({r["seed"] for r in rows})
print(f"# paired sign counts, final generation, clean test channel, source {path}")
for a, b, m in [("MC", "RC", "agree_all"), ("MN", "RN", "agree_all"),
                ("MC", "RC", "agree_between"), ("MN", "RN", "agree_between"),
                ("MC", "RC", "seen_all"), ("MN", "RN", "seen_all"),
                ("RC", "MC", "seen_within"), ("RN", "MN", "seen_within"),
                ("RN", "RC", "seen_within"), ("MN", "MC", "seen_within")]:
    wins = sum(float(by[(a, s)][m]) > float(by[(b, s)][m]) for s in seeds)
    print(f"{a} > {b} on {m}: {wins}/{len(seeds)} seeds")
for c in ["RC", "RN", "MC", "MN"]:
    above = sum(float(by[(c, s)]["unseen_within"]) > 1 / 3 for s in seeds)
    print(f"{c}: unseen_within > 1/3 in {above}/{len(seeds)} seeds")
