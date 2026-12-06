// sim.js — a faithful JavaScript port of the KOINESIS networks and evaluator.
//
// Mirrors src/brain.c (sender/receiver MLPs), src/data.c (concept encoding,
// diagonal held-out split), src/game.c (noisy channel) and src/metrics.c
// (exact expected accuracy over the 16 possible received messages).
// Arithmetic is rounded to float32 at every step, like the C build, so the
// accuracies below match results/main_g20000/summary.csv.
//
// Classic script: sets window.KSim in a browser (works from file://) and
// module.exports in Node (`node site/verify.mjs`).
(function () {

const f = Math.fround;

const COLOURS = ["red", "green", "blue"];
const SHAPES = ["circle", "square", "triangle"];
const SYMBOLS = "ABCD";
const N_AGENTS = 8;
const HID = 12;
const S_W1 = 0, S_B1 = 72, S_W2 = 84, S_B2 = 180;
const R_W1 = 188, R_B1 = 356, R_W2 = 368, R_B2 = 380;

const conceptOf = (id) => ({ colour: Math.floor(id / 3), shape: id % 3, id });
const isTraining = (id) => Math.floor(id / 3) !== id % 3;
const conceptName = (id) => `${COLOURS[Math.floor(id / 3)]} ${SHAPES[id % 3]}`;
const msgString = (m) => SYMBOLS[m[0]] + SYMBOLS[m[1]];
const sameGroup = (a, b) => (a >> 2) === (b >> 2);

function encode(id, out, off) {
  out[off + Math.floor(id / 3)] = 1;
  out[off + 3 + (id % 3)] = 1;
}

function dense(g, w, b, input, nIn, nOut) {
  const out = new Array(nOut);
  for (let j = 0; j < nOut; j++) {
    let sum = g[b + j];
    const row = w + j * nIn;
    for (let i = 0; i < nIn; i++) sum = f(sum + f(g[row + i] * input[i]));
    out[j] = f(Math.tanh(sum));
  }
  return out;
}

/** Sender forward pass: returns {hidden, logits, message}. */
function senderForward(g, conceptId) {
  const input = new Array(6).fill(0);
  encode(conceptId, input, 0);
  const hidden = dense(g, S_W1, S_B1, input, 6, HID);
  const logits = [];
  for (let k = 0; k < 8; k++) {
    let sum = g[S_B2 + k];
    const row = S_W2 + k * HID;
    for (let j = 0; j < HID; j++) sum = f(sum + f(g[row + j] * hidden[j]));
    logits.push(sum);
  }
  const message = [0, 1].map((p) => {
    let best = 0;
    for (let s = 1; s < 4; s++) if (logits[p * 4 + s] > logits[p * 4 + best]) best = s;
    return best;
  });
  return { input, hidden, logits, message };
}

/** Receiver forward pass for one candidate: returns {input, hidden, score}. */
function receiverForward(g, message, conceptId) {
  const input = new Array(14).fill(0);
  input[message[0]] = 1;
  input[4 + message[1]] = 1;
  encode(conceptId, input, 8);
  const hidden = dense(g, R_W1, R_B1, input, 14, HID);
  let score = g[R_B2];
  for (let j = 0; j < HID; j++) score = f(score + f(g[R_W2 + j] * hidden[j]));
  return { input, hidden, score };
}

/** Highest score wins, ties -> lowest index (metrics.c choose()). */
function choose(scores) {
  let best = 0;
  for (let i = 1; i < scores.length; i++) if (scores[i] > scores[best]) best = i;
  return best;
}

/** Channel noise (game.c): each symbol flips to one of the other three with prob p. */
function corrupt(message, p, rand = Math.random) {
  return message.map((s) => {
    if (rand() < p) {
      let r = Math.floor(rand() * 3);
      if (r >= s) r++;
      return r;
    }
    return s;
  });
}

/** Evaluation sets exactly as nm_build_eval_set: 'train' | 'seen' | 'heldout'. */
function evalSet(kind) {
  const eps = [];
  for (let t = 0; t < 9; t++) {
    if ((kind === "heldout") === isTraining(t)) continue;
    for (let d1 = 0; d1 < 9; d1++)
      for (let d2 = 0; d2 < 9; d2++) {
        if (d1 === t || d2 === t || d1 === d2) continue;
        if (kind === "train" && (!isTraining(d1) || !isTraining(d2))) continue;
        for (let pos = 0; pos < 3; pos++) {
          const c = [];
          c[pos] = t;
          c[(pos + 1) % 3] = d1;
          c[(pos + 2) % 3] = d2;
          eps.push({ target: pos, cands: c });
        }
      }
  }
  return eps;
}

/** Tabulate every sender message and every receiver score of a population. */
function tabulate(pop) {
  const sent = [], score = [];
  for (let a = 0; a < N_AGENTS; a++) {
    sent.push([...Array(9).keys()].map((c) => senderForward(pop[a], c).message));
    const sc = [];
    for (let m = 0; m < 16; m++) {
      const msg = [Math.floor(m / 4), m % 4];
      sc.push([...Array(9).keys()].map((c) => receiverForward(pop[a], msg, c).score));
    }
    score.push(sc);
  }
  return { sent, score };
}

function transition(s, r, p) {
  let prob = 1;
  const sm = [Math.floor(s / 4), s % 4], rm = [Math.floor(r / 4), r % 4];
  for (let k = 0; k < 2; k++) prob *= sm[k] === rm[k] ? 1 - p : p / 3;
  return prob;
}

/** Exact expected accuracy (nm_population_accuracy). pairs: 'within' | 'between' | 'all'. */
function populationAccuracy(tab, pairs, episodes, p) {
  p = f(p); // the C API takes a float
  const T = [];
  for (let s = 0; s < 16; s++) {
    T.push([]);
    for (let r = 0; r < 16; r++) T[s].push(transition(s, r, p));
  }
  let total = 0, games = 0;
  for (let a = 0; a < N_AGENTS; a++)
    for (let b = 0; b < N_AGENTS; b++) {
      if (a === b) continue;
      const sg = sameGroup(a, b);
      if ((pairs === "within" && !sg) || (pairs === "between" && sg)) continue;
      for (const ep of episodes) {
        const m = tab.sent[a][ep.cands[ep.target]];
        const s = m[0] * 4 + m[1];
        let acc = 0;
        for (let r = 0; r < 16; r++) {
          if (T[s][r] === 0) continue;
          const sc = ep.cands.map((c) => tab.score[b][r][c]);
          if (choose(sc) === ep.target) acc += T[s][r];
        }
        total += acc;
        games++;
      }
    }
  return total / games;
}

/** Share of agent pairs (in `pairs`) that send the same message for a concept. */
function agreement(tab, pairs = "all") {
  let same = 0, n = 0;
  for (let a = 0; a < N_AGENTS; a++)
    for (let b = a + 1; b < N_AGENTS; b++) {
      const sg = sameGroup(a, b);
      if ((pairs === "within" && !sg) || (pairs === "between" && sg)) continue;
      for (let c = 0; c < 9; c++) {
        same += msgString(tab.sent[a][c]) === msgString(tab.sent[b][c]) ? 1 : 0;
        n++;
      }
    }
  return same / n;
}

/** Parse a saved population file (results/main_g20000/repro/populations/*.txt). */
function parsePopulation(text) {
  return text
    .split("\n")
    .filter((l) => l && !l.startsWith("#"))
    .map((l) => l.trim().split(/\s+/).slice(1).map(Number).map(f));
}

const api = { COLOURS, SHAPES, SYMBOLS, N_AGENTS, conceptOf, isTraining, conceptName, msgString, sameGroup,
  senderForward, receiverForward, choose, corrupt, evalSet, tabulate, populationAccuracy, agreement, parsePopulation };
if (typeof module === "object" && module.exports) module.exports = api;
else window.KSim = api;
})();
