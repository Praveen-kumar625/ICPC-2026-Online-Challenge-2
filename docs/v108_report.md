# LP-duals track (v108) — report

Base chain: v104wf -> speed v105 -> LKH v106 -> family v107.
This track tested bound duals in three places: inside segment DP
(dualseg), as LKH candidate-list alpha, and integrated on each new base
as it landed. Final deliverable v108 = family v107 + family-gated
dual-alpha LKH candidates.

## 1. Dualseg probe (duals inside segment DP)

Design (probe3): per-window legal-arc assignment duals (Hungarian on
S-max/R-min, arcs forbidden when ancestor-related, forced-between, or
window-incompatible; incumbent edges keep the assignment feasible),
per-state completion bound K[mask] (dual G/E subset sums + pairwise
cost LB), beam-DP achievable-gain estimates for window ranking,
dual-chosen scalarisations, segDP->relocate->segDP chaining with
delta-evaluated relocate/swap. Acceptance always exact-scored, so
pruning is heuristic-safe. Cost mode capB (cost <= B) is the honest
in-solver mode; strict cap c<=c0 blocks real gains (t400a: x1.0004
strict vs x1.0029 capB at 10 s).

Gate (tight-10, v100 starts, CPU-time budgets; VM was contended):
- dual 1.3 s W16: mean x1.0022
- dual-2tier 5 s: mean x1.0035 (gate >= x1.004 met on 3/10 tests:
  t400a x1.0047, t500a x1.0058, t500c x1.0075; mean narrowly missed)
- plain segDP 1.3 s baseline: mean x1.0015 (duals consistently beat
  plain at equal time)
- 30 s ceilings (6 tests): mean x1.0059. Capture is DP-throughput-
  bound, not bound-quality-bound: the x1.009 exact-segDP ceiling
  needs 15-120 s of DP; 5 s funds only part of it even with duals.

Integration on v104wf: dualseg-everywhere -0.247 (tight-10, 2 reps);
polish-only dualseg +0.327 (wins 7-3). On speed v105 the same
placements gave -0.31 / -0.26 / -0.05: the 2x faster DP already
extracts the segDP value, dual overhead (Hungarian + beam estimates)
displaces as much as it gains. Dualseg was not carried into v108.

## 2. Dual-alpha LKH candidates

Global legal-arc assignment duals ((N+1)x(N+1) Hungarian with dummy
endpoint, integer costs val = S*K1 - R*2000, K1 = 1e9/(Q+G)).
Alpha(u,v) = U_u + V_v - val(u,v) >= 0, zero on assignment arcs.
Candidate score mode 3: val - 0.5*max(0, bestIn[v]-val) - alpha.

LKH gate (2.5 s equal-cost from post-VND incumbent, 16 tests,
sum of dvtot over 2 reps):
- v106 (heuristic alpha): 0.0275 / 0.0334 -> mean 0.0304 (0.190%/test)
- mode 3 beta=1.0: 0.0411 / 0.0324 -> mean 0.0368 (0.230%/test)
- mode 1 (val - alpha): 0.0316 (0.198%, 15/16 improved)
- beta=0.5: 0.0291; beta=2.0: 0.0161 (too much alpha hurts)
Gate gain is real but small and rep variance overlaps.

Integrated paired benches (official scorer, interleaved reps):
- On LKH v106, mode 3 everywhere: -0.288 (tight-10, 3 reps)
- On family v107, mode 3 everywhere (v108): -0.467 (CF20, 3 reps,
  wins 8-12)
- On family v107, mode 3 gated to family != 1 (v108b): +0.257
  (CF20, 3 reps, wins 11-9). Tight tests keep v107 behaviour
  (Hungarian skipped); gains concentrate on loose tests
  (l300a +0.12, l400a +0.18).

Interpretation: on cost-tight tests the Hungarian overhead (~0.2 s)
plus candidate perturbation costs more than the gate headroom pays
back inside the full pipeline; on loose structured tests the alpha
ranking helps LKH find G/E moves. Family gating keeps the second
effect and drops the first.

## 3. v108 deliverable

v108 = family v107 + family-gated dual-alpha candidates
(family_g global set in main; Hungarian runs only when family != 1).
Packaging cuts for the 63k limit: fx_hh_phase and fx_window_phase
removed (polish slot -> segment_dp_sweep), build_blocks construction
candidate removed, WSETS_G/E dead arrays removed, ifdefs resolved
(NO_JOINT/FX/LKH_*/NO_STAGE2 etc.), DEADLINE/POLISH_END literals,
dead r_mean removed, add_cand labels stripped. Packaged submit build
vs v107 on tight-10 (2 reps): -0.151 — the build_blocks/fx cuts cost
a little on tight tests; net packaged effect vs v107 is ~parity
(+0.26 source bench on CF20, -0.15 packaging delta on tight-10).

Validation:
- Submit: 62,670 chars, CRLF-adj 62,869, 199 lines, max line 500.
- Compile-verified g++ -O2 -std=c++23 (source and submit txt).
- Samples optimal: 14.0714859355 / 0.1836316438 (official scorer).
- Submit build t500a: valid, 28.7913.
- ASan+UBSan fuzz 8/8: rc=0, valid, no sanitizer output.
- RSS 37.7 MB; wall 4.89 s on t500a. 0 invalid in all benches.

## Verdict (brutal)

LP duals do not break the plateau. Dualseg captures x1.0035 of the
x1.009 segDP ceiling in 5 s (gate x1.004 narrowly missed) and adds
nothing once the speed DP is in place. Dual-alpha improves the LKH
gate by ~+21% relative but integrates negative unless family-gated;
gated, it is worth ~+0.25 CF20 points — inside the noise band.
v108 is a safe, non-negative integration candidate on top of v107,
not a +5-10 jump and not a top-20 lever. Expected CF ~= v107 +- 1
(888-892 territory). For the last submission, prefer the best
verified candidate at contest end; v108 >= v107 by the CF20 bench,
v101 remains the validity-safest fallback.

Files: multi_agent_routing_cpp_v108.cpp (packaged source of record;
pre-cut integration source at ~/workspace/dualseg_v105/v108b.cpp),
multi_agent_routing_cpp_v108_submit.txt. Probe and bench artefacts:
~/workspace/dualseg_v105/ (dualseg_probe3.cpp, bench_v108*.log,
gate binaries v107gate*).
