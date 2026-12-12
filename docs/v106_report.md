# LKH-style k-opt track (v106) — report

Base: speed-track v105 (`multi_agent_routing_cpp_v105.cpp`, segment DP 2.0x
faster). LKH integration rebased onto it unchanged in design.

## What was built

LKH-style variable-depth k-opt for the adjacency (SOP) objective, integrated
as a phase alternating with tabu (main cycle: 0.30 s after VND + 0.15 s after
LNS; polish: 0.30 s per round; main-loop kicks provide the perturb step):

- Candidate lists per node: top-14 legal arcs ranked by
  S/(Q+G) - 0.002R with an alpha-style penalty
  (value - 0.5*max(0, bestIn[v]-value)). Legal = no ancestor relation, no
  forced-between node (desc(u) & anc(v) empty), window-adjacency feasible.
- Sequential DFS over orientation-preserving segment permutations (depth
  <= 6 segments, span <= 128 positions, segment lengths 1..40): next segment
  head from the tail's candidate list, gap segment always available so the
  tiling can close. LKH gain criterion on partial moves (cumulative
  adjacency gain > -0.06 to go deeper), backtracking, node budget
  1500/root, early exit on a closure with dv > 0.004.
- Feasibility during DFS: window check via tightened early/late bounds,
  predecessor/successor checks against placed segments; closure delta is
  exact (boundary-edge adjacency delta + pairwise segment cost delta via
  prefix sums). Applied moves re-verified with full_eval + violations().
- Cost: exact delta + hard budget reject (moves with cost > B never apply;
  phase only runs on feasible incumbents).
- Don't-look bits: per-node active queue; failed roots deactivate, applied
  moves reactivate the affected span.

## Gate: G/E improvement at equal cost (mechanism test)

From the post-initial-VND incumbent, LKH run 2.5 s with cost cap = incumbent
cost (so gains are pure G/E at equal cost), CF20 tight + gain + risk (16
tests):

- 13/16 tests improve; mean log-score gain +0.19%/test
  (sum dvtot 0.0306/16). Best: t500d +0.69%, t400b +0.66%, t500b +0.48%.
- Zero on t300a, t300b, e300a: at N=300 the VND+segDP incumbent is already
  optimal inside this neighbourhood (hundreds of thousands of closures
  evaluated, none improving), and roots do not finish a full pass in 2.5 s.
- Interpretation: improving k-opt moves that relocate/swap/or-opt/segDP miss
  do exist, but the capturable G/E headroom at equal cost is ~+0.2%/test
  from a VND incumbent, far below the x1.009 exact-segDP ceiling measured
  from weaker incumbents. The speed base's stronger segDP shrank LKH's
  headroom vs the v104wf base (same gate there: mean +0.28%/test).

## Paired results (integrated)

CF20 vs speed v105, 3 reps (A=v106, B=v105; DELTA=B-A):
rep1 +0.329, rep2 -0.469, rep3 -0.800 -> mean A-B = +0.31 over 20 tests.
Suite17 vs speed v105, 3 reps: DELTA +0.213 / -0.499 / +0.495 -> mean
A-B = -0.07. Packaged binary, CF20 1 rep: -0.651 (single rep).
All inside the paired noise band (~+-1.3). 0 invalid everywhere.

## Verdict (brutal)

Mechanism: real but small. Integrated effect: parity to slight positive;
does NOT meet the +5-10 direct-jump bar and is not a top-20 lever by
itself. Expected CF score ~= speed-v105 +- 1. LKH's 5 s budget share
(~0.75-1.0 s total) displaces tabu/segDP time that was already capturing
most of the same G/E headroom. Keep v106 only as an equal-or-slightly-
better safe candidate; do not expect a rank jump from it. If more LKH
value is wanted later, the evidence points to candidate quality
(assignment-dual alpha) and root throughput, not deeper search.

## Validation

- Samples optimal: 14.07149 (2 1 3 4), 0.18363 (2 3 1).
- ASan+UBSan fuzz, 53 cases: no sanitizer reports, no crashes. Two cases
  flagged "bad" (n1_zero_q_zero_b, n20_zero_all_b0) are official-scorer
  NaN points at B=0 with valid outputs; identical behaviour on base v105.
- Official scorer verified on packaged output (t500a: valid, 28.573).
- Packaged submit: 62,672 chars (CRLF-adj 62,900 <= 63,000), 228 lines,
  max line 480, compile-verified g++ -O2 -std=c++23, RSS 36.8 MB,
  wall 4.91 s on t500a.
- Packaging cuts vs source are behaviour-preserving only (dead gate code,
  resolved FX/NO_JOINT ifdefs, dead WSETS_G/E + r_mean, DEADLINE literals,
  single-pass candidate init with identical lists).

## Files

- Source: your_files/multi_agent_routing_cpp_v106.cpp
- Submit: your_files/multi_agent_routing_cpp_v106_submit.txt
- Workdir: ~/workspace/lkh_v106/ (gate_v106.log, bench_v106_v105spd.log,
  bench_suite_v106.log, bench_pkg.log, fuzz_v106.py)
