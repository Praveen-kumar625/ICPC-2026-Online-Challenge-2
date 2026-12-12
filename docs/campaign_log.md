# Routing Optimization Campaign Log

Problem: A. Multi-Agent Collaboration Routing (ICPC 2026 Online Challenge 2). Maximize sum of per-test points; 5s/test.
Benchmark: ~/workspace/bench_suite.py — fixed suite of 17 tests + sample/brute gates. Keep rule: total improves, no family regresses badly, max local runtime ≤4.75s, all validity gates pass. Note: solver uses wall-clock deadlines, so totals vary ±~2 between runs; promising candidates get a confirmation re-run.

## Baseline
- v13 (~/workspace/your_files/multi_agent_routing_v13.py): TOTAL=832.996, MAXT=4.66s (2026-12-09)
  - loose500 68.224 | tightb500 29.936 | risky500 20.529 | dense200 34.414 | narrow100 34.281 | loose60 77.218 | tightb20 25.411 | dense500 33.897 | loose300 71.684 | tightb500b 30.058 | dense400 34.653 | G500 93.663 | C500 30.636 | E500 46.224 | G150 92.957 | C150 34.753 | E150 74.458

## Experiments
| ver | experiment | total | Δ vs base | max t | verdict |
|-----|-----------|-------|-----------|-------|---------|
| v13 | baseline | 832.996 | — | 4.66s | current best |
| v14 | Exp1 profile+inline | 833.018 | +0.02 | 4.65s | semantics-identical, faster scans (2.51×); keep for PyPy merge |
| v15 | Exp2 beam construction N≤200 | 834.113 | +1.12 | 4.66s | beam raw > portfolio raw consistently; kept as base |
| v16 | Exp4 LNS tuning + repair fixes | 831.874 | −1.12 | 4.65s | repair fix is real (v13 LNS failed ~100% at N=500) but large-q rounds eat SA time; transplant repair fixes with cheaper q |
| v17 | v15 + ins_delta bug fix (right=-1 leak on last-element leftward move) | 838.058 | **+5.06** | 4.66s | NEW BEST → multi_agent_routing_best.py. Biggest gains: tightb20 +1.86, E500 +0.69, loose60 +0.66 vs v15 |

## Wave 2 (coordinator session 2026-12-09)
Baseline re-verified: v17 TOTAL=835.918 MAXT=4.68s (run variance ±2 vs logged 838.058).
| ver | experiment | total | Δ vs base | max t | verdict |
|-----|-----------|-------|-----------|-------|---------|
| v18 | v17 + v16 LNS repair transplant (prefix feas. badLp/badRp+preMaxLo/sufMinHi, defer-on-dead-end, backup-rank fallback repair, Shaw op, time-rate q cap), q 5-12% cap 40 | 837.349 | +1.43 | 4.65s | KEEP as new base. Gains dense400/G500/E500/E150 ~+0.33 each; worst C150 -0.29 (noise) |

## Next (wave 2, per steer: PyPy speed + beam DP)
- v18: v17 + LNS repair robustness transplant (prefix feasibility, defer, fallback repair) with moderate q (cap ~40, time-capped).
- v19: PyPy iteration-speed pass on best (inline d_obj/ins_delta with locals, replace randrange with int(rnd()*n) where stream-safe, hoist ins_range in scans); deadlines main 4.35 / polish 4.65 (local max must stay ≤4.75s).
- v20: beam DP for N≤40 with Pareto pruning per last-agent (Exp3).
- Then: ejection chains (Exp5), dominance phases (Exp7), SA bandit (Exp6), numpy matrix sweep (Exp8), relinking variants (Exp9), PyPy audit (Exp10).

## Real CF calibration (2026-12-09, from parent)
- v17 on PyPy 3-64: 830.523 (4500ms) and 830.005 (4421ms); latest counts. Previous best 825.967 (Python 3, v5). v17+PyPy ≈ +4.0-4.6 real prelim; rank 1280 (dense pack). Run variance ~0.5pt.
- CF speed ≈ local; ~0.5s margin under 5s limit → test deadlines main 4.45 / polish 4.70. Gap to rank 20 (906.038) ≈ 76 points.
- Headroom analysis (v18 outputs): COST dominates — cost/B 0.73-0.99 vs Smith lower bound 0.38-0.60 on tight/dense/C tests; G near ceiling on G-tests (qf 0.95); E headroom small (R floor). Cost-focused moves are the lever.
| v21 | v18 + cost-descent phase (1.6x cost overweight, initial+mid-loop) + LNS marginal-cost op | 834.994 | -2.36 | 4.74s | REJECT as built: basin move doesn't pay back; trying gentler variants (v21b 1.25x initial-only, v21c LNS op only) |
| v21b | v21 with 1.25x overweight, initial-only cost descent | 831.633 | -5.72 | 4.90s | REJECT (contention-inflated times; retest solo later) |
| v21c | v18 + LNS marginal-cost op only | 830.484 | -6.87 | 4.79s | REJECT for now; cost-op dilutes good ops / destroys G structure. Retest solo after workers finish |
| v22 | v18 + deadlines 4.45/4.70 | 831.114 | -6.24 | 4.97s | INCONCLUSIVE: measured under parallel-worker CPU contention (1.5 vCPU); local MAXT too high. Re-bench solo back-to-back vs v18 before deciding |

Note: benchmarks run while v19/v20 workers also benchmark suffer CPU contention (wall-clock deadlines => fewer iterations, inflated MAXT). Final keep decisions need solo re-runs.
| v23 | v18 + ejection chains depth-2 in VND (near-miss insertion + displaced-agent best insertion, cap 60 attempts/pass) | 833.170 | -4.18 | 4.80s | INCONCLUSIVE under contention; solo re-bench queued with v21c/v22 after workers finish |

## C++ port (2026-12-09)
- cpp v1 (multi_agent_routing.cpp, g++ -O2 -std=c++17): TOTAL=854.140 MAXT=4.64s — beats v17 838.058 by +16.08. Samples optimal, N=8 brute exact. Per-test vs v17: loose500 +2.92, C500 +1.93, dense500 +1.90, tightb20 +1.86, tightb500 +1.59, G500 +1.56, loose300 +1.44, tightb500b +1.34, E500 +1.29, dense400 +1.01, C150 +0.90, risky500 +0.90, G150 +0.88, E150 +0.77, loose60 +0.66, dense200 +0.16, narrow100 +0.01.
- Prelim estimate: +0.95/test avg -> ~+24 prelim (range +15..+35) -> ~854-865. Still ~45 short of rank 20 (906.038). Iterating.

## C++ alternatives (parallel worker, 2026-12-09)
Core: ~/workspace/your_files/cpp_alt_core.h (shared) + cpp_alt_*.cpp variants. Property self-test (cpp_alt_selftest.cpp): 3145 delta checks vs full recomputation + segment-DP vs brute force — all pass. Benchmarks via bench_cpp.py, sequential, g++ -O2 -std=c++17. Reference: v17 Python TOTAL=838.058.
| variant | total | Δ vs v17 | max t | notes |
|---------|-------|----------|-------|-------|
| cpp_alt_base (C++ port structure: portfolio+NEH+beam, VND, SA+LNS+relink) | 855.505 | +17.45 | 4.61s | samples/brute exact. Per-test: loose500 71.970, tightb500 31.530, risky500 21.439, dense200 34.557, narrow100 34.281, loose60 77.893, tightb20 27.273, dense500 35.454, loose300 73.299, tightb500b 31.472, dense400 35.818, G500 95.331, C500 32.550, E500 47.426, G150 94.379, C150 35.745, E150 75.089 |
| v19 | PyPy speed pass on v18 (full SA/VND/LNS inlining, fast RNG, hoisted ranges, deadlines 4.42/4.62, timer at import) | paired: 825.772 vs v18 821.552 under load 3.5 (**+4.22 paired**) | 5.15s under contention; CF-expected ~4.6s | NEW BEST → multi_agent_routing_best.py. it/s +17% loose500, +37% C500 (CPython); equivalence asserted vs reference deltas; PyPy gain expected larger. Deadline bump alone +0.72 on 4-test subset |
| v20 | beam DP N<=40 (Pareto per (mask,last), admissible UB prune, multi-pass) on v18 | suite neutral (tightb20 tied 27.273); small-N head-to-head +0.685/17, 14 ties | 4.92s contended | KEEP as insurance: construction near-exact on cost-tight small N; merged into v24 |
| v24 | v19 + beam DP transplant | paired 829.722 vs v19 829.879 (-0.16, noise) | 4.97s contended | KEEP as base (DP free insurance for small-N real tests) |
| v25 | v24 + ejection chains depth-2 in VND (near-miss insertion + displaced-agent best insertion, cap 60) | **834.525 vs v24 paired 830.532 (+3.99)** | 4.97s contended | NEW BEST -> multi_agent_routing_best.py. Broad gains: loose500 +1.07, loose300 +1.53, G500 +1.09, dense400 +0.39 |
| cpp_alt_tabu (Taillard steepest tabu, sole engine) | 846.166 | +8.11 | 4.68s | Below base: pure tabu loses to SA+LNS hybrid, esp. C500/C150/G500. Use as bursts, not sole engine |
| cpp_alt_segdp (segment-DP heavy) | 852.845 | +14.79 | 5.29s | Runtime unsafe as built (Pareto blow-up); fixed later with cap 32 + deadline aborts. Gains tightb500/dense200, loses loose300 |
| cpp_alt_ejection (SA+LNS+ejection VND) | 858.526 / 858.307 | +20.4 | 4.66s | Most consistent winner; broad gains (C500 +0.44, loose500 +0.48 vs base) |
| cpp_alt_oscillation (dominance phases + adaptive lambda + weighted elites) | 855.169 | +17.11 | 4.66s | ≈ base; small family gains (dense500 +0.48), loose500 -0.67 |
| cpp_alt_memetic (pop 14, OX+rank-merge) | 848.638 | +10.58 | 4.62s | Population dilutes deep search at N=500 |
| cpp_alt_ils (double-bridge perturb + VND) | 852.138 | +14.08 | 4.47s | Wins small tests, loses loose500 |
| cpp_alt_beamdp (wide Pareto beam N<=120 + base loop) | 858.587 / 855.667 | +19.6 avg | 4.62s | First run lucky on big tests (variance); real effect is small-N construction |
| cpp_alt_combo (SA+LNS+eject+segdp+tabu bursts+osc) | 858.702 / 857.496 | +20.0 avg | 4.67s | Tied with ejection within noise |
| cpp_alt_combo2 (ejection engine + segdp polish + wide beam) | 858.248 | +20.19 | 4.66s | Lean combo; chosen architecture |
| **multi_agent_routing_cpp.cpp (single-file final = combo2)** | **860.418** | **+22.36** | **4.61s** | All gates exact. Per-test vs v17: loose500 +4.81, tightb500 +2.57, dense500 +2.45, loose300 +2.31, C500 +2.16, tightb20 +1.86, tightb500b +1.66, G500 +1.55, dense400 +1.44, E500 +1.41, G150 +1.26, risky500 +1.15, C150 +1.13, E150 +0.87, loose60 +0.62, dense200 +0.17, narrow100 +0.01 |

Component ranking (suite gain over C++ base 855.505): ejection chains +3.0 (consistent) > wide beam DP +1.6 avg (small-N) ≈ segment DP (as polish; heavy use -2.7) > oscillation/dominance -0.3 (≈neutral, family hedge) > ILS -3.4 > memetic -6.9 > pure tabu -9.3 (valuable only as bursts). Estimated prelim impact of final: suite +22.4/17 tests ≈ +1.3/test → ~+33 prelim (range +25..+40) → ~855-870 vs current 830.005. Top-20 (906) still needs more; next levers: don't-look bits + candidate-list speed layer, larger LNS share, per-family time allocation.

