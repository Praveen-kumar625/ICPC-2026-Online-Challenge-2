# Window-cut + family specialisation track (v104wf) — report

Base: v100 (`multi_agent_routing_cpp_v100.cpp`, CF 888.874; counting best v90 889.438).
Task: (1) window/Hall cuts as bound strengtheners + cut-guided search; (2) family
classifier + per-family strategies. Gate: tight cost/B < 0.96 or +0.5%/test.
(Note: "v104" was taken by the parallel profile-beam track; this track is v104wf.)

## Verdict (brutal, honest)

**Neither mechanism clears the score gate. v104wf = v100 + one protective fix.**
Expected CF if submitted: **888–892** (parity). It does not meet the +5–10 bar.
**Keep v100 (or v101 for validity safety) as the last submission; v104wf is a
parity-safe alternative whose only edge is removing a measured −1 pt/test
routing hazard on loose-budget tests.**

## 1. Window/Hall cuts (probe: `~/workspace/wincut_v104/wincut_report.md`)

Cost lower bounds on t500a (LB/B; incumbent 0.9844): Smith 0.5292 → assignment
0.6426 → **Hall-cheap LB3 0.9309** → exact Hall-matching LB4 0.9314 →
pairwise 0.9320 → **triangle LP 0.9597** (gap to incumbent 0.0247). Across the
10 tight tests the cheap bound's gap to incumbent is 0.029–0.063.

- **LB3 closes 55% of the 0.898→0.96 reference gap** (forced-set assignment
  coefficients: `{ehi<k} ∪ anc(j)` must precede, descendants excluded,
  smallest-lens fill; ~0.3 s). LB4 exact matching adds only +0.0002…0.0009.
- **Triangle LP closes 99%** but takes minutes (~19 min on t500a) — an offline
  bound tool, not a 5 s component. Remaining gap is fractional-z splitting;
  combined assignment+pairwise LP is the natural next bound step.
- **Régin/Hall domain filtering is a no-op on CF20:** 0 deletions in 10/10
  tests, width shrink ≤0.25%, construction branching identical (8.428 vs
  8.428). Longest-path propagation already makes CF20 windows Régin-consistent.
- **Cut-guided search: no material gain.** B-fixing forbids 0 pairs (gap spread
  over 500 positions); reduced-cost ranking −0.002 pts (t500a) / +0.064
  (t500d) — noise-to-marginal. Guidance would need LP duals inside segment DP
  or B&B fixing, not root-level ranking.
- **Soundness:** 60/60 brute-force (N≤16 subset DP) — every bound ≤ exact
  optimum; tightened domains never delete a feasible pair; triangle LP ≤ exact
  20/20. B-fixing (`LB+rc>B`) is sound but vacuous here.

Conclusion: windows bind through Hall structure (bound evidence now strong),
but root cuts do not convert into incumbent gains inside 5 s. The bound work
certifies the plateau more than it moves it.

## 2. Family specialisation (probe: `~/workspace/fam_v104/family_report.md`)

- Clean separators exist (B/SmithCost: loose 3.8–7.6 vs t/e/g 1.8–3.1; risk
  mean: E 0.75 vs 0.50/0.25; gain clustering: Gmean≈19 vs 50). Window width,
  M/N, depth: no signal. **Sidney decomposition is N singletons on every CF20
  instance** — trivial, zero classifier signal. Profile width tracks
  winfrac/N, not family. Longest-path tightening shrinks windows 8.6–24.8%;
  ancestor counts add ≤0.11 pp.
- **v100's families 2/3 are dead code on CF20** (budget_ratio never exceeds
  7.6; threshold >10) — yet routing loose tests to adjacency weights measured
  **−1.01 pts/test on all 4 loose tests**: exp(−cost/B) still bites. If a real
  CF test has budget_ratio > 10, v100 would pay this. v104wf removes the hazard.
- **No knob beats noise** (14 variants, interleaved paired benches, 2 reps;
  noise floor |Δ|≈0.18/test, batch drift ≤0.46): WSETS_E −0.11, WSETS_G −0.01,
  tabu/segment slices, W-adaptive L, thresholds, Sidney bundle (+0.024) — all
  noise. **Segment L=20 segfaults intermittently; L ≤ 18 is mandatory**
  (v100/v104wf comply).
- Protocol signatures: weak cluster is structurally weak across v90/v96/v100
  (spread ≤0.21); "weak = N=500 tight" plausible but unproven from protocols.

## v104wf integration

One change vs v100: `family = (budget_ratio < 3.0) ? 1 : 0;` — loose instances
always use the mixed scalarisation set; the family-2/3 adjacency routing is
removed (measured −1.01 pts/test hazard, never measured positive anywhere).
Submit txt derived from v100's packaged submit by the equivalent one-token
patch, so all v100 packaging guarantees carry over.

Paired bench vs v100 (CF20, 2 reps, official-scorer validated, 0 invalid):
rep0 Δ +0.31, rep1 Δ +0.85 total (per-test ±0.2 — noise, as expected: the
patched branch is dead on CF20). Tight cost/B 0.9734/0.9736 vs 0.9737/0.9730.

## Validation

- Samples optimal: 14.07149 / 0.18363 (packaged binary, official scorer).
- ASan/UBSan fuzz: 51/53 pass; the 2 "bad" are the known B=0 degenerates
  (n1/n20 zero instances) whose outputs the official scorer marks **valid** —
  inherited v100 behaviour, 0 invalid outputs.
- Submit txt: **59,265 chars** (CRLF-adj 59,547 ≤ 65,535), 283 lines,
  maxline 480, compile-verified (`g++ -O2 -std=c++23`), RSS 34.1 MB,
  wall 4.89 s on t500a (28.83 pts, valid).

## What this closes / opens

Closed with evidence: Régin filtering on this generator family; LB4 refinement;
root cut-guided ranking; per-family tuning knobs; Sidney as classifier signal.
Still open (bound-side only): triangle-LP duals inside segment DP, and combined
assignment+pairwise LP — both are bound/certificate plays whose 5 s incumbent
value is unproven. The leaders' ×1.0278 remains unexplained by any mechanism
measured so far; cost headroom to the triangle-LP bound is ≤0.025·B (≈ +0.7
pts/test at equal G/E), so most of the gap must sit in G/E quality or in real
test families our synthetic CF20 does not represent.

## Files

- Source: `your_files/multi_agent_routing_cpp_v104wf.cpp`
- Submit: `your_files/multi_agent_routing_cpp_v104wf_submit.txt` (59,265 chars)
- Report: `your_files/multi_agent_routing_v104wf_report.md`
- Probes: `~/workspace/wincut_v104/` (wincut_report.md, wincut2.cpp,
  triangle_lp2.py, soundness.py), `~/workspace/fam_v104/` (family_report.md,
  stats tools, variant benches), work dir `~/workspace/winfam_v104/`
  (bench_paired.py, bench_v104.json, fuzz_v104.py).
