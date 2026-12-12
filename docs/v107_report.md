# v107 — Real-family generator + portfolio (rebased on LKH v106)

Date: 2026-12-11. Track: REAL-FAMILY GENERATOR + PORTFOLIO for CF 2291 Problem A.
Base chain: v104wf → v105 (speed, segDP 2×) → v106 (LKH k-opt) → **v107 (this)**.
Work dir: `~/workspace/famport_v105/`.

## 1. Generator families (90 instances)

`gen_families.py`, planted-permutation construction (windows contain the planted
position, DAG edges go forward in planted order, B ≥ planted cost ⇒ feasible).
N ∈ {100, 300, 500}, 10 seeds each, instances in `inst/`, stats in `meta.json`.

| family | construction | B/SmithCost | mutual-best S | R var |
|---|---|---|---|---|
| cost | random S/R, planted = Smith + swaps, windows 5–14% N | 1.04 | 0.00 | 0.083 |
| gain | clusters 4–14 with S=78–100 chains, windows 18–40% N | 10.25 | 0.89 | 0.083 |
| risk | flat S (30–55), typed R (safe ≤0.12 / unsafe ≥0.55), windows 15–35% N | 6.21 | 0.00 | 0.131 |

Solver beats the planted score on every family/N cell (cost +5.8/+10.5/+13.6,
gain +0.1/+1.9/+6.6, risk +4.4/+6.1/+6.4 for N=100/300/500), so the planted
solutions are not the ceiling; assignment-UB gaps are 16–37% (loose bounds,
windows ignored — headroom exists but is overstated by the bound).

## 2. What actually helps per family (measured, env-hook screens)

Screened on N=500 subsets, 2 reps, paired vs base:

- **Forced scalarisations hurt everywhere**: WSETS_G on gain −0.34/test,
  WSETS_E on risk −0.16/test. The v104wf protective fix (never route loose
  tests to family 2/3) is confirmed on structured families too.
- **Or-opt block cap 5→8 (OR8)**: gain +0.04, cost +0.12 (v104wf base),
  risk −0.06. On v105: part of the winning combo below.
- **OR8 + chain-greedy construction candidates (OR8CH)**: gain **+0.085/test**,
  risk **+0.060/test**, cost −0.069/test, CF20 +0.21 total (neutral-positive).
- **E-weighted segDP sweep in polish** (risk only): +0.026/test over OR8CH.
- Neutral/negative: SEG_MULT 2–3, TABU_MULT 0.5/1.6, LNS QMAX 160, POLISH_GE.
- 4× time headroom (DL_MULT=4): +0.42/test on gain — real but modest; the
  search is not starved, it is near its move-set ceiling.

## 3. Portfolio in v107

Runtime detection from input statistics only (no test-id tricks):

- `budget_ratio = B / SmithCost < 3` → **cost**: base behaviour unchanged
  (byte-identical code path; OR8CH measured negative here).
- Else compute strict unique-argmax mutual-best S fraction, R mean/variance:
  - gain-structured: mutual ≥ 0.12 → OR8 + 4 chain candidates
  - risk-structured: Rvar ≥ 0.105 or Rmean ≥ 0.65 → OR8 + 2 chain + E-polish sweep
  - plain loose: OR8 + 2 chain candidates
- WSETS routing unchanged (see §2).

Detection accuracy: **90/90** on the generated suite. On CF20: t/e → cost
(br<3), g400a → gain, l → plain-loose — no misfires into gain/risk.

## 4. Validation (paired, v107 vs LKH v106)

| suite | reps | v106 | v107 | delta |
|---|---|---|---|---|
| family 90 (cost/gain/risk) | 2 | 4071.28 | 4072.77 | **+1.49** (cost +0.03, gain 0.00, risk +0.02 per test) |
| CF20 | 3 | 643.83 | 644.07 | **+0.24** |
| suite17 | 2 | 867.75 / 867.79 | 868.38 / 869.19 | **+0.64 / +1.40** |

Honest read: on the v105 base the portfolio was worth +3.66/90 family tests
(gain +0.08/test); LKH's k-opt absorbs most of the chain-move gain, so on
v106 the portfolio is a small, consistently non-negative addition. No
regression beyond noise anywhere; cost-family behaviour is unchanged by
construction.

## 5. Packaging & safety

- Submit: `multi_agent_routing_cpp_v107_submit.txt` — 62,016 chars, 263 lines,
  maxline 470, CRLF-adjusted 62,279 ≤ 65,535. Built with
  `speed_v105/package_submit.py` (minify6 + macro_pass4) plus `qpass.py`
  (parameterised loop macros; LKH+portfolio pushed the plain pipeline to
  65,526 chars, over budget).
- Compile-verified `g++ -O2 -std=c++23`; samples optimal (14.07149 / 0.18363)
  on both readable and submit binaries; official `local_scorer` agrees.
- ASan+UBSan fuzz: 66 tests (bench_suite gen/gen_fam + family N=100), 0 fails.
- RSS 35.4 MB on gain_n500. Submit binary spot-bench matches readable binary
  (256.85 vs 256.93 over 6 N=500 tests — timing noise).
- 0 invalid outputs across all benches (bench harness validates every run).

## 6. Expected CF impact & recommendation

- Prelim (25 tests, best counts): expected +0.3–1.0 over v106 — small.
- Final (100 tests, family siblings, last counts): the gain/risk N=500 cells
  are where the portfolio earns; expected +1–3 over v106 if the official
  families resemble the generated ones. This does **not** meet the +5–10
  delivery bar on its own; it is a safe superset of v106 (no measured
  regression, cost path untouched), so v107 is the better last-submission
  candidate than v106 on evidence, with v101 still the validity-safest
  fallback. The leaders' ×1.0278 edge is not explained by family
  mis-tuning alone — forced family scalarisations actively hurt, and 4×
  time buys only +0.42/test on gain.

Files: `multi_agent_routing_cpp_v107.cpp`, `multi_agent_routing_cpp_v107_submit.txt`,
this report. Generator/bench/UB tooling in `~/workspace/famport_v105/`
(`gen_families.py`, `bench.py`, `ub.py`, `qpass.py`, `results/`).
