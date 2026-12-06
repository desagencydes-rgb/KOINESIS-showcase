// Checks that site/sim.js reproduces the C evaluator on all 20 saved populations.
//   node site/verify.mjs
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { dirname, join } from "node:path";
import { createRequire } from "node:module";
const sim = createRequire(import.meta.url)("./sim.js");

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const csv = readFileSync(join(root, "results/main_g20000/summary.csv"), "utf8").trim().split("\n");
const head = csv[0].split(",");
const rows = csv.slice(1).map((l) => Object.fromEntries(l.split(",").map((v, i) => [head[i], v])));
const sets = { train: sim.evalSet("train"), seen: sim.evalSet("seen"), heldout: sim.evalSet("heldout") };
if (sets.train.length !== 360 || sets.seen.length !== 1008 || sets.heldout.length !== 504) throw new Error("eval set sizes");

let worst = 0, checks = 0;
for (const r of rows) {
  const pop = sim.parsePopulation(readFileSync(join(root, `results/main_g20000/repro/populations/${r.run_id}.txt`), "utf8"));
  const tab = sim.tabulate(pop);
  const p = Number(r.test_noise);
  for (const [col, set, pairs] of [["train_within", "train", "within"], ["seen_within", "seen", "within"],
    ["unseen_within", "heldout", "within"], ["seen_all", "seen", "all"], ["unseen_all", "heldout", "all"]]) {
    const js = sim.populationAccuracy(tab, pairs, sets[set], p);
    const diff = Math.abs(js - Number(r[col]));
    worst = Math.max(worst, diff);
    checks++;
    if (diff > 1e-6) console.log(`MISMATCH ${r.run_id} p=${p} ${col}: js ${js} vs C ${r[col]}`);
  }
  if (p === 0) {
    const ag = sim.agreement(tab, "all");
    if (Math.abs(ag - Number(r.agree_all)) > 1e-6) console.log(`MISMATCH ${r.run_id} agree_all: ${ag} vs ${r.agree_all}`);
    checks++;
  }
}
console.log(`${checks} checks against summary.csv, worst |diff| = ${worst.toExponential(2)}`);
