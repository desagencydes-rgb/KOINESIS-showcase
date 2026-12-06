"""Regenerate the animated SVG figures used by README.md.

    python3 -m pip install fonttools
    python3 scripts/readme_assets/build.py

Every number in the figures is read from committed output:
results/main_g20000/*.csv and results/logs/demo_transcript.txt.
Fonts (OFL, Google Fonts) are downloaded once into build/fonts/ and
converted to outlines, so the SVGs carry no font files.
"""
import csv
import re
import sys
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import ROOT  # noqa: E402


def load_demo():
    lines = (ROOT / "results/logs/demo_transcript.txt").read_text().splitlines()
    out = {"lines": lines}
    # final-generation message table (section 6)
    i = next(k for k, l in enumerate(lines) if l.startswith("6) Final generation"))
    codes = lines[i + 1].split("concept:")[1].split("(")[0].split()
    out["concept_codes"] = [c.rstrip("*") + ("*" if c.endswith("*") else "") for c in codes]
    msgs = {}
    for l in lines[i + 2:i + 10]:
        m = re.match(r"\s+agent (\d) \(group \d\):\s+(.*)", l)
        msgs[int(m.group(1))] = m.group(2).split()
    out["final_messages"] = msgs
    # sample games (section 7)
    games, cur = [], None
    j = next(k for k, l in enumerate(lines) if l.startswith("7) Sample games"))
    for l in lines[j + 1:]:
        if l.startswith("8)"):
            break
        m = re.match(r'\s+agent (\d) sees "([a-z]+) ([a-z]+)"( \(HELD-OUT\))? -> says (\w\w) (-> channel noise )?-> agent (\d) hears (\w\w)', l)
        if m:
            cur = {"sender": int(m.group(1)), "colour": m.group(2), "shape": m.group(3), "held_out": bool(m.group(4)),
                   "says": m.group(5), "noise": bool(m.group(6)), "receiver": int(m.group(7)), "hears": m.group(8),
                   "cands": []}
            games.append(cur)
            continue
        m = re.match(r"\s+candidate \d: ([a-z]+) ([a-z]+)\s+score\s+([+-][\d.]+)(\s+<- chosen)?", l)
        if m:
            cur["cands"].append((m.group(1), m.group(2), float(m.group(3)), bool(m.group(4))))
            continue
        m = re.match(r"\s+result: (\w+)", l)
        if m:
            cur["correct"] = m.group(1) == "CORRECT"
    out["games"] = games
    return out


def load_results():
    base = ROOT / "results/main_g20000"
    runs = defaultdict(lambda: defaultdict(dict))
    for r in csv.DictReader(open(base / "runs.csv")):
        if float(r["test_noise"]) != 0:
            continue
        cond = r["run_id"].strip('"').split("-")[0]
        runs[cond][int(r["generation"])][r["seed"]] = (float(r["train_accuracy"]), float(r["unseen_accuracy"]))
    curves = {}
    for c, gens in runs.items():
        gs = sorted(gens)
        curves[c] = {
            "gen": gs,
            "train": [sum(v[0] for v in gens[g].values()) / len(gens[g]) for g in gs],
            "unseen": [sum(v[1] for v in gens[g].values()) / len(gens[g]) for g in gs],
            "unseen_min": [min(v[1] for v in gens[g].values()) for g in gs],
            "unseen_max": [max(v[1] for v in gens[g].values()) for g in gs],
        }
    cond = defaultdict(dict)
    for r in csv.DictReader(open(base / "conditions.csv")):
        if float(r["test_noise"]) == 0:
            cond[r["condition"]][r["metric"]] = (float(r["mean"]), float(r["sd"]))
    inter = {}
    for r in csv.DictReader(open(base / "interaction.csv")):
        if float(r["test_noise"]) == 0:
            inter[r["metric"]] = r
    summ = list(csv.DictReader(open(base / "summary.csv")))
    g120 = list(csv.DictReader(open(ROOT / "results/protocol_default_g120/summary.csv")))
    return {"curves": curves, "cond": cond, "inter": inter, "summary": summ, "summary_g120": g120}


def build_site_data(res, demo):
    """site/data.js: the 20 evolved populations plus curves and summaries."""
    import json
    base = ROOT / "results/main_g20000"
    pops = {}
    for f in sorted((base / "repro/populations").glob("*.txt")):
        rows = [l.split()[1:] for l in f.read_text().splitlines() if l and not l.startswith("#")]
        pops[f.stem] = "[" + ",".join("[" + ",".join(r) + "]" for r in rows) + "]"
    curves = defaultdict(lambda: {"gen": [], "train": [], "unseen": []})
    for r in csv.DictReader(open(base / "runs.csv")):
        if float(r["test_noise"]) != 0:
            continue
        c = curves[r["run_id"].strip('"')]
        c["gen"].append(int(r["generation"]))
        c["train"].append(round(float(r["train_accuracy"]), 4))
        c["unseen"].append(round(float(r["unseen_accuracy"]), 4))
    keep = ["train_within", "seen_within", "unseen_within", "seen_all", "unseen_all", "agree_all",
            "agree_within", "agree_between", "gen0_train_within", "gen0_unseen_within", "gate_train_ge_0_80"]
    summ = defaultdict(dict)
    for r in res["summary"]:
        summ[r["run_id"]]["p0" if float(r["test_noise"]) == 0 else "p10"] = {k: float(r[k]) for k in keep}
    inter = {k: {"delta": float(v["delta_of_means"]), "sd": float(v["paired_sd"]), "pos": int(v["n_positive"])}
             for k, v in res["inter"].items()}
    payload = {"curves": curves, "summary": summ, "interaction": inter,
               "games": demo["games"], "demoFinal": demo["final_messages"]}
    out = ROOT / "site" / "data.js"
    out.write_text(
        "// Generated by scripts/readme_assets/build.py from results/main_g20000. Do not edit.\n"
        "window.KOINESIS_DATA = " + json.dumps(payload, separators=(",", ":"))[:-1]
        + ',"populations":{' + ",".join(f'"{k}":{v}' for k, v in pops.items()) + "}};\n")
    print(f"  site/data.js           {out.stat().st_size/1024:7.1f} KB")


def main():
    import fig_hero
    import figs

    demo = load_demo()
    res = load_results()
    which = set(sys.argv[1:])
    jobs = {
        "hero.svg": lambda: fig_hero.hero(demo),
        "stats.svg": lambda: figs.stats(res),
        "game.svg": lambda: figs.game(demo),
        "world.svg": lambda: figs.world(),
        "conditions.svg": lambda: figs.conditions(res),
        "results.svg": lambda: figs.results(res),
        "terminal.svg": lambda: figs.terminal(demo),
        "footer.svg": lambda: figs.footer(),
    }
    if not which or "site" in which:
        build_site_data(res, demo)
    for name, fn in jobs.items():
        if which and name.split(".")[0] not in which:
            continue
        fn().save(name)


if __name__ == "__main__":
    main()
