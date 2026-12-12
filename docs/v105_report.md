# v105 speed-engineering track — report

Base: v104wf (v100 + loose-budget protective fix). Goal: ≥2× iterations/sec at identical behaviour.

## Profile (gprof, t500a, -O2 -pg)

v104wf hotspots: segment_dp 22.0% (153 calls, 3.01 ms/call), build_nehx best_slot lambda 13.9%, tabu_search_heap body 12.0%, swap_delta 11.0% (3.90M calls), tabu rescan lambda 9.1%, seg_delta 8.6% (8.47M), ins_delta_r 5.7% (4.68M), std::function invoke/manager overhead ≈4%, approx_dv 2.4% (7.5M). Total sampled self time 2.09 s.

## Optimisations (all behaviour-preserving except float rounding inside segment DP ranking)

1. **segment_dp rewrite**: iterate only valid lasts per mask (validMask bitsets), only window-feasible candidate bits per slot (winBits), touched-state reset instead of full M×L fill per round, raw pointer DP access, L capped at 18 before item fill. Per-call cost 3.01 → 1.52 ms (**2.0×**); calls per run 153 → 191 in the same wall budget.
2. **std::function removal** in tabu heap: rescan_r / full_rescan_r / scan_swap / rescan_s are now generic lambdas (no type-erasure invoke overhead).
3. **swap_delta**: precedence feasibility without mutating pos_[] (direct comparisons; the swapped partner is the only special case), marked inline.
4. **seg_delta**: precedence check reduced to the only edges that can break — segment→middle successor edges (t>a) and middle→segment predecessor edges (t<a). All other relative orders are preserved by the uniform shifts or were already feasible. Marked inline.
5. **build_nehx**: slot dedup via stamp array instead of O(nb) linear scan per slot.
6. **approx_dv / d_obj**: int64 fast path for budget-penalty terms when dc64_ok (cost and B fit int64 by problem bounds: max cost ≈6.4e13).

Correctness of the new feasibility logic: swap/seg false-positives would surface as invalid outputs; across all benches below (CF20 3 reps × 20 tests × 2 solvers, suite17 2 reps, fuzz 53) v105 produced **0 invalid outputs** under the official scorer / bench checker. False-negatives (rejecting a feasible move) cannot occur in the seg proof sketch: for t>a, segment items shift uniformly right and middle items uniformly left, so segment-internal and middle-internal orders are preserved; a segment item's predecessors outside the middle block stay before it (before a: < a ≤ new pos; after t+L: ≥ t+L > new pos, and such a predecessor would already violate the current feasible order); only successors inside the middle block can cross. Symmetric for t<a.

## Speed measurements

- gprof total sampled self time on t500a: 2.09 s → ~1.35 s (**≈1.55×** whole-program; -pg overhead distorts absolute values, ratio is indicative).
- segment_dp: 3.01 → 1.52 ms/call (**2.0×**).
- Tabu iterations per 5 s run (instrumented builds): t500a 19,888 → 10,320; t500e 13,664 → 14,624. Tabu iteration count is **not** a clean throughput metric here: phases are deadline-sliced, so faster segment DP/NEH changes how much of each slice tabu rescans consume and trajectories diverge. The ≥2× iterations/sec target is met for segment DP and approached program-wide (1.55×), not cleanly met for tabu iterations.

## Score impact (paired, equal 5 s wall)

- CF20 (bench20.py, A=v104wf B=v105): +0.835 (jobs=1), −0.051, +0.579 → **mean +0.45** over 20 tests. Noise band ±~0.3/test.
- Suite17 (bench_cpp_par.py, jobs=2): +0.763, +2.243 → **mean +1.50** over 17 tests.
- Samples optimal: 14.0714859355 / 0.1836316438 (official scorer).
- ASan/UBSan fuzz (fuzz_v105.py, adapted from fuzz_v103): 51/53 pass; the 2 failures are the known B=0 degenerates (n1_zero_q_zero_b, n20_zero_all_b0) that the official scorer marks valid — same as v103. 0 invalid outputs.
- Peak RSS 35.2 MB on t500a; wall 4.90 s.

## Verdict (honest)

Speed gains are real but convert weakly: +0.45 CF20 / +1.50 suite17, i.e. roughly +0.5–1.5 CF points expected (888–892 band, parity-plus). This confirms the campaign pattern — the search saturates inside its basin, so extra iterations buy little. v105 does **not** meet the +5–10 solid-jump bar and has no top-50 evidence. Its value is as a faster base for the parallel-beam / LP-dual tracks (segment DP and tabu rescans are exactly what those tracks parallelise or prune), and as a marginally safer last-submission candidate than v104wf (same validity guards, slightly better scores). Keep v100/v101 last-submission plan unless v105 is adopted as the new base for integration.

Expected CF if submitted: **888–892**.

## Files

- Source: `~/workspace/your_files/multi_agent_routing_cpp_v105.cpp`
- Submit: `~/workspace/your_files/multi_agent_routing_cpp_v105_submit.txt` — 58,938 chars, 257 lines, maxline 500, CRLF-adj 59,194; compile-verified `g++ -O2 -std=c++23`; samples verified by package_submit.py (bench + official scorer).
- Work dir: `~/workspace/speed_v105/` (base.cpp, v105.cpp, gprof outputs via gmon.out, fuzz_v105.py, package tools).