## Wave 3 (Python, 2026-12-09) — paired subset screens (8 tests) + full paired confirmations
Paired harness: ~/workspace/bench_paired.py (AB/BA alternating). Subset = loose500,tightb500,dense500,G500,C500,E500,loose60,G150. Note subset deltas proved noisy (v28 subset +1.75 but full -1.60) — full paired required for keep decisions.
| ver | experiment | subset Δ vs v25 | full paired Δ | verdict |
|-----|-----------|-----------------|---------------|---------|
| v26 | Or-opt L4-5 (VND+SA) + Smith elite + distant relink partner | -0.41 | — | REJECT (L4/5 VND eats time at N=500, loose500 -1.18) |
| v26b | v26 with L4/5 gated to polish/small-N | -0.94 | — | REJECT |
| v26c | Smith elite + distant partner only | +0.09 | — | REJECT (neutral; C500 +0.74 but dense500 -0.51) |
| v27 | SA move-type bandit (gain-per-trial adaptive weights) | -0.21 | — | REJECT (fixed mix already tuned) |
| v28 | dominance-triggered Smith-inversion LNS op (op5, forced odd cycles when cost share>0.55) | +1.75 | **-1.60** (830.480 vs 832.080) | REJECT on full paired; subset was variance. Inversion destroy dilutes good ops similar to v21c |
- cpp v2 (beam all-N, full swap, oropt5, LNS q-mix, cost-bias SA, polish loop): TOTAL=855.373 MAXT=4.78s
- cpp v3 (playbook port: integer scaling x1000 + i128 cost, robust tabu w/ cached moves, segment DP linearised+Pareto, window beam DP L=32, ALNS 9 ops incl. ratio-inversion/marginal-cost/IG/window-DP, ejection DFS depth4, budget oscillation lambda, dominance phases, family-aware weighted scalarisation, NEH+beam+portfolio starts, exact DP N<=20 capped, SA cycles, mid-run restart, path relinking): TOTAL=862.2-863.2 across runs (variance ~+-1.5), MAXT=4.79s. Samples optimal, N=8 brute exact, tightb20 confirmed optimal (27.2728) by exact DP. Delta property test: 0 fails / ~4000 checks.
- Plateau: variants (tabu-heavy, SA cycles, weighted sets) all land 858-863. Headroom: cost/B 0.88 vs Smith LB 0.52 on C/tightb tests (constraints bind); G500 qf 0.973 near ceiling; E500 E=331 near floor.
- Prelim estimate vs v17 PyPy 830.005: suite +24.5 over v17 (862.5 vs 838.1) = +1.44/test -> prelim ~+36 (range +25..+50) -> ~855-880. Still short of rank-20 906; C++ is the right vehicle but needs another structural idea or much longer tuning.
| v29 | restart diversity N<=150 (short cycles 0.3/0.45s, fresh-build restarts every 3rd cycle) on v25 | full paired +2.268, repeat +0.845 (mean +1.56) | 4.74s paired; solo TOTAL=835.654 MAXT=5.30s (contention spike on tightb500b; typical 4.6-4.9s) | KEEP — NEW BEST -> multi_agent_routing_best.py |
| v30 | segment-DP neighbourhood L11-12 as VND escalation (every VND pass) on v29 | full paired -0.649 | 4.95s | REJECT as built (Python DP overhead eats gains) |
| v30b | segment DP gated to polish phase / N<=100 | vs v29: +1.352, -0.652, -0.878 (mean -0.06); vs v25 x3 mean +0.17 | 4.85s | NEUTRAL in Python — segment DP windows do improve loose60/loose500 locally but DP cost offsets; transfer to C++ where DP is ~50x cheaper |
| v31 | SA tabu-lite (randomised tenure, aspiration) on v30b | -3.159 | 4.84s | REJECT (tabu blocks SA's useful revisits at Python iteration rates) |
| v32 | strategic oscillation (adaptive penalty lambda 1.5-14) on v30b | -0.893 | 4.77s | REJECT (fixed 6x penalty already near-optimal; oscillation wastes feasible-region time) |
| v33 | segment DP L13 + dedicated final segment phase on v30b | -0.948 | 4.78s | REJECT |
| v21c retest | LNS marginal-cost op, paired solo-ish vs v18 | -1.290 (was -6.87 under contention) | 4.66s | REJECT confirmed |
Plateau: v31/v32/v33 three consecutive <0.5. Wave-3 conclusion: restart diversity (v29) is the only verified Python gain (+1.56 mean paired vs v25 ≈ +2-3 prelim est.). Cost-side structural attacks (inversion LNS, marginal-cost op, oscillation) all fail in Python — cost headroom is real but Python search cannot exploit it; segment DP is the C++ transfer candidate. Best Python = v29.

## C++ wave 4 (2026-12-09, continuation on v3 playbook port)
Baselines re-verified solo: combo2 (multi_agent_routing_cpp.cpp) 860.608; v3 (multi_agent_routing.cpp / cpp_best_submit) 861.974. Paired harness: bench_cpp_paired.py (AB/BA alternating). Paired run variance ~±1.3.
| ver | experiment | paired Δ | verdict |
|-----|-----------|----------|---------|
| v4 | v3 + DLB relocate queue + candidate swap/or-opt sweeps in VND (full-round confirmation) | +0.08 vs v3 (862.818 vs 862.735) | KEEP (neutral score, frees VND time) |
| v4b | v4 + LNS segdp polish + 4 LNS rounds + bigger q + ejection depth6/nodes900/roots100 + tabu 0.55 + segdp L16/15 + beam L40 | **-1.93 vs v4** | REJECT bundle (broad small losses; time reallocation hurts) |
| v4c | v4 + tabu candidate-restricted rescan (top-neighbour slots + local ±16 + old best; full refresh every 25 iters) | **+1.00 vs v4** (864.595 vs 863.594) | KEEP as new base. Gains loose500/tightb500/risky/E500 |
| v4e | v4c + LNS segment-DP repair polish (windows over repaired agents) | running | |
| v4e | v4c + LNS segment-DP repair polish | **+1.72 vs v4c** (864.756 vs 863.038) | KEEP as new base. C500 +0.66, dense400 +0.30, loose500 +0.32 |
| v4f | v4e + ejection depth 6 / nodes 900 | -1.21 vs v4e | REJECT (deeper chains eat VND time) |
| v4g | v4e + per-family budgets (C: tabu 0.55 + wC segdp; G: beam W2500) + deadlines 4.60/4.76 + N<=200 restart2 | -0.50 vs v4e, MAXT 4.79 | REJECT bundle |
| v4h | v4e + tabu full_refresh 25->40 + polish window_beam L48/W4000 + pareto L16 | running | |
Packaging: minify2.py (comment strip + whitespace + identifier renaming, member/std names reserved) -> 62,122 chars, compiles, samples exact, scores match within variance. Under the 63,000 target.
| v4i | v4e + SA every 4th cycle + elite pool 10 + relink every cycle | +0.54 vs v4e | KEEP |
| v4j | v4i + single N<=250 multi-start | -0.45 vs v4i | REJECT |
| v4k | v4i + many short restarts N<=150 (every 3rd cycle, rotating constructions) | +0.46 vs v4i | KEEP |
| v4l | v4k + tabu swap scan every iteration | +0.88 vs v4k | KEEP |
| v4m | v4l + tabu slice 0.6 + segment trials 120/L<=4 | +0.62 vs v4l | KEEP — final architecture |
| v4n | v4m + beam L40/W3000 + segdp L16/15 + LNS op6 weight 2 | +0.15 vs v4m | REJECT (noise, MAXT 4.78) |
| v4h | v4e + tabu full_refresh 40 + polish beam L48 | -0.17 vs v4e | REJECT |

## Wave-4 final verification (paired repeats)
- v4m vs v3 paired run 1: 865.187 vs 864.102 (+1.085); run 2 (reversed order): 865.205 vs 864.156 (+1.049). Consistent ≈ **+1.07 suite** over v3. Note: chain of single paired keeps summed higher; direct repeats are the honest figure (paired noise ±1.5).
- Final files: readable ~/workspace/your_files/multi_agent_routing_cpp_v4.cpp; submit build ~/workspace/your_files/multi_agent_routing_cpp_v4_submit.cpp (**62,416 chars**, minify2.py; compiles g++ -O2 -std=c++17; solo bench TOTAL=864.645 MAXT=4.74s; samples optimal; N=8 brute exact).
- Prelim estimate: v3 ≈ 855-870; v4m adds ≈ +1.6 prelim (range +0..+4) → ~857-874. Top-20 (906.038) still ~32-49 away. Plateau: last six levers each < +0.9 paired; remaining gap needs a structural idea beyond this neighbourhood set (e.g., much stronger cost-focused exact windows or problem-specific DP), not more tuning.

## Basin-quality campaign (2026-12-09, coordinator + 3 workers; target 920+, counting 883.807)
Basin trace (v16_trace, corrected points conversion; contended run, treat times cautiously): raw constructions are weak (loose500 raw 45.1, tightb500 18.1, G500 74.8, C500 17.2, E500 34.5); main VND lifts them hugely (68.4 / 30.1 / 93.6 / 30.1 / 45.9). Beam raw usually loses to greedy modes (loose 44.0 vs 45.1; G 71.8 vs 74.8; E 33.7 vs 34.5) but is the only feasible construction on tightb/C (greedy cost/B ~1.007). Repeated deterministic modes (5,4) produce identical orders. Same-test headroom after t=2.0s ≈ +8.9 suite points over 16 tests (tightb20 excluded, exact DP); after t=0.9 ≈ +82.9 (front-end still running under contention).
Subset paired (8 tests: loose500,tightb500,dense500,G500,C500,E500,loose300,dense400; AB/BA vs v16):
- basin1 (front-load window_beam+pareto+VND after initial phases): -7.147 REJECT (steals main-loop time).
- basin2 (racing lite: short VND on all distinct constructions): -2.992 REJECT as built.
- blend1 (v16 + Smith-guided blend constructions adaptive+fixed, dedup modes): +1.408 KEEP candidate.
- basin3b (skip beam when feasible construction exists and family!=1): +1.203 KEEP candidate.
- race variant (blend + portfolio racing + second-basin burst, worker): subset +1.204; worker full paired x2: +1.560/+0.111 (mean +0.84). Blend raw gains huge on loose/G/E (G500 raw 92.95 vs adjacency 69.82).
- blend2 (blend1 + Sidney composite-ratio constructions): partial subset -1.13 over 7 tests (run killed) REJECT lean.
Pending: blend3 (blend1+skip-beam) subset; wide Pareto beam worker; regret-NEH/block worker; blend weight sweep.
Basin campaign update 2: blend1 full paired run1 +4.400 (tightb20 exact-DP contention artifact -2.550; ex-tightb20 +6.95), run2 +2.269 (artifact +2.550; ex-tightb20 -0.28). Mean ex-tightb20 +3.33; variance driven by G500/C500 under multi-worker contention — solo confirmation required. blend4 (race + fam1 burst trim + beam fallback) full +0.019 neutral. basin5 (blend1 + tabu-first basin .22 + VND .08) vs blend1 subset +0.939 (C500 +1.99, G500 +0.61, loose500 -1.75). blend3 (blend1+skip-beam) subset +0.433. blend1 minifies to 64,521 chars (needs <=63,000 packaging pass; CF limit 65,535 OK). Pending: blend6 (race + noisy adaptive blends), weight sweep, beam/NEH workers, solo paired repeats.
Basin update 3: weight sweep (basin-eval coordinate descent): fam2 tuned [0.1,2.0,0.1,0.5] val +1.03/3 tests vs start; fam1 tuned [1.6,0.4,1.0,1.0] val -0.52 -> keep fam1 original [1.2,0.4,1.4,1.0]. blend7 (=basin5 + tuned fam2) vs basin5 fam2 subset (6 tests) +3.065. blend6 (race+noisy blends) subset vs v16 +1.141. Packaging: minify2 + typedef compression -> blend1 61,441 chars, compiles -std=c++23 (package_submit.py; boundary-aware replacement). Wide Pareto beam worker done (beam/multi_agent_routing_cpp_beam.cpp); blend8 = blend7 + wide beam integrated, compiles; paired tests running. NEH worker still running.

## Speed worker (v16s) — 9 Dec 2026

Parallel bench runner: `~/workspace/bench_cpp_par.py BIN_A BIN_B [--jobs J] [--tests names] [--reps R]`
(per-test A/B back-to-back on same worker, AB/BA alternating, tests parallel; gates samples+brute first).
Wall-clock solvers distort under parallel load: use --jobs 2 while siblings bench, --jobs 4 only when
idle; confirm keeps with solo bench_cpp_paired.py. Self-paired noise: per-test up to ±1.3, total ~±0.1-2.

Hotspots in v16 (gprof, loose500/C500): ins_delta_r ~16%, beam_search ~16% (+ sorts ~18%),
window_beam_dp sorts ~17%, top-neighbour sorts ~14%, eject_dfs ~9%, swap_delta ~5%, build_order ~5%,
build_neh 40% on C500 (per-item allocations + log1p per position), seg_delta ~10%.

v16s speedups (all delta-verified: 338,078 property checks vs full_eval, 0 fails):
- Adjacency-edge cache adjG/adjR + packed SRp matrix (one 64-bit load per edge) in ins/swap/seg deltas.
- CSR pred/succ arrays in hot loops; int64 prefix sums (products stay i128); dc64_ok fast dcost->double.
- Lemire rrange (no modulo); tabu elapsed() check every 16 iters; tabu aspiration approx-gate.
- SA approx-screen: skips log1p/exp on sure rejects (error-bounded, RNG stream preserved).
- beam_search rewrite: parent pointers (no order copies), uint64_t[8] masks + popcount, sort dedup,
  nth_element candidate cut, hoisted Bs_d. window_beam_dp: one val sort + hash dedup, nth_element
  4W pre-cut with exact fallback, double cost product.
- build_neh: hoisted buffers, approx scan + exact top-3 recheck, own adjacency arrays.
- eject_dfs: inverse-insert undo instead of snapshot+rebuild. Top-neighbour lists via nth_element.
- dominance_phase hoisted ins_delta_r; smith_lb double (was truncating i128->int64).

Delta throughput (microbench, N=500): ins ~4.0M->4.3-5.1M/s, swap ~3.1M->3.2M/s, seg 0.72M->2.0-3.0M/s.
Paired full-suite (17 tests, jobs=2, reps): batch1a+1b +4.55/+1.64; batch2 +5.76/+1.38 (earlier rep +5.79).
Mean ~+4.3 suite pts from speed alone (~+6 prelim pts). Submit build: multi_agent_routing_cpp_v16s_submit.cpp
62,942 chars, -std=c++23 OK, gates pass, solo 4.74-4.80s. Readable source: multi_agent_routing_cpp_v16s.cpp
(stats counters behind -DROUTING_STATS). NOTE: exact_dp on tightb20 stretched to 7-9.8s wall under
4-core contention in BOTH v16 and v16s (pre-existing; solo CF fine) - worth a deadline guard.

## Basin campaign final (2026-12-09, basin worker)

Base: v16s (speed worker). Final basin candidate: **basin_s2** = v16s + Smith-blend constructions (fam2 tuned [0.1,2.0,0.1,0.5], fam1 [1.2,0.4,1.4,1.0], mixed [0.8,0.9,0.8,0.9], fixed noisy [0.8,0.8,0.8,0.8] n=0.15, adaptive noisy n=0.5/1.0) + tabu-first basin (tabu 0.22 + VND 0.08) + slim Pareto beam (adaptive width, exact Smith LB + budget prune, gamma-calibrated; cap 0.5s fam1/infeasible else 0.25s).

Paired vs v16s (17 tests, par jobs=2, reps=2): +3.920 / +3.842 raw; ex-tightb20 (contention artifact +2.4..2.6) **+1.370 / +1.446, mean +1.41 suite pts**. Consistent: loose500 +0.87/+0.92, C500 +0.87/+0.30, E500 +0.32/+0.64. basin_s1 (no noisy blends) was +1.457 mean raw full. Gates (samples 14.07149/0.18363, N=8 exact) pass. Max runtime ≤4.91s ex-artifact.

Packaged submit: `your_files/multi_agent_routing_cpp_basin_s2_submit.cpp` **62,762 chars**, compiles -std=c++23, gates OK; pkg-vs-source subset delta −0.82 (noise). Readable source: `your_files/multi_agent_routing_cpp_basin_s2_source.cpp`.

Rejected on S2 stack (subset paired vs S1/S2): beam-heavy slim beam 2.2s −1.84, beam2 (memory-budgeted) 2.2s −0.95 / 3.2s −3.2, beam3 (fast-log/key-sort) 3.2s −1.48, beam4 (frontier indeg) 1.6s −1.77 / 2.4s −4.0, beam5 (eff_late) untested-final, beam6 (urgency+diversity) 1.6s −2.02. Root cause: beam population collapses (feasible-prefix diversity limited; states die on window deadlines ~lvl 190-290) and beam time steals main-loop iterations. NEH regret-as-elite (worker: +0.68 ex-tightb20 vs plain v16) does NOT stack on S2: cap0.45 −0.81, cap0.25 −1.85 subset mean. Block seeding rejected by NEH worker (−3.02 ex-tightb20). Beam worker's wide beam: +3.411/+1.355 vs v16 (mean +2.4, contention) — coordinator slim beam captures similar gain inside S2 stack (blend10 +2.288 vs v16 full).

Basin evidence: constructions+VND set basin by t≈0.9s; blend constructions raw >> greedy (G500 92.95 vs 69.82, loose500 69.75 vs 39.31); beam is only feasible construction on tightb/C families. CF calibration note: v16s real +0.38 vs local +6 predicted — speed gains compress on CF; basin (algorithmic) gains expected to transfer better but treat local +1.41 suite ≈ +2 prelim as optimistic.

## Population/recombination wave (worker 4) — 9 Dec 2026

Base progression: v16 → v16s (speed worker, CF 884.187 counting).

Variants (paired 17-test suite, AB/BA; par bench jobs=2 reps=3 vs v16s unless noted):
- v17pop (memetic pop24 + OX/PPX + seed, on v16): -0.14 vs v16 (sequential paired).
- v18pop (+ bidirectional relink_pair w/ segDP polish + IG exact-repair): -7.30 (IG repair too expensive).
- v19pop (IG capped/alternate): -2.20.
- v20pop (lean pop, no IG): -2.02.
- v21pop (crossover only at stagnation kicks + crossover restarts N<=150): +2.00 / -0.18 (mean +0.91).
- v22pop (v21 + cheap per-cycle crossover child + relink kicks): +5.45/+2.77/+3.44 incl. tightb20 contention artifact; ex-artifact mean +1.34. Minified submit 61,665 chars verified.
- v24pop (v22 design ported to v16s): +1.57, +3.00/+2.04/-1.52 (mean +1.27/4 runs).
- v25pop (wider tabu gate + kick relink polish): +0.68 mean. Rejected.
- v26pop (v24 + note_pop after tabu): -0.38/+2.99/+1.70 (mean +1.44).
- v27pop (pop80 + seeding + 2nd child/cycle): -0.33 mean. Rejected (seeding/extra children dilute).
- v28pop (pop300 + consensus PPX edge/pos freq + archive + child cache): +0.14 mean (archive dup-check O(n) cost).
- **v29pop (pop120 + consensus 0.7/0.3 + hash archive + child cache + archive relink targets): +3.80/+0.21/+2.07 (mean +2.03 vs v16s). CHAMPION.** Gates OK (samples optimal, brute8 exact). RSS 28.4MB on loose500. Minified submit 64,860 chars (multi_agent_routing_cpp_v29pop_submit.cpp), compiles -std=c++23, minified paired reps -0.29/+3.50 (mean +1.61), gates OK.
- v30pop/v31pop (+ segment-DP window cache, byte-capped 1.2M entries, guarded): +1.07 / +0.93 mean. Cache costs ~1.1 suite pts (stale-weight hits skip useful DP). Rejected for champion; memory-heavy structures tested with guards, no crash.
- v32pop (consensus 1.2/0.5): -1.02 mean. Rejected.

Findings: recombination pays only when budgeted inside existing diversification slots (stagnation kicks, restarts, one cheap child/cycle); dedicated population phases and extra children dilute the tabu/LNS engine. Consensus-guided PPX (edge+position frequency over pop) adds ~+0.6 over plain PPX. Pop-layer memory is naturally ~28MB RSS; forcing 150MB+ via caches did not help — leaders' 60-125MB likely DP/beam tables, not population storage.

CF estimate for v29pop: v16s CF 884.187; +2.03 suite pts ≈ +2-3 prelim pts → ~886-887. Far from 920+; pop layer alone cannot close the gap.

## Exact/near-exact + family-tuning campaign (worker 3) — 9 Dec 2026

Base adopted: v16s (+4.3 paired from speed; CF 884.187, +0.38 over v16 — CF timing compresses speed gains).
Final: v17x = v16s + exact B&B (N<=48) + exact_dp deadline guard + famtune seg-every-cycle table.
Files: multi_agent_routing_cpp_v17x.cpp (readable), _submit.cpp 61,574 chars, _formatted.cpp 65,057 chars (both -std=c++23 OK, gates pass).

### Exact branch-and-bound (child 30b0cf28 + parent integration)
- DFS B&B over (mask,last), incumbent-seeded, exact on completion: bound-dominance memo (log term worst-cased
  over remaining-G range), Smith cost LB, G/E bounds from precedence/window-feasible edges with dummy-predecessor
  fix at k=0, Hall + ancestor/descendant feasibility + forced moves. Phase A after initial VND (ends 3.4/2.6/2.2s
  by size band), early exit on proof.
- Proof frontier (bench density ~3N edges): N=21-30 24/24 exact, N=35 7/8, N=40 3/8; proof times 0.001-0.4s (N<=30).
  On v17x small suite (N=25/35 x 8 families): 16/16 ties vs v16s, B&B exits in 0.06-1.12s — v16s incumbent already
  optimal there; B&B value = proof + insurance for final-test siblings.
- Sparse stress (<=0.5N edges, wide windows): completion rare; full B&B (cache+group-penalty+hopeless) +1.077/16
  vs v16s; size-slimmed B&B -0.099/16 (variance scale). Bound cache alone did not recover sparse gains (-0.098).
- exact_dp deadline guard: mask check every 4096 + inner-loop check, abort 2.2s. tightb20 under contention:
  v16s 24.723 @ 6.50s (TLE-risk) -> v17x 27.273 (optimal) @ 0.13s. B&B extended to N<=48 (arrays 48, key mask*64+last+1).
- Memory scaling (user directive 150-220MB, rank-2 zeros at 138-152MB): byte guard memo*150B > 170MB aborts B&B
  to incumbent; per-key DomEntry cap 8192; try/catch(...) around DFS -> fallback; reserve 1<<21. Measured peak
  RSS ~84MB (sparse N=48), ~84MB loose500. Deadlines: DEADLINE 4.62 / POLISH_END 4.78 (famtune calibration:
  4.65/4.80 highest safe pair; 4.85+ polish produced 5.10s local tails).

### Wide beam (child 09c0c90a) — built, measured, dropped for size
- W=10000 gated beam for 41<=N<=120: width sweep 10k best (+2.946/12 tests); full 24-test paired +2.456/+0.224
  (mean +1.34, ~+0.06/test); gains at loose/G/E N=100-120. Integrated v17 medium suite +0.396/11 vs v16s.
- Dropped from final build: +15.5k minified chars could not fit the 63k budget alongside B&B; medium value
  (~+0.2 prelim est.) traded for exactness + formatted-build headroom. Code: multi_agent_routing_cpp_widebeam.cpp.

### Family tuning (child 18f0eb9c)
- Biggest lever: segment DP every main-loop cycle (seg_mode=1) beats beam/seg alternation (loose +0.271/test,
  E +0.159; beam-heavy screen -4.57). G family keeps alternation. E: segL 16/16, slice 0.18. tightb (2<=br<3):
  SA off (+0.130). dense (M/N>=6): tabu 1.2/0.6s (+0.097). Family WSETS load-bearing (MIX-everywhere -3.84).
- Integrated into v17x via br/r_mean/prec-density gates. On v16s base the edits measured neutral
  (subset reps +0.074/-0.167; full main -0.820 single run) — kept on famtune's 8-obs confirms + CF solo timing.
- Deadline dose-response monotone (4.55/4.72 < 4.65/4.80 < 4.70/4.85 < 4.75/4.90) but tails cap at 4.65/4.80.

### v17x validation vs v16s
- Gates: samples optimal, N=8 brute exact (seeds 41/42), tightb20 optimal 0.07-0.10s. All three builds
  (readable/packaged/formatted) pass.
- Small (16 tests): 813.246 = 813.246 (all ties, proofs 0.06-1.12s). Sparse (16): -0.099. Medium (11): +0.119 (v17w).
- Main 17-test par: v17w 865.621 vs v16s 867.628 (-2.007, single run, noise-dominated; v17u 867.447 in head-to-head).
- Held-out 71 tests (disjoint seeds): v17w +1.479 vs v16s, wins 12/71. v17x held-out: +0.556/71, wins 9/71, max 4.82s.
- Runtime: solo 4.73-4.84s typical; 5.15-5.26s only under multi-worker contention. Memory peak ~84MB.
- Size cuts for packaging (all measured neutral): dropped WB, triple-cycle penalties, bound cache, group
  penalty, outgoing refinement, conf penalties, Phase B, hopeless-abort, exact_dp (B&B covers N<=48),
  dominance_phase + restarted NEH burst (subset reps -0.909/+0.335). Packaging: minify2 + package_submit
  macros + extra macros/renames + dl/pl deadline lambdas.

## Structural continuation + v16s port (2026-12-09 afternoon)

Real CF calibration: v16 = 883.807; v16s (speed worker, +4.3 local suite) = 884.187 (only +0.38 — CF timing compresses speed gains; internal deadlines bind). Rank-20 threshold 907.406, rank 1 912.23; user target 920+. Leaders: C++20, 4.35–4.55s times, 60–125 MB memory (138–152 MB experiments scored 0 — keep ≤~120 MB, guard allocations).

Key results (paired suite deltas; noise ±1.3):
- v20 weights+tabu slice +0.26; v21 segx-in-VND +0.09; v22 Lagrangian +0.15; v23 B&B N≤28 +0.09 suite, proves optimality in 0.02–1.38s vs 4.6s (kept as small-N insurance).
- v25 relocate pruning + approx screening +2.06 (v16 base). v30 shorter tabu slices +1.04; v31 construction compression +0.99; v32 bucket dirty-marking +1.55; v36 dominance_r + nth_element +0.36; v41 restart2 +1.29; v42 segment kicks +1.31; v46 segx-in-tabu +1.50. Rejected: v24 wide beam, v26 multi-cand VND, v28 bundle, v35 LNS burst (−3.03), v38 tenure (−6.15), v39 fam1 segdp, v40 window W2600 (−7.53), v44 pareto cycles, v45 big LNS, v47 deadline+segx70.
- Long-run probe: 10× time ≈ +6.5 over 6 hard tests — time-bound, diminishing.
- v16s port: full port (v50) regressed vs v16s sequential (−0.05; tightb20-driven parallel +2.29 not a win); v51 −2.57. Minimal port v52 (exact guard + B&B + segx tabu + dominance_r + restart2 + segment kicks) +0.06 vs v16s. Regressing pieces among {relocate pruning, bucket marking, v20 weights, tabu slice+LNS2, seg trials 80} — not individually bisected.
- v55 = v52 + deadline 4.68/4.85 + beam W 2500/1200/600 + window W3000 + segdp L16/15 + elites 24: −0.48 local (deadline benefit unmeasurable locally; CF times were 4500 ms at polish 4.72).
- v56 memory-aggressive beam (W up to 10000, cap 900k states): −1.74. v57 window W7000/L40 + pareto17 + elites40: −3.2/−3.7. Wider single sweeps do not pay; RSS v55 17.8 MB, v56 34.2 MB.
- v58 elite OX crossover (every 3rd cycle): +0.26/+3.14 vs v55. v59 crossover every 2nd cycle ×2 + elites 40: +1.26 vs v58. Direct v59 vs v16s: AB −1.15, BA +0.10 (mean −0.53, within noise) — v59 carries CF upside (deadline raise, crossover diversity, B&B/guard) the local suite cannot measure.
- v60 = v59 with DEADLINE 4.66 / POLISH 4.82. Submit build: exact_dp + segment pareto dropped for size (B&B covers N≤28), minified+renamed to 61,370 chars, C++23 compile OK, gates OK (samples optimal, N=8 brute exact), suite-equivalent to readable build (+0.63), RSS 18.6 MB, solo max runtime ~4.9s local.
- Files: your_files/multi_agent_routing_cpp_v60.cpp (readable), multi_agent_routing_cpp_v60_clean.cpp (size-trimmed readable), multi_agent_routing_cpp_v60_submit.cpp (61,370 chars), multi_agent_routing_cpp_v60.zip.
- Honest estimate: local suite ≈ v16s level; CF upside from deadline raise (+0.13s main / +0.10s polish ≈ +3% search time) + crossover + small-N exactness. Expected prelim ~888–900; top-20 (907.4) still needs ~+8–18 more; 920+ needs ~+20–32. Next levers: bisect regressing port pieces on v52/v60, population diversity over full runtime (leaders' memory use), construction-basin quality in first 1.2s, deadline 4.75/4.90 variant test on CF.

## Stacking worker (v16s+basin S2+v29pop+v60 pieces+v17x B&B) — 9 Dec 2026 evening
CF calibration: v60 = 885.177 best (882.593 second sub, variance ±1.3); deadline raise alone ~+1. Counting 885.177; rank20 907.406; target 920+.
Builds: stack2 = v16s+basinS2+v29pop+v60(B&B<=28, segx tabu, elites40, restart2, seg kicks, deadlines 4.66/4.82). stack5 = stack2 - exact_dp/dominance/SA/window-sweep/NEH/window_beam_dp/child_cache + v17x B&B (N<=48, Phase A bb_end 3.4/2.6/2.2) + famtune (seg every cycle already; E segL16+0.18s via br>25&r>0.65; dense tabu 1.2/0.6 via prec/N>=6; deadlines 4.65/4.80) + bucket dirty-marking. PPX consensus kept as the single crossover system (v60 OX dropped).
Paired (17 tests, par jobs=2, DELTA=B-A): stack2 vs v29pop mean -0.05 (tie); stack2 vs v60 +2.57/+1.71; stack5 vs v29pop -0.88/+0.65 (mean -0.11); stack5 vs stack2 4 reps -2.35/+0.19/+0.07/+0.16 (mean -0.48, tie within noise; stack5 max runtime 4.84-4.85s vs stack2 4.86-4.90s).
Bisect of v50 port pieces on stack2 (variant gain, 2 reps): relocate pruning -0.55 REJECT; bucket marking +0.23 KEEP (in stack5); v20 weights -0.47 REJECT; tabu-slice/LNS -1.64 REJECT; seg trials 80 -1.01 REJECT.
Small-N (bench_exact_small 25/35/48): all ties vs stack2; stack5 B&B exits 0.05-1.0s on most (proof/optimal incumbent), G/C 35-48 use full time. tightb20 optimal 27.27282 @0.11s. Gates: samples optimal, N=8 brute exact; minified build matches readable on gates.
Packaging: minify3.py (aggressive renames, keywords/std/macros reserved) + typedefs/macros -> stack5 submit 62,972 chars, -std=c++23 OK. Files: multi_agent_routing_cpp_stack5.cpp (readable), multi_agent_routing_cpp_stack5_submit.cpp. Bug fixed during packaging: B&B exact_done print guarded on non-empty best_order (infeasible-instance crash).
Estimate: local suite ~867 (≈v29pop/stack2 level); CF upside from B&B exactness on small/medium prelim+final siblings, basin constructions, pop recombination, famtune E/dense. Expected prelim ~888-898. Gap to rank20 ~10-19; 920+ needs further algorithmic gains (next: G-family subtour-penalty bound, sparse full-strength B&B bounds).

## stack6 bug fix — stack5 invalid on CF test 7 (2026-12-09 night)
CF result: stack5 = 850.387 (sub 401461537); test 7 = 0.0 "an agent is outside its position interval"
(v60 scored 32.0764903056 on test 7 in both runs; test 20 = 29.2808911263 in all three runs).
ROOT CAUSE (not the B&B DFS — its candidates enforce preds + tightened windows, bounds/dominance
audited sound; v60 fe() comparison clean): incumbent pollution via PPX repair failure.
Chain: (1) ppx_crossover fallback ("ignore late bound") can emit an infeasible child;
(2) repair_perm on failure left the global order_ as a PARTIAL permutation (load_partial +
regret_repair clobber globals; size N-1 observed); (3) the restart-branch caller (N<=150,
cycle%3) did not restore state (cycle-PPX and kick callers did), so tabu/VND ran on the partial
state; (4) note_best() recorded order_ into best_order checking only cost<=Bs — no size/
violations check — and the partial state's score is inflated (missing item's cost, tiny G loss),
so it can beat the true incumbent and then never be displaced; (5) both print paths (B&B
proof-print and final print) printed best_order with no feasibility validation; the
`best_order = order_` fallbacks had the same hole. Test 7 path: stack5 B&B aborted (memo cap
1.13M / bb_end) leaving a beatable incumbent, main-loop restart PPX repair failed, partial
order recorded, print emitted garbage/partial -> interval verdict. Reproduction: debug build
on hardbb N=81 seed 510125: PPXFALLBACK k=45 -> REPAIRFAIL removed=1 ordsize=80 -> note_best
called on size-80 state (34 PPX fallbacks, 12 repair failures in 300 debug runs). Plain stack5
manifested 0/240 invalid locally — needs partial score > incumbent at that instant; CF test 7 hit it.
FIX (stack6 = stack5 + belt-and-braces, no search changes):
- repair_perm snapshots global state and restores it on any failure return.
- note_best records only if size==N && violations==0 (checked when f>best_val); lowcost_order
  size-guarded. note_elite/note_pop validate feasibility before insert. consider() validates.
- B&B: seeds incumbent only if feasible_full (recomputed score); accepts bb.bestOrd only after
  feasible_full + recomputed score; proof-print gated on feasible_full(best_order).
- violations() hardened (size/range/dup guard returns 1e6 instead of OOB).
- restore_incumbent() replaces all unguarded `order_ = best_order` restores; restart branch
  restores if order_ partial; entry guards (size!=N return) on tabu/vnd/lns/ejection/segdp/dlb.
- segment_dp acceptance requires violations(cand)==0.
- Initial feasibility rescue if best_order empty before B&B (cost-focused builds + beam + tabu).
- ensure_feasible_output() before EVERY print: feasible_full check -> repair attempts on
  best/lowcost/order/elites/pop -> constructions/beam -> B&B (N<=48) -> minimal-violations
  last resort. Replaces `best_order = order_` fallbacks.
- Dead segment_dp_pareto removed for size.
VALIDATION: gates samples optimal (14.07149/0.18363), N=8 brute exact (41/42), 30 small-N brute
sweep exact. Stress (submit build): 261 instances N=2..500 (tiny 40, B&B-range 21-48 x100,
mid 49-150 x60, big 151-500 x60, known-path instance) incl. tight intervals/release/dense
precedence/tight budgets/pin-all: 0 invalid, 0 crashes. Paired 17-test (jobs=2, AB/BA):
stack6 862.926 vs stack5 862.515 (+0.41); stack6 864.630 vs v60 863.641 (+0.99) — no regression.
Max runtime 4.88s. Submit build 62,116 chars (<=63,000 target, CF limit 65,535), -std=c++23 OK.
Files: multi_agent_routing_cpp_stack6.cpp (readable), multi_agent_routing_cpp_stack6_submit.cpp,
multi_agent_routing_cpp_stack6.zip. Expected CF: ~882-888 (stack5's valid tests + test 7 ~32).
Reminder: final system testing counts the LAST submission — submit stack6 last / keep it last.

## Deep research: leaders + statement re-read (9 Dec 2026 night)
Report: ~/workspace/deep_research_leaders_dec9.md. Key findings:
- CF Time/Memory = MAX single-test values (verified vs protocols: 4515/4640/4484 match max test time). Each test is an independent 5s invocation; no cross-test time reallocation.
- +1 pt/test at P=35 needs ΔF=0.0282: Cost -2.78% of B, or E -14.1, or G +2.82% of (Q+G) (~+1100 S-units at N=500). Structural, not polish.
- Variance harvesting exhausted: sum of per-test maxima across v60x2+stack5 runs = 886.53, only +1.36 over best run. Tests 7/20 at proven optima. Unstable tests: 10,23,15,19 (spread 0.5-1.36). Deficit is a consistent ~+1.1/test vs rank 1.
- Zazmuz: 3.9MB, 4531ms, pair spread 0.2-0.5, memory DROPPED 70-165MB->3.9MB while score rose -> lean array-only steepest-tabu core, near-deterministic. linvg: 65MB, plateau 910.7-911.2 -> heavier machinery, basin-bound.
- Ranked actions: (1) lean iteration-maximising tabu core +5-10; (2) segment DP every cycle L16-18 float +3-6; (3) G-subtour B&B bound + sparse bounds +2-5; (4) multi-basin racing <=0.5s screen +1-3; (5) Smith window re-sort for C-family +1-3; (6) deadline 4.88 w/ granularity caps +0.5-1.5; (7) keep stack6 validity guard for final (last submission counts).

## Hard push wave (9 Dec 2026, evening) — v61..v78

- Chain v61-v76 (tournament, seg-reloc, SA share, cuts) measured +5.6 suite
  incrementally but direct 5-rep bench vs v60 = -0.94 mean: winner's curse
  across 2-rep keeps. Lesson: direct multi-rep baseline before stacking.
- B&B child: slim upgraded B&B (N<=48, subtour-penalty bound, bound-dominance
  memo, bb_validate guard) holds 35:8/8, 40:8/8, 48:2/8 proofs; report
  ~/workspace/bbup_report.md. Integrated into v77/v78.
- v77 = v60 + slim B&B + deadlines 4.70/4.88, minus beam/NEH/window-beam/
  dominance/exact_dp (size): vs v60 +2.378/+1.600/-1.664 (mean +0.77).
- v78 = v77 + seg-reloc-DP: vs v77 +0.445/+0.026/-0.078 (mean +0.13).
  Submit build 61,000 chars. Gates OK (samples 14.07149/0.18363, N=8 brute).
  Small-N check: N=35/40/48 x 8 families all optimal-tie vs v60, v78 proofs
  0.05-2.3s, 0 invalid. Solo suite times 4.89-5.05s under contention.
- CF estimate: 885.177 + ~1.3 (suite +0.9 x25/17) + B&B small-test upside
  (sparse +0.34/12 measured by B&B child) => ~887-891. Top-20 (908.2) still
  needs a further structural idea; leaders' edge is a leaner/faster core.
- Files: your_files/multi_agent_routing_cpp_v78.cpp (readable),
  _v78_submit.txt/.cpp (61,000 chars), _v78.zip.

## Lean core build (10 Dec 2026) — v79..v85

Base v78 (CF 884.541; counting v60 885.177). Profile (v78, solo): tabu only
~12-13k iters/run; ins 23-30M (full-refresh every 60 iters dominates), swap
19-22M, seg 6-9M. Segment DP allocated 2^L*L doubles per window call.

- v79 speed pack: full_refresh 60->160; swap-feasible range filter +
  candidate dedup in try_swap_x; preds/succs dirty-marking in swap/seg
  branches; segment_dp static float buffers (no per-call alloc, float DP,
  3 relinearisation rounds kept). vs v78: +1.25/+0.13/-0.58 (mean +0.27,
  noise-level; ins 30M->9M, swap 19M->3M).
- v80 + blend constructions (basin S2 build_blend, family weights) + full
  multi-basin racing screen (<=0.5s): vs v79 +0.38/-0.62/-1.79 (mean -0.68)
  REJECT racing as built (v78 already had alt-burst; screen eats main time).
- v81 = v80 + Smith window re-sort (40-80, Kahn+ratio, exact accept;
  C-family every 3rd cycle + polish) + seg L17/18 every cycle + final
  validity guard (bb_validate before print, repair fallback).
- v82 = v81 with racing replaced by light top-2 screen (<=0.3s): vs v79
  -0.04/-0.11/-0.21 (neutral; tails better).
- v83 TABU-DOMINANT rebalance: tabu slice 0.6->1.1s (N>150), adaptive
  extension +0.6s when slice improves best; SA only N<=150; LNS 3->1
  rounds/cycle; crossover 2->1. vs v82: +2.27/+1.69/+1.86 (mean +1.94).
  The cycle was ~1.5-2s with tabu getting ~1.2s total; giving tabu the
  majority is the Zazmuz-direction lever that actually pays.
- v84: tabu 1.5s + extension 0.9s, diversify threshold 150->300, relink
  every 2nd cycle. vs v83: -0.27/+1.43/+0.27 (mean +0.48).
- v85: deadline granularity — seg_deadline_g checked inside segment_dp /
  pareto mask loops (G500 solo wall was 5.42s: L18 window overshoot);
  rescan local window +-10->+-6. vs v84: +2.17/+0.34/+0.31 (mean +0.94),
  tails 8.31->5.39 max under load.
- v86 (swap-scan gating + bigger seg budgets): -1.64/+0.21/-2.15 REJECT.
- Direct re-baseline v85 vs v60 (3 reps): +3.70/+5.06/+2.64 (mean +3.80
  suite). Solo walls 4.93-5.09s. Gates OK (samples 14.07149/0.18363,
  N=8 brute exact); all suite outputs valid.
- Packaging: segment_dp_pareto removed for size (paired neutral
  -0.08/+0.33); minify3 -> 62,247 chars, -std=c++23 OK.
  Files: your_files/multi_agent_routing_cpp_v85.cpp (readable),
  _v85_submit.txt/.cpp (62,247), _v85.zip.
- Honest CF estimate: 885.177 + 3.80*25/17 ~= +5.6 -> ~889-892 (B&B
  small-test upside may add ~+1). Still short of 900/908: the remaining
  gap needs another structural idea (tabu iters still only 2-6k/run at
  N=500; per-iter cost dominated by dirty rescans). Next levers: cheaper
  per-iteration tabu (incremental best-move heap instead of rescans),
  ejection-chain share increase inside tabu cycles, LNS q tuned per family.

## Basin-instability detector (Task C, 10 Dec 2026)
- 44 local instances (8 stock families + 8 knob contrasts), v78 x5 +
  2 seed variants x2 each; all outputs valid. Report: basinC_report.md,
  data: basinC_data.csv.
- Top predictor of run-to-run basin instability: tightened positional
  freedom mean(late-early)/N (Spearman +0.72 vs spread, +0.69 vs
  cross-seed basin spread). Narrow intervals / dense precedence ->
  spread exactly 0. Instability grows with N in every family; regret
  concentrates at N>=300.
- Detector (parse-time, v78 already computes early/late + budget_ratio):
  race if N>=150 & widthT>=0.27 & widthN>=0.45 & !(bratio<5 & Rmean>0.75);
  cheap burst-only tier at widthT>=0.19. In-sample P=0.85 R=0.96,
  LOFO P~0.70 R~0.83; flagged set holds 95% of recoverable regret.
- Steal cost of 0.5s screen measured ~0.00-0.08/test (search saturates
  at 4.2s vs 4.7s). CF-calibrated value of targeted racing: +0.7 to
  +1.3 over 25 tests (tests 10/23/15/19 families). Advice: gate the
  screen on the detector, diversify constructions along the
  cost<->adjacency axis, keep runner-up for a mid-run burst; v82's
  untargeted top-2 screen neutrality is consistent with this.

## BasinA worker (2026-12-10) — multi-basin racing + construction quality on v78 base

Deliverable: `your_files/multi_agent_routing_cpp_basinA.cpp` (report: `~/workspace/basinA_report.md`). Components: z-normalised Smith-blend constructions (fam1 [1.2,0.4,1.4,1.0], fam2 [0.1,2.0,0.1,0.5], mixed [0.8,0.9,0.8,0.9] + noisy) with exact marginal cost, pin=0/O=0 degenerate fix (cost-neutral, edge-placed), and a chain guard (EDF on effective deadline late-need; without it blends dead-end on loose500/C500/C150); regret-2 NEH insertion, completion-anchored (partial P + feasible completion C, slot feasible iff C-move keeps C feasible; anytime, cap 0.30s) — present 20/21 harness tests, often best raw; race-lite screen (top-3 raw basins, VND-only 0.09s each = 0.27s total) + second-basin burst at stagnation/t>=2.2 (0.25s VND+segdp). 2-step lookahead implemented but ablated negative (-0.49 mean, G-subset) — off by default.

Results (paired vs v78, jobs=2, AB/BA, gates pass, 0 invalid): full 0.5s racing REJECT (mean -0.98 over 3 reps: -3.294/-0.368/+0.736 — screen time steals main-loop value). Race-lite KEEP: +2.198/+3.464/+2.268, mean +2.64 full suite; solo sequential confirm +2.329. Ablations (8-test subset): constructions+NEH with v78 front-end +2.70 mean (constructions carry most gain); NEH +0.97; burst +0.54 (weak/noisy, keep). Screen quality (harness, 21 tests, final = 1.5s VND+segdp per basin): screen pick = winner 11/21 final run (pooled 33/63 across 3 runs) vs raw pick 7/21 (17/63); mean regret vs oracle 0.131 pts (pooled ~0.17) vs raw-pick 0.255; mean Spearman(screen,final) 0.471. Screen halves pick regret but absolute regret is small (basins converge) — hence cheap screen only. Size: minified 68,672 vs v78 61,000 (+7,672; 3,137 over CF limit — strip harness/ablation/look2 blocks ~-1.8k, rest from identifier shortening; NEH is largest block if forced). Expected transfer ~+3-4 prelim pts if algorithmic gain holds. Nothing submitted to CF.

## Basin B: Smith window re-sort + cross-exchange (10 Dec 2026, Task B)

Operator on v78 copy (`your_files/multi_agent_routing_cpp_basinB.cpp`, report
`~/workspace/basinB_report.md`): large-window (40-120) Smith re-sort with DFS
feasibility repair (intra-window precedence + tightened early/late bounds +
effective-deadline urgency + Hall forward checks; repair failure 0), three
candidates per window (blend greedy = exact-marginal pair cost + Smith
correction + adjacency/best-out lookahead; pure Smith; bond-block preserving
high-S edges), exact span delta (i128 cost + boundary/internal G/E), staged
polish (span relocate/swap, then lean L12 DP within 0.012), accept on exact
dF via existing d_obj/lambda_pen semantics. Cross-exchange: Smith-inverted
subsets (k=3-8) between two windows with cross-precedence feasibility checks.
Sweep ranks windows by Smith excess (skip <0.003). Enabled family1 or
cost/B>0.7, N>=60 (verified 0 calls / inert on loose/G/E tests).

Mechanism: candidate raw dF med -0.023..-0.044, dCost/B med -0.0013..-0.0058;
accepts 12-36% of SR calls, per-accept dCost/B ~-0.007, dF +0.001..+0.005
(C150: 17/47 accepts, sum_dF +0.0838; C500 best cost/B 0.8945->0.8802).
Pure Smith alone: dCost/B -0.008..-0.011 but dF -0.12 (G destruction);
polish recovers G, keeps ~half the cost gain. Frontier math: full Smith
order loses ~0.30 F in G + ~0.39 in E for ~0.37 cost gain, so gains are
second-order. Cost: repair ~0.3ms CPU, full call 6-19ms CPU (N=500).

Paired vs v78 (gates OK every run, 0 invalid): C-subset means by hook:
VND-only +0.83/+0.01/+0.25 across runs (only hook ever positive);
periodic-only -0.18, polish-only -0.06, kick -0.40, VND+periodic -0.95..+0.26.
Final config (VND-only, CW1.25/LAM1): C-subset -0.32 (jobs2), -0.58 (jobs1
solo); full suite -1.92/-6.43/+1.24 (rep2 contention-hit; operator-off
loose500 swung -3.07 that rep = noise floor). Verdict: mechanism validated,
net neutral on v78 (gains ~ displacement); integrate into lean core at VND
hook only (after relocate, slice min(0.04,0.3*rem), 4 SR+1 XG/round), reuse
core DP for polish, drop bond candidate first if size-constrained, re-bench
there. Size: readable +41,899 chars; crude-minified +24,272 — submit build
needs slimming (strip env/trace/stats, share DP). Nothing submitted to CF.

## Neighbourhood wave (10 Dec 2026, on v85 = CF 888.592)
Four prototypes vs v85 (bench_cpp_par jobs=2; subset screen 8 tests x2 reps, full 17-test x3 for the leader):
- Deep ejection (depth5/branch4/nodes900 + worst-edge roots + ejection inside tabu cycles): aggressive -1.07/-1.31 REJECT; tuned (0.03s/25 roots) +0.08/-0.15; N<=150-gated -0.41/+0.61. All noise or worse; tightb/C lose. REJECT.
- Elite-elite bidirectional path relinking (max-distance partner, both directions, best-intermediate polish): -1.00/+0.32 subset. tightb500 -1.54/-0.73 both reps. REJECT.
- Cycle-level UCB1 AOS (bandit over {LNS, crossover, relink, ejection, segDP} replacing fixed even/odd schedule; reward = best_val gain/sec): subset +0.11/+1.44; FULL 17-test x3 reps: +0.675/-1.156/+0.889, mean +0.14 — within noise (+-1.3). C=0.2 variant subset +0.42/-0.25. Closest to positive but NOT a proven beat.
- Edge-loss LNS op9 (worst-edge cluster destroy in true objective units + regret repair): subset -0.66/+0.05. Neutral. REJECT.
- Stack AOS+op9: subset +0.77/-0.54. Noise.
Verdict: none of the four neighbourhood ideas beats v85 beyond noise. Best modified source kept for reference: nb_wave/v85_aos.cpp (= your_files/multi_agent_routing_cpp_v86_nb.cpp). The remaining gap to 908/920 is not in these neighbourhoods; per log's own analysis it needs cheaper per-iteration tabu (incremental best-move heap) or stronger exact windows.

## Exact/B&B track — v79bb (10 Dec 2026, exact-track subagent)

- Rewrote v78 B&B: N≤64 (uint64 masks), iterative DFS with persistent stack
  (Phase B resumes Phase A with warm memo/cache), two-tier bound-dominance,
  outgoing bound + outgoing subtour (gated k<6), window-forced pairs in cost
  LB (late'_a < early'_b), triples gated k<12, sparse/large-N root-gap cap
  (0.6s/0.45s improver mode), CPU-time two-stage hopeless abort.
- Dual-ascent assignment bounds implemented then REJECTED by ablation: root
  UB identical with/without dual on 8/8 instances, ~2x node cost. Root UB
  gains over v78 come from outgoing + triples + window pairs.
- Frontier (bench6, contended): N=35 8/8, N=40 5/8 (7/8 with 4.6s Phase A,
  but −1.7 score), N=48 2/8 (dense/narrow root proofs), N=60 2/8 (v78: 0).
  Solo proof times beat v78 (C35 1.53 vs 2.41s; risky40 0.61 vs 1.81s;
  tightb35 0.14 vs 1.08s). Sparse: 0/24 proofs both; B&B score-neutral
  after cap (was −2.83 before).
- Paired (bench6): main v79 2082.733 vs v78 2082.767 vs heur-only 2082.417;
  sparse v79 1885.364 vs v78 1885.157. 0 invalid everywhere.
- Window exact DP L=20–24 (bound-dominance frontier): NEGATIVE. 0 window
  improvements over segment DP L=16–18 on 25 medium/large tests; ~90k
  states / 0.2–1.0s per window vs ~1–3ms segment DP. Do not integrate;
  code env-gated in window_dp_block.cpp.
- Validation: bound admissibility vs subset-DP brute on 80 instances
  (0 violations, completed⇒exact); stress 122 instances 0 invalid.
- Deliverables: your_files/bb79_component.cpp (slim B&B block, 18,137
  minified chars), your_files/multi_agent_routing_cpp_v79bb.cpp (full),
  your_files/multi_agent_routing_cpp_v79bb_slim.cpp, bb79_report.md.
  Full slim solver minifies to 70,225 — lean-core base must budget ~18.1k
  for B&B. Nothing submitted.

## Basin-quality + C-family track final (2026-12-10, parallel track)
Recommended stack: basin_final = v78 + Smith-blend constructions (chain guard, degenerate fix, exact marginal) + anchored regret-2 NEH (0.30s) + race-lite screen (top-3, VND-only 0.27s; 0.36s detector-strong) + second-basin burst + Task-C detector budget tiers. Paired (17 tests, AB/BA): basinA-v78 pooled +1.5 suite over 10 reps (worker +2.64 par3/+2.33 solo; reruns +1.07 par3/+0.78 j1); ABC2 (tiered, smith off) -v78 +0.97 j1, -v60 -1.71 j1 (v60 locally stronger; CF gap was +0.64 v60). Full 0.5s screen REJECT (-0.98); screen halves pick regret (0.13-0.17 vs 0.26 pts/test, pick=winner 52% vs 27%). Hard detector gating cost ~0.5 (elite-seeding loss) -> detector tiers budgets instead. Smith re-sort: mechanism validated (C500 cost/B 0.8945->0.8802, LB 0.515; C150 17/47 accepts +0.084F) but net -0.41 on v78 -> VND-hook only, re-bench in lean core; component in smith_component_slim.txt (+10,099 minified). Detector: widthT=mean(late-early)/N rho +0.72; race=N>=150 & widthT>=0.27 & widthN>=0.45 & !(bratio<5 & Rmean>0.75); LOFO P0.70/R0.83; CF value +0.7-1.3. Sizes (minified): basin_final 68,205 (2,670 over CF limit; -NEH 65,147 fits; NEH +3,058). 0 invalid outputs everywhere; gates pass. Full report: basin_track_report.md.

## Integration push (10 Dec 2026) — v87heap -> v88
Chain: v85 (CF 888.592) -> v86diag (+1.08 suite, 6 reps) -> v87heap (+0.35) -> v88.
Step 1 schedule grid on v87heap (8-test subset, 2 reps): A tabu-long (slice 2.3/ext 1.3) +0.81/+1.24; B diversify (short tabu + N>150 restarts + kick 0.45) +1.03/+0.38; C segDP-heavy -0.25/+0.44; D tabu-extreme 2.8 +1.09/+0.59; AB hybrid +0.35/+0.87. Winner A. Full-suite A vs v87heap: +0.64/+1.17/-0.80 (mean +0.34).
Step 2 cost-aware segment DP: true Pareto DP (K=5 frontier over adjacency/cost, penalty-kink final pick) REJECTED as built — ~60-120ms/window, 1-2 windows per 0.12s budget, cost subset -0.18/-0.72. Replaced with multi-scalarisation DP (scalar DP under wc multipliers {1, 1+pen/2, 1+pen}, exact accept, windows ranked by Smith cost excess, L=17): E2 vs A cost subset +0.12/+0.26/+0.00; E3 (budget 0.22, 32 windows, polish hook, family0 ratio>0.55 gate) vs A: +0.74/+0.61/-0.01 (mean +0.44). Window-internal cost reordering is nearly exhausted — feasibility binds the remaining cost gap, per diag.
Step 3 stack confirmations (full 17-test, jobs=2): E3 vs v87heap +0.18/+0.09 (reps 2-3); E3 vs v85 6 reps: +0.52/+0.54/-1.32/+0.06/+1.58/+0.99 -> mean +0.39, 5/6 positive. A vs v85: +0.31/-0.05/-0.14 (mean +0.04). All deltas inside the ±1.3 paired-noise band individually; the chain's small gains do not compound measurably.
Packaging: v87heap minifies to 74,098 (over CF limit). v88 submit build cuts: tabu_search_scan removed (heap for all N), ROUTING_STATS stripped, sa_phase removed (tabu slice instead), type macros, ejection_sweep/eject_dfs removed. Packaged vs E3 full: -0.45/-0.06/+0.57 (mean +0.02, neutral). Submit build 65,373 chars (split lines, no mega-lines), -std=c++23 compile OK, gates OK (samples 14.07149/0.18363, N=8 brute), max runtime 4.91s under contention (deadlines unchanged 4.70/4.88).
Files: your_files/multi_agent_routing_cpp_v88.cpp (readable packaged), _v88_submit.txt (65,373 chars). Work dir ~/workspace/int_v88/.
Honest CF estimate: 888.592 + ~0.4 suite x25/17 ≈ +0.6 (range -1..+2) -> ~889-891. This is a variance-level improvement, not a proven beat; v85's 888.592 remains the counting best until v88 is submitted and beats it. 920+ still needs a structural lever beyond schedule/DP tuning (cost-feasibility interaction is the binding constraint).

## Fresh-eyes research-lever track (10 Dec 2026) — v88fresh
Base v87pack (CF 888.465; counting v85 888.592). Report: fresh920/fresh920_report.md.
- Exact Pareto window DP (true log, w16-18): v1 mean -0.24 + 8.72s spike REJECT; v2 (cap 14/10, mask deadline checks, L16 polish) +0.441/+1.723/+0.465 mean +0.88 vs v87pack. Linearised DP already captured most window value.
- Sidney blocks (Dinkelbach max-closure ideals + construction + block-clamped targets): -0.186/+0.588/-0.439 mean -0.01 NEUTRAL (tight +0.03..0.10, loose300 -0.34). Blocks dropped for size; precedence-forced pairwise LB tau=LB_prec/B kept for calibration.
- Auto-calibration (construction-swing shares -> generated WSETS, lambda from tau, slice/segL from shares/width): +0.726/+0.854/+2.106 mean +1.23 vs Sidney variant. Largest lever.
- Exact tabu re-ranking by d_obj added in final (v87 already had log1p d_obj + per-iter alpha refresh).
- Final v88fresh vs v85 confirm: +1.286/+0.875/-0.896 mean +0.42 (pooled stack evidence +0.5..0.9). Per-test: G150 +0.27, loose300 +0.24, E500 +0.18; G500 -0.27, C500 -0.09. Cost gap on tight tests barely moved.
- Packaging: minified 62,916 chars (minify3 reserved patched for jn/yn rename collision); submit txt 63,084 with <=390-char lines; -std=c++23 OK; gates pass. Files: your_files/multi_agent_routing_cpp_v88fresh.cpp + _submit.txt.
- Expected CF ~889-890 (+0.7..1.3). NOT 920+: remaining gap is structural cost-feasibility on tight tests.

## Speed/throughput track (10 Dec 2026) — v89
Profile (v88): rescan_r 20.8%, seg_delta 14.5%, cost_dp_sweep 13.9%, swap_delta 12.7%, ins_delta_r 8.1%.
Optimizations: swap/seg feasibility -> range-membership (half loops, no pos mutation); block-minima window slack (BSZ16) for jumped-block checks; int64 dcost under strengthened bound; do_swap masks only at a,b; fused do_insert; tabu std::function->lambdas, stack gathered/deferred, bucket pool lists, top-list CSR; tabu-filtered swap scan cache (scan_swap was 3.99M calls from tabu-blocked pop churn); segment DP edge-matrix + gen stamps (kills 2.2M-float fill/call); SRt transposed edge matrix; penalty memo in approx_dv/d_obj.
Time spend: DEADLINE 4.72/POLISH 4.90; polish restart-fill (perturb+tabu+vnd+segDP until POLISH_END) for early-converging tests (CF #6/#12/#16/#24 finished 2.6-3.1s); N<=150 tabu slice 0.65/ext 0.4.
Size: full v89 minified 70,871 -> cut oropt_cand_sweep, swap_cand_sweep, segx, dead beam code -> submit 64,606 chars (64,757 CRLF-adj), lines<=500, compile+gates OK.
Measurements: tabu IPS median ratios 1.09-1.21x (5 alternating reps, contended machine; below 1.5x target). Paired 17-test fitted v89 vs v88: +0.599/-0.367/+0.098 (mean +0.11, noise). Full (oversize) v89: +0.54/+1.44 reps 2-3. Verdict: throughput is not the binding constraint; search saturated. Expected CF ~889-890. Files: your_files/multi_agent_routing_cpp_v89.cpp + _v89_submit.txt; report speed_track_report.md; work dir speed_track/.

## Construction track (10 Dec 2026) — v89
Base v88 (CF 888.79). Anchored NEH front-end: neh_smith (Smith prio, exact-delta slots), regret-2 NEH (pruned slots), Sidney-lite Smith blocks (EDF-on-effective-deadlines emit), neh_block, iterated neh2, post-screen neh_polish (family1), NEH restart mode; pool 7->11, screen top-3x0.09s VND. Constructions: raw cost/B on tight tests 0.95 (NEH) / 0.87-0.90 (blocks) vs blends 0.98-0.99; NEH takes 2/3 screen slots on tight tests. BUT finals barely move: final cost/B v88 vs v89a identical (tightb500 0.8810/0.8803) — v88 search saturates to same finals; construction quality is NOT the binding constraint on this base. Paired vs v88: v89a -0.08, v89b +0.12, packaged v89f +0.68/-0.17 (pooled ~+0.3, noise band). Expected CF ~889-890. Size: 72,813 -> 62,665 minified via neutral cuts (smith_resort, cost_dp, crossover, path_relink, seg_reloc, B&B bounds-memo, NEH slim, neh_adj). MEMORY: segment_dp buffers were sized L=20 (108MB) though max caller L=18; capped to 18 -> peak RSS 117.6MB -> 34.0MB local (CF reported 221MB for v88; another v89-track build zeroed at 256MB on CF — cap buffers in ALL v88-lineage builds). Files: your_files/multi_agent_routing_cpp_v89.cpp, _v89_submit.txt (62,665); report ~/workspace/constr_v89/construction_track_report.md.

## Structural cost-gap track (10 Dec 2026) — v90
Base switched mid-track: v88fresh CF 885.349 (local gains did not transfer) -> v88 (CF 888.79) as base. CF protocol: 8 weak tests (<30 pts) sum 225.66; +15% there = 922.6.
- Part 1 cost-inversion ejection chains: REJECT. Tight subset -1.00 mean, full -0.34; cost/B unmoved (|d|<=0.005 vs 0.28-0.40 gap). Chains complete 30-45% of seeds but average -0.003..-0.005 F, net cost saving ~0.0000-0.0006 B — ejecting blockers costs what the inversion saves. Feasibility binds at chain level too.
- Part 2 basin front-end on v88: locally neutral (final config -0.42, pooled ~-0.03). Constructions improved (raw blend cost/B 0.99->0.92 tightb500) but finals saturate identically (tightb500 final cost/B 0.8841 vs 0.8841). Burst: 0 best-improvements in 7 firings. Only blend upgrades (chain guard, degenerate fix, exact marginal) stacked as robustness insurance; NEH/screen/burst skipped (size +4,817, no mechanism gain on finals).
- Part 3 bb79 B&B into v88: INTEGRATED. Size 59,843 minified (old B&B 8,327 -> new slim 8,070 after ablation cuts + packaging macros). Proofs 60/84 vs 56/84 small-N screen; N=60: 0->4 proofs, +0.851 unproven; rootUB lower everywhere; 0 admissibility violations.
- Memory: segment_dp buffers capped L=20 -> L=18 (no caller >18): local peak RSS 117.6MB -> 34MB (readable), submit build 44.6MB. v89 died at CF 256MB limit; v90 has huge margin.
- v90 = v88 + bb79 B&B + blend upgrades + L18 cap. Paired vs v88 (17-test x3): -0.020/-0.025/-0.687 (mean -0.24, noise); cost/B identical on tight tests; tightb20 runtime 0.40->0.10s (faster proof). Submit build 60,503 chars, lines <=500, compile+gates OK.
- Honest bottom line: cost gap did NOT move (tightb500 cost/B 0.878->0.882, C500 0.865->0.865 vs LB 0.50-0.52). Three independent mechanisms (chains, constructions, windows) all saturate at cost/B ~0.88: the binding constraint is which items precedence/intervals force late, i.e. basin-level structure, not move availability. 920+ needs a lever that changes forced-late structure (precedence-aware block re-optimisation / Sidney-block search over block orders), not more neighbourhoods. v90 is a safe, memory-fixed, exactness-improved submission expected ~888-890, not a 920 jump.

## Sidney-block sequencing track (10 Dec 2026) — v91
Base v90. Sidney decomposition (Dinkelbach + max-closure Dinic, w=pin/p=O): 131-186 blocks on tight tests (many singletons, few large 53-127). Mechanisms tested, all exact-evaluated: (1) unit relocate — dead, bystander window shifts empty the gap ranges; (2) equal-size unit swap — 169-978 feasible/phase, best delta -0.0025..-0.0038 (incumbent is block-locally optimal); (3) swap + alternating exact DPs (unit Pareto DP + segment assignment DP with bystander prefix-cost accounting, verified exact vs full_eval) — near misses do not tip; (4) Sidney construction + block-order hill-climb — raw order window-infeasible (viol 9.5k-15.8k, raw cost/B 0.87-0.90), climb stalls ~6k; (5) block-level tabu (worsening swaps, tabu on (unit,segment)) + item recovery (segment DP + VND-lite) — 100-365 iters/phase, 2.6s long probe (269 iters) reaches 17.005 vs incumbent-path 17.02; blocks contiguous in incumbent 0-2/55-74. LB evidence: precedence+window forced-pair LB 0.660/0.684/0.695 (tightb500/C500/tightb500b) vs Smith 0.50-0.52, incumbent 0.88 — headroom exists vs pair LB but it ignores G/E tradeoffs + transitivity. Paired vs v90 (17 tests x3): full v91 -1.309/-1.828/-0.610 (mean -1.25); slim submit build -1.362/+0.160/-1.767 (mean -0.99). cost/B medians v90->v91: tightb500 0.8780->0.8834, C500 0.8639->0.8669, tightb500b 0.8895->0.8925 — DID NOT MOVE. Verdict: forced-late structure is not a separable block-level lever; windows+precedence+adjacency jointly bind and item tabu already prices block structure in. Packaging: 80,822 -> 62,251 minified (cuts: construct search, relocate, seg-assign DP, chains, counters; base: smith_resort, seg_reloc, cand sweeps, cost_dp trio, dead beam structs). Submit 62,379 chars (62,544 CRLF-adj), lines<=500, compile+gates OK, RSS 44.6MB. Files: your_files/multi_agent_routing_cpp_v91.cpp, _v91_submit.txt; report sidney_v91/sidney_report.md. Expected CF ~v90-1..2; safe to submit (prelim best counts), not a top-20 lever; keep v88c/v90-family last for final.

## Penalty-oscillation track (10 Dec 2026, on v89 = CF 888.799)
Report: ~/workspace/osc_v90/oscillation_track_report.md. Deliverables:
multi_agent_routing_cpp_v90.cpp + _v90_submit.txt (62,986 CRLF-adjusted,
lines <=500, -std=c++23 OK, gates pass, RSS <=71MB, L=18 buffer cap kept).
Design: family-1 stagnation-gated oscillation — tabu cost-descent (wC=8/5 by
tau=smith_lb/B, lambda=6) + greedy exchange-rate descent (beta=0.35, G floor
-5% of Q+G) -> ascent from lowcost state at true weights, lambda=0.5/0.7.
Mechanism: descent min cost/B tightb500 0.859-0.876 (wC=14: 0.859) vs final
0.88-0.90 — reachable cost floor ~0.86, Smith LB 0.52 is not achievable;
swing only ~0.03-0.04 CB and WSETS_C already cycles cost weights.
Variants: greedy-first -0.52, tabu-descent carve-out -0.46/+0.21, deep round
-0.18 (7-test subset means) — all REJECT. Stagnation-gated final: subset
-0.29/+0.23/+0.18; full 17-test +0.095/-0.076/+1.341 (mean +0.45, loose-noise
driven; tight tests ~neutral); packaged vs v89 subset -0.02/-0.11/+0.40.
Verdict: oscillation NEUTRAL — safe diversification insurance for final
siblings, expected CF ~888.8+-1.3, not a top-20 lever. Final counts LAST.

## Time-fill multi-restart track (10 Dec 2026) — v91
Base v90 (CF 889.438). Design: main-loop convergence break (no meaningful gain
>0.0015 F for 1.6/1.0/0.6s by N band; main bound 4.70->4.55) -> restart phase
to 4.76s (reseed_rng per restart; ILS-perturb incumbent first, then rotating
Smith/adjacency/cost blend biases + build_order 4/5 + NEH-regret; tabu+VND+DP
polish; productive restart +0.3s extension; slices 0.15/0.35/0.6/0.8s by N).
Measured: restarts improve ~half of N=500 runs but gains 0.0002-0.0032 F
(<=0.11 pts/test); cold restarts cannot reach saturated quality in <=1.3s.
Paired vs v90 (jobs=2, 3 reps): v91a +0.33 mean, v91b (hard main cap 3.6)
+0.02, v91c -0.05, final v91 -0.149/+0.427/-0.056 (mean +0.07, noise).
Variance: per-test range sums v90 3.371 vs v91 3.535 (no reduction).
Verdict: NEUTRAL — restarts converge to same finals; guarantees full-budget
use only. Expected CF ~889-890. Submit build 62,934 CRLF-adjusted chars
(minify3 65,920 -> typedef/macro compression; avoid D/pb name collisions),
gates OK, RSS <=68MB. Files: multi_agent_routing_cpp_v91.cpp,
_v91_submit.txt; report ~/workspace/restart_track_report.md.

## LNS track (v92) — 2026-12-10

LNS interleaved with tabu: destroy 15–42% (segment, random, inversion,
true worst-contribution, Shaw-profile, precedence-chain, IG; tight family
restricted to chain/worst/inversion/segment), partial-sequence regret
repair in batches of 8 with constrained-first ordering, feasibility
lookahead and bounded ejections, segment-DP polish on worst repaired
windows, late-acceptance + SA acceptance. Anchored (NEH-style) repair was
tried first and saturated (subset −0.11, tight negative); partial repair
with batching + SRt transposed matrix + int64 deltas made rounds cheap
(0.1–0.2s repair). Final packaged build vs v90, 17 tests × 3 reps:
**+1.03 mean** (reps +1.083/+1.247/+0.762). Gains concentrated in loose
family (loose500 +0.88, loose300 +0.44, E500 +0.23), driven mostly by E
reduction; tight family neutral/negative (tightb500 −0.07, dense400
−0.24) and cost/B unmoved (0.875→0.895) — LNS does not break the cost
plateau. Pre-packaging build +1.36; packaging (drop osc, block
constructions, anchored fallback, small-q repair, ops 0/1/4/6/8) cost
≈0.3. Submit build 62,518 chars, max line 486, RSS 36MB, gates OK.
Verdict: real but small; below the +5–10 delivery bar. Keep as base for
next track; do not submit unless stacked with a tight-family gain.
Report: ~/workspace/lns_v92/lns_track_report.md. Files:
your_files/multi_agent_routing_cpp_v92.cpp + _v92_submit.txt.

## Stacking track (v93) — 2026-12-10
Base v92 (LNS, +1.03 local vs v90). Three components paired-tested vs v92 (jobs=2):
- E-reduction phase (Pareto window DP + beam + ejection chain): DROP. Full-suite mean -0.17, subset +0.26, 0-2 accepted moves/test — v92 segment_dp+DLB+LNS already at window/relocate/swap E-optimum. Report: stack_v93/ered/.
- ILS-perturb fill (stagnation trigger + LNS-seeded micro-rounds): KEEP. 6 reps mean +0.41 (4/6 pos); ablation: late fill alone -0.87, micro-rounds are the active ingredient. E500 tweak applied (skip micro when family==3 && phase_gain>=0.005). Report: stack_v93/ilsfill/ilsfill_report.md.
- GCHAIN adjacency (block3/chain/eject/segrev/rev, polish-only): KEEP polish-only. +0.288 mean (3/3 reps pos); block3 dominates accepts, others ~0. Report: stack_v93/gchain/gchain_report.md.
Stack v93 = v92 + ILS + GCHAIN(block3 only after packaging cuts). Stack vs v92: jobs=2 reps +0.639/+1.342/+1.105/+1.785 (mean +1.22); solo jobs=1 reps -0.821/+0.124/+1.166/-0.147 (mean +0.08) — solo does NOT confirm the jobs=2 gain; treat stacked delta over v92 as unproven (0..+1). Packaging: 77,528 -> 62,612 chars (cut chain/eject/segrev/rev sweeps, swap/oropt cand sweeps, stats blocks; typedef+macro compression; minify5 = minify4 + tm reserved). Slim vs full stack solo: -0.010/+1.105 (neutral). Gates OK (samples 14.07149/0.18363, N=8 brute x2), RSS 36MB, lines <=480, compile g++ -O2 -std=c++23.
Honest CF expectation: v92-level to +2 over v90's 889.438 => ~890-892. Does NOT meet the +5-10 solid-jump delivery bar; local stacked over v90 ~+1.1..+2.3 (unproven solo). Do not submit as a solid jump; if submitted for variance, v90/v93-best must go LAST (final counts last). Files: your_files/multi_agent_routing_cpp_v93.cpp + _v93_submit.txt (62,612 chars); report stack_v93/stack_report.md.

## 2026-12-10 — Memetic track (v94) verdict: NEUTRAL, do not submit as upgrade
Population layer on v90 (pop ≤32 L-SHADE-reduced, OX + PPX with effective-deadline urgency, NEH completion-anchored repair, DE one-to-one slot selection + pbest parents + archive + SHADE-style operator adaptation). Paired vs v90 (jobs 2, 3 reps): packaged v94 +0.86/−0.27/+0.35, mean +0.31 (noise). Heavy-hook variant −0.93 (children displace tabu time). Tight cost/B unmoved (0.86–0.90); diversity stays 0.4–0.97 (not the bottleneck — child time is). Regret repair fails on crossover children; NEH repair fixed it (0 failures). Submit build: 62,527 chars, lines ≤500, compile-verified, samples optimal, RSS 33.9MB. Files: your_files/multi_agent_routing_cpp_v94.cpp, _v94_submit.txt; report memetic_v94/memetic_track_report.md. v90 stays counting version; v94 only as last-submission seed variant if needed.

## Lean SA engine track (v94sa) — 2026-12-10
Fresh engine from scratch (not a patch): SA with O(1) exact deltas
(relocate/swap/block/reverse; bitset-mask + sqrt-decomposition slack
range-mins for window feasibility; precedence via pred/succ position
bounds), best-of-4 candidate proposals, Ben-Ameur T0 calibration
(chi0=0.65), single cooling bursts + reheating, tabu-lite position
memory, steepest-descent intensifier (lazy heap, candidate lists),
own linearised segment DP (L15) polish, ILS kicks with record-to-record
acceptance (dev 0.003), DE random-key crossover over elite pool,
greedy construction (Smith/blend/adjacency/EDF + deadline-Hall
restriction), exact Pareto subset DP for N<=17. Property tests:
22M+ delta/state checks, 0 fails. Solo N=500: ~11M SA iterations,
3.3-3.7M iters/s, SA time ~3.0s of 4.83s, peak RSS <=24MB.
Paired vs v90 (17 tests x 3 reps, jobs=2): -6.86/-5.34/-6.05 (mean
-6.08, -0.36/test). Vs v93: -8.40/-6.37/-7.90 (mean -7.56). Gap
concentrated at N=500 (C500 -1.1, tightb500b -0.8, loose500 -0.7);
N<=200 at parity. CF-weak validation set (8 tests: tight budget
B=cost*1.001-1.05, M~5000, narrow windows, N=300-500; scores ~28/test
matching CF weak tests #13/#12/#25/#9): SA trails v90 by only
-1.70/-1.76 total (-0.22/test) — closer on CF-like tests than on the
suite, but still behind. Mechanism: SA does NOT break the cost
plateau — CF-weak cost/B SA 0.978-0.993 vs v90 0.946-0.985 (SA higher
on all 8); suite tightb500 cost/B 0.915 vs v90 ~0.88. A/B findings:
full-scan VND, depth-2 ejection, LNS-lite slice, wider acceptance
dev, segL17 all net-negative; record-to-record acceptance + shorter
initial intensification gained ~+2.5 on subset. LNS repair note:
regret order breaks feasibility on tight windows; ascending-original
order with insertion capped at original position is provably
completable (0 aborts after fix) but LNS slice still net-negative on
this engine. Verdict: hypothesis rejected — a leaner SA engine at
11M iterations saturates at the same plateau, slightly below the
tabu/LNS stack. Does NOT meet the +5-10 delivery bar; do not submit
as an upgrade. If ever submitted for variance, v90-family best must
go LAST (final counts last). Files:
your_files/multi_agent_routing_cpp_v94sa.cpp +
_v94sa_submit.txt (58,389 chars, max line 125, compile-verified,
samples optimal, 0 invalid, RSS <=24MB). Work dir: sa_v94/
(cfweak/ test set + cfweak_gen.py, fullbench logs).

## 2026-12-10 — hybrid track v95 (SA infra + steepest tabu + segDP + B&B)

- Built hybrid on v94sa infra: heap tabu on O(1) deltas (27k-37k tabu iters/run, 8.1-10.7k ips — 3-5x v90 iteration count), weighted scalarisation cycling, segment-DP polish (static buffers, in-loop deadline), segx trials, ejection on stagnation, race-lite construction screen, LNS slice, B&B-lite exact N<=48 (30/30 proved optimal vs DP reference).
- Results vs v90 paired: 17-test suite v95 -2.02 mean (3 reps), v95c -2.16; CF-weak set v95c -1.67 total (-0.21/test), cost/B identical to v90 — deficit is G/E quality. Pure SA was -6.08; hybrid closes 2/3 of gap but stays behind v90.
- Variants v95d (tabu-dominant+VND) and v95e (PPX+LNS polish) neutral on subset screens.
- Verdict: iteration rate is not the binding constraint; v90 move quality (ALNS+segDP repair, depth-2 ejection VND, PPX, blend+NEH) still wins. Expected CF ~887-889 — NOT a 900+ candidate, do not submit as upgrade; v90-family must go last (v93 currently last).
- Deliverables: your_files/multi_agent_routing_cpp_v95hybrid.cpp + _submit.txt (56,609 chars, CRLF-adj 56,731, compile+gates verified, RSS<=68MB); report hybrid_v95/hybrid_track_report.md; B&B hybrid_v95/bnb_lite_snippet.cpp.

## CF-weak tuning track (v95tune) — 10 Dec 2026
- Built CF20 validation set (20 tests, ~/workspace/cfweak_tune/cfweak20/): tight scores ~28/test like CF weak tests; v93 vs v90 on CF20 = +0.164 (noise) — reproduces CF transfer failure.
- Raced 18 parameter configs (tabu/LNS/segDP/WSETS/ILS/deadline). Winner c15 (small destroy, segDP-light, tabu-up, DL 4.55, ILS-early): 17-test +1.87 vs v90 (3 reps, all +) but CF20 −0.99 vs v90, −0.28 vs v93. All per-test CF20 means within ±0.24 = noise. Tuning saturated; no robust CF-weak gain exists in parameter space.
- v95tune packaged (62,604 chars, RSS 35.7MB, gates OK) but expected CF ≈888–890, NOT 900+. Do not submit as upgrade; v90 stays counting/last. Future tracks must validate on CF20 tight tests.

## Port track v96 (2026-12-10, subagent) — parity with v90, not 900+
- v90/v93 components ported onto v95 fast infra in 3 validated tracks:
  ALNS (anchored regret repair; partial-sequence repair never completed at
  q=80-160, cut), depth-2/3 ejection chains + Or-opt/segx VND (confirmation
  sweeps 0 keeps, dropped), blend+NEH constructions + PPX (0 direct best
  improvements, diversity only).
- Decisive lever was schedule, not components: v90-style long tabu slices
  (2.3s + adaptive 1.3s extension) + segDP + cost-relocate + ALNS 0.45s +
  VND + stagnation kicks. First merge -1.24/4 tests -> parity.
- Final v96f vs v90: suite 3 reps +0.34/+0.68/-0.52; solo paired +0.005;
  CF-weak -0.21/+0.12/+0.16 (v95 was -1.67). Expected CF 888-891.
  Submit txt 64,566 CRLF-adjusted chars, compile-verified, RSS <=64MB.
- Files: your_files/multi_agent_routing_cpp_v96.cpp + _v96_submit.txt;
  report port_v96/port_track_report.md.

## Forensics track v98 (11 Dec 2026)
- Deficit ledger: proportional model (leader = ours x1.0278, dF +0.0274/test) fits version movement; deficit broad, weak-cluster share only 5.5/24.7. CF20 component attribution: tight cost share 0.56-0.65, G-heavy cost+G split, loose balanced.
- Time-value: v90 deadlines 3.5s vs 4.75s on CF20 tight = +0.68/10 tests mean. Extra time is NOT most of the gap; quality/second is. CF protocol early finishes are judge CPU-time accounting (local v90 runs 4.91s).
- Modules: crit-segment CUT (ablation -0.89, 0 accepts); window-slack keep (+0.40); SGS decoder keep (+0.46); cluster keep in source (+0.19/3 G tests), cut in packaging; HH learning vs uniform +0.08.
- v98final source CF20 +0.61 mean vs v96 (3 reps); packaged submit -0.57 CF20, suite parity (-0.09/+0.12). ASan/UBSan 26 stress clean; RSS 34MB; submit 62,305 chars maxline 469; samples/brute exact.
- Files: your_files/multi_agent_routing_cpp_v98.cpp, _v98_submit.txt; report forensics_v98/forensics_report.md.

## Beam + scorer track (v99) — 11 Dec 2026
- Scorer verification: independent Decimal scorer matches samples + replica (1.4e-14, 112 pairs). CRITICAL bug: FastIn::nextScaled desynced on >=5-decimal inputs (v96 invalid on probe); fixed in v99 (consume all digits, round half-up). Official problem-a-local_scorer.zip confirmed in contest materials but not downloadable by fetch tools (codeforces.com blocked) — parent/Praveen to fetch via live browser, then re-run beam_v98/scorer_verify.py.
- Beam construction (v96 base): raw competitive on tight/C/E, weak loose/G; finals CF20 -2.26 (0.7s budget) / -0.46 gated vs v96. Construction not binding; beam excluded from submit, kept in beam_v98/v98beam.cpp.
- Protocol root cause: v90 early exits are B&B proofs (bb79 N<=48); v96 bnb_lite fails those proofs. v99 = v90 + parser fix + B&B extended to N<=64 (caught/fixed [50]-array overflow false proofs; brute16 32/32, brute20 24/24, 25 proof exits match independent solver) + polish fill to 4.88s (CF20 +0.58 vs v90, +0.44 vs v96; suite parity). Osc/cost_descent cut for size (neutral).
- v99 submit: your_files/multi_agent_routing_cpp_v99_submit.txt (62,667 chars, 156 lines, compile-verified, samples exact, stress 42/42, RSS 34MB). Expected CF 889-892 — not 900+, but safest last-submission candidate (v96 currently last at 888.085 with parser risk). Report: beam_v98/beam_track_report.md.

## v98 exact mid-N track (2026-12-11)

- BnbMid replaces B&B-lite for N=49..160: joint G/E assignment-dual bound (Hungarian on W'=1e6*S-2(Q+G0)*R, concavity-linearised), pairwise cost LB1, stage-2 positional+Abel cost LB (gated), edge-finding window tightening, dominance memo (Pareto frontiers on placed-set+last), child pre-bounds + child-bound candidate ordering.
- Schedule proof-or-full-budget: N49-80 break 1.30/B&B 4.55; N81-150 break 2.20/B&B 4.00; N151-160 break 2.60/B&B 4.35; polish to ~4.90; N>160 unchanged v96.
- Proofs (production schedule): tight/loose/G/E N<=60 (ct60 124k nodes ~2.7s B&B), dense<=100, narrow60. Stall: tight N>=70 unproved (ct70 664k nodes/25s diag unproved); failing bound = joint G/E assignment (subtour looseness; cost LB nearly tight at mid-N, gapC~0.03 of F gap 0.09-0.12).
- Paired deltas vs v96 (3 reps): suite -0.515, CF20 +0.096, cfmid +0.045, mid -0.821 — all noise-level; heuristic incumbent already optimal on local mid-N generators (B&B imp=0 in benches). Value = proof certificates + incumbent insurance on CF mid-N tests where v96 exits early by schedule (#14/#11/#12 class).
- Ablations: joint bound -41% nodes; memo + pre-bound essential; conflict penalties, per-position bounds, separate S/R assignment bounds CUT (superseded); stage2 kept (prunes N>=100), gate 0.08.
- Validation: brute 44/44 exact; samples optimal; ASan/UBSan fuzz 0/110; 7 review bugs fixed (incl. Abel sweep-direction soundness bug caught pre-delivery).
- Submit: multi_agent_routing_cpp_v98_submit.txt 62,989 chars (CRLF-adj 63,229), 241 lines, maxline 480, compile-verified, RSS <=49MB. Source: multi_agent_routing_cpp_v98.cpp. Report: ~/workspace/exactmid_v98/exactmid_track_report.md.
- Submission guidance: likely-neutral probe; does not close top-50 gap (lives in N=500 cost plateau). Counting best v90 889.438; current LAST submission v96 888.085 — best version must go last before ~22 Dec.

## v98 dual-guided track (11 Dec 2026) — NEGATIVE, parity shipped
- Lagrangian precedence duals: LB_lag 0.879–0.917 (mean 0.898) vs Smith 0.483–0.564, incumbent 0.9742 → true cost floor ≥0.90·B on CF20-tight; remaining headroom ≈0.076·B.
- Guidance (constructions, op8, sweep, GLS, Hall) all failed paired ablation; sweep hit rate 0.5–2.2%; GLS precedence-blocked; Hall inert (0 tightenings).
- Oracle (exact DP, N=28–44): dual targets near-optimal (mean |Δpos| 0.45–0.73) yet guidance adds nothing — fault is search redundancy + G/E-vs-cost trade, not the bound.
- Full-budget fill: reallocating main-loop time to fill cycles loses (tabu fill −0.82, dual fill −1.81, CF20 tight paired); v96 schedule already saturates budget locally. Shipped: leftover-only dual fill cycles to 4.85s (insurance for CF early-exit tests).
- Final v98dual: paired vs v96 CF20-tight +0.10 mean (3 reps); submit 62,853 chars/162 lines, gates+stress pass, RSS 34.1MB. Files: your_files/multi_agent_routing_cpp_v98dual.cpp + _submit.txt; report dual_v98/v98_report.md. Does NOT meet +5–10 delivery bar; keep v90/v96-family last unless beaten.

## 11 Dec 2026 — v101 subtour-elimination exact track (subagent)

- Subtour penalties (entering-rc): sound after fixing enter+exit double-count caught by brute force; measured penF~0 (tight entering edges exist) → worthless here.
- Assignment-B&B subtour branching: root gap 0.0924→0.0852 after 3000 solves → removed as ineffective.
- Lagrangian cost LB: root strong (0.982 of exact min cost), node-level neutral (pairwise LB dominates at mid-N); 2 soundness bugs caught+fixed (missing -Σw''·O term). Cut from packaged build for size; prices remain a candidate for N=500 heuristic guidance (CP track).
- Best-first B&B (N 61-160) + dual propagation (window-restricted re-solve at pos≤8): certified gap closure at abort (ct70 0.092→0.027, ct80 0.116→0.043); proofs preserved N≤60 tight (ct60 124k nodes solo); NO proofs at tight N≥70 — frontier too large (565k expansions/10s extended test unproved).
- Feasibility fallback (effLo/effHi DFS): fuzz 0/110 (v100 6/110 tinyB window violations) — final-test validity robustness.
- Paired vs v100: source cfmid −0.072; packaged CF20 +0.215, cfmid −0.053, suite −1.30 (jobs=4 noise). Parity.
- Submit: 62,999 chars, compile-verified, RSS 65MB, brute 0/44, official scorer valid.
- Expected CF 888-892: below the +5-10 delivery bar; v100 stays safest last submission on score grounds.
- Report: ~/workspace/subtour_v101/subtour_track_report.md; source your_files/multi_agent_routing_cpp_v101.cpp; submit your_files/multi_agent_routing_cpp_v101_submit.txt.

## 11 Dec 2026 — v103 G/E quality track (subagent)
- Decomposition (CF20, v100 outputs): needed for x1.0278 at n=500 = dG +1800 or dE -13.7 or dcost/B -0.027. Assignment-relaxation headrooms x1.12-1.30 are subtour/window fiction.
- Feasible probes: exhaustive relocate/or-opt/swap under cost caps = 0 accepts (tight); LNS strict-cap 1.3-2.4M iters = 0; G-only LNS max +185 G (needed 1863) at +8 E cost; E-only <= -1.5 E. Move-based G/E frontier exhausted.
- Exact segment DP (W18, 15 scalarisations, strict cap, 120s): x1.0081-1.0089 at equal cost on t500a/t500c/g500a/e500a (+177..319 G, -2.1..2.9 E). Real headroom ~0.5-0.9%; v100's segment_dp misses it (single scalarisation, starved 0.08-0.15s slices, mid-DP aborts).
- v103 = v100 + ge_segdp_phase (6 lambdas, ranked windows, true-score acceptance, segDP-dominant final phase, DEADLINE 3.55; fx HH phase removed for size). Paired vs v100: CF20 -0.232 (3 reps jobs=1), suite17 +0.12 mean (3 reps) — parity. Probe ceiling needs 15-120s segDP; 5s limit funds ~1.3s, displacement cancels gain.
- Validation: gates OK; ASan fuzz 51/53 pass (2 B=0 degenerates, official scorer valid); packaged 59,935 chars/264 lines/maxline 480, RSS 58.7MB, official-scorer verified.
- Verdict: G/E capturable headroom <1%; with cost floor settled (v102), campaign score search CLOSED. Keep v100 last (888.874); counting best v90 889.438. Expected v103 CF 888-892 if submitted.
- Files: your_files/multi_agent_routing_cpp_v103.cpp + _submit.txt + _report.md; work dir ge_v103/.

## 11 Dec 2026 — v104 profile beam / decision-diagram track (subagent)

- Profile width (tightened): CF20 tight N=500 Wmax 30-55 (t500e 74), median active 23-55; suite17 mostly 85-284 (beam gated off). W<<n/3 so profile-state merging works; W>25 rules out exact DP.
- Profile beam (state = placed mask over elo-rank space + last; Pareto<=4/key; gfac-strengthened pairwise cost LB; deadline-Hall checks; top-64 successor filter): raw construction only -0.5..-1.7/test below v100 final at width 4000 (71s), cost/B 0.949-0.979 consistently below v100 finals 0.956-0.987. Strongest construction in campaign.
- Integrated (front-end beam costW1.35 + alts + BS polish 5-scalarisation segDP + incumbent-guided restart beam): parity with v100 on CF20 (+1.04/-0.97 reps; packaged +0.26) and suite17 (+0.37/-2.55/+0.71). Beam-dominant 2.2s variant also parity on tight subset. v100 tabu reaches same frontier from own basins.
- Validation: samples exact, brute 3/3, official scorer agrees 1e-9, ASan fuzz 47/47, 0 invalid. Submit 62,990 chars/199 lines/maxline 484, RSS 33.9MB.
- Expected CF 888-892; below +5-10 bar. Keep v100 last (888.874); v101 validity-safest near end. Report: your_files/multi_agent_routing_v104_report.md; work dir profile_v104/.

## 11 Dec 2026 — Window-cut + family specialisation track (v104wf)
- Hall LB3 (forced-set assignment coeffs) closes 55% of 0.898->0.96 gap (t500a LB/B 0.9309); triangle LP 0.9597 (99%, minutes-scale, offline only). LB4 +0.0002..0.0009. Régin filtering no-op on CF20 (0 deletions). Cut-guided search: B-fixing forbids 0 pairs; rc ranking noise. Soundness 60/60 brute force. Probe: ~/workspace/wincut_v104/.
- Family: clean separators exist but no tuning knob beats noise (14 variants); Sidney = N singletons everywhere; loose->adjacency routing -1.01 pts/test (hazard in v100 budget>10 branch); segment L=20 segfaults, cap 18. Probe: ~/workspace/fam_v104/.
- v104wf = v100 + protective family fix (loose always MIX). Paired CF20 2 reps: +0.31/+0.85 (noise), 0 invalid. Submit 59,265 chars, samples optimal, ASan fuzz 51/53 (2 known B=0 scorer-valid). Expected CF 888-892; keep v100/v101 last.

## Speed engineering (v105, 11 Dec 2026)
Base v104wf. gprof t500a: segment_dp 22% (3.01ms/call), NEH lambda 14%, tabu heap+lambdas ~25%, swap_delta 11%, seg_delta 8.6%, std::function ~4%. Optimisations: segment_dp valid-last/candidate-bit iteration + touched reset (1.52ms/call, 2.0x); std::function -> generic lambdas in tabu heap; swap_delta feasibility without pos_ mutation; seg_delta precedence reduced to segment<->middle crossing edges only; NEH stamp dedup; int64 penalty fast path. Whole-program sampled CPU 2.09s -> ~1.35s (~1.55x). Tabu iters/run not a clean metric (deadline-sliced phases): t500a 19888->10320, t500e 13664->14624. Paired: CF20 +0.835/-0.051/+0.579 (mean +0.45); suite17 +0.763/+2.243 (mean +1.50). Samples optimal; ASan fuzz 51/53 (2 known B=0 degenerates); RSS 35.2MB. Expected CF 888-892 — speed converts weakly (basin saturation); value is as faster base for parallel/LP-dual tracks. Files: multi_agent_routing_cpp_v105.cpp, _v105_submit.txt (58,938 chars), multi_agent_routing_v105_report.md.

## 2026-12-11 — v107 family portfolio (famport track, rebased v104wf→v105→LKH v106)

- Built 90-instance planted-permutation family suite (cost/gain/risk × N=100/300/500 × 10 seeds) in ~/workspace/famport_v105/.
- Findings: forced WSETS_G/E scalarisations hurt even on their own families (gain −0.34, risk −0.16 per test); OR8 (Or-opt cap 8) + chain-greedy candidates help gain +0.085/test and risk +0.060/test, hurt cost −0.069/test; 4× time = +0.42/test on gain (move-set ceiling, not starvation).
- v107 = LKH v106 + runtime family detection (B/SmithCost<3 → cost unchanged; mutual-best S ≥0.12 → gain; Rvar≥0.105 or Rmean≥0.65 → risk) with per-family OR8/chain/E-polish params. Detection 90/90.
- Paired vs v106: family90 +1.49 (2 reps), CF20 +0.24 (3 reps), suite17 +0.64/+1.40 (2 reps). LKH absorbs most chain gains; portfolio is small but non-negative everywhere, cost path untouched.
- Submit 62,016 chars / 263 lines / maxline 470 (package_submit + qpass loop macros), samples optimal, official scorer OK, ASan fuzz 66/66 clean, RSS 35.4MB.
- Verdict: safe superset of v106, expected final +1–3 if official families match; does not meet +5–10 bar alone. Report: ~/workspace/your_files/multi_agent_routing_cpp_v107_report.md
