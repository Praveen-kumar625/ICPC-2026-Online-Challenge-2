// ============================================================================
//  Optimal Multi-Agent Collaboration Routing
//  Codeforces Contest 2291 (ICPC 2026 Online Challenge 2), Problem A
//  Author: Praveen Kumar Jayswal (Codeforces: Praveen_4446)
//
//  Approach in short:
//    1. Build good starting orders (beam search + NEH + portfolio of rules).
//    2. Improve them with tabu search, ALNS and exact segment DP polish.
//    3. For small N, prove the best answer with branch and bound.
//  This is the latest version (v108 line). Best score: 889.438 (v90).
//  Formatted with clang-format (Google style, 4-space indent).
// ============================================================================

// Multi-Agent Collaboration Routing — Codeforces 2291 Problem A (v78)
// v60 engine + slim upgraded exact B&B (N<=48, subtour-penalty bound,
// bound-dominance memo, bb_validate output guard) + deadlines 4.70/4.88
// + seg-reloc-DP neighbourhood. Beam/NEH/window-beam/dominance/exact_dp
// removed for size (bench-neutral). Submit with GNU C++23.
// A. Multi-Agent Collaboration Routing
// Hybrid heuristic solver:
//   - exact Pareto DP for N<=16
//   - beam + portfolio + NEH constructions
//   - VND: relocate / swap / Or-opt / ejection chains / exact segment DP
//   - Taillard-style robust tabu search (randomised tenure, aspiration)
//   - ALNS with adaptive destroy operators and regret-3 repair
//   - budget strategic oscillation (adaptive penalty), elite pool, relinking
// All inputs are scaled by 1000 to integers, so every delta is exact;
// the only floating point left is the log term of the objective.
// Objective (log space): log(Q+G) - Cost/B - 0.002*E, maximised.
#include <bits/stdc++.h>
#define VI vector<int>
#define VL vector<long long>
#define VU vector<unsigned long long>
#define VVI vector<vector<int>>
#define LL long long
#define ULL unsigned long long
#define VD vector<double>
#define VC vector<char>
using namespace std;

typedef __int128 i128;
inline double to_double(i128 x) {
    if (x < 0) return -to_double(-x);
    return (double)(ULL)(x >> 64) * 18446744073709551616.0 + (double)(ULL)x;
}
chrono::steady_clock::time_point T_START;
#define PHASE_T() 0.0
inline double elapsed() {
    return chrono::duration<double>(chrono::steady_clock::now() - T_START).count();
}

// ---------- fast input: numbers scaled x1000 ----------
struct FastIn {
    static const int SZ = 1 << 20;
    char buf[SZ];
    int idx, size;
    FastIn() : idx(0), size(0) {}
    inline char nextChar() {
        if (idx >= size) {
            size = fread(buf, 1, SZ, stdin);
            idx = 0;
            if (size == 0) return 0;
        }
        return buf[idx++];
    }
    // reads a decimal with up to 3 fraction digits, returns value*1000
    bool nextScaled(LL& out) {
        char c = nextChar();
        if (!c) return false;
        while (c != '-' && c != '.' && (c < '0' || c > '9')) {
            c = nextChar();
            if (!c) return false;
        }
        bool neg = false;
        if (c == '-') {
            neg = true;
            c = nextChar();
        }
        LL val = 0;
        while (c >= '0' && c <= '9') {
            val = val * 10 + (c - '0');
            c = nextChar();
        }
        val *= 1000;
        if (c == '.') {
            LL frac = 0;
            int digits = 0;
            bool round_up = false;
            c = nextChar();
            while (c >= '0' && c <= '9') {
                if (digits < 3)
                    frac = frac * 10 + (c - '0');
                else if (digits == 3 && c >= '5')
                    round_up = true;
                digits++;
                c = nextChar();
            }
            while (digits < 3) {
                frac *= 10;
                digits++;
            }
            if (round_up) frac++;
            val += frac;
        }
        out = neg ? -val : val;
        return true;
    }
    bool nextInt(int& out) {
        LL v;
        if (!nextScaled(v)) return false;
        out = (int)(v / 1000);
        return true;
    }
} fin;

// ---------- problem data (scaled x1000) ----------
int N;
LL L0s;
i128 Bs;  // B * 1e6 (cost units)
vector<LL> Qs, Os, pins, pouts;
vector<int> Ss, Rs;  // flat N x N, scaled
vector<ULL> SRp;     // packed: (uint64)(uint32)S<<32 | (uint32)R, one load per edge
vector<vector<int>> preds, succs;
vector<int> lo_, hi_, early_, late_, indeg0_;
vector<int> topo_;
LL Qsum_s = 0;
double invB_s = 0;                                // 1 / (B*1e6)
double denom_s = 1;                               // Qsum_s + 50000*(N-1) + 1000 (for heuristics)
double lambda_pen = 2.0;                          // budget penalty coefficient (adaptive)
double wG_mul = 1.0, wC_mul = 1.0, wE_mul = 1.0;  // scalarisation weights (search only)
int family_g = 1;
int pf_ormax = 5;     // portfolio: Or-opt block cap (8 for structured loose families)
int pf_chain = 0;     // portfolio: chain-greedy construction candidates (0/2/4)
int pf_polish_e = 0;  // portfolio: E-weighted segDP sweep in polish (risk family)

// fast rng (xoshiro256++)
ULL rng_state[4];
inline ULL rotl64(ULL x, int k) { return (x << k) | (x >> (64 - k)); }
inline ULL rng_next() {
    ULL r = rotl64(rng_state[1] * 5, 7) * 9;
    ULL t = rng_state[1] << 17;
    rng_state[2] ^= rng_state[0];
    rng_state[3] ^= rng_state[1];
    rng_state[1] ^= rng_state[2];
    rng_state[0] ^= rng_state[3];
    rng_state[2] ^= t;
    rng_state[3] = rotl64(rng_state[3], 45);
    return r;
}
inline double rnd() { return (rng_next() >> 11) * (1.0 / 9007199254740992.0); }
inline int rrange(int n) {
    return n <= 1 ? 0 : (int)(((ULL)(unsigned)(rng_next() >> 32) * (unsigned)n) >> 32);
}
inline int rint(int a, int b) { return a + rrange(b - a + 1); }

inline double score_of(LL G, LL E, i128 cost) {
    double v = (Qsum_s + G > 0) ? log((double)(Qsum_s + G)) : 0.0;
    return v - to_double(cost) * invB_s - 0.002 * (double)E / 1000.0;
}
inline double obj_of_ge(LL G, LL E, i128 cost) {
    double v = (Qsum_s + G > 0) ? wG_mul * log((double)(Qsum_s + G)) : 0.0;
    v -= wC_mul * to_double(cost) * invB_s + wE_mul * 0.002 * (double)E / 1000.0;
    if (cost > Bs) v -= lambda_pen * to_double(cost - Bs) * invB_s;
    return v;
}

// ---------- current solution state ----------
vector<int> order_, pos_;
vector<LL> preO, preP;
vector<int> adjG, adjR;  // adjG[k] = Ss[order_[k]*N+order_[k+1]], maintained on every move
vector<int> pred_off, pred_flat, succ_off, succ_flat;  // CSR copies of preds/succs for hot loops
inline void refresh_adj(int lk, int hk) {
    int sz = (int)order_.size();
    int lo = max(0, lk - 1), hi = min(sz - 2, hk);
    for (int k = lo; k <= hi; k++) {
        int u = order_[k] * N + order_[k + 1];
        adjG[k] = Ss[u];
        adjR[k] = Rs[u];
    }
}
int W64 = 0;
vector<ULL> maskL, maskR;
LL G = 0, E = 0;
i128 cost = 0;
double cur = 0;

vector<int> best_order;
double best_val = -1e100;  // best feasible penalised obj (= true F when feasible)
vector<int> lowcost_order;
i128 lowcost = (i128)1 << 120;

void refresh_masks(int l, int r) {
    for (int k = l; k <= r; k++) {
        int m = order_[k];
        int w = k >> 6;
        ULL bit = 1ull << (k & 63);
        if (lo_[m] > k - 1)
            maskL[w] |= bit;
        else
            maskL[w] &= ~bit;
        if (hi_[m] < k + 1)
            maskR[w] |= bit;
        else
            maskR[w] &= ~bit;
    }
}
void rebuild() {
    for (int k = 0; k < (int)order_.size(); k++) {
        int a = order_[k];
        pos_[a] = k;
        preO[k + 1] = preO[k] + Os[a];
        preP[k + 1] = preP[k] + pins[a];
    }
    refresh_adj(0, (int)order_.size() - 1);
    if ((int)order_.size() == N) refresh_masks(0, N - 1);
}
void full_eval(const vector<int>& ord, LL& g, LL& e, i128& c) {
    c = 0;
    i128 T = L0s;
    g = 0;
    e = 0;
    int prev = -1;
    for (int a : ord) {
        c += (i128)pins[a] * T + (i128)pouts[a] * Os[a];
        T += Os[a];
        if (prev >= 0) {
            ULL p = SRp[prev * N + a];
            g += (int)(p >> 32);
            e += (int)(p & 0xffffffffull);
        }
        prev = a;
    }
}
int violations(const vector<int>& ord) {
    vector<int> p(N);
    for (int k = 0; k < N; k++) p[ord[k]] = k;
    int bad = 0;
    for (int i = 0; i < N; i++) {
        if (p[i] < lo_[i])
            bad += lo_[i] - p[i];
        else if (p[i] > hi_[i])
            bad += p[i] - hi_[i];
    }
    for (int u = 0; u < N; u++)
        for (int v : succs[u])
            if (p[u] > p[v]) bad += p[u] - p[v];
    return bad;
}
inline void note_best() {
    if (cost < lowcost) {
        lowcost = cost;
        lowcost_order = order_;
    }
    if (cost <= Bs) {
        double f = score_of(G, E, cost);
        if (f > best_val) {
            best_val = f;
            best_order = order_;
        }
    }
}
bool dc64_ok = false;  // set in main: dcost magnitudes provably fit int64
inline double approx_dv(LL dG, LL dE, i128 dcost, i128 ncost, double invQG) {
    double v = wG_mul * (double)dG * invQG -
               wC_mul * (dc64_ok ? (double)(LL)dcost : to_double(dcost)) * invB_s -
               wE_mul * 0.002 * (double)dE / 1000.0;
    if (ncost > Bs)
        v -= lambda_pen * (dc64_ok ? (double)(LL)(ncost - Bs) : to_double(ncost - Bs)) * invB_s;
    if (cost > Bs)
        v += lambda_pen * (dc64_ok ? (double)(LL)(cost - Bs) : to_double(cost - Bs)) * invB_s;
    return v;
}
inline double d_obj(LL dG, LL dE, i128 dcost, i128 ncost) {
    LL den = Qsum_s + G;
    double v = wG_mul * (den > 0 ? log1p((double)dG / (double)den) : (dG > 0 ? 2.0 : 0.0)) -
               wC_mul * (dc64_ok ? (double)(LL)dcost : to_double(dcost)) * invB_s -
               wE_mul * 0.002 * (double)dE / 1000.0;
    if (ncost > Bs)
        v -= lambda_pen * (dc64_ok ? (double)(LL)(ncost - Bs) : to_double(ncost - Bs)) * invB_s;
    if (cost > Bs)
        v += lambda_pen * (dc64_ok ? (double)(LL)(cost - Bs) : to_double(cost - Bs)) * invB_s;
    return v;
}

// feasible insertion range for x (precedence + windows via masks)
inline void ins_range(int x, int& bmin, int& bmax) {
    int a = pos_[x];
    int mp = -1;
    for (int i = pred_off[x]; i < pred_off[x + 1]; i++) {
        int p = pred_flat[i];
        if (pos_[p] > mp) mp = pos_[p];
    }
    int ms = N;
    for (int i = succ_off[x]; i < succ_off[x + 1]; i++) {
        int s = succ_flat[i];
        if (pos_[s] < ms) ms = pos_[s];
    }
    bmax = ms - 1;
    if (hi_[x] < bmax) bmax = hi_[x];
    int w = (a + 1) >> 6;
    ULL word = (w < W64) ? (maskL[w] & (~0ull << ((a + 1) & 63))) : 0;
    int fb = -1;
    while (true) {
        if (word) {
            fb = (w << 6) + __builtin_ctzll(word);
            break;
        }
        if (++w >= W64) break;
        word = maskL[w];
    }
    if (fb >= 0 && fb - 1 < bmax) bmax = fb - 1;
    bmin = mp + 1;
    if (lo_[x] > bmin) bmin = lo_[x];
    if (a > 0) {
        int w2 = (a - 1) >> 6;
        ULL word2 = maskR[w2] & ((a & 63) ? ((1ull << (a & 63)) - 1) : ~0ull);
        int hb = -1;
        while (true) {
            if (word2) {
                hb = (w2 << 6) + 63 - __builtin_clzll(word2);
                break;
            }
            if (--w2 < 0) break;
            word2 = maskR[w2];
        }
        if (hb >= 0 && hb + 1 > bmin) bmin = hb + 1;
    }
}

inline bool ins_delta_r(int a, int b, int bmin, int bmax, LL& dG, LL& dE, i128& dcost) {
    int x = order_[a];
    if (b < bmin || b > bmax) return false;
    const int* ord = order_.data();
    const ULL* P = SRp.data();
    const int* aG = adjG.data();
    const int* aR = adjR.data();
    int xN = x * N;
    if (a < b) {
        LL midO = preO[b + 1] - preO[a + 1];
        LL midP = preP[b + 1] - preP[a + 1];
        dcost = (i128)pins[x] * midO - (i128)Os[x] * midP;
        ULL p1 = P[ord[b] * N + x];
        dG = -aG[a] + (int)(p1 >> 32);
        dE = -aR[a] + (int)(p1 & 0xffffffffull);
        if (a > 0) {
            ULL p2 = P[ord[a - 1] * N + ord[a + 1]];
            dG += -aG[a - 1] + (int)(p2 >> 32);
            dE += -aR[a - 1] + (int)(p2 & 0xffffffffull);
        }
        if (b + 1 < N) {
            ULL p3 = P[xN + ord[b + 1]];
            dG += -aG[b] + (int)(p3 >> 32);
            dE += -aR[b] + (int)(p3 & 0xffffffffull);
        }
    } else {
        LL midO = preO[a] - preO[b];
        LL midP = preP[a] - preP[b];
        dcost = (i128)Os[x] * midP - (i128)pins[x] * midO;
        ULL p1 = P[xN + ord[b]];
        dG = -aG[a - 1] + (int)(p1 >> 32);
        dE = -aR[a - 1] + (int)(p1 & 0xffffffffull);
        if (b > 0) {
            ULL p2 = P[ord[b - 1] * N + x];
            dG += -aG[b - 1] + (int)(p2 >> 32);
            dE += -aR[b - 1] + (int)(p2 & 0xffffffffull);
        }
        if (a + 1 < N) {
            ULL p3 = P[ord[a - 1] * N + ord[a + 1]];
            dG += -aG[a] + (int)(p3 >> 32);
            dE += -aR[a] + (int)(p3 & 0xffffffffull);
        }
    }
    return true;
}
inline bool ins_delta(int a, int b, LL& dG, LL& dE, i128& dcost) {
    int bmin, bmax;
    ins_range(order_[a], bmin, bmax);
    return ins_delta_r(a, b, bmin, bmax, dG, dE, dcost);
}

inline void do_insert(int a, int b) {
    int x = order_[a];
    if (a < b)
        memmove(&order_[a], &order_[a + 1], (b - a) * sizeof(int));
    else
        memmove(&order_[b + 1], &order_[b], (a - b) * sizeof(int));
    order_[b] = x;
    int lk = min(a, b), hk = max(a, b);
    for (int k = lk; k <= hk; k++) {
        pos_[order_[k]] = k;
        preO[k + 1] = preO[k] + Os[order_[k]];
        preP[k + 1] = preP[k] + pins[order_[k]];
    }
    refresh_masks(lk, hk);
    refresh_adj(lk, hk);
}

inline bool swap_delta(int a, int b, LL& dG, LL& dE, i128& dcost) {
    int x = order_[a], y = order_[b];
    if (!(lo_[x] <= b && b <= hi_[x] && lo_[y] <= a && a <= hi_[y])) return false;
    // precedence without mutating pos_: x moves a->b, y moves b->a (a<b)
    for (int i = pred_off[x]; i < pred_off[x + 1]; i++) {
        int p = pred_flat[i];
        if (p != y && pos_[p] > b) return false;
    }
    for (int i = succ_off[x]; i < succ_off[x + 1]; i++) {
        int q = succ_flat[i];
        if (q == y || pos_[q] < b) return false;
    }
    for (int i = pred_off[y]; i < pred_off[y + 1]; i++) {
        int p = pred_flat[i];
        if (p == x || pos_[p] > a) return false;
    }
    for (int i = succ_off[y]; i < succ_off[y + 1]; i++) {
        int q = succ_flat[i];
        if (q != x && pos_[q] < a) return false;
    }
    const int* ord = order_.data();
    const ULL* P = SRp.data();
    LL og = 0, oe = 0, ng = 0, ne = 0;
    int starts[4] = {a - 1, a, b - 1, b};
    int ns = (b > a + 1) ? 4 : 3;
    if (ns == 3) starts[2] = b;
    for (int i = 0; i < ns; i++) {
        int k = starts[i];
        if (0 <= k && k < N - 1) {
            og += adjG[k];
            oe += adjR[k];
            int u = (k == a) ? y : (k == b) ? x : ord[k];
            int v = (k + 1 == a) ? y : (k + 1 == b) ? x : ord[k + 1];
            ULL p = P[u * N + v];
            ng += (int)(p >> 32);
            ne += (int)(p & 0xffffffffull);
        }
    }
    dG = ng - og;
    dE = ne - oe;
    LL dO = Os[y] - Os[x], dP = pins[y] - pins[x];
    LL midO = preO[b] - preO[a + 1], midP = preP[b] - preP[a + 1];
    dcost = (i128)pins[x] * Os[y] - (i128)pins[y] * Os[x] + (i128)dO * midP - (i128)dP * midO;
    return true;
}
inline void do_swap(int a, int b) {
    int x = order_[a], y = order_[b];
    swap(order_[a], order_[b]);
    pos_[x] = b;
    pos_[y] = a;
    LL dO = Os[y] - Os[x], dP = pins[y] - pins[x];
    if (dO || dP)
        for (int k = a + 1; k <= b; k++) {
            preO[k] += dO;
            preP[k] += dP;
        }
    refresh_masks(a, b);
    refresh_adj(a, b);
}

// segment move: order[a..a+L) to index t in the shortened list
inline bool seg_delta(int a, int L, int t, LL& dG, LL& dE, i128& dcost) {
    LL segO = preO[a + L] - preO[a];
    LL segP = preP[a + L] - preP[a];
    int rem1a = -1, rem1b = -1, rem2a = -1, rem2b = -1, rem3a = -1, rem3b = -1;
    int add1a = -1, add1b = -1, add2a = -1, add2b = -1, add3a = -1, add3b = -1;
    int seg_first = order_[a], seg_last = order_[a + L - 1];
    if (t > a) {
        for (int i = 0; i < L; i++) {
            int s = order_[a + i];
            if (!(lo_[s] <= t + i && t + i <= hi_[s])) return false;
        }
        LL midO = preO[t + L] - preO[a + L];
        LL midP = preP[t + L] - preP[a + L];
        dcost = (i128)segP * midO - (i128)midP * segO;
        // precedence: segment shifts right by (t-a), middle shifts left by L.
        // Only segment->middle successor edges can break (all other relative
        // orders vs segment items are preserved or already feasible).
        for (int i = 0; i < L; i++) {
            int s = order_[a + i];
            int lim = (a + i) + (t - a) + L;  // need pos_q > lim for middle succs
            for (int i2 = succ_off[s]; i2 < succ_off[s + 1]; i2++) {
                int pp = pos_[succ_flat[i2]];
                if (pp >= a + L && pp < t + L && pp <= lim) return false;
            }
        }
        for (int k = a + L; k < t + L; k++)
            if (lo_[order_[k]] > k - L) return false;
        if (a > 0) {
            rem1a = order_[a - 1];
            rem1b = seg_first;
        }
        rem2a = seg_last;
        rem2b = order_[a + L];
        if (t + L < N) {
            rem3a = order_[t + L - 1];
            rem3b = order_[t + L];
        }
        if (a > 0) {
            add1a = order_[a - 1];
            add1b = order_[a + L];
        }
        add2a = order_[t + L - 1];
        add2b = seg_first;
        if (t + L < N) {
            add3a = seg_last;
            add3b = order_[t + L];
        }
    } else {
        for (int i = 0; i < L; i++) {
            int s = order_[a + i];
            if (!(lo_[s] <= t + i && t + i <= hi_[s])) return false;
        }
        LL midO = preO[a] - preO[t];
        LL midP = preP[a] - preP[t];
        dcost = (i128)midP * segO - (i128)segP * midO;
        // symmetric: only middle->segment predecessor edges can break
        for (int i = 0; i < L; i++) {
            int s = order_[a + i];
            int lim = (a + i) - (a - t) - L;  // need pos_p < lim... pos_p + L < ns
            for (int i2 = pred_off[s]; i2 < pred_off[s + 1]; i2++) {
                int pp = pos_[pred_flat[i2]];
                if (pp >= t && pp < a && pp >= lim) return false;
            }
        }
        for (int k = t; k < a; k++)
            if (hi_[order_[k]] < k + L) return false;
        if (t > 0) {
            rem1a = order_[t - 1];
            rem1b = order_[t];
        }
        rem2a = order_[a - 1];
        rem2b = seg_first;
        if (a + L < N) {
            rem3a = seg_last;
            rem3b = order_[a + L];
        }
        if (t > 0) {
            add1a = order_[t - 1];
            add1b = seg_first;
        }
        add2a = seg_last;
        add2b = order_[t];
        if (a + L < N) {
            add3a = order_[a - 1];
            add3b = order_[a + L];
        }
    }
    dG = 0;
    dE = 0;
    // removed edges are current adjacencies: read them from adjG/adjR by position
    if (t > a) {
        if (a > 0) {
            dG -= adjG[a - 1];
            dE -= adjR[a - 1];
        }
        dG -= adjG[a + L - 1];
        dE -= adjR[a + L - 1];
        if (t + L < N) {
            dG -= adjG[t + L - 1];
            dE -= adjR[t + L - 1];
        }
    } else {
        if (t > 0) {
            dG -= adjG[t - 1];
            dE -= adjR[t - 1];
        }
        dG -= adjG[a - 1];
        dE -= adjR[a - 1];
        if (a + L < N) {
            dG -= adjG[a + L - 1];
            dE -= adjR[a + L - 1];
        }
    }
    auto add = [&](int u, int v) {
        if (u >= 0) {
            ULL p = SRp[u * N + v];
            dG += (int)(p >> 32);
            dE += (int)(p & 0xffffffffull);
        }
    };
    add(add1a, add1b);
    add(add2a, add2b);
    add(add3a, add3b);
    return true;
}
void do_seg(int a, int L, int t) {
    int tmp[8];
    for (int i = 0; i < L; i++) tmp[i] = order_[a + i];
    if (t > a)
        memmove(&order_[a], &order_[a + L], (t - a) * sizeof(int));
    else
        memmove(&order_[t + L], &order_[t], (a - t) * sizeof(int));
    for (int i = 0; i < L; i++) order_[t + i] = tmp[i];
    int lk = min(a, t), hk = max(a, t) + L - 1;
    for (int k = lk; k <= hk; k++) {
        pos_[order_[k]] = k;
        preO[k + 1] = preO[k] + Os[order_[k]];
        preP[k + 1] = preP[k] + pins[order_[k]];
    }
    refresh_masks(lk, hk);
    refresh_adj(lk, hk);
}

// ---------- exact branch-and-bound for small N (21..28) ----------
// DFS with Smith-relaxation cost LB, max-edge G UB, min-edge E LB and
// (mask,last) Pareto dominance memo. Returns true iff optimality proven.

bool bb_validate(const vector<int>& ord, double& f_out) {
    if ((int)ord.size() != N) return false;
    vector<char> seen(N, 0);
    for (int a : ord) {
        if (a < 0 || a >= N || seen[a]) return false;
        seen[a] = 1;
    }
    if (violations(ord) != 0) return false;
    LL g, e;
    i128 c;
    full_eval(ord, g, e, c);
    if (c > Bs) return false;
    f_out = score_of(g, e, c);
    return true;
}

struct BnbMidSolver {
    static const int BM = 160;
    double deadline_ = 0;
    bool aborted_ = false;
    int nodes_ = 0;
    bool nonneg_ = true;

    // precomputed
    ULL anc_[BM][3];
    bool eok_[BM][BM];
    int inS_[BM][4];
    int inSsrc_[BM][4];
    int inSn_[BM];
    int inR_[BM][4];
    int inRsrc_[BM][4];
    int inRn_[BM];
    int outS_[BM][4];
    int outStgt_[BM][4];
    int outSn_[BM];
    int outR_[BM][4];
    int outRtgt_[BM][4];
    int outRn_[BM];
    i128 PM_[BM][BM];  // pairwise contribution, a<b only used
    vector<int> descList_[BM];
    int oRank_[BM];    // rank of O_x in sorted order (for BIT)
    int oSorted_[BM];  // items sorted by O asc
    // BIT over O ranks: counts and O-sums of remaining items
    int bitC_[BM + 2];
    i128 bitS_[BM + 2];

    // dynamic state
    bool placed_[BM];
    int indeg_rem_[BM];
    int cur_[BM];
    int remList_[BM];
    int remPos_[BM];
    int remN_ = 0;
    i128 pairSum_ = 0;
    i128 rowSum_[BM];
    i128 remPinSum_ = 0, remPoutO_ = 0;
    i128 ancOSum_[BM];
    int ancCnt_[BM];
    int cntL_[BM + 1], cntE_[BM + 1];
    int incNext_[BM];    // incumbent order for candidate guidance
    int smithRank_[BM];  // v99 port: Smith-order rank (v96 global smith_pos absent in v99)
    // per-node effective bounds scratch
    int effInS_[BM], effInR_[BM], effOutS_[BM], effOutR_[BM];
    int e2_[BM], l2_[BM];  // edge-finding tightened window bounds (per node)
    LL incG_ = 0, incE_ = 0;
    int srcInS_[BM], srcInR_[BM];
    int srcOutS_[BM], srcOutR_[BM];
    // v99 port trim: separate S/R assignment duals + suf bounds removed
    // (computed in v98 but never read by any bound; joint UW/VW below live).
    // joint G/E assignment duals: W'[x][y] = 1000000*S - 2*(Q+G0)*R (milli units);
    // UW_[y]+VW_[x] >= W'[x][y] on eok edges. Linearised F bound via concavity.
    LL UW_[BM], VW_[BM];
    LL VWdummy_ = 0;
    LL remUSumW_ = 0, remVSumW_ = 0;
    LL W0_ = 0;               // sum of W' over incumbent edges
    LL QG0_ = 1;              // Qsum + incG
    double jointBase_ = 0.0;  // log(Q+G0) - 0.002*E0/1000
    LL minRVW_ = 0;  // per-node scratch // argmax/argmin source achieving effIn, -3 unknown
    bool defIn_[BM], defOut_[BM];

    // dominance memo: open addressing
    struct Slot {
        ULL w0, w1, w2;
        int last;
        int head;
    };
    struct Ent {
        LL g, e;
        i128 c;
        int next;
    };
    vector<Slot> tab_;
    vector<Ent> pool_;
    static const int TABN = 1 << 19;
    static const int POOLCAP = 700000;

    void bitAdd(int idx, int dc, i128 ds) {
        for (int i = idx + 1; i <= BM; i += i & -i) {
            bitC_[i] += dc;
            bitS_[i] += ds;
        }
    }
    // sum of smallest k O values among remaining items (k<=remN_)
    i128 bitSmallest(int k) {
        if (k <= 0) return 0;
        if (k > remN_) k = remN_;
        int idx = 0;
        int cnt = 0;
        i128 sum = 0;
        int pw = 1;
        while (pw <= BM) pw <<= 1;
        for (int step = pw; step > 0; step >>= 1) {
            int nxt = idx + step;
            if (nxt <= BM && cnt + bitC_[nxt] < k) {
                idx = nxt;
                cnt += bitC_[nxt];
                sum += bitS_[nxt];
            }
        }
        // need (k-cnt) copies of the value at rank idx (0-based rank = idx)
        int need = k - cnt;
        if (idx >= N) idx = N - 1;
        sum += (i128)need * Os[oSorted_[idx]];
        return sum;
    }

    static inline ULL hashKey(ULL w0, ULL w1, ULL w2, int last) {
        ULL h = w0 * 0x9e3779b97f4a7c15ULL ^ w1 * 0xc2b2ae3d27d4eb4fULL ^
                w2 * 0x165667b19e3779f9ULL ^ (ULL)(last + 1) * 0x27d4eb2f165667c5ULL;
        h ^= h >> 29;
        h *= 0xbf58476d1ce4e5b9ULL;
        h ^= h >> 32;
        return h;
    }
    // returns slot index or -1 if absent (insert=false) ; creates if insert
    int occCount_ = 0;
    int memoSlot(ULL w0, ULL w1, ULL w2, int last, bool insert) {
        ULL h = hashKey(w0, w1, w2, last);
        int mask = TABN - 1;
        int i = (int)(h & (ULL)mask);
        for (int probe = 0; probe < TABN; probe++) {
            Slot& s = tab_[i];
            if (s.head == -2) {  // empty
                if (!insert) return -1;
                if (occCount_ > TABN * 7 / 8) return -1;  // table nearly full: stop inserting
                s.w0 = w0;
                s.w1 = w1;
                s.w2 = w2;
                s.last = last;
                s.head = -1;
                occCount_++;
                return i;
            }
            if (s.w0 == w0 && s.w1 == w1 && s.w2 == w2 && s.last == last) return i;
            i = (i + 1) & mask;
        }
        return -1;
    }

    void place(int x) {
        placed_[x] = true;
        int rp = remPos_[x];
        int lastItem = remList_[--remN_];
        remList_[rp] = lastItem;
        remPos_[lastItem] = rp;
        pairSum_ -= rowSum_[x];
        for (int i = 0; i < remN_; i++) {
            int y = remList_[i];
            rowSum_[y] -= PM_[min(x, y)][max(x, y)];
        }
        remPinSum_ -= pins[x];
        remUSumW_ -= UW_[x];
        remVSumW_ -= VW_[x];
        remPoutO_ -= (i128)pouts[x] * Os[x];
        for (int d : descList_[x]) {
            ancOSum_[d] -= Os[x];
            ancCnt_[d]--;
        }
        cntL_[late_[x]]--;
        cntE_[early_[x]]--;
        bitAdd(oRank_[x], -1, -(i128)Os[x]);
        for (int j = succ_off[x]; j < succ_off[x + 1]; j++) indeg_rem_[succ_flat[j]]--;
    }
    void unplace(int x) {
        for (int j = succ_off[x]; j < succ_off[x + 1]; j++) indeg_rem_[succ_flat[j]]++;
        bitAdd(oRank_[x], 1, (i128)Os[x]);
        cntL_[late_[x]]++;
        cntE_[early_[x]]++;
        for (int d : descList_[x]) {
            ancOSum_[d] += Os[x];
            ancCnt_[d]++;
        }
        remPinSum_ += pins[x];
        remUSumW_ += UW_[x];
        remVSumW_ += VW_[x];
        remPoutO_ += (i128)pouts[x] * Os[x];
        for (int i = 0; i < remN_; i++) {
            int y = remList_[i];
            rowSum_[y] += PM_[min(x, y)][max(x, y)];
        }
        pairSum_ += rowSum_[x];
        remPos_[x] = remN_;
        remList_[remN_++] = x;
        placed_[x] = false;
    }

    void dfs(int pos, int last, ULL w0, ULL w1, ULL w2, LL g, LL e, i128 c, i128 Tcur) {
        if (aborted_) return;
        if ((++nodes_ & 2047) == 0 && elapsed() >= deadline_) {
            aborted_ = true;
            return;
        }
        if (pos == N) {
            if (c <= Bs) {
                double f = score_of(g, e, c);
                if (f > best_val) {
                    vector<int> o(cur_, cur_ + N);
                    LL g2, e2;
                    i128 c2;
                    full_eval(o, g2, e2, c2);
                    if (g2 == g && e2 == e && c2 == c && violations(o) == 0) {
                        best_val = f;
                        best_order = o;
                        for (int i = 0; i < N; i++) incNext_[i] = o[i];
                    }
                }
            }
            return;
        }
        // Hall checks + edge-finding tightening (job-shop CP propagation:
        // if #{x: late_x<=t} == t-pos+1 those items fill slots pos..t exactly,
        // so every other item has early'>=t+1; symmetric from the early side)
        int cum = 0, forced = -1;
        for (int t = pos; t < N; t++) {
            cum += cntL_[t];
            if (cum > t - pos + 1) return;
        }
        cum = 0;
        for (int t = N - 1; t >= pos; t--) {
            cum += cntE_[t];
            if (cum > N - t) return;
        }
        for (int i = 0; i < remN_; i++) {
            int x = remList_[i];
            if (late_[x] < pos) return;
            e2_[x] = early_[x];
            l2_[x] = late_[x];
        }
        if (cntL_[pos] > 1) return;
        if (cntL_[pos] == 1) {
            for (int i = 0; i < remN_; i++)
                if (late_[remList_[i]] == pos) {
                    forced = remList_[i];
                    break;
                }
            if (forced < 0 || indeg_rem_[forced] > 0 || pos < early_[forced]) return;
            if (last >= 0 && !eok_[last][forced]) return;
        }
        // dominance memo check
        int slot = memoSlot(w0, w1, w2, last, false);
        if (slot >= 0) {
            for (int ei = tab_[slot].head; ei >= 0; ei = pool_[ei].next) {
                const Ent& en = pool_[ei];
                if (en.g >= g && en.e <= e && en.c <= c) return;
            }
        }
        // effective per-item bounds over remaining set
        LL sumInS = 0, sumInR = 0, sumOutS = 0, sumOutR = 0;
        int minInS = INT_MAX, maxInR = INT_MIN, minOutS = INT_MAX, maxOutR = INT_MIN;
        int noIn = 0, noOut = 0;
        LL adjG = LLONG_MIN, adjE = LLONG_MAX;  // set below; guarded before use
        // Top-4 lists may be truncated: if none of the top-4 is available but
        // the list was truncated (n==4), a feasible edge may still exist
        // beyond the list; the 4th value is then a valid bound fallback and
        // feasibility must be assumed (no prune). Only a complete list
        // (n<4) with nothing available proves infeasibility.
        for (int i = 0; i < remN_; i++) {
            int x = remList_[i];
            int vi = 0, vr = 0;
            bool di = false;
            int srcS = -3, srcR = -3;
            for (int k = 0; k < inSn_[x]; k++) {
                int s = inSsrc_[x][k];
                if (s == last || !placed_[s]) {
                    vi = inS_[x][k];
                    srcS = s;
                    di = true;
                    break;
                }
            }
            if (!di && inSn_[x] == 4) {
                vi = inS_[x][3];
                di = true;
            }
            bool diR = false;
            for (int k = 0; k < inRn_[x]; k++) {
                int s = inRsrc_[x][k];
                if (s == last || !placed_[s]) {
                    vr = inR_[x][k];
                    srcR = s;
                    diR = true;
                    break;
                }
            }
            if (!diR && inRn_[x] == 4) vr = inR_[x][3];
            srcInS_[x] = srcS;
            srcInR_[x] = srcR;
            defIn_[x] = di;
            effInS_[x] = vi;
            effInR_[x] = vr;
            if (!di)
                noIn++;
            else {
                sumInS += vi;
                sumInR += vr;
                if (vi < minInS) minInS = vi;
                if (vr > maxInR) maxInR = vr;
                if (last >= 0 && eok_[last][x]) {
                    LL d = (LL)Ss[(size_t)last * N + x] - vi;
                    if (d > adjG) adjG = d;
                    LL d2 = (LL)Rs[(size_t)last * N + x] - vr;
                    if (d2 < adjE) adjE = d2;
                }
            }
            int vo = 0, vro = 0;
            bool doo = false;
            int tgtS = -3, tgtR = -3;
            for (int k = 0; k < outSn_[x]; k++) {
                int t = outStgt_[x][k];
                if (!placed_[t]) {
                    vo = outS_[x][k];
                    tgtS = t;
                    doo = true;
                    break;
                }
            }
            if (!doo && outSn_[x] == 4) {
                vo = outS_[x][3];
                doo = true;
            }
            bool doR = false;
            for (int k = 0; k < outRn_[x]; k++) {
                int t = outRtgt_[x][k];
                if (!placed_[t]) {
                    vro = outR_[x][k];
                    tgtR = t;
                    doR = true;
                    break;
                }
            }
            if (!doR && outRn_[x] == 4) vro = outR_[x][3];
            srcOutS_[x] = tgtS;
            srcOutR_[x] = tgtR;
            defOut_[x] = doo;
            effOutS_[x] = vo;
            effOutR_[x] = vro;
            if (!doo)
                noOut++;
            else {
                sumOutS += vo;
                sumOutR += vro;
                if (vo < minOutS) minOutS = vo;
                if (vro > maxOutR) maxOutR = vro;
            }
        }
        if (noIn > (last >= 0 ? 0 : 1)) return;
        if (noOut > 1) return;
        if (last >= 0 && adjG == LLONG_MIN) return;  // no eok edge from last to any remaining item
        int lastOutS = 0, lastOutR = 0;
        if (last >= 0) {
            bool dlast = false;
            for (int k = 0; k < outSn_[last]; k++) {
                int t = outStgt_[last][k];
                if (!placed_[t]) {
                    lastOutS = outS_[last][k];
                    dlast = true;
                    break;
                }
            }
            if (!dlast && outSn_[last] == 4) {
                lastOutS = outS_[last][3];
                dlast = true;
            }
            if (!dlast) return;
            bool dlastR = false;
            for (int k = 0; k < outRn_[last]; k++) {
                int t = outRtgt_[last][k];
                if (!placed_[t]) {
                    lastOutR = outR_[last][k];
                    dlastR = true;
                    break;
                }
            }
            if (!dlastR && outRn_[last] == 4) lastOutR = outR_[last][3];
        }
        LL inUB = g + sumInS + (last >= 0 ? adjG : (noIn == 1 ? (LL)0 : -minInS));
        LL outUB = g + (last >= 0 ? lastOutS : 0) + sumOutS - (noOut == 1 ? (LL)0 : minOutS);
        LL Gub = min(inUB, outUB);
        LL inLB = e + sumInR + (last >= 0 ? adjE : (noIn == 1 ? (LL)0 : -maxInR));
        LL outLB = e + (last >= 0 ? lastOutR : 0) + sumOutR - (noOut == 1 ? 0 : maxOutR);
        LL Elb = max(inLB, outLB);
        // joint G/E bound: F <= jointBase + (Wub-W0)/(1e6*QG0) - Clb/B (Clb applied below)
        double jointGE = 0.0;
        {
            LL minVW = (last >= 0 ? VW_[last] : VWdummy_);
            minRVW_ = LLONG_MAX;
            for (int i = 0; i < remN_; i++) {
                int x = remList_[i];
                if (VW_[x] < minVW) minVW = VW_[x];
                if (VW_[x] < minRVW_) minRVW_ = VW_[x];
            }
            LL gW = (LL)1000000 * g - 2 * QG0_ * e;
            LL Wub = gW + remUSumW_ + remVSumW_ + (last >= 0 ? VW_[last] : VWdummy_) - minVW;
            jointGE = jointBase_ + (double)(Wub - W0_) / (1000000.0 * (double)QG0_);
        }
        // cost LB stage 1: pairwise forced
        i128 Clb = c + Tcur * remPinSum_ + remPoutO_ + pairSum_;
        if (Clb > Bs) return;
        double ub = (Qsum_s + Gub > 0) ? log((double)(Qsum_s + Gub)) : 0.0;
        ub -= to_double(Clb) * invB_s + 0.002 * (double)Elb / 1000.0;
        {
            double ubJ = jointGE - to_double(Clb) * invB_s;
            if (ubJ < ub) ub = ubJ;
        }
        if (pos == 0) {
        }
        if (ub <= best_val + 1e-12) return;
        // cost LB stage 2: positional + Abel (nonneg only, gated by margin)
        if (nonneg_ && (ub - best_val < 0.08 || pos <= 4)) {
            int m = remN_;
            i128 skArr[BM + 2];
            skArr[0] = 0;
            for (int k = 1; k <= m; k++) skArr[k] = bitSmallest(k);
            skArr[m + 1] = skArr[m];
            i128 add = 0;
            for (int i = 0; i < m; i++) {
                int x = remList_[i];
                int k = e2_[x] - pos;
                i128 need = ancOSum_[x];
                if (k > 0) {
                    // smallest k O among R\{x} from skArr (see bitSmallest note)
                    i128 skk = skArr[k];
                    i128 sk1 = skArr[k + 1];
                    i128 use = ((i128)Os[x] <= sk1 - skk) ? (sk1 - (i128)Os[x]) : skk;
                    if (use > need) need = use;
                }
                add += (i128)pins[x] * need;
            }
            i128 Clb2 = c + Tcur * remPinSum_ + remPoutO_ + add;
            if (Clb2 > Clb) {
                Clb = Clb2;
                if (Clb > Bs) return;
                ub = (Qsum_s + Gub > 0) ? log((double)(Qsum_s + Gub)) : 0.0;
                ub -= to_double(Clb) * invB_s + 0.002 * (double)Elb / 1000.0;
                {
                    double ubJ = jointGE - to_double(Clb) * invB_s;
                    if (ubJ < ub) ub = ubJ;
                }
                if (ub <= best_val + 1e-12) return;
            }
        }
        // memo insert (Pareto frontier, capped pool)
        if ((int)pool_.size() < POOLCAP) {
            int sl = memoSlot(w0, w1, w2, last, true);
            if (sl >= 0) {
                int head = tab_[sl].head;
                int cnt = 0;
                for (int ei = head; ei >= 0; ei = pool_[ei].next) cnt++;
                if (cnt < 128) {
                    // drop entries dominated by new state
                    int prev = -1;
                    for (int ei = head; ei >= 0;) {
                        int nxt = pool_[ei].next;
                        if (g >= pool_[ei].g && e <= pool_[ei].e && c <= pool_[ei].c) {
                            if (prev < 0)
                                tab_[sl].head = nxt;
                            else
                                pool_[prev].next = nxt;
                        } else
                            prev = ei;
                        ei = nxt;
                    }
                    pool_.push_back({g, e, c, tab_[sl].head});
                    tab_[sl].head = (int)pool_.size() - 1;
                }
            }
        }
        // candidates (snapshot parent eff bounds into locals: child dfs
        // overwrites the member eff arrays, and the pre-bound below must use
        // this node's values)
        int pEffS[BM], pEffR[BM];
        bool pDef[BM];
        LL pRemUSumW = remUSumW_, pRemVSumW = remVSumW_, pMinRVW = minRVW_;
        for (int i = 0; i < remN_; i++) {
            int x = remList_[i];
            pEffS[x] = effInS_[x];
            pEffR[x] = effInR_[x];
            pDef[x] = defIn_[x];
        }
        int cand[BM];
        int nc = 0;
        if (forced >= 0) {
            cand[nc++] = forced;
        } else {
            for (int i = 0; i < remN_; i++) {
                int x = remList_[i];
                if (indeg_rem_[x] == 0 && pos >= e2_[x] && pos <= l2_[x]) {
                    if (last >= 0 && !eok_[last][x]) continue;
                    if (!defOut_[x] && remN_ > 1) continue;  // x must be final
                    cand[nc++] = x;
                }
            }
        }
        if (nc == 0) return;
        int inc = (pos < N) ? incNext_[pos] : -1;
        // score every candidate by its child pre-bound; recurse best-bound
        // first (incumbent-next wins ties) so strong incumbents land early
        struct CandSc {
            int x;
            double cub;
            LL cg;
            LL ce;
            i128 cc;
        };
        CandSc cs[BM];
        int ncs2 = 0;
        for (int i = 0; i < nc; i++) {
            int x = cand[i];
            LL cg = g + (last >= 0 ? Ss[(size_t)last * N + x] : 0);
            LL ce = e + (last >= 0 ? Rs[(size_t)last * N + x] : 0);
            i128 cc = c + (i128)pins[x] * Tcur + (i128)pouts[x] * Os[x];
            LL cGub = cg + (sumInS - (pDef[x] ? pEffS[x] : 0));
            LL cElb = ce + (sumInR - (pDef[x] ? pEffR[x] : 0));
            i128 cClb = cc + (Tcur + Os[x]) * (remPinSum_ - pins[x]) +
                        (remPoutO_ - (i128)pouts[x] * Os[x]) + (pairSum_ - rowSum_[x]);
            double cub = 1e100;
            if (cClb > Bs) continue;
            cub = (Qsum_s + cGub > 0) ? log((double)(Qsum_s + cGub)) : 0.0;
            cub -= to_double(cClb) * invB_s + 0.002 * (double)cElb / 1000.0;
            {
                LL cgW = (LL)1000000 * cg - 2 * QG0_ * ce;
                LL WubC = cgW + (pRemUSumW - UW_[x]) + pRemVSumW - pMinRVW;
                double cubJ = jointBase_ + (double)(WubC - W0_) / (1000000.0 * (double)QG0_) -
                              to_double(cClb) * invB_s;
                if (cubJ < cub) cub = cubJ;
            }
            if (cub <= best_val + 1e-12) continue;
            cs[ncs2++] = {x, cub, cg, ce, cc};
        }
        sort(cs, cs + ncs2, [&](const CandSc& A, const CandSc& B) {
            if (A.cub != B.cub) return A.cub > B.cub;
            if (A.x == inc) return true;
            if (B.x == inc) return false;
            return smithRank_[A.x] < smithRank_[B.x];
        });
        for (int i = 0; i < ncs2; i++) {
            int x = cs[i].x;
            place(x);
            cur_[pos] = x;
            ULL nw0 = w0, nw1 = w1, nw2 = w2;
            if (x < 64)
                nw0 |= 1ULL << x;
            else if (x < 128)
                nw1 |= 1ULL << (x - 64);
            else
                nw2 |= 1ULL << (x - 128);
            dfs(pos + 1, x, nw0, nw1, nw2, cs[i].cg, cs[i].ce, cs[i].cc, Tcur + Os[x]);
            unplace(x);
            if (aborted_) return;
        }
    }

    bool run(double deadline_t) {
        deadline_ = deadline_t;
        if (N <= 0) return true;
        if (N > BM) return false;
        if (elapsed() >= deadline_) return false;
        if ((int)best_order.size() != N) {
            best_order.clear();
            best_val = -1e100;
        } else {
            LL g, e;
            i128 c;
            full_eval(best_order, g, e, c);
            if (violations(best_order) == 0 && c <= Bs) {
                best_val = score_of(g, e, c);
                incG_ = g;
                incE_ = e;
            } else {
                best_order.clear();
                best_val = -1e100;
            }
        }
        if ((int)topo_.size() != N) return false;  // cyclic precedence: leave to heuristic
        for (int i = 0; i < N; i++) incNext_[i] = best_order.empty() ? topo_[i] : best_order[i];
        {  // v99 port: Smith rank (same comparator as v99 BBSearch::init)
            int sidx[BM];
            for (int i = 0; i < N; i++) sidx[i] = i;
            sort(sidx, sidx + N, [&](int a, int b) {
                __int128 l = (__int128)Os[a] * pins[b], r = (__int128)Os[b] * pins[a];
                return l != r ? l < r : a < b;
            });
            for (int i = 0; i < N; i++) smithRank_[sidx[i]] = i;
        }
        if (N == 1) {
            vector<int> o{0};
            LL g, e;
            i128 c;
            full_eval(o, g, e, c);
            if (violations(o) == 0 && c <= Bs) {
                double f = score_of(g, e, c);
                if (f > best_val) {
                    best_val = f;
                    best_order = o;
                }
            }
            return true;
        }
        for (int x = 0; x < N; x++)
            if (early_[x] > late_[x]) return true;
        nonneg_ = true;
        for (int i = 0; i < N; i++)
            if (pins[i] < 0 || Os[i] < 0) nonneg_ = false;
        // ancestors / descendants via topo order
        for (int i = 0; i < N; i++) {
            anc_[i][0] = anc_[i][1] = anc_[i][2] = 0;
        }
        for (int u : topo_) {
            for (int j = succ_off[u]; j < succ_off[u + 1]; j++) {
                int v = succ_flat[j];
                anc_[v][0] |= anc_[u][0];
                anc_[v][1] |= anc_[u][1];
                anc_[v][2] |= anc_[u][2];
                anc_[v][u >> 6] |= 1ULL << (u & 63);
            }
        }
        for (int i = 0; i < N; i++)
            for (int j = 0; j < N; j++)
                if (anc_[j][i >> 6] & (1ULL << (i & 63))) descList_[i].push_back(j);
        auto forcedBefore = [&](int a, int b) -> bool {  // a before b forced
            if (anc_[b][a >> 6] & (1ULL << (a & 63))) return true;
            return late_[a] < early_[b];
        };
        for (int a = 0; a < N; a++)
            for (int b = 0; b < N; b++) {
                if (a == b) {
                    eok_[a][b] = false;
                    continue;
                }
                bool ok = !forcedBefore(b, a) &&
                          max(early_[a], early_[b] - 1) <= min(late_[a], late_[b] - 1);
                eok_[a][b] = ok;
            }
        // top-4 edge lists
        for (int x = 0; x < N; x++) {
            int idx[BM];
            int m = 0;
            for (int y = 0; y < N; y++)
                if (y != x && eok_[y][x]) idx[m++] = y;
            sort(idx, idx + m,
                 [&](int a, int b) { return Ss[(size_t)a * N + x] > Ss[(size_t)b * N + x]; });
            inSn_[x] = min(m, 4);
            for (int k = 0; k < inSn_[x]; k++) {
                inS_[x][k] = Ss[(size_t)idx[k] * N + x];
                inSsrc_[x][k] = idx[k];
            }
            sort(idx, idx + m,
                 [&](int a, int b) { return Rs[(size_t)a * N + x] < Rs[(size_t)b * N + x]; });
            inRn_[x] = min(m, 4);
            for (int k = 0; k < inRn_[x]; k++) {
                inR_[x][k] = Rs[(size_t)idx[k] * N + x];
                inRsrc_[x][k] = idx[k];
            }
            m = 0;
            for (int y = 0; y < N; y++)
                if (y != x && eok_[x][y]) idx[m++] = y;
            sort(idx, idx + m,
                 [&](int a, int b) { return Ss[(size_t)x * N + a] > Ss[(size_t)x * N + b]; });
            outSn_[x] = min(m, 4);
            for (int k = 0; k < outSn_[x]; k++) {
                outS_[x][k] = Ss[(size_t)x * N + idx[k]];
                outStgt_[x][k] = idx[k];
            }
            sort(idx, idx + m,
                 [&](int a, int b) { return Rs[(size_t)x * N + a] < Rs[(size_t)x * N + b]; });
            outRn_[x] = min(m, 4);
            for (int k = 0; k < outRn_[x]; k++) {
                outR_[x][k] = Rs[(size_t)x * N + idx[k]];
                outRtgt_[x][k] = idx[k];
            }
        }
        // assignment duals via Hungarian on (N+1)x(N+1) with dummy source/target
        {
            int n = N + 1;
            const LL BIGC = (LL)400000000LL;
            static LL a[170][170];
            static LL u[171], v[171];
            static int p[171], way[171];
            static LL minv[171];
            static bool used[171];
            // v99 port trim: S/R hungarian duals removed (dead).
            // joint G/E duals: max assignment on W' = 1e6*S - 2*QG0*R
            QG0_ = max<LL>(1, Qsum_s + incG_);
            {
                const LL BIGC = (LL)400000000000000LL;
                LL Wmax = 0;
                for (int x = 0; x < N; x++)
                    for (int y = 0; y < N; y++)
                        if (x != y && eok_[x][y]) {
                            LL w = (LL)1000000 * Ss[(size_t)x * N + y] -
                                   2 * QG0_ * (LL)Rs[(size_t)x * N + y];
                            if (w > Wmax) Wmax = w;
                        }
                for (int i = 1; i <= n; i++) {
                    for (int j = 1; j <= n; j++) {
                        int x = i - 1, y = j - 1;
                        LL cst;
                        if (x == N || y == N)
                            cst = Wmax;  // dummy W'=0
                        else if (!eok_[x][y])
                            cst = BIGC;
                        else
                            cst = Wmax - ((LL)1000000 * Ss[(size_t)x * N + y] -
                                          2 * QG0_ * (LL)Rs[(size_t)x * N + y]);
                        a[i][j] = cst;
                    }
                }
                for (int i = 0; i <= n; i++) {
                    u[i] = 0;
                    v[i] = 0;
                    p[i] = 0;
                    way[i] = 0;
                }
                for (int i = 1; i <= n; i++) {
                    p[0] = i;
                    int j0 = 0;
                    for (int j = 0; j <= n; j++) {
                        minv[j] = (LL)4e18;
                        used[j] = false;
                    }
                    do {
                        used[j0] = true;
                        int i0 = p[j0], j1 = -1;
                        LL delta = (LL)4e18;
                        for (int j = 1; j <= n; j++)
                            if (!used[j]) {
                                LL cur = a[i0][j] - u[i0] - v[j];
                                if (cur < minv[j]) {
                                    minv[j] = cur;
                                    way[j] = j0;
                                }
                                if (minv[j] < delta) {
                                    delta = minv[j];
                                    j1 = j;
                                }
                            }
                        for (int j = 0; j <= n; j++) {
                            if (used[j]) {
                                u[p[j]] += delta;
                                v[j] -= delta;
                            } else
                                minv[j] -= delta;
                        }
                        j0 = j1;
                    } while (p[j0] != 0);
                    do {
                        int j1 = way[j0];
                        p[j0] = p[j1];
                        j0 = j1;
                    } while (j0);
                }
                LL mn = (LL)4e18;
                for (int x = 0; x < N; x++) {
                    VW_[x] = -u[x + 1];
                    if (VW_[x] < mn) mn = VW_[x];
                }
                VWdummy_ = -u[N + 1];
                if (VWdummy_ < mn) mn = VWdummy_;
                for (int x = 0; x < N; x++) VW_[x] -= mn;
                VWdummy_ -= mn;
                for (int y = 0; y < N; y++) UW_[y] = -v[y + 1] + Wmax + mn;
                remUSumW_ = remVSumW_ = 0;
                for (int i = 0; i < N; i++) {
                    remUSumW_ += UW_[i];
                    remVSumW_ += VW_[i];
                }
                W0_ = 0;
                if ((int)best_order.size() == N)
                    for (int i = 0; i + 1 < N; i++)
                        W0_ += (LL)1000000 * Ss[(size_t)best_order[i] * N + best_order[i + 1]] -
                               2 * QG0_ * (LL)Rs[(size_t)best_order[i] * N + best_order[i + 1]];
                jointBase_ = log((double)QG0_) - 0.002 * (double)incE_ / 1000.0;
            }
        }
        // pairwise matrix + initial sums
        pairSum_ = 0;
        remPinSum_ = 0;
        remPoutO_ = 0;
        for (int i = 0; i < N; i++) {
            rowSum_[i] = 0;
            ancOSum_[i] = 0;
            ancCnt_[i] = 0;
        }
        for (int a = 0; a < N; a++)
            for (int b = a + 1; b < N; b++) {
                i128 ab = (i128)pins[b] * Os[a];  // a before b
                i128 ba = (i128)pins[a] * Os[b];  // b before a
                i128 v;
                if (forcedBefore(a, b))
                    v = ab;
                else if (forcedBefore(b, a))
                    v = ba;
                else
                    v = min(ab, ba);
                PM_[a][b] = v;
                pairSum_ += v;
                rowSum_[a] += v;
                rowSum_[b] += v;
            }
        for (int i = 0; i < N; i++) {
            remPinSum_ += pins[i];
            remPoutO_ += (i128)pouts[i] * Os[i];
            for (int d : descList_[i]) {
                ancOSum_[d] += Os[i];
                ancCnt_[d]++;
            }
        }
        // O ranks + BIT
        for (int i = 0; i < N; i++) oSorted_[i] = i;
        sort(oSorted_, oSorted_ + N, [&](int a, int b) { return Os[a] < Os[b]; });
        for (int i = 0; i < N; i++) oRank_[oSorted_[i]] = i;
        memset(bitC_, 0, sizeof(bitC_));
        for (int i = 0; i <= BM; i++) bitS_[i] = 0;
        for (int i = 0; i < N; i++) bitAdd(oRank_[i], 1, (i128)Os[i]);
        // dynamic state init
        remN_ = N;
        for (int i = 0; i < N; i++) {
            remList_[i] = i;
            remPos_[i] = i;
            placed_[i] = false;
            indeg_rem_[i] = pred_off[i + 1] - pred_off[i];
            cntL_[i] = 0;
            cntE_[i] = 0;
        }
        cntL_[N] = 0;
        cntE_[N] = 0;
        for (int i = 0; i < N; i++) {
            cntL_[late_[i]]++;
            cntE_[early_[i]]++;
        }
        tab_.assign(TABN, {0, 0, 0, -1, -2});
        pool_.clear();
        pool_.reserve(1 << 20);
        dfs(0, -1, 0, 0, 0, 0, 0, (i128)0, (i128)L0s);
        return !aborted_;
    }
};

// v99 wrapper: heap-allocates the solver (struct ~0.6MB + 16MB memo table
// + up to ~22MB pool; v98 stack allocation risks overflow beside v99's
// heuristic frames), guards proof with bb_validate like run_bnb_upgraded,
// restores a fallback incumbent if best_order ends empty (BnbMid clears an
// invalid seed), syncs order_/G/E/cost/cur + lowcost for the polish tail.
bool bnb_exact_v99(double deadline_t) {
    if (N < 2 || N > BnbMidSolver::BM) return false;
    vector<int> saved_best = best_order;
    double saved_val = best_val;
    auto solver = make_unique<BnbMidSolver>();
    bool proved = solver->run(deadline_t);
    double vf;
    if (best_order.empty()) {
        if (!saved_best.empty()) {
            best_order = saved_best;
            best_val = saved_val;
        } else if ((int)order_.size() == N)
            best_order = order_;
        else
            best_order = topo_;
        proved = false;
    }
    if (proved && !bb_validate(best_order, vf)) proved = false;
    if ((int)best_order.size() == N) {
        order_ = best_order;
        rebuild();
        full_eval(order_, G, E, cost);
        cur = obj_of_ge(G, E, cost);
        if (cost < lowcost) {
            lowcost = cost;
            lowcost_order = order_;
        }
        if (bb_validate(best_order, vf)) best_val = vf;
    }
    return proved;
}

// ---------- constructions ----------
bool build_order(int mode, vector<int>& out) {
    vector<int> indeg = indeg0_;
    vector<char> placed(N, 0);
    out.clear();
    LL T = L0s;
    int prev = -1;
    LL pin_left = 0;
    for (auto p : pins) pin_left += p;
    int left = N;
    vector<int> cand;
    for (int k = 0; k < N; k++) {
        cand.clear();
        for (int i = 0; i < N; i++)
            if (!placed[i] && indeg[i] == 0 && early_[i] <= k && k <= late_[i]) cand.push_back(i);
        if (cand.empty()) return false;
        int pick = -1;
        if (mode == 4) {
            // Smith ratio priority with EDF urgency override
            int min_late = INT_MAX;
            for (int i : cand) min_late = min(min_late, late_[i]);
            bool any_urgent = false;
            for (int i : cand)
                if (late_[i] == min_late && late_[i] <= k + 2) any_urgent = true;
            double bestv = 1e100;
            for (int i : cand) {
                if (any_urgent && !(late_[i] == min_late && late_[i] <= k + 2)) continue;
                double v = (double)Os[i] / (double)(pins[i] + 1) + late_[i] * 0.001;
                if (v < bestv) {
                    bestv = v;
                    pick = i;
                }
            }
        } else if (mode == 5) {
            int min_late = INT_MAX;
            for (int i : cand) min_late = min(min_late, late_[i]);
            double bestv = -1e100;
            for (int i : cand) {
                double v =
                    -10.0 * (late_[i] - min_late) - (double)pins[i] * (double)T * invB_s * 0.3;
                if (prev >= 0) v += Ss[prev * N + i] / denom_s - 0.002 * Rs[prev * N + i] / 1000.0;
                if (v > bestv) {
                    bestv = v;
                    pick = i;
                }
            }
        } else {
            double avg_pin = left ? (double)pin_left / left : 0;
            int min_late = INT_MAX;
            for (int i : cand) min_late = min(min_late, late_[i]);
            double bestv = -1e100;
            for (int i : cand) {
                double v = -(double)pins[i] * (double)T * invB_s - (double)Os[i] * avg_pin * invB_s;
                if (prev >= 0) v += Ss[prev * N + i] / denom_s - 0.002 * Rs[prev * N + i] / 1000.0;
                if (mode == 0)
                    v -= 10.0 * (late_[i] - min_late);
                else
                    v -= 0.0004 * (late_[i] - k) + rnd() * 0.002;
                if (v > bestv) {
                    bestv = v;
                    pick = i;
                }
            }
            if (pick < 0) pick = cand[0];  // NaN guard: never index with -1
        }
        out.push_back(pick);
        placed[pick] = 1;
        T += Os[pick];
        pin_left -= pins[pick];
        left--;
        prev = pick;
        for (int v : succs[pick]) indeg[v]--;
    }
    return true;
}

vector<double> out_pot_;
// Chain-greedy construction: nearest-neighbour chaining on the true
// exchange rate with EDF urgency override (gain/risk-structured tests).
bool build_chain(double noise, vector<int>& out) {
    if ((int)out_pot_.size() != N) {
        out_pot_.assign(N, 0.0);
        for (int i = 0; i < N; i++) {
            double b = -1e100;
            for (int j = 0; j < N; j++)
                if (j != i) b = max(b, Ss[i * N + j] / denom_s - 0.002 * Rs[i * N + j] / 1000.0);
            out_pot_[i] = b;
        }
    }
    vector<int> indeg = indeg0_;
    vector<char> placed(N, 0);
    out.clear();
    int prev = -1;
    for (int k = 0; k < N; k++) {
        int pick = -1;
        double bestv = -1e100;
        bool any_must = false;
        for (int i = 0; i < N; i++)
            if (!placed[i] && indeg[i] == 0 && early_[i] <= k && k <= late_[i] && late_[i] == k)
                any_must = true;
        for (int i = 0; i < N; i++) {
            if (placed[i] || indeg[i] != 0 || early_[i] > k || k > late_[i]) continue;
            if (any_must && late_[i] != k) continue;
            double v = (prev >= 0)
                           ? (Ss[prev * N + i] / denom_s - 0.002 * Rs[prev * N + i] / 1000.0)
                           : out_pot_[i];
            v -= 0.0002 * (late_[i] - k);
            if (noise > 0) v += noise * (rnd() - 0.5);
            if (v > bestv) {
                bestv = v;
                pick = i;
            }
        }
        if (pick < 0) return false;
        out.push_back(pick);
        placed[pick] = 1;
        prev = pick;
        for (int v : succs[pick]) indeg[v]--;
    }
    return true;
}
// Smith-guided blend construction (ported from basin S2): z-normalised
// Smith/adjacency/cost/urgency priority with EDF slack pressure.
bool build_blend(double wS, double wA, double wC, double wU, double noise, vector<int>& out) {
    if ((int)out_pot_.size() != N) {
        out_pot_.assign(N, 0.0);
        for (int i = 0; i < N; i++) {
            double best = -1e100;
            for (int j = 0; j < N; j++)
                if (j != i) {
                    double v = Ss[i * N + j] / denom_s - 0.002 * Rs[i * N + j] / 1000.0;
                    if (v > best) best = v;
                }
            out_pot_[i] = best;
        }
    }
    vector<int> indeg = indeg0_;
    vector<char> placed(N, 0);
    out.clear();
    LL T = L0s;
    int prev = -1;
    LL pin_left = 0;
    for (auto pp : pins) pin_left += pp;
    int left = N;
    vector<int> cand;
    vector<double> cs, ca, cc, cu;
    for (int k = 0; k < N; k++) {
        cand.clear();
        for (int i = 0; i < N; i++)
            if (!placed[i] && indeg[i] == 0 && early_[i] <= k && k <= late_[i]) cand.push_back(i);
        if (cand.empty()) return false;
        double avg_pin = left ? (double)pin_left / left : 0;
        int m = (int)cand.size();
        cs.assign(m, 0);
        ca.assign(m, 0);
        cc.assign(m, 0);
        cu.assign(m, 0);
        for (int t = 0; t < m; t++) {
            int i = cand[t];
            cs[t] = -log(((double)Os[i] + 1.0) / ((double)pins[i] + 1.0));
            ca[t] = (prev >= 0) ? (Ss[prev * N + i] / denom_s - 0.002 * Rs[prev * N + i] / 1000.0)
                                : out_pot_[i];
            cc[t] = -((double)pins[i] * (double)T + (double)Os[i] * avg_pin) * invB_s;
            cu[t] = -(double)(late_[i] - k);
        }
        auto znorm = [&](vector<double>& v) {
            double mu = 0;
            for (double x : v) mu += x;
            mu /= max(1, (int)v.size());
            double var = 0;
            for (double x : v) var += (x - mu) * (x - mu);
            var /= max(1, (int)v.size());
            double sd = sqrt(var);
            if (sd < 1e-12) sd = 1.0;
            for (double& x : v) x = (x - mu) / sd;
        };
        znorm(cs);
        znorm(ca);
        znorm(cc);
        znorm(cu);
        bool any_must = false;
        for (int i : cand)
            if (late_[i] == k) any_must = true;
        int pick = cand[0];
        double bestv = -1e100;
        for (int t = 0; t < m; t++) {
            int i = cand[t];
            if (any_must && late_[i] != k) continue;
            double v = wS * cs[t] + wA * ca[t] + wC * cc[t] + wU * cu[t];
            v += wU * 2.5 * exp(-(double)(late_[i] - k) * 0.7);
            if (noise > 0) v += noise * (rnd() - 0.5) * 2.0;
            if (v > bestv) {
                bestv = v;
                pick = i;
            }
        }
        out.push_back(pick);
        placed[pick] = 1;
        T += Os[pick];
        pin_left -= pins[pick];
        left--;
        prev = pick;
        for (int v : succs[pick]) indeg[v]--;
    }
    return true;
}

vector<int> repair_order(vector<int> ord) {
    int cur_bad = violations(ord);
    while (cur_bad > 0) {
        bool moved = false;
        for (int a = 0; a + 1 < N; a++) {
            swap(ord[a], ord[a + 1]);
            int nb = violations(ord);
            if (nb < cur_bad) {
                cur_bad = nb;
                moved = true;
            } else
                swap(ord[a], ord[a + 1]);
        }
        if (!moved) break;
    }
    return ord;
}

// NEH-style insertion construction: items in Smith order, each at its best feasible slot

vector<vector<int>> top_succ, top_pred;
// ---------- anchored NEH constructions ----------
// C = order_ (feasible completion); P = placed sequence (subsequence of C).
// Slot i moves x in C to just before P[i]; feasible iff ins_range allows it;
// gain = exact d_obj. C stays feasible, so capped NEH still returns a valid order.
inline int neh_b(int x, const vector<int>& P, int i) {
    int a = pos_[x];
    if (P.empty()) return a;
    if (i < (int)P.size()) {
        int p = pos_[P[i]];
        return p - (a < p ? 1 : 0);
    }
    int p = pos_[P.back()];
    return p + (a > p ? 1 : 0);
}
inline bool neh_gain(int x, const vector<int>& P, int i, int bmin, int bmax, double& g, int& b,
                     LL& dG, LL& dE, i128& dc) {
    int a = pos_[x];
    b = neh_b(x, P, i);
    if (b < bmin || b > bmax) return false;
    if (b == a) {
        g = 0;
        dG = 0;
        dE = 0;
        dc = 0;
        return true;
    }
    if (!ins_delta_r(a, b, bmin, bmax, dG, dE, dc)) return false;
    g = d_obj(dG, dE, dc, cost + dc);
    return true;
}
inline void neh_put(int x, vector<int>& P, int i, int b, LL dG, LL dE, i128 dc) {
    int a = pos_[x];
    if (b != a) {
        do_insert(a, b);
        G += dG;
        E += dE;
        cost += dc;
        cur = obj_of_ge(G, E, cost);
    }
    P.insert(P.begin() + i, x);
}
// mode 0: fixed priority order; mode 2/3: regret-k dynamic order
bool build_nehx(const vector<int>& prio, int K, const vector<int>& seed, vector<int>& out,
                double cap_t, double noise) {
    if ((int)seed.size() != N) return false;
    vector<int> saved = order_;
    order_ = seed;
    rebuild();
    full_eval(order_, G, E, cost);
    cur = obj_of_ge(G, E, cost);
    vector<int> P;
    P.reserve(N);
    vector<char> placed(N, 0);
    vector<int> pidx(N, -1), slots;
    auto best_slot = [&](int x, double& g1, double& g2, double& g3, int& i1, int& b1, LL& dG1,
                         LL& dE1, i128& dc1) {
        int bmin, bmax;
        ins_range(x, bmin, bmax);
        int ps = (int)P.size();
        slots.clear();
        if (ps <= 70 || K == 0) {
            for (int i = 0; i <= ps; i++) slots.push_back(i);
        } else {
            int a = pos_[x], cs = ps;
            for (int i = 0; i < ps; i++)
                if (pos_[P[i]] > a) {
                    cs = i;
                    break;
                }
            slots.push_back(cs);
            for (int y : top_pred[x])
                if (placed[y]) {
                    slots.push_back(pidx[y]);
                    slots.push_back(pidx[y] + 1);
                }
            for (int y : top_succ[x])
                if (placed[y]) {
                    slots.push_back(pidx[y]);
                    slots.push_back(pidx[y] + 1);
                }
            for (int p : preds[x])
                if (placed[p]) slots.push_back(pidx[p] + 1);
            for (int s : succs[x])
                if (placed[s]) slots.push_back(pidx[s]);
            int step = max(1, ps / 10);
            for (int i = 0; i <= ps; i += step) slots.push_back(i);
            slots.push_back(0);
            slots.push_back(ps);
            sort(slots.begin(), slots.end());
            slots.erase(unique(slots.begin(), slots.end()), slots.end());
        }
        g1 = g2 = g3 = -1e100;
        i1 = -1;
        b1 = pos_[x];
        dG1 = 0;
        dE1 = 0;
        dc1 = 0;
        static int seenStamp[512];
        static int seenMark = 0;
        if (++seenMark == INT_MAX) {
            memset(seenStamp, 0, sizeof(seenStamp));
            seenMark = 1;
        }
        for (int i : slots) {
            if (i < 0 || i > ps) continue;
            int bb = neh_b(x, P, i);
            if (bb >= 0 && bb < 512) {
                if (seenStamp[bb] == seenMark) continue;
                seenStamp[bb] = seenMark;
            }
            double g;
            int b;
            LL dG, dE;
            i128 dc;
            if (!neh_gain(x, P, i, bmin, bmax, g, b, dG, dE, dc)) continue;
            if (g > g1) {
                g3 = g2;
                g2 = g1;
                g1 = g;
                i1 = i;
                b1 = b;
                dG1 = dG;
                dE1 = dE;
                dc1 = dc;
            } else if (g > g2) {
                g3 = g2;
                g2 = g;
            } else if (g > g3)
                g3 = g;
        }
    };
    if (K == 0) {
        for (int x : prio) {
            if (placed[x]) continue;
            double g1, g2, g3;
            int i1, b1;
            LL dG, dE;
            i128 dc;
            best_slot(x, g1, g2, g3, i1, b1, dG, dE, dc);
            if (i1 < 0) {
                i1 = (int)P.size();
                b1 = pos_[x];
                dG = 0;
                dE = 0;
                dc = 0;
            }
            neh_put(x, P, i1, b1, dG, dE, dc);
            placed[x] = 1;
            if ((int)P.size() % 32 == 0 && elapsed() >= cap_t) break;
        }
    } else {
        while ((int)P.size() < N) {
            double breg = -1e100;
            int bx = -1, bi = -1, bb = 0;
            LL bdG = 0, bdE = 0;
            i128 bdc = 0;
            for (int x = 0; x < N; x++) {
                if (placed[x]) continue;
                double g1, g2, g3;
                int i1, b1;
                LL dG, dE;
                i128 dc;
                best_slot(x, g1, g2, g3, i1, b1, dG, dE, dc);
                if (i1 < 0) continue;
                double reg =
                    (g2 <= -1e99 ? 2.0 : g1 - g2) + (K >= 3 ? (g3 <= -1e99 ? 2.0 : g1 - g3) : 0.0);
                if (noise > 0) reg += noise * (rnd() - 0.5);
                if (reg > breg) {
                    breg = reg;
                    bx = x;
                    bi = i1;
                    bb = b1;
                    bdG = dG;
                    bdE = dE;
                    bdc = dc;
                }
            }
            if (bx < 0) break;
            neh_put(bx, P, bi, bb, bdG, bdE, bdc);
            placed[bx] = 1;
            for (int i = bi; i < (int)P.size(); i++) pidx[P[i]] = i;
            if ((int)P.size() % 16 == 0 && elapsed() >= cap_t) break;
        }
    }
    out = order_;
    order_ = saved;
    rebuild();
    full_eval(order_, G, E, cost);
    cur = obj_of_ge(G, E, cost);
    return (int)out.size() == N && violations(out) == 0;
}
bool build_neh(const vector<int>& prio, const vector<int>& seed, vector<int>& out, double cap_t) {
    return build_nehx(prio, 0, seed, out, cap_t, 0.0);
}
bool build_neh_regret(int K, const vector<int>& seed, vector<int>& out, double cap_t,
                      double noise) {
    return build_nehx({}, K, seed, out, cap_t, noise);
}
// Smith-block construction: Sidney-lite blocks (ideal-closed, composite-ratio
// stopping); emit = global EDF on effective deadlines biased to block members.
vector<int> smith_prio_order() {
    vector<int> S(N);
    iota(S.begin(), S.end(), 0);
    sort(S.begin(), S.end(), [&](int a, int b) {
        __int128 l = (__int128)Os[a] * (pins[b] + 1), r = (__int128)Os[b] * (pins[a] + 1);
        return l != r ? l < r : late_[a] < late_[b];
    });
    return S;
}

// ---------- beam search construction ----------
// Speed version: states carry parent pointers (no per-state order copies),
// masks are 8 raw words, dedup is sort-based with a stored word hash.

// ---------- exact Pareto DP for tiny N ----------

// ---------- exact segment DP reoptimisation ----------

double seg_deadline_g = 4.90;
// Reoptimise window [a, a+L) exactly (linearised log, re-linearised).
// Returns true if the current order improved.
bool segment_dp(int a, int L) {
    if (L < 3 || a + L > N) return false;
    if (L > 18) L = 18;
    int items[18];
    for (int i = 0; i < L; i++) items[i] = order_[a + i];
    int prev = a > 0 ? order_[a - 1] : -1;
    int nxt = a + L < N ? order_[a + L] : -1;
    int predm[18] = {0};
    auto compute_predm = [&]() {
        for (int i = 0; i < L; i++) {
            int x = items[i];
            predm[i] = 0;
            for (int p : preds[x]) {
                int pp = pos_[p];
                if (a <= pp && pp < a + L) predm[i] |= 1 << (pp - a);
            }
        }
    };
    compute_predm();
    int M = 1 << L;
    static vector<LL> sumO;
    static vector<float> dp;
    static vector<signed char> par;
    static vector<int> validMask;
    static vector<int> touched;
    if ((int)sumO.size() < (1 << 18)) {
        sumO.assign(1 << 18, 0);
        dp.assign((size_t)(1 << 18) * 18, -1e30f);
        par.assign((size_t)(1 << 18) * 18, -1);
        validMask.assign(1 << 18, 0);
    }
    sumO[0] = 0;
    for (int m = 1; m < M; m++) {
        int b = __builtin_ctz((unsigned)m);
        sumO[m] = sumO[m & (m - 1)] + Os[items[b]];
    }
    // window-feasible item bits per slot offset k (position a+k)
    int winBits[18];
    for (int k = 0; k < L; k++) {
        int bits = 0, t = a + k;
        for (int i = 0; i < L; i++) {
            int x = items[i];
            if (lo_[x] <= t && t <= hi_[x]) bits |= 1 << i;
        }
        winBits[k] = bits;
    }
    // candidate bits per mask: items not in mask whose preds are all in mask.
    // Computed on the fly from predm via loop over unset bits is already cheap;
    // the big win is iterating only valid lasts and only candidate next items.
    bool improved_any = false;
    float* dpd = dp.data();
    signed char* pard = par.data();
    for (int round = 0; round < 3; round++) {
        float w = (float)(wG_mul / (double)max(1LL, Qsum_s + G));
        float wc = (float)(wC_mul * invB_s);
        float we = (float)(wE_mul * 0.002 / 1000.0);
        touched.clear();
        for (int i = 0; i < L; i++) {
            int x = items[i];
            if (predm[i] != 0) continue;
            if (!(winBits[0] & (1 << i))) continue;
            float v = 0;
            if (prev >= 0) v += w * Ss[prev * N + x] - we * Rs[prev * N + x];
            size_t id = (size_t)(1 << i) * L + i;
            if (dpd[id] <= -1e29f) {
                touched.push_back((int)id);
                validMask[1 << i] |= 1 << i;
            }
            dpd[id] = v;
            pard[id] = -1;
        }
        for (int mask = 1; mask < M; mask++) {
            int vm = validMask[mask];
            if (!vm) continue;
            if ((mask & 4095) == 0 && elapsed() >= seg_deadline_g) {
                for (int id : touched) dpd[id] = -1e30f;
                for (int m2 = 0; m2 < M; m2++) validMask[m2] = 0;
                return improved_any;
            }
            int k = __builtin_popcount((unsigned)mask);
            if (k >= L) continue;
            float sumOm = (float)sumO[mask];
            int cand = winBits[k] & ~mask;
            // iterate valid lasts
            while (vm) {
                int last = __builtin_ctz((unsigned)vm);
                vm &= vm - 1;
                float cur_v = dpd[(size_t)mask * L + last];
                int lx = items[last];
                int lxN = lx * N;
                int c = cand;
                while (c) {
                    int i = __builtin_ctz((unsigned)c);
                    c &= c - 1;
                    if (predm[i] & ~mask) continue;
                    int x = items[i];
                    float nv =
                        cur_v + w * Ss[lxN + x] - wc * (float)pins[x] * sumOm - we * Rs[lxN + x];
                    int nmask = mask | (1 << i);
                    size_t id = (size_t)nmask * L + i;
                    if (nv > dpd[id]) {
                        if (dpd[id] <= -1e29f) {
                            touched.push_back((int)id);
                            validMask[nmask] |= 1 << i;
                        }
                        dpd[id] = nv;
                        pard[id] = (signed char)last;
                    }
                }
            }
        }
        int full = M - 1;
        float bestv = -1e30f;
        int bestlast = -1;
        int vmf = validMask[full];
        while (vmf) {
            int last = __builtin_ctz((unsigned)vmf);
            vmf &= vmf - 1;
            float v = dpd[(size_t)full * L + last];
            if (nxt >= 0) v += w * Ss[items[last] * N + nxt] - we * Rs[items[last] * N + nxt];
            if (v > bestv) {
                bestv = v;
                bestlast = last;
            }
        }
        // reset DP state for next round / next call
        for (int id : touched) dpd[id] = -1e30f;
        for (int m2 = 0; m2 < M; m2++) validMask[m2] = 0;
        if (bestlast < 0) return improved_any;
        int seq[18];
        int mask = full, last = bestlast;
        for (int i = L - 1; i >= 0; i--) {
            seq[i] = items[last];
            int p = pard[(size_t)mask * L + last];
            mask &= ~(1 << last);
            last = p;
        }
        bool same = true;
        for (int i = 0; i < L; i++)
            if (seq[i] != items[i]) {
                same = false;
                break;
            }
        if (same) return improved_any;
        vector<int> cand = order_;
        for (int i = 0; i < L; i++) cand[a + i] = seq[i];
        LL cg, ce;
        i128 cc;
        full_eval(cand, cg, ce, cc);
        double cv = obj_of_ge(cg, ce, cc);
        if (cv > cur + 1e-12) {
            order_ = cand;
            rebuild();
            G = cg;
            E = ce;
            cost = cc;
            cur = cv;
            note_best();
            improved_any = true;
            for (int i = 0; i < L; i++) items[i] = order_[a + i];
            compute_predm();
            for (int k = 0; k < L; k++) {
                int bits = 0, t = a + k;
                for (int i = 0; i < L; i++) {
                    int x = items[i];
                    if (lo_[x] <= t && t <= hi_[x]) bits |= 1 << i;
                }
                winBits[k] = bits;
            }
            for (int m = 1; m < M; m++) {
                int b = __builtin_ctz((unsigned)m);
                sumO[m] = sumO[m & (m - 1)] + Os[items[b]];
            }
        } else {
            return improved_any;
        }
    }
    return improved_any;
}

// ---------- cost-aware multi-scalarisation segment DP ----------
// Scalar segment DP run under several cost weights (the plain weight plus
// penalty-inflated weights that approximate the budget kink at Bs). Each
// pass yields one candidate; the best by exact objective is accepted.
// Windows are ranked by Smith cost excess so passes run where cost
// headroom lives. Much cheaper than a true Pareto DP per window.

void segment_dp_sweep(double deadline_t, int L) {
    seg_deadline_g = deadline_t;
    if (N < L) L = N;
    if (L < 4) return;
    vector<int> starts;
    int stride = max(1, L / 2);
    for (int a = 0; a + L <= N; a += stride) starts.push_back(a);
    if (starts.empty() || starts.back() != N - L) starts.push_back(N - L);
    for (int i = (int)starts.size() - 1; i > 0; i--) swap(starts[i], starts[rrange(i + 1)]);
    for (int a : starts) {
        if (elapsed() >= deadline_t) return;
        segment_dp(a, L);
    }
}
// Smith window re-sort: re-order a window of 40-80 items by Smith ratio
// (O/pin) with intra-window precedence respected (Kahn, ratio tie-break);
// accept only on exact objective improvement. Targets C-family cost headroom.

// Cost-relocate sweep: move the most Smith-misplaced items toward their
// ratio-rank positions; exact-delta acceptance. Targets cost-bound families
// where adjacency-based candidate lists miss cost-driven moves.
void tabu_search(double deadline_t);
void vnd(double deadline_t, bool with_segdp);
void note_elite();

// ---------- VND ----------
// ---------- don't-look bits + candidate lists (speed layer) ----------
vector<char> dlb_inq;
vector<int> dlb_q;
size_t dlb_head = 0;
vector<int> seen_stamp;
int seen_cur = 1;

inline void dlb_push(int x) {
    if (!dlb_inq[x]) {
        dlb_inq[x] = 1;
        dlb_q.push_back(x);
    }
}
inline void dlb_reactivate(int l, int r, int moved_x) {
    int lo = max(0, l - 2), hi = min(N - 1, r + 2);
    for (int k = lo; k <= hi; k++) dlb_push(order_[k]);
    if (moved_x >= 0) {
        dlb_push(moved_x);
        for (int p : preds[moved_x]) dlb_push(p);
        for (int s : succs[moved_x]) dlb_push(s);
    }
}
void dlb_reset_all() {
    dlb_q.clear();
    dlb_head = 0;
    fill(dlb_inq.begin(), dlb_inq.end(), 0);
    vector<int> agents(N);
    iota(agents.begin(), agents.end(), 0);
    for (int i = N - 1; i > 0; i--) swap(agents[i], agents[rrange(i + 1)]);
    for (int x : agents) dlb_push(x);
}
bool relocate_dlb(double deadline_t) {
    bool improved = false;
    while (dlb_head < dlb_q.size()) {
        if ((dlb_head & 63) == 0 && elapsed() >= deadline_t) return improved;
        int x = dlb_q[dlb_head++];
        dlb_inq[x] = 0;
        int a = pos_[x];
        int bmin, bmax;
        ins_range(x, bmin, bmax);
        int best_b = -1;
        double best_dv = 1e-12;
        LL bdG = 0, bdE = 0;
        i128 bdc = 0;
        for (int b = bmin; b <= bmax; b++) {
            if (b == a) continue;
            LL dG, dE;
            i128 dc;
            if (!ins_delta_r(a, b, bmin, bmax, dG, dE, dc)) continue;
            double dv = d_obj(dG, dE, dc, cost + dc);
            if (dv > best_dv) {
                best_dv = dv;
                best_b = b;
                bdG = dG;
                bdE = dE;
                bdc = dc;
            }
        }
        if (best_b >= 0) {
            do_insert(a, best_b);
            G += bdG;
            E += bdE;
            cost += bdc;
            cur += best_dv;
            note_best();
            improved = true;
            dlb_reactivate(min(a, best_b), max(a, best_b), x);
        }
    }
    return improved;
}
bool swap_cand_sweep(double deadline_t) {
    bool improved = false;
    vector<int> agents(N);
    iota(agents.begin(), agents.end(), 0);
    for (int i = N - 1; i > 0; i--) swap(agents[i], agents[rrange(i + 1)]);
    int cand[80];
    for (int x : agents) {
        if (elapsed() >= deadline_t) return improved;
        int a = pos_[x];
        int nc = 0;
        seen_cur++;
        auto addb = [&](int b) {
            if (b >= 0 && b < N && b != a && seen_stamp[b] != seen_cur && nc < 80) {
                seen_stamp[b] = seen_cur;
                cand[nc++] = b;
            }
        };
        for (int p : top_pred[x]) {
            addb(pos_[p]);
            addb(pos_[p] + 1);
        }
        for (int s : top_succ[x]) {
            addb(pos_[s]);
            addb(pos_[s] - 1);
        }
        for (int b = max(0, a - 10); b <= min(N - 1, a + 10); b++) addb(b);
        int best_b = -1;
        double best_dv = 1e-12;
        LL bdG = 0, bdE = 0;
        i128 bdc = 0;
        for (int i = 0; i < nc; i++) {
            int b = cand[i];
            int aa = min(a, b), bb = max(a, b);
            LL dG, dE;
            i128 dc;
            if (!swap_delta(aa, bb, dG, dE, dc)) continue;
            double dv = d_obj(dG, dE, dc, cost + dc);
            if (dv > best_dv) {
                best_dv = dv;
                best_b = b;
                bdG = dG;
                bdE = dE;
                bdc = dc;
            }
        }
        if (best_b >= 0) {
            int aa = min(a, best_b), bb = max(a, best_b);
            do_swap(aa, bb);
            G += bdG;
            E += bdE;
            cost += bdc;
            cur += best_dv;
            note_best();
            improved = true;
            dlb_reactivate(aa, bb, x);
            dlb_reactivate(aa, bb, order_[aa]);
        }
    }
    return improved;
}
bool oropt_cand_sweep(double deadline_t, int Lmax) {
    bool improved = false;
    int cand[96];
    for (int L = 2; L <= Lmax; L++) {
        if (N <= L + 1) continue;
        vector<int> starts;
        for (int a = 0; a + L <= N; a++) starts.push_back(a);
        for (int i = (int)starts.size() - 1; i > 0; i--) swap(starts[i], starts[rrange(i + 1)]);
        for (int a : starts) {
            if (elapsed() >= deadline_t) return improved;
            int head = order_[a], tail = order_[a + L - 1];
            int nc = 0;
            seen_cur++;
            auto addt = [&](int t) {
                if (t >= 0 && t + L <= N && t != a && seen_stamp[t] != seen_cur && nc < 96) {
                    seen_stamp[t] = seen_cur;
                    cand[nc++] = t;
                }
            };
            for (int t = max(0, a - 24); t <= min(N - L, a + 24); t++) addt(t);
            for (int p : top_pred[head]) addt(pos_[p] + 1);
            for (int s : top_succ[tail]) addt(pos_[s] - L);
            for (int s : top_succ[head]) addt(pos_[s] - 1);
            for (int p : top_pred[tail]) addt(pos_[p] + 1 - L);
            int best_t = -1;
            double best_dv = 1e-12;
            LL bdG = 0, bdE = 0;
            i128 bdc = 0;
            for (int i = 0; i < nc; i++) {
                int t = cand[i];
                LL dG, dE;
                i128 dc;
                if (!seg_delta(a, L, t, dG, dE, dc)) continue;
                double dv = d_obj(dG, dE, dc, cost + dc);
                if (dv > best_dv) {
                    best_dv = dv;
                    best_t = t;
                    bdG = dG;
                    bdE = dE;
                    bdc = dc;
                }
            }
            if (best_t >= 0) {
                do_seg(a, L, best_t);
                G += bdG;
                E += bdE;
                cost += bdc;
                cur += best_dv;
                note_best();
                improved = true;
                dlb_reactivate(min(a, best_t), max(a, best_t) + L - 1, head);
            }
        }
    }
    return improved;
}

void relocate_sweep(double deadline_t) {
    vector<int> agents(N);
    iota(agents.begin(), agents.end(), 0);
    for (int i = N - 1; i > 0; i--) swap(agents[i], agents[rrange(i + 1)]);
    for (int x : agents) {
        if (elapsed() >= deadline_t) return;
        int a = pos_[x];
        int bmin, bmax;
        ins_range(x, bmin, bmax);
        int best_b = -1;
        double best_dv = 1e-12;
        LL bdG = 0, bdE = 0;
        i128 bdc = 0;
        for (int b = bmin; b <= bmax; b++) {
            if (b == a) continue;
            LL dG, dE;
            i128 dc;
            if (!ins_delta_r(a, b, bmin, bmax, dG, dE, dc)) continue;
            double dv = d_obj(dG, dE, dc, cost + dc);
            if (dv > best_dv) {
                best_dv = dv;
                best_b = b;
                bdG = dG;
                bdE = dE;
                bdc = dc;
            }
        }
        if (best_b >= 0) {
            do_insert(a, best_b);
            G += bdG;
            E += bdE;
            cost += bdc;
            cur += best_dv;
            note_best();
        }
    }
}

void swap_sweep(double deadline_t) {
    vector<int> agents(N);
    iota(agents.begin(), agents.end(), 0);
    for (int i = N - 1; i > 0; i--) swap(agents[i], agents[rrange(i + 1)]);
    for (int x : agents) {
        if (elapsed() >= deadline_t) return;
        int a = pos_[x];
        int best_b = -1;
        double best_dv = 1e-12;
        LL bdG = 0, bdE = 0;
        i128 bdc = 0;
        for (int b = 0; b < N; b++) {
            if (b == a) continue;
            int aa = min(a, b), bb = max(a, b);
            LL dG, dE;
            i128 dc;
            if (!swap_delta(aa, bb, dG, dE, dc)) continue;
            double dv = d_obj(dG, dE, dc, cost + dc);
            if (dv > best_dv) {
                best_dv = dv;
                best_b = b;
                bdG = dG;
                bdE = dE;
                bdc = dc;
            }
        }
        if (best_b >= 0) {
            int aa = min(a, best_b), bb = max(a, best_b);
            do_swap(aa, bb);
            G += bdG;
            E += bdE;
            cost += bdc;
            cur += best_dv;
            note_best();
        }
    }
}

void oropt_sweep(double deadline_t, int Lmax) {
    for (int L = 2; L <= Lmax; L++) {
        if (N <= L + 1) continue;
        vector<int> starts;
        for (int a = 0; a + L <= N; a++) starts.push_back(a);
        for (int i = (int)starts.size() - 1; i > 0; i--) swap(starts[i], starts[rrange(i + 1)]);
        for (int a : starts) {
            if (elapsed() >= deadline_t) return;
            int best_t = -1;
            double best_dv = 1e-12;
            LL bdG = 0, bdE = 0;
            i128 bdc = 0;
            for (int t = 0; t + L <= N; t++) {
                if (t == a) continue;
                LL dG, dE;
                i128 dc;
                if (!seg_delta(a, L, t, dG, dE, dc)) continue;
                double dv = d_obj(dG, dE, dc, cost + dc);
                if (dv > best_dv) {
                    best_dv = dv;
                    best_t = t;
                    bdG = dG;
                    bdE = dE;
                    bdc = dc;
                }
            }
            if (best_t >= 0) {
                do_seg(a, L, best_t);
                G += bdG;
                E += bdE;
                cost += bdc;
                cur += best_dv;
                note_best();
            }
        }
    }
}

bool segx_delta(int a, int L1, int b, int L2, LL& dG, LL& dE, i128& dcost) {
    if (L1 < 1 || L2 < 1 || a + L1 > b || b + L2 > N) return false;
    int m0 = a + L1, m1 = b;  // middle [m0, m1)
    // feasibility: no edges S1->M, S1->S2, M->S2
    for (int i = a; i < a + L1; i++) {
        int x = order_[i];
        for (int s : succs[x]) {
            int ps = pos_[s];
            if (ps >= m0 && ps < b + L2) return false;
        }
    }
    for (int i = b; i < b + L2; i++) {
        int x = order_[i];
        for (int q : preds[x]) {
            int pq = pos_[q];
            if (pq >= a && pq < b) return false;
        }
    }
    // windows
    for (int i = 0; i < L2; i++) {
        int x = order_[b + i];
        int np = a + i;
        if (np < lo_[x] || np > hi_[x]) return false;
    }
    int shift = L2 - L1;
    if (shift != 0) {
        for (int p = m0; p < m1; p++) {
            int x = order_[p];
            int np = p + shift;
            if (np < lo_[x] || np > hi_[x]) return false;
        }
    }
    for (int i = 0; i < L1; i++) {
        int x = order_[a + i];
        int np = b + L2 - L1 + i;
        if (np < lo_[x] || np > hi_[x]) return false;
    }
    // cost delta
    i128 sumO1 = preO[a + L1] - preO[a];
    i128 sumP1 = preP[a + L1] - preP[a];
    i128 sumOM = preO[m1] - preO[m0];
    i128 sumPM = preP[m1] - preP[m0];
    i128 sumO2 = preO[b + L2] - preO[b];
    i128 sumP2 = preP[b + L2] - preP[b];
    dcost = sumP1 * (sumOM + sumO2) + sumPM * (sumO2 - sumO1) - sumP2 * (sumOM + sumO1);
    // adjacency delta: boundary edges
    dG = 0;
    dE = 0;
    int s1f = order_[a], s1l = order_[a + L1 - 1];
    int s2f = order_[b], s2l = order_[b + L2 - 1];
    auto sub_edge = [&](int u, int v) {
        dG -= Ss[u * N + v];
        dE -= Rs[u * N + v];
    };
    auto add_edge = [&](int u, int v) {
        dG += Ss[u * N + v];
        dE += Rs[u * N + v];
    };
    if (a > 0) {
        sub_edge(order_[a - 1], s1f);
        add_edge(order_[a - 1], s2f);
    }
    if (m0 < m1) {
        sub_edge(s1l, order_[m0]);
        sub_edge(order_[m1 - 1], s2f);
        add_edge(s2l, order_[m0]);
        add_edge(order_[m1 - 1], s1f);
    } else {
        sub_edge(s1l, s2f);
        add_edge(s2l, s1f);
    }
    if (b + L2 < N) {
        sub_edge(s2l, order_[b + L2]);
        add_edge(s1l, order_[b + L2]);
    }
    return true;
}

void do_segx(int a, int L1, int b, int L2) {
    vector<int> seg1(order_.begin() + a, order_.begin() + a + L1);
    vector<int> seg2(order_.begin() + b, order_.begin() + b + L2);
    vector<int> mid(order_.begin() + a + L1, order_.begin() + b);
    int p = a;
    for (int x : seg2) order_[p++] = x;
    for (int x : mid) order_[p++] = x;
    for (int x : seg1) order_[p++] = x;
    rebuild();
}

// ---------- LKH-style variable-depth k-opt (SOP adaptation) ----------
// Orientation-preserving segment-permutation k-opt driven by LKH candidate
// lists (legal arcs ranked by S/(Q+G) - 0.002R), sequential gain-criterion
// DFS with backtracking (depth <= 5 segments), don't-look bits. Moves are
// evaluated with exact adjacency + pairwise cost deltas; hard budget reject.
vector<vector<int>> lkh_cand;
vector<int> lkh_cand_start;
vector<char> lkh_active;
vector<int> lkh_used_stamp;
int lkh_stamp = 0;
double lkh_alpha = 0.0;
bool lkh_ready = false;
long long lkh_nodes = 0;
inline double lkh_v(int u, int v) {
    return Ss[(size_t)u * N + v] * lkh_alpha - 0.002 * (Rs[(size_t)u * N + v] / 1000.0);
}
void lkh_init() {
    int W = (N + 63) / 64;
    static ULL anc[500][8], desc[500][8];
    for (int i = 0; i < N; i++)
        for (int w = 0; w < W; w++) {
            anc[i][w] = 0;
            desc[i][w] = 0;
        }
    for (int u : topo_)
        for (int v : succs[u]) {
            for (int w = 0; w < W; w++) anc[v][w] |= anc[u][w];
            anc[v][u >> 6] |= 1ULL << (u & 63);
        }
    for (int i = (int)topo_.size() - 1; i >= 0; i--) {
        int u = topo_[i];
        for (int v : succs[u]) {
            for (int w = 0; w < W; w++) desc[u][w] |= desc[v][w];
            desc[u][v >> 6] |= 1ULL << (v & 63);
        }
    }
    double g0 = (G > 0) ? (double)G : 25000.0 * max(1, N - 1);
    lkh_alpha = 1.0 / max(1.0, (double)Qsum_s + g0);
    lkh_cand.assign(N, {});
    vector<pair<double, int>> buf;
    buf.reserve(N);
    vector<double> bestIn(N, -1e100);
    // --- assignment duals (alpha) on legal arcs, (N+1)x(N+1) with dummy ---
    // (bestIn accumulated in the same legality loop)
    static double du_[500], dv_[500];
    static short legalBuf[500][500];
    static short legalCnt[500];
    {
        int n2 = N + 1;
        const LL BIGC = (LL)4e14;
        static LL cbuf[502 * 502];
        auto C = [&](int i, int j) -> LL& { return cbuf[i * 502 + j]; };
        fill_n(cbuf, n2 * 502, BIGC);
        LL K1 = (LL)(1e9 / max(1.0, (double)Qsum_s + g0) + 0.5);
        for (int u = 0; u < N; u++) legalCnt[u] = 0;
        for (int u = 0; u < N; u++)
            for (int v = 0; v < N; v++) {
                if (v == u) continue;
                if (anc[u][v >> 6] & (1ULL << (v & 63))) continue;
                bool fb = false;
                for (int w = 0; w < W; w++)
                    if (desc[u][w] & anc[v][w]) {
                        fb = true;
                        break;
                    }
                if (fb) continue;
                if (max(early_[u], early_[v] - 1) > min(late_[u], late_[v] - 1)) continue;
                LL val = (LL)Ss[(size_t)u * N + v] * K1 - (LL)Rs[(size_t)u * N + v] * 2000LL;
                C(u + 1, v) = -val;
                bestIn[v] = max(bestIn[v], lkh_v(u, v));
                legalBuf[u][legalCnt[u]++] = (short)v;
            }
        for (int i = 0; i < n2; i++) {
            C(0, i) = 0;
            C(i, N) = 0;
        }
        bool useAlpha = (family_g != 1);
        if (!useAlpha) {
            for (int u = 0; u < N; u++) {
                du_[u] = 0;
                dv_[u] = 0;
            }
        }
        if (useAlpha) {
            // Hungarian (min) with potentials, O(n^3)
            static LL uu[503], vv2[503], minv[503];
            static int p[503], way[503];
            static char used[503];
            for (int i = 0; i <= n2; i++) {
                uu[i] = 0;
                vv2[i] = 0;
                p[i] = 0;
            }
            const LL INFLL = (LL)4e18;
            for (int i = 1; i <= n2; i++) {
                p[0] = i;
                int j0 = 0;
                for (int j = 0; j <= n2; j++) {
                    minv[j] = INFLL;
                    used[j] = 0;
                }
                do {
                    used[j0] = 1;
                    int i0 = p[j0], j1 = -1;
                    LL delta = INFLL;
                    for (int j = 1; j <= n2; j++)
                        if (!used[j]) {
                            LL cur2 = C(i0 - 1, j - 1) - uu[i0] - vv2[j];
                            if (cur2 < minv[j]) {
                                minv[j] = cur2;
                                way[j] = j0;
                            }
                            if (minv[j] < delta) {
                                delta = minv[j];
                                j1 = j;
                            }
                        }
                    for (int j = 0; j <= n2; j++) {
                        if (used[j]) {
                            uu[p[j]] += delta;
                            vv2[j] -= delta;
                        } else
                            minv[j] -= delta;
                    }
                    j0 = j1;
                } while (p[j0] != 0);
                do {
                    int j1 = way[j0];
                    p[j0] = p[j1];
                    j0 = j1;
                } while (j0 != 0);
            }
            for (int u = 0; u < N; u++) du_[u] = (double)uu[u + 2] / 1e9;
            for (int v = 0; v < N; v++) dv_[v] = (double)vv2[v + 1] / 1e9;
        }
    }
    for (int u = 0; u < N; u++) {
        buf.clear();
        for (int t = 0; t < legalCnt[u]; t++) {
            int v = legalBuf[u][t];
            double vv = lkh_v(u, v);
            buf.push_back({vv - 0.5 * max(0.0, bestIn[v] - vv) + du_[u] + dv_[v] + vv, v});
        }
        int kk = min((int)buf.size(), 14);
        if (kk > 0) {
            nth_element(buf.begin(), buf.begin() + kk - 1, buf.end(),
                        [](const pair<double, int>& a, const pair<double, int>& b) {
                            return a.first > b.first;
                        });
            sort(buf.begin(), buf.begin() + kk,
                 [](const pair<double, int>& a, const pair<double, int>& b) {
                     return a.first > b.first;
                 });
            for (int t = 0; t < kk; t++) lkh_cand[u].push_back(buf[t].second);
        }
    }
    lkh_cand_start.clear();
    {
        vector<pair<double, int>> sb;
        for (int v = 0; v < N; v++)
            if (indeg0_[v] == 0 && !lkh_cand[v].empty())
                sb.push_back({lkh_v(v, lkh_cand[v][0]), v});
        int kk2 = min((int)sb.size(), 12);
        if (kk2 > 0)
            nth_element(sb.begin(), sb.begin() + kk2 - 1, sb.end(),
                        [](const pair<double, int>& a, const pair<double, int>& b) {
                            return a.first > b.first;
                        });
        for (int t = 0; t < kk2; t++) lkh_cand_start.push_back(sb[t].second);
    }
    lkh_active.assign(N, 1);
    lkh_used_stamp.assign(N, 0);
    lkh_ready = true;
}
// DFS state
int lk_l, lk_rmax, lk_nseg, lk_placed, lk_nodes_left;
int lk_segs[6][2];
int lk_best_segs[6][2];
int lk_best_nseg, lk_best_r;
double lk_gain, lk_best_dv, lk_deadline;
i128 lk_cap;
vector<int> lk_reactivate;
inline bool lk_used(int p) { return lkh_used_stamp[p] == lkh_stamp; }
bool lk_seg_ok(int s, int e) {
    int base = lk_l + lk_placed;
    for (int i = s; i < e; i++) {
        int x = order_[i];
        int np = base + (i - s);
        if (np < early_[x] || np > late_[x]) return false;
        for (int p : preds[x]) {
            int pp = pos_[p];
            if (pp >= lk_l && pp < s && !lk_used(pp)) return false;
        }
        for (int y : succs[x]) {
            int py = pos_[y];
            if (py >= lk_l && py < lk_rmax && lk_used(py)) return false;
        }
    }
    return true;
}
void lk_closure(int r) {
    // identity check: chosen segments already in original order
    bool ident = true;
    for (int j = 1; j < lk_nseg; j++)
        if (lk_segs[j][0] < lk_segs[j - 1][0]) {
            ident = false;
            break;
        }
    if (ident) return;
    // segment sums
    i128 sumO[6], sumP[6];
    for (int j = 0; j < lk_nseg; j++) {
        sumO[j] = preO[lk_segs[j][1]] - preO[lk_segs[j][0]];
        sumP[j] = preP[lk_segs[j][1]] - preP[lk_segs[j][0]];
    }
    // original internal cost: segments sorted by start
    int ord5[6];
    for (int j = 0; j < lk_nseg; j++) ord5[j] = j;
    sort(ord5, ord5 + lk_nseg, [&](int a, int b) { return lk_segs[a][0] < lk_segs[b][0]; });
    i128 orig = 0, nw = 0;
    for (int a = 0; a < lk_nseg; a++)
        for (int b = a + 1; b < lk_nseg; b++) orig += sumP[ord5[b]] * sumO[ord5[a]];
    for (int a = 0; a < lk_nseg; a++)
        for (int b = a + 1; b < lk_nseg; b++) nw += sumP[b] * sumO[a];
    i128 dc = nw - orig;
    if (cost + dc > lk_cap) return;
    LL dG = 0, dE = 0;
    auto sub_e = [&](int u, int v) {
        dG -= Ss[(size_t)u * N + v];
        dE -= Rs[(size_t)u * N + v];
    };
    auto add_e = [&](int u, int v) {
        dG += Ss[(size_t)u * N + v];
        dE += Rs[(size_t)u * N + v];
    };
    if (lk_l > 0) sub_e(order_[lk_l - 1], order_[lk_l]);
    for (int a = 0; a + 1 < lk_nseg; a++)
        sub_e(order_[lk_segs[ord5[a]][1] - 1], order_[lk_segs[ord5[a + 1]][0]]);
    if (r < N) sub_e(order_[r - 1], order_[r]);
    if (lk_l > 0) add_e(order_[lk_l - 1], order_[lk_segs[0][0]]);
    for (int a = 0; a + 1 < lk_nseg; a++)
        add_e(order_[lk_segs[a][1] - 1], order_[lk_segs[a + 1][0]]);
    if (r < N) add_e(order_[lk_segs[lk_nseg - 1][1] - 1], order_[r]);
    double dv = d_obj(dG, dE, dc, cost + dc);
    if (dv > 0.004) lk_nodes_left = 0;  // first-strong-move exit (LKH style)
    if (dv > lk_best_dv) {
        lk_best_dv = dv;
        lk_best_nseg = lk_nseg;
        lk_best_r = r;
        for (int j = 0; j < lk_nseg; j++) {
            lk_best_segs[j][0] = lk_segs[j][0];
            lk_best_segs[j][1] = lk_segs[j][1];
        }
    }
}
void lk_dfs(int tail) {
    if (lk_nodes_left-- <= 0) return;
    lkh_nodes++;
    if ((lkh_nodes & 255) == 0 && elapsed() >= lk_deadline) {
        lk_nodes_left = 0;
        return;
    }
    int r = lk_l;
    while (r < lk_rmax && lk_used(r)) r++;
    if (lk_nseg >= 2 && r - lk_l == lk_placed) lk_closure(r);
    if (lk_nseg >= 6) return;
    int starts[20];
    int ns = 0;
    auto add_start = [&](int s) {
        if (s < lk_l || s >= lk_rmax || lk_used(s)) return;
        for (int i = 0; i < ns; i++)
            if (starts[i] == s) return;
        if (ns < 20) starts[ns++] = s;
    };
    if (tail >= 0) {
        for (int v : lkh_cand[tail]) add_start(pos_[v]);
        add_start(pos_[tail] + 1);
    } else {
        for (int v : lkh_cand_start) add_start(pos_[v]);
    }
    add_start(r);  // gap segment start (first unused)
    static const int LSET[13] = {1, 2, 3, 4, 5, 6, 8, 10, 12, 16, 20, 24, 32};
    for (int si = 0; si < ns; si++) {
        int s = starts[si];
        int ge = s;
        while (ge < lk_rmax && !lk_used(ge)) ge++;
        for (int li = 0; li < 14; li++) {
            int len = (li < 13) ? LSET[li] : (ge - s);
            if (len < 1 || s + len > ge) continue;
            if (li == 13 && (ge - s > 40)) continue;
            int e = s + len;
            if (!lk_seg_ok(s, e)) continue;
            double g = lk_gain + (tail >= 0 ? lkh_v(tail, order_[s]) : 0.0) -
                       (s > 0 ? lkh_v(order_[s - 1], order_[s]) : 0.0);
            if (lk_nseg >= 1 && g < -0.06) continue;  // LKH gain criterion
            for (int p = s; p < e; p++) lkh_used_stamp[p] = lkh_stamp;
            lk_segs[lk_nseg][0] = s;
            lk_segs[lk_nseg][1] = e;
            lk_nseg++;
            lk_placed += len;
            double saved_gain = lk_gain;
            lk_gain = g;
            lk_dfs(order_[e - 1]);
            lk_gain = saved_gain;
            lk_nseg--;
            lk_placed -= len;
            for (int p = s; p < e; p++) lkh_used_stamp[p] = lkh_stamp - 1;
            if (lk_nodes_left <= 0) return;
        }
    }
}
bool lk_root(int l, int tail0) {
    lk_l = l;
#define LKH_SPAN 128
    lk_rmax = min(N, l + LKH_SPAN);
    lk_nseg = 0;
    lk_placed = 0;
    lk_gain = 0.0;
    lk_best_dv = 1e-12;
    lk_best_nseg = 0;
    lk_best_r = l;
    lk_nodes_left = 1500;
    lkh_stamp++;
    lk_dfs(tail0);
    if (lk_best_nseg < 2) return false;
    vector<int> cand = order_;
    int p = l;
    for (int j = 0; j < lk_best_nseg; j++)
        for (int i = lk_best_segs[j][0]; i < lk_best_segs[j][1]; i++) cand[p++] = order_[i];
    LL g2, e2;
    i128 c2;
    full_eval(cand, g2, e2, c2);
    if (c2 > lk_cap) return false;
    double dv2 = d_obj(g2 - G, e2 - E, c2 - cost, c2);
    if (dv2 <= 1e-12) return false;
    if (violations(cand) != 0) return false;
    order_ = cand;
    rebuild();
    G = g2;
    E = e2;
    cost = c2;
    cur = obj_of_ge(G, E, cost);
    note_best();
    lk_reactivate.clear();
    for (int i = max(0, l - 2); i < min(N, lk_best_r + 2); i++) lk_reactivate.push_back(order_[i]);
    return true;
}
void lkh_phase(double deadline_t, i128 cap) {
    if (N < 8) return;
    if (!lkh_ready) lkh_init();
    if (cost > cap) return;
    lk_cap = cap;
    lk_deadline = deadline_t;
    vector<int> q;
    q.reserve(N);
    for (int x = 0; x < N; x++)
        if (lkh_active[x]) q.push_back(x);
    lk_root(0, -1);
    for (int x : lk_reactivate)
        if (!lkh_active[x]) {
            lkh_active[x] = 1;
            q.push_back(x);
        }
    size_t qi = 0;
    while (qi < q.size() && elapsed() < deadline_t) {
        int u = q[qi++];
        if (!lkh_active[u]) continue;
        lkh_active[u] = 0;
        int l = pos_[u] + 1;
        if (l >= N) continue;
        if (lk_root(l, u)) {
            for (int x : lk_reactivate)
                if (!lkh_active[x]) {
                    lkh_active[x] = 1;
                    q.push_back(x);
                }
            if (cost > cap) break;
        }
    }
}

// ejection chains: DFS depth<=4 with gain pruning

void vnd(double deadline_t, bool with_segdp) {
    dlb_reset_all();
    int rounds = 0;
    while (elapsed() < deadline_t && rounds < 40) {
        rounds++;
        double before = cur;
        relocate_dlb(deadline_t);
        swap_cand_sweep(deadline_t);
        oropt_cand_sweep(deadline_t, pf_ormax);
        if (with_segdp) segment_dp_sweep(deadline_t, N <= 150 ? 14 : 13);
        if (cur <= before + 1e-12) {
            // fast neighbourhoods exhausted: confirm with one full round
            double fb = cur;
            relocate_sweep(deadline_t);
            swap_sweep(deadline_t);
            oropt_sweep(deadline_t, pf_ormax);
            if (cur <= fb + 1e-12) break;
            dlb_reset_all();
        }
    }
}

// ---------- dominance phases ----------

// ---------- robust tabu search (incremental best-move heap) ----------
// Per-item relocate/swap caches hold exact deltas; a lazy max-heap orders
// candidates by cached dv. After a move, only clearly-affected items are
// rescanned eagerly; others are marked suspect and rescanned when popped.
// Every applied move is re-verified with the exact delta functions.
void tabu_search_heap(double deadline_t) {
    double _tt0 = elapsed();
    vector<int> tabu_pos(N, -1000);
    vector<int> tabu_until(N, -1);
    vector<int> freq(N, 0);
    int maxfreq = 1;
    struct RCache {
        double dv;
        int b;
        LL dG, dE;
        i128 dc;
        bool valid;
        int ver;
    };
    struct SCache {
        double dv;
        int b;
        int y;
        LL dG, dE;
        i128 dc;
        bool valid;
        int ver;
    };
    vector<RCache> rc(N, {-1e100, -1, 0, 0, 0, false, 0});
    vector<SCache> sc(N, {-1e100, -1, -1, 0, 0, 0, false, 0});
    vector<char> suspect_r(N, 0), suspect_s(N, 0);
    vector<int> last_r_iter(N, -1000000), last_s_iter(N, -1000000);
    vector<vector<int>> bucket_r(N), bucket_s(N);
    struct HEnt {
        double key;
        int x;
        int kind;
        int ver;
    };
    struct HCmp {
        bool operator()(const HEnt& a, const HEnt& b) const { return a.key < b.key; }
    };
    priority_queue<HEnt, vector<HEnt>, HCmp> heap;
    int iter = 0;
    auto push_r = [&](int x) {
        if (rc[x].valid) heap.push({rc[x].dv, x, 0, rc[x].ver});
    };
    auto push_s = [&](int x) {
        if (sc[x].valid) heap.push({sc[x].dv, x, 1, sc[x].ver});
    };
    auto rescan_r = [&](int x, double invQG) {
        int a = pos_[x];
        int bmin, bmax;
        ins_range(x, bmin, bmax);
        RCache best{-1e100, -1, 0, 0, 0, false, rc[x].ver + 1};
        auto try_b = [&](int b) {
            if (b == a || b < bmin || b > bmax) return;
            LL dG, dE;
            i128 dc;

            if (!ins_delta_r(a, b, bmin, bmax, dG, dE, dc)) return;
            double dv = approx_dv(dG, dE, dc, cost + dc, invQG);
            if (dv > best.dv) best = {dv, b, dG, dE, dc, true, best.ver};
        };
        int cand[72];
        int nc = 0;
        seen_cur++;
        auto addb = [&](int b) {
            if (b >= bmin && b <= bmax && b != a && seen_stamp[b] != seen_cur && nc < 72) {
                seen_stamp[b] = seen_cur;
                cand[nc++] = b;
            }
        };
        for (int p : top_pred[x]) {
            addb(pos_[p]);
            addb(pos_[p] + 1);
        }
        for (int s : top_succ[x]) {
            addb(pos_[s]);
            addb(pos_[s] - 1);
        }
        for (int b = max(bmin, a - 6); b <= min(bmax, a + 6); b++) addb(b);
        if (rc[x].valid) {
            addb(rc[x].b);
            addb(rc[x].b - 1);
            addb(rc[x].b + 1);
        }
        addb(bmin);
        addb(bmax);
        for (int i = 0; i < nc; i++) try_b(cand[i]);
        rc[x] = best;
        suspect_r[x] = 0;
        last_r_iter[x] = iter;
        if (best.valid) bucket_r[best.b].push_back(x);
        push_r(x);
    };
    auto full_rescan_r = [&](int x, double invQG) {
        int a = pos_[x];
        int bmin, bmax;
        ins_range(x, bmin, bmax);
        RCache best{-1e100, -1, 0, 0, 0, false, rc[x].ver + 1};
        for (int b = bmin; b <= bmax; b++) {
            if (b == a) continue;
            LL dG, dE;
            i128 dc;

            if (!ins_delta_r(a, b, bmin, bmax, dG, dE, dc)) continue;
            double dv = approx_dv(dG, dE, dc, cost + dc, invQG);
            if (dv > best.dv) best = {dv, b, dG, dE, dc, true, best.ver};
        }
        rc[x] = best;
        suspect_r[x] = 0;
        last_r_iter[x] = iter;
        if (best.valid) bucket_r[best.b].push_back(x);
        push_r(x);
    };
    // best swap for x over the standard candidate set; tabu_filter applies
    // tabu+aspiration filtering (used when the raw best is tabu-blocked).
    struct SwapCand {
        bool found;
        int b;
        int y;
        LL dG, dE;
        i128 dc;
        double dv;
    };
    auto scan_swap = [&](int x, double invQG, bool tabu_filter) -> SwapCand {
        SwapCand best{false, -1, -1, 0, 0, 0, -1e100};
        int a = pos_[x];
        int xlo = lo_[x], xhi = hi_[x];
        for (int i = pred_off[x]; i < pred_off[x + 1]; i++) xlo = max(xlo, pos_[pred_flat[i]] + 1);
        for (int i = succ_off[x]; i < succ_off[x + 1]; i++) xhi = min(xhi, pos_[succ_flat[i]] - 1);
        if (xlo > xhi) return best;
        int cand_b[40];
        int nc = 0;
        seen_cur++;
        auto addcb = [&](int b) {
            if (b >= xlo && b <= xhi && b != a && seen_stamp[b] != seen_cur && nc < 38) {
                seen_stamp[b] = seen_cur;
                cand_b[nc++] = b;
            }
        };
        for (int p : top_pred[x]) {
            addcb(pos_[p]);
            addcb(pos_[p] + 1);
        }
        for (int s : top_succ[x]) {
            addcb(pos_[s]);
            addcb(pos_[s] - 1);
        }
        for (int b = max(0, a - 3); b < min(N, a + 4); b++) addcb(b);
        for (int ci = 0; ci < nc; ci++) {
            int b = cand_b[ci];
            int y = order_[b];
            int aa = min(a, b), bb = max(a, b);
            LL dG, dE;
            i128 dc;

            if (!swap_delta(aa, bb, dG, dE, dc)) continue;
            double dv = approx_dv(dG, dE, dc, cost + dc, invQG);
            if (tabu_filter) {
                bool tabu = (iter <= tabu_until[x] && abs(b - tabu_pos[x]) <= 2) ||
                            (iter <= tabu_until[y] && abs(a - tabu_pos[y]) <= 2);
                if (tabu) {
                    bool asp = false;
                    if (cost + dc <= Bs) {
                        if (wG_mul == 1.0 && wC_mul == 1.0 && wE_mul == 1.0 && cost <= Bs) {
                            double u = (double)dG * invQG;
                            double err =
                                (u > -0.5 && u < 0.5) ? u * u / (1.0 - fabs(u)) + 0.01 : 1e9;
                            if (cur + dv + err > best_val)
                                asp = score_of(G + dG, E + dE, cost + dc) > best_val + 1e-12;
                        } else {
                            asp = score_of(G + dG, E + dE, cost + dc) > best_val + 1e-12;
                        }
                    }
                    if (!asp) continue;
                }
            }
            if (dv > best.dv) best = {true, b, y, dG, dE, dc, dv};
        }
        return best;
    };
    auto rescan_s = [&](int x, double invQG) {
        SwapCand c = scan_swap(x, invQG, false);
        SCache ns{-1e100, -1, -1, 0, 0, 0, false, sc[x].ver + 1};
        if (c.found) ns = {c.dv, c.b, c.y, c.dG, c.dE, c.dc, true, ns.ver};
        sc[x] = ns;
        suspect_s[x] = 0;
        last_s_iter[x] = iter;
        if (ns.valid) bucket_s[ns.b].push_back(x);
        push_s(x);
    };
    auto aspirated = [&](LL dG, LL dE, i128 dc, double dv, double invQG) -> bool {
        if (cost + dc > Bs) return false;
        if (wG_mul == 1.0 && wC_mul == 1.0 && wE_mul == 1.0 && cost <= Bs) {
            double u = (double)dG * invQG;
            double err = (u > -0.5 && u < 0.5) ? u * u / (1.0 - fabs(u)) + 0.01 : 1e9;
            if (cur + dv + err > best_val)
                return score_of(G + dG, E + dE, cost + dc) > best_val + 1e-12;
            return false;
        }
        return score_of(G + dG, E + dE, cost + dc) > best_val + 1e-12;
    };
    // initial cache build
    {
        double invQG0 = 1.0 / (double)max(1LL, Qsum_s + G);
        for (int x = 0; x < N; x++) {
            rescan_r(x, invQG0);
            rescan_s(x, invQG0);
        }
    }
    int since_improve = 0;
    double local_best = cur;
    int rr_cursor = 0;
    int full_cursor = 0;
    vector<char> swap_ok(N, 0);
    vector<int> swap_drawn;
    swap_drawn.reserve(48);
    bool forced_refresh = false;
    while (true) {
        iter++;
        if ((iter & 15) == 0 && elapsed() >= deadline_t) break;
        double invQG = 1.0 / (double)max(1LL, Qsum_s + G);
        bool diversify = since_improve > 300;
        // segment moves (Or-opt L=2,3 + segx) as tabu candidates (unchanged)
        int seg_a = -1, seg_L = 0, seg_t = -1, segx_L2 = 0;
        double seg_adj = -1e100;
        LL segdG = 0, segdE = 0;
        i128 segdc = 0;
        if (since_improve > 25 || iter % 5 == 0) {
            double _pg0 = PHASE_T();
            for (int trial = 0; trial < 40; trial++) {
                int L1 = rint(1, 3), L2 = rint(1, 3);
                if (N <= L1 + L2 + 1) break;
                int a = rrange(N - L1 - L2 + 1);
                int b = a + L1 + rrange(N - L1 - L2 - a + 1);
                if (b + L2 > N) continue;
                LL dG, dE;
                i128 dc;

                if (!segx_delta(a, L1, b, L2, dG, dE, dc)) continue;
                double dv = approx_dv(dG, dE, dc, cost + dc, invQG);
                if (dv > seg_adj) {
                    seg_adj = dv;
                    seg_a = a;
                    seg_L = L1;
                    seg_t = b;
                    segdG = dG;
                    segdE = dE;
                    segdc = dc;
                    segx_L2 = L2;
                }
            }
            for (int trial = 0; trial < 120; trial++) {
                int L = rint(2, 4);
                if (N <= L + 1) break;
                int a = rrange(N - L + 1);
                int t = rrange(N - L + 1);
                if (t == a) continue;
                LL dG, dE;
                i128 dc;

                if (!seg_delta(a, L, t, dG, dE, dc)) continue;
                double dv = approx_dv(dG, dE, dc, cost + dc, invQG);
                if (dv > seg_adj) {
                    seg_adj = dv;
                    seg_a = a;
                    seg_L = L;
                    seg_t = t;
                    segdG = dG;
                    segdE = dE;
                    segdc = dc;
                    segx_L2 = 0;
                }
            }
        }
        // swap eligibility: 40 random items per iter (matches scan version's sampling)
        for (int x : swap_drawn) swap_ok[x] = 0;
        swap_drawn.clear();
        for (int i = 0; i < 40; i++) {
            int x = rrange(N);
            if (!swap_ok[x]) {
                swap_ok[x] = 1;
                swap_drawn.push_back(x);
            }
        }
        // heap selection: gather top admissible verified candidates
        struct Cand {
            int kind;
            int x;
            int b;
            LL dG, dE;
            i128 dc;
            double dv;
            double adj;
        };
        vector<Cand> gathered;
        vector<HEnt> deferred;
        int K = diversify ? 8 : 1;
        int pops = 0;
        bool time_out = false;
        double _ps0 = PHASE_T();
        while ((int)gathered.size() < K && !heap.empty() && pops < 600) {
            HEnt e = heap.top();
            heap.pop();
            pops++;

            if ((pops & 63) == 0 && elapsed() >= deadline_t) {
                time_out = true;
                deferred.push_back(e);
                break;
            }
            if (e.kind == 0) {
                int x = e.x;
                if (e.ver != rc[x].ver || !rc[x].valid) continue;
                if (suspect_r[x]) {
                    rescan_r(x, invQG);
                    continue;
                }
                double dv = approx_dv(rc[x].dG, rc[x].dE, rc[x].dc, cost + rc[x].dc, invQG);
                int b = rc[x].b;
                bool tabu = (iter <= tabu_until[x] && abs(b - tabu_pos[x]) <= 2);
                if (tabu && !aspirated(rc[x].dG, rc[x].dE, rc[x].dc, dv, invQG)) {
                    deferred.push_back(e);
                    continue;
                }
                if (gathered.empty() && !heap.empty() && dv < heap.top().key - 1e-12) {
                    heap.push({dv, x, 0, e.ver});
                    continue;
                }
                int a = pos_[x];
                int bmin, bmax;
                ins_range(x, bmin, bmax);
                LL dG, dE;
                i128 dc;

                if (b < bmin || b > bmax || !ins_delta_r(a, b, bmin, bmax, dG, dE, dc)) {
                    rescan_r(x, invQG);
                    continue;
                }
                if (dG != rc[x].dG || dE != rc[x].dE || dc != rc[x].dc) {
                    rescan_r(x, invQG);
                    continue;
                }
                double adj = dv;
                if (diversify) adj -= 0.002 * (double)freq[x] / maxfreq;
                gathered.push_back({0, x, b, dG, dE, dc, dv, adj});
                deferred.push_back(e);
            } else {
                int x = e.x;
                if (e.ver != sc[x].ver || !sc[x].valid) continue;
                if (!swap_ok[x]) {
                    deferred.push_back(e);
                    continue;
                }
                if (suspect_s[x]) {
                    rescan_s(x, invQG);
                    continue;
                }
                int b = sc[x].b;
                int y = sc[x].y;
                if (order_[b] != y) {
                    rescan_s(x, invQG);
                    continue;
                }
                double dv = approx_dv(sc[x].dG, sc[x].dE, sc[x].dc, cost + sc[x].dc, invQG);
                int a = pos_[x];
                bool tabu = (iter <= tabu_until[x] && abs(b - tabu_pos[x]) <= 2) ||
                            (iter <= tabu_until[y] && abs(a - tabu_pos[y]) <= 2);
                if (tabu && !aspirated(sc[x].dG, sc[x].dE, sc[x].dc, dv, invQG)) {
                    SwapCand fc = scan_swap(x, invQG, true);
                    if (fc.found) {
                        double adj = fc.dv;
                        if (diversify)
                            adj -= 0.002 * (double)(freq[x] + freq[fc.y]) / (2.0 * maxfreq);
                        gathered.push_back({1, x, fc.b, fc.dG, fc.dE, fc.dc, fc.dv, adj});
                    }
                    deferred.push_back(e);
                    continue;
                }
                if (gathered.empty() && !heap.empty() && dv < heap.top().key - 1e-12) {
                    heap.push({dv, x, 1, e.ver});
                    continue;
                }
                int aa = min(a, b), bb = max(a, b);
                LL dG, dE;
                i128 dc;

                if (!swap_delta(aa, bb, dG, dE, dc)) {
                    rescan_s(x, invQG);
                    continue;
                }
                if (dG != sc[x].dG || dE != sc[x].dE || dc != sc[x].dc) {
                    rescan_s(x, invQG);
                    continue;
                }
                double adj = dv;
                if (diversify) adj -= 0.002 * (double)(freq[x] + freq[y]) / (2.0 * maxfreq);
                gathered.push_back({1, x, b, dG, dE, dc, dv, adj});
                deferred.push_back(e);
            }
        }

        for (auto& e : deferred) heap.push(e);
        if (time_out) break;
        if (gathered.empty()) {
            if (!forced_refresh) {
                forced_refresh = true;
                for (int x = 0; x < N; x++) {
                    full_rescan_r(x, invQG);
                    rescan_s(x, invQG);
                }
                continue;
            }
            break;
        }
        forced_refresh = false;
        Cand best_c = gathered[0];
        for (auto& c : gathered)
            if (c.adj > best_c.adj) best_c = c;
        int lo_k, hi_k;
        int moved_items[8];
        int nmoved = 0;
        double _pa0 = PHASE_T();
        if (seg_a >= 0 && seg_adj > best_c.adj) {
            double dv = d_obj(segdG, segdE, segdc, cost + segdc);
            for (int i = 0; i < seg_L; i++) moved_items[nmoved++] = order_[seg_a + i];
            if (segx_L2 > 0) {
                for (int i = 0; i < segx_L2; i++) moved_items[nmoved++] = order_[seg_t + i];
                do_segx(seg_a, seg_L, seg_t, segx_L2);
            } else {
                do_seg(seg_a, seg_L, seg_t);
            }
            G += segdG;
            E += segdE;
            cost += segdc;
            cur += dv;
            int tenure = rint(15, 50);
            for (int i = 0; i < nmoved; i++) {
                int mi = moved_items[i];
                tabu_pos[mi] = pos_[mi];
                tabu_until[mi] = iter + tenure;
                freq[mi]++;
                if (freq[mi] > maxfreq) maxfreq = freq[mi];
            }
            lo_k = min(seg_a, seg_t);
            hi_k = max(seg_a + seg_L, seg_t + max(seg_L, segx_L2)) - 1;
        } else if (best_c.kind == 1) {
            int x = best_c.x;
            int a = pos_[x];
            int b = best_c.b;
            int aa = min(a, b), bb = max(a, b);
            int xi = order_[aa], yi = order_[bb];
            double dv = d_obj(best_c.dG, best_c.dE, best_c.dc, cost + best_c.dc);
            do_swap(aa, bb);
            G += best_c.dG;
            E += best_c.dE;
            cost += best_c.dc;
            cur += dv;
            int tenure = rint(15, 50);
            tabu_pos[xi] = aa;
            tabu_until[xi] = iter + tenure;
            tabu_pos[yi] = bb;
            tabu_until[yi] = iter + tenure;
            freq[xi]++;
            if (freq[xi] > maxfreq) maxfreq = freq[xi];
            freq[yi]++;
            if (freq[yi] > maxfreq) maxfreq = freq[yi];
            moved_items[nmoved++] = xi;
            moved_items[nmoved++] = yi;
            lo_k = aa;
            hi_k = bb;
        } else {
            int x = best_c.x;
            int a = pos_[x];
            int b = best_c.b;
            double dv = d_obj(best_c.dG, best_c.dE, best_c.dc, cost + best_c.dc);
            do_insert(a, b);
            G += best_c.dG;
            E += best_c.dE;
            cost += best_c.dc;
            cur += dv;
            int tenure = rint(15, 50);
            tabu_pos[x] = a;
            tabu_until[x] = iter + tenure;
            freq[x]++;
            if (freq[x] > maxfreq) maxfreq = freq[x];
            moved_items[nmoved++] = x;
            lo_k = min(a, b);
            hi_k = max(a, b);
        }
        note_best();
        if (cur > local_best + 1e-12) {
            local_best = cur;
            since_improve = 0;
        } else
            since_improve++;

        lo_k = max(0, lo_k);
        hi_k = min(N - 1, hi_k);
        // affected marking: suspect first, then eager rescan of moved + windows
        double invQG2 = 1.0 / (double)max(1LL, Qsum_s + G);
        double _pr0 = PHASE_T();
        for (int k = lo_k; k <= hi_k; k++) {
            suspect_r[order_[k]] = 1;
            suspect_s[order_[k]] = 1;
        }
        for (int i = 0; i < nmoved; i++) {
            int mi = moved_items[i];
            for (int i2 = pred_off[mi]; i2 < pred_off[mi + 1]; i2++) {
                suspect_r[pred_flat[i2]] = 1;
                suspect_s[pred_flat[i2]] = 1;
            }
            for (int i2 = succ_off[mi]; i2 < succ_off[mi + 1]; i2++) {
                suspect_r[succ_flat[i2]] = 1;
                suspect_s[succ_flat[i2]] = 1;
            }
        }
        for (int p = max(0, lo_k - 2); p <= min(N - 1, hi_k + 2); p++) {
            for (int x : bucket_r[p])
                if (rc[x].valid && rc[x].b == p) suspect_r[x] = 1;
            bucket_r[p].clear();
            for (int x : bucket_s[p])
                if (sc[x].valid && sc[x].b == p) suspect_s[x] = 1;
            bucket_s[p].clear();
        }
        auto eager = [&](int x) {
            if (suspect_r[x] || last_r_iter[x] < iter) rescan_r(x, invQG2);
            if (suspect_s[x] || last_s_iter[x] < iter) rescan_s(x, invQG2);
        };
        for (int i = 0; i < nmoved; i++) eager(moved_items[i]);
        for (int k = max(0, lo_k - 2); k <= min(N - 1, lo_k + 2); k++) eager(order_[k]);
        for (int k = max(0, hi_k - 2); k <= min(N - 1, hi_k + 2); k++) eager(order_[k]);
        // rotating rescan slice (bounds staleness of non-suspect entries)
        for (int j = 0; j < 2; j++) {
            int x = rr_cursor % N;
            rr_cursor++;
            if (last_r_iter[x] < iter) rescan_r(x, invQG2);
            if (last_s_iter[x] < iter) rescan_s(x, invQG2);
        }
        // rotating full-range rescan (replaces periodic full refresh)
        if (iter % 4 == 0) {
            int x = full_cursor % N;
            full_cursor++;
            full_rescan_r(x, invQG2);
        }

        if (iter % 50 == 0) {
            if (cost > Bs)
                lambda_pen = min(60.0, lambda_pen * 1.25);
            else
                lambda_pen = max(0.5, lambda_pen / 1.15);
            cur = obj_of_ge(G, E, cost);
            // rebuild heap keys from stored deltas (deltas unchanged)
            priority_queue<HEnt, vector<HEnt>, HCmp> fresh;
            heap.swap(fresh);
            double invQG3 = 1.0 / (double)max(1LL, Qsum_s + G);
            for (int x = 0; x < N; x++) {
                if (rc[x].valid) {
                    rc[x].dv = approx_dv(rc[x].dG, rc[x].dE, rc[x].dc, cost + rc[x].dc, invQG3);
                    push_r(x);
                }
                if (sc[x].valid) {
                    sc[x].dv = approx_dv(sc[x].dG, sc[x].dE, sc[x].dc, cost + sc[x].dc, invQG3);
                    push_s(x);
                }
            }
        }
    }
}

void tabu_search(double deadline_t) { tabu_search_heap(deadline_t); }

// ---------- simulated annealing phase ----------

// ---------- ALNS ----------
double lns_w[9] = {1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0};
vector<bitset<500>> pred_mask_all, succ_mask_all;

void lns_round(int q, double guard_t) {
    if (elapsed() >= guard_t) return;
    if (q > N - 1) q = N - 1;
    if (q < 1) q = 1;
    int wop = -1;
    vector<int> backup = order_;
    LL bG = G, bE = E;
    i128 bcost = cost;
    double bcur = cur;
    vector<int> brank(N);
    for (int k = 0; k < N; k++) brank[backup[k]] = k;
    double prev_best = best_val;
    const int nops = 9;
    double tot_w = 0;
    for (int i = 0; i < nops; i++) tot_w += lns_w[i];
    double r = rnd() * tot_w;
    int op = 0;
    for (int i = 0; i < nops; i++) {
        r -= lns_w[i];
        if (r <= 0) {
            op = i;
            break;
        }
    }
    bool greedy_repair = false;
    wop = op;
    if (op == 7) {
        // iterated-greedy style: bigger destroy, greedy repair
        greedy_repair = true;
        q = max(q, (int)(N * (0.15 + rnd() * 0.18)));
        if (q > N - 1) q = N - 1;
        op = (rnd() < 0.5) ? 0 : 3;  // worst or random destroy
        // fall through with greedy repair; weights tracked under index 7
    }
    if (op == 6) {
        // window destroy + exact segment-DP repair
        int L = rint(12, 16);
        if (L > N) L = N;
        int a = rrange(N - L + 1);
        segment_dp(a, L);
        int L2 = rint(12, 16);
        if (L2 > N) L2 = N;
        int a2 = rrange(N - L2 + 1);
        segment_dp(a2, L2);
        lns_w[wop] = lns_w[wop] * 0.85 + 0.15 * (best_val > prev_best ? 3.0 : 1.0);
        return;
    }
    vector<int> removed;
    if (op == 0) {
        vector<pair<double, int>> scored;
        for (int k = 0; k < N; k++) {
            int x = order_[k];
            double v = 0;
            if (k > 0)
                v += Ss[order_[k - 1] * N + x] -
                     0.002 * Rs[order_[k - 1] * N + x] * denom_s / 1000.0;
            if (k + 1 < N)
                v += Ss[x * N + order_[k + 1]] -
                     0.002 * Rs[x * N + order_[k + 1]] * denom_s / 1000.0;
            scored.push_back({v, x});
        }
        sort(scored.begin(), scored.end());
        double p_exp = 2.5 + rnd() * 1.5;
        while ((int)removed.size() < q && !scored.empty()) {
            int idx = (int)(scored.size() * pow(rnd(), p_exp));
            if (idx >= (int)scored.size()) idx = (int)scored.size() - 1;
            removed.push_back(scored[idx].second);
            scored.erase(scored.begin() + idx);
        }
    } else if (op == 1) {
        int seed = rrange(N), sx = order_[seed];
        vector<pair<double, int>> rel;
        for (int k = 0; k < N; k++) {
            int x = order_[k];
            if (x == sx) continue;
            rel.push_back(
                {abs(k - seed) * 2.0 - (Ss[sx * N + x] + Ss[x * N + sx]) * 0.05 + rnd() * 8.0, x});
        }
        sort(rel.begin(), rel.end());
        removed.push_back(sx);
        for (int i = 0; i < q - 1 && i < (int)rel.size(); i++) removed.push_back(rel[i].second);
    } else if (op == 4) {
        double p_exp = 3.0 + rnd() * 2.0;
        double denomG = (double)max(1LL, Qsum_s + G);
        int seed = rrange(N);
        vector<char> in_rem(N, 0);
        removed.push_back(order_[seed]);
        in_rem[order_[seed]] = 1;
        while ((int)removed.size() < q) {
            int ref = removed[rrange((int)removed.size())];
            vector<pair<double, int>> cand;
            for (int k = 0; k < N; k++) {
                int x = order_[k];
                if (in_rem[x]) continue;
                double ws = (Ss[ref * N + x] + Ss[x * N + ref]) -
                            0.002 * (Rs[ref * N + x] + Rs[x * N + ref]) * denomG / 1000.0;
                double synergy = ws / 200000.0;
                int shared = (int)(pred_mask_all[ref] & pred_mask_all[x]).count() +
                             (int)(succ_mask_all[ref] & succ_mask_all[x]).count();
                int direct = (pred_mask_all[ref].test(x) || succ_mask_all[ref].test(x)) ? 1 : 0;
                double relv = 0.6 * abs(k - pos_[ref]) / (double)N - 0.9 * synergy - 0.12 * shared -
                              0.25 * direct;
                cand.push_back({relv, x});
            }
            if (cand.empty()) break;
            sort(cand.begin(), cand.end());
            int idx = (int)(cand.size() * pow(rnd(), p_exp));
            if (idx >= (int)cand.size()) idx = (int)cand.size() - 1;
            int x = cand[idx].second;
            removed.push_back(x);
            in_rem[x] = 1;
        }
    } else if (op == 5) {
        // ratio-inversion removal: items with many Smith inversions
        vector<pair<double, int>> scored;
        for (int k = 0; k < N; k++) {
            int x = order_[k];
            LL inv = 0;
            for (int j = 0; j < N; j++) {
                if (j == k) continue;
                int y = order_[j];
                __int128 l = (__int128)Os[x] * (pins[y] + 1);
                __int128 rr = (__int128)Os[y] * (pins[x] + 1);
                // x should come before y if ratio_x < ratio_y
                if (l < rr && j < k) inv++;
                if (l > rr && j > k) inv++;
            }
            scored.push_back({-(double)inv + rnd() * 4.0, x});
        }
        sort(scored.begin(), scored.end());
        for (int i = 0; i < q && i < (int)scored.size(); i++) removed.push_back(scored[i].second);
    } else if (op == 8) {
        // marginal-cost removal: items whose presence costs most
        vector<pair<double, int>> scored;
        LL totP = preP[N];
        for (int k = 0; k < N; k++) {
            int x = order_[k];
            i128 mc = (i128)pins[x] * (L0s + preO[k]) + (i128)Os[x] * (totP - preP[k + 1]);
            double v = -to_double(mc) * invB_s;
            // adjacency bonus keeps good neighbours
            double adj = 0;
            if (k > 0) adj += Ss[order_[k - 1] * N + x];
            if (k + 1 < N) adj += Ss[x * N + order_[k + 1]];
            v += adj / denom_s * 0.5 + rnd() * 0.02;
            scored.push_back({v, x});
        }
        sort(scored.begin(), scored.end());
        double p_exp = 2.5 + rnd() * 1.5;
        while ((int)removed.size() < q && !scored.empty()) {
            int idx = (int)(scored.size() * pow(rnd(), p_exp));
            if (idx >= (int)scored.size()) idx = (int)scored.size() - 1;
            removed.push_back(scored[idx].second);
            scored.erase(scored.begin() + idx);
        }
    } else if (op == 2) {
        int a = rrange(max(1, N - q + 1));
        for (int i = 0; i < q; i++) removed.push_back(order_[a + i]);
    } else {
        vector<int> idx(N);
        iota(idx.begin(), idx.end(), 0);
        for (int i = N - 1; i > 0; i--) swap(idx[i], idx[rrange(i + 1)]);
        for (int i = 0; i < min(q, N); i++) removed.push_back(order_[idx[i]]);
    }
    vector<char> rem_set(N, 0);
    for (int x : removed) rem_set[x] = 1;
    vector<int> partial;
    for (int x : order_)
        if (!rem_set[x]) partial.push_back(x);
    order_ = partial;
    {
        int n = (int)order_.size();
        for (int k = 0; k < n; k++) {
            pos_[order_[k]] = k;
            preO[k + 1] = preO[k] + Os[order_[k]];
            preP[k + 1] = preP[k] + pins[order_[k]];
        }
        refresh_adj(0, n - 1);
    }
    full_eval(order_, G, E, cost);
    cur = obj_of_ge(G, E, cost);
    vector<int> pending = removed;
    vector<char> in_pending(N, 0);
    for (int x : pending) in_pending[x] = 1;
    bool ok = true;
    vector<int> badL, badR, badLp, badRp, preMaxLo, sufMinHi;
    auto build_prefix = [&]() {
        int n = (int)order_.size();
        int rem_after = (int)pending.size() - 1;
        badL.assign(n + 1, 0);
        badR.assign(n + 1, 0);
        badLp.assign(n + 1, 0);
        badRp.assign(n + 1, 0);
        preMaxLo.assign(n + 1, 0);
        sufMinHi.assign(n + 1, N + 5);
        for (int k = 0; k < n; k++) {
            int m = order_[k];
            badL[k + 1] = badL[k] + (lo_[m] > k + 1 + rem_after ? 1 : 0);
            badR[k + 1] = badR[k] + (hi_[m] < k + 1 ? 1 : 0);
            badLp[k + 1] = badLp[k] + (lo_[m] > k + rem_after ? 1 : 0);
            badRp[k + 1] = badRp[k] + (hi_[m] < k ? 1 : 0);
            preMaxLo[k + 1] = max(preMaxLo[k], lo_[m]);
        }
        for (int k = n - 1; k >= 0; k--) sufMinHi[k] = min(sufMinHi[k + 1], hi_[order_[k]]);
    };
    auto scan_x = [&](int x, double& v1dv, int& v1b, LL& v1G, LL& v1E, i128& v1c, double& v2dv,
                      double& v3dv) -> bool {
        int n = (int)order_.size();
        int rem_after = (int)pending.size() - 1;
        int mp = -1, ms = n;
        for (int p : preds[x])
            if (!in_pending[p] && pos_[p] > mp) mp = pos_[p];
        for (int s : succs[x])
            if (!in_pending[s] && pos_[s] < ms) ms = pos_[s];
        bool found = false;
        v1dv = -1e100;
        v2dv = -1e100;
        v3dv = -1e100;
        v1b = -1;
        for (int b = mp + 1; b <= ms; b++) {
            if (lo_[x] > b + rem_after || hi_[x] < b) continue;
            if (badL[n] - badL[b] > 0 || badR[n] - badR[b] > 0) continue;
            if (badLp[b] > 0 || badRp[b] > 0) continue;
            if (lo_[x] >= sufMinHi[b] || preMaxLo[b] >= hi_[x]) continue;
            i128 dcost = (i128)pins[x] * (L0s + preO[b]) + (i128)pouts[x] * Os[x] +
                         (i128)Os[x] * (preP[n] - preP[b]);
            LL dG = 0, dE = 0;
            int before = b > 0 ? order_[b - 1] : -1;
            int after = b < n ? order_[b] : -1;
            if (before >= 0 && after >= 0) {
                dG -= adjG[b - 1];
                dE -= adjR[b - 1];
            }
            if (before >= 0) {
                dG += Ss[before * N + x];
                dE += Rs[before * N + x];
            }
            if (after >= 0) {
                dG += Ss[x * N + after];
                dE += Rs[x * N + after];
            }
            double dv = d_obj(dG, dE, dcost, cost + dcost);
            if (!found || dv > v1dv) {
                v3dv = v2dv;
                v2dv = v1dv;
                v1dv = dv;
                v1b = b;
                v1G = dG;
                v1E = dE;
                v1c = dcost;
                found = true;
            } else if (dv > v2dv) {
                v3dv = v2dv;
                v2dv = dv;
            } else if (dv > v3dv) {
                v3dv = dv;
            }
        }
        return found;
    };
    int stuck_rounds = 0;
    while (!pending.empty()) {
        if (elapsed() >= guard_t) {
            ok = false;
            break;
        }
        build_prefix();
        int best_x = -1, best_b = -1;
        double best_regret = -1e100;
        LL bdG = 0, bdE = 0;
        i128 bdc = 0;
        for (int x : pending) {
            double v1dv, v2dv, v3dv;
            int v1b;
            LL v1G, v1E;
            i128 v1c;
            if (!scan_x(x, v1dv, v1b, v1G, v1E, v1c, v2dv, v3dv)) continue;
            double key;
            if (greedy_repair) {
                key = v1dv;
            } else {
                double r2 = (v2dv <= -1e99) ? v1dv - 0.01 : v2dv;
                double r3 = (v3dv <= -1e99) ? v1dv - 0.02 : v3dv;
                key = (v1dv - r2) + (v1dv - r3);
            }
            if (key > best_regret) {
                best_regret = key;
                best_x = x;
                best_b = v1b;
                bdG = v1G;
                bdE = v1E;
                bdc = v1c;
            }
        }
        if (best_x < 0) {
            vector<int> sorted_p = pending;
            sort(sorted_p.begin(), sorted_p.end(),
                 [&](int u, int v) { return brank[u] < brank[v]; });
            bool placed_any = false;
            for (int z : sorted_p) {
                double v1dv, v2dv, v3dv;
                int v1b;
                LL v1G, v1E;
                i128 v1c;
                if (scan_x(z, v1dv, v1b, v1G, v1E, v1c, v2dv, v3dv)) {
                    best_x = z;
                    best_b = v1b;
                    bdG = v1G;
                    bdE = v1E;
                    bdc = v1c;
                    placed_any = true;
                    break;
                }
            }
            if (!placed_any) {
                stuck_rounds++;
                if (stuck_rounds > 1) {
                    ok = false;
                    break;
                }
                continue;
            }
        }
        order_.insert(order_.begin() + best_b, best_x);
        for (int k = best_b; k < (int)order_.size(); k++) {
            pos_[order_[k]] = k;
            preO[k + 1] = preO[k] + Os[order_[k]];
            preP[k + 1] = preP[k] + pins[order_[k]];
        }
        refresh_adj(best_b, (int)order_.size() - 1);
        G += bdG;
        E += bdE;
        cost += bdc;
        cur = obj_of_ge(G, E, cost);
        in_pending[best_x] = 0;
        pending.erase(remove(pending.begin(), pending.end(), best_x), pending.end());
    }
    if (!ok || violations(order_) != 0) {
        order_ = backup;
        rebuild();
        G = bG;
        E = bE;
        cost = bcost;
        cur = bcur;
        lns_w[wop] = lns_w[wop] * 0.85 + 0.15 * 0.1;
        return;
    }
    if (cur >= bcur - 0.0005 || rnd() < 0.15) {
        rebuild();
        {
            int L = (N <= 150) ? 16 : 14;
            vector<char> covered(N, 0);
            for (int x : removed) {
                if (elapsed() >= guard_t) break;
                int p = pos_[x];
                int s = max(0, min(N - L, p - L / 2));
                if (covered[s]) continue;
                covered[s] = 1;
                segment_dp(s, L);
            }
        }
        dlb_reset_all();
        relocate_dlb(min(guard_t, elapsed() + 0.03));
        note_best();
        lns_w[wop] = lns_w[wop] * 0.85 + 0.15 * (best_val > prev_best ? 3.0 : 1.0);
    } else {
        order_ = backup;
        rebuild();
        G = bG;
        E = bE;
        cost = bcost;
        cur = bcur;
        lns_w[wop] = lns_w[wop] * 0.85 + 0.15 * 0.2;
    }
}

// ---------- elite pool + path relinking ----------
vector<pair<double, vector<int>>> elites;
void note_elite() {
    if (cost > Bs) return;
    for (auto& e : elites)
        if (e.second == order_) return;
    // diversity: reject near-duplicates unless better than worst
    double f = score_of(G, E, cost);
    for (auto& e : elites) {
        int same = 0;
        for (int k = 0; k < N; k++)
            if (e.second[k] == order_[k]) same++;
        if (same > N - max(2, N / 20) && f <= e.first) return;
    }
    elites.push_back({f, order_});
    sort(elites.begin(), elites.end(), [](auto& a, auto& b) { return a.first > b.first; });
    if (elites.size() > 40) elites.resize(40);
}

// ---------- v98 forensic family modules (v99-adapted) ----------
bool fx_window = false;
vector<int> fx_smith_pos;  // [ADAPT] v96 global smith_pos; v99 has no such
                           // global, derived from smith_prio_order() in fx_detect

// [ADAPT] v96 feasible_full(o) = violations(o)==0 && cost<=Bs.
// v99 violations() does NOT validate the permutation (v96's did: size/range/
// duplicate check returning 1000000). The explicit permutation guard below
// restores exact v96 feasible_full semantics; without it a malformed
// candidate would read/write p[] out of range inside v99 violations().
static bool fx_feasible_full(const vector<int>& o) {
    if ((int)o.size() != N) return false;
    vector<char> seen(N, 0);
    for (int x : o) {
        if (x < 0 || x >= N || seen[x]) return false;
        seen[x] = 1;
    }
    if (violations(o) != 0) return false;
    LL g, e;
    i128 c;
    full_eval(o, g, e, c);
    return c <= Bs;
}

// [ADAPT] v96 load_state(o): ord_=o; rebuild_all(); full_eval; curF=...
// v99 idiom (lines 1095/1164/2758...): order_=o; rebuild(); full_eval;
// cur = obj_of_ge(G,E,cost) (obj_of_ge already carries weights + penalty).
static inline void fx_load(const vector<int>& o) {
    order_ = o;
    rebuild();
    full_eval(order_, G, E, cost);
    cur = obj_of_ge(G, E, cost);
}

// Accept a candidate iff budget-feasible and strictly better in true F
// than the CURRENT state (v98 semantics: threshold is current F, not
// best_val; note_best() still only records it if it beats best_val).
// [ADAPT] v96 trueF_of(g,e,c) == v99 score_of(g,e,c), verbatim formula.
static bool fx_try(const vector<int>& cand) {
    if ((int)cand.size() != N) return false;
    if (!fx_feasible_full(cand)) return false;
    LL g, e;
    i128 c;
    full_eval(cand, g, e, c);
    double v = score_of(g, e, c);
    double curF = score_of(G, E, cost);
    if (v > curF + 1e-12) {
        fx_load(cand);
        note_best();
        return true;
    }
    return false;
}

// Window-slack polish: exact segment DP (L=18) centred on the 36
// lowest-slack positions, 2 rounds with slack recomputed between rounds.
// [ADAPT] v96 segment_dp(s, L, deadline); v99 segment_dp(a, L) takes its
// deadline from the global seg_deadline_g. Save/restore it: v99's LNS
// segment_dp callers (lines 2237/2498) never set seg_deadline_g, so
// leaking a past deadline here would silently disable them (they already
// inherit segment_dp_sweep's last deadline — pre-existing v99 behaviour,
// preserved by save/restore; see flag F3 in the report).

// ---------- serial-SGS decoder (decoder-based-representations) ----------
// Genotype = priority keys; the decoder builds a permutation serially:
// at each position pick, among precedence-ready items whose tightened
// window contains the position, the smallest key (forced late==pos first).
// Returns true only for a fully feasible order (precedence + windows +
// budget, via fx_feasible_full); a dead end returns false and the caller
// falls back to anchored NEH repair.
bool fx_decode(const vector<double>& key, vector<int>& out) {
    vector<char> done(N, 0);
    vector<int> rempred(N);
    for (int i = 0; i < N; i++) rempred[i] = pred_off[i + 1] - pred_off[i];
    out.clear();
    out.reserve(N);
    for (int k = 0; k < N; k++) {
        int pick = -1;
        double bk = 1e100;
        bool forced = false;
        for (int i = 0; i < N; i++) {
            if (done[i] || rempred[i] > 0) continue;
            if (k < early_[i] || k > late_[i]) continue;
            bool f = (late_[i] == k);
            if (f && !forced) {
                forced = true;
                pick = i;
                bk = key[i];
            } else if (f == forced && key[i] < bk) {
                bk = key[i];
                pick = i;
            }
        }
        if (pick < 0) return false;
        done[pick] = 1;
        out.push_back(pick);
        for (int j = succ_off[pick]; j < succ_off[pick + 1]; j++) rempred[succ_flat[j]]--;
    }
    return fx_feasible_full(out);
}

// Keys biased by incumbent position + Smith rank, plus noise.
// [ADAPT] v98 read the global pos_ for the incumbent bias. In v99 pos_
// mirrors order_, which at construction time is not yet best_order (and
// best_order is empty then, so v98 took the Smith-only branch anyway).
// Deriving incumbent positions from best_order itself is equivalent at
// every v98 call site and safe at every v99 call site.
bool fx_decode_biased(double noise, vector<int>& out) {
    vector<double> key(N);
    vector<int> bpos;
    if (!best_order.empty()) {
        bpos.assign(N, 0);
        for (int i = 0; i < N; i++) bpos[best_order[i]] = i;
    }
    for (int i = 0; i < N; i++) {
        double base = best_order.empty() ? (double)fx_smith_pos[i] / max(1, N)
                                         : 0.55 * ((double)bpos[i] / max(1, N)) +
                                               0.45 * ((double)fx_smith_pos[i] / max(1, N));
        key[i] = base + noise * (rnd() - 0.5);
    }
    if (fx_decode(key, out)) return true;
    // decoder fallback: anchored NEH repair of the key order.
    // v99 build_neh has the identical signature and anchored semantics as
    // v96 (save/restore of global state; returns violations(out)==0).
    // With best_order empty the seed is the (infeasible) key order, exactly
    // as in v98; build_neh's return check keeps the output valid.
    vector<int> prio(N);
    iota(prio.begin(), prio.end(), 0);
    sort(prio.begin(), prio.end(), [&](int a, int b) { return key[a] < key[b]; });
    vector<int> seed = best_order.empty() ? prio : best_order;
    return build_neh(prio, seed, out, elapsed() + 0.06);
}

// ---------- hyper-heuristic module selection (hyper-heuristics) ----------
// Pool: 0 = window-slack polish, 1 = decode-kick.
// (v98 pool was {crit, window, cluster, decode}; crit and cluster are cut,
// so the pool shrinks to the two keepers. Priors for the surviving slots
// are preserved verbatim: window 1.0/0.35 by fx_window, decode 0.7.)
// Selection: family prior + decayed reward (improvement/sec + new-best
// bonus) + UCB exploration (coef 0.6). Window picks loop in 0.05s slices
// until the phase deadline; a decode pick is one-shot (phase ends), as
// in v98. Empty-pool guard: v98 fell through to pick=0 and ran window
// even when every module was gated off; here an empty pool returns.

// ---------- runtime family detection (input statistics only) ----------
// Call once from main after window tightening (early_/late_ final),
// topo_ and the CSR arrays built. Computes the fx gates and fx_smith_pos.
// Gates (v98, unchanged): chain = depth>=0.30 or density>=6;
// window = narrow>=0.35 or mean width<=0.16N; clust = high-S pair
// fraction in [0.015, 0.22]. fx_chain/fx_clust no longer drive a keeper
// directly (crit/cluster cut); they are kept for diagnostics and for the
// optional chain blend noted at HOOK 2. fx_window drives the EDF blend
// and the HH window prior. With no gate set, behaviour reduces to v99
// plus decoder candidates (the decoder is ungated, as in v98).
// Coexists with v99's own budget-ratio `family` variable (line 2645):
// fx gates are structural (window narrowness / DAG depth / density),
// v99 family is budget-based; no name or logic collision.
void fx_detect() {
    double wsum = 0;
    int narrow = 0;
    for (int i = 0; i < N; i++) {
        int w = late_[i] - early_[i];
        wsum += w;
        if (w <= max(4, N / 10)) narrow++;
    }
    fx_window = (N > 0 && ((double)narrow / N >= 0.35 || wsum / N <= 0.16 * N));
    // [ADAPT] Smith ranks: v96 sorted Os[a]*(pins[b]+1) < Os[b]*(pins[a]+1);
    // v99 smith_prio_order() uses the same cross-product (tie-break late_).
    fx_smith_pos.assign(N, 0);
    {
        vector<int> so = smith_prio_order();
        for (int i = 0; i < N; i++) fx_smith_pos[so[i]] = i;
    }
}

// ---------- main ----------
int main() {
    T_START = chrono::steady_clock::now();
    rng_state[0] = 88172645463325252ull;
    rng_state[1] = 12345678910111213ull;
    rng_state[2] = 9876543211234567ull;
    rng_state[3] = 5555555555555555ull;
    if (!fin.nextInt(N)) return 0;
    LL B1000;
    fin.nextScaled(L0s);
    fin.nextScaled(B1000);
    Bs = (i128)B1000 * 1000;  // B * 1e6
    Qs.assign(N, 0);
    Os.assign(N, 0);
    pins.assign(N, 0);
    pouts.assign(N, 0);
    for (int i = 0; i < N; i++) {
        fin.nextScaled(Qs[i]);
        fin.nextScaled(Os[i]);
        fin.nextScaled(pins[i]);
        fin.nextScaled(pouts[i]);
    }
    Ss.assign((size_t)N * N, 0);
    Rs.assign((size_t)N * N, 0);
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++) {
            LL v;
            fin.nextScaled(v);
            Ss[(size_t)i * N + j] = (int)v;
        }
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++) {
            LL v;
            fin.nextScaled(v);
            Rs[(size_t)i * N + j] = (int)v;
        }
    SRp.assign((size_t)N * N, 0);
    for (size_t i = 0; i < (size_t)N * N; i++)
        SRp[i] = ((ULL)(unsigned int)Ss[i] << 32) | (unsigned int)Rs[i];
    int M = 0;
    fin.nextInt(M);
    preds.assign(N, {});
    succs.assign(N, {});
    indeg0_.assign(N, 0);
    for (int i = 0; i < M; i++) {
        int u, v;
        fin.nextInt(u);
        fin.nextInt(v);
        --u;
        --v;
        preds[v].push_back(u);
        succs[u].push_back(v);
        indeg0_[v]++;
    }
    pred_off.assign(N + 1, 0);
    succ_off.assign(N + 1, 0);
    for (int i = 0; i < N; i++) {
        pred_off[i + 1] = pred_off[i] + (int)preds[i].size();
        succ_off[i + 1] = succ_off[i] + (int)succs[i].size();
    }
    pred_flat.resize(pred_off[N]);
    succ_flat.resize(succ_off[N]);
    for (int i = 0; i < N; i++) {
        copy(preds[i].begin(), preds[i].end(), pred_flat.begin() + pred_off[i]);
        copy(succs[i].begin(), succs[i].end(), succ_flat.begin() + succ_off[i]);
    }
    lo_.assign(N, 0);
    hi_.assign(N, 0);
    for (int i = 0; i < N; i++) {
        fin.nextInt(lo_[i]);
        fin.nextInt(hi_[i]);
        --lo_[i];
        --hi_[i];
    }
    if (N == 1) {
        printf("1\n");
        return 0;
    }
    Qsum_s = 0;
    for (auto q : Qs) Qsum_s += q;
    {
        bool all_int = (L0s % 1000 == 0) && (B1000 % 1000 == 0);
        for (int i = 0; i < N && all_int; i++)
            if (Os[i] % 1000 || pins[i] % 1000 || pouts[i] % 1000) all_int = false;
        if (all_int) {
            L0s /= 1000;
            Bs = B1000 / 1000;
            for (int i = 0; i < N; i++) {
                Os[i] /= 1000;
                pins[i] /= 1000;
                pouts[i] /= 1000;
            }
        }
    }
    {
        __int128 totO = 0, totP = 0;
        LL mxPin = 0, mxO = 0;
        for (int i = 0; i < N; i++) {
            totO += Os[i];
            totP += pins[i];
            mxPin = max(mxPin, pins[i]);
            mxO = max(mxO, Os[i]);
        }
        __int128 bound = (__int128)mxPin * totO + (__int128)mxO * totP + (__int128)8 * mxPin * totO;
        dc64_ok = bound < (__int128)4000000000000000000LL;
    }
    invB_s = (Bs > 0) ? 1.0 / to_double(Bs) : 1.0;  // B=0: only zero-cost orders feasible; unit
                                                    // invB keeps penalties finite and huge
    denom_s = (double)Qsum_s + 50000.0 * (N - 1) + 1000.0;

    // topo + window tightening (longest paths in DAG)
    {
        vector<int> indeg = indeg0_;
        vector<int> stack;
        for (int i = 0; i < N; i++)
            if (indeg[i] == 0) stack.push_back(i);
        while (!stack.empty()) {
            int u = stack.back();
            stack.pop_back();
            topo_.push_back(u);
            for (int v : succs[u])
                if (--indeg[v] == 0) stack.push_back(v);
        }
    }
    early_ = lo_;
    late_ = hi_;
    for (int u : topo_)
        for (int v : succs[u]) early_[v] = max(early_[v], early_[u] + 1);
    for (int i = (int)topo_.size() - 1; i >= 0; i--) {
        int u = topo_[i];
        for (int p : preds[u]) late_[p] = min(late_[p], late_[u] - 1);
    }

    // Smith lower bound + family detection
    double smith_lb;
    {
        vector<int> idx(N);
        iota(idx.begin(), idx.end(), 0);
        sort(idx.begin(), idx.end(), [&](int a, int b) {
            __int128 l = (__int128)Os[a] * (pins[b] + 1), r = (__int128)Os[b] * (pins[a] + 1);
            return l < r;
        });
        LL g, e;
        i128 c;
        full_eval(idx, g, e, c);
        smith_lb = to_double(c);
    }
    double budget_ratio = smith_lb > 0 ? to_double(Bs) / smith_lb : 1e9;
    // family: 0 = mixed, 1 = cost-tight, 2 = adjacency (budget loose), 3 = E-heavy loose
    int family = (budget_ratio < 3.0) ? 1 : 0;
    family_g = family;  // v104: loose->adjacency routing measured -1.01 pts/test (fam_v104); never
                        // route loose to family 2/3
    // --- family portfolio detection (input statistics only) ---
    // cost family: budget_ratio < 3 (family==1) keeps base behaviour.
    // gain-structured: strict mutual-best S fraction (chains/clusters).
    // risk-structured: bimodal R (high variance) or uniformly high R mean.
    // Measured (famport): OR8+chain helps gain (+0.09/test) and risk
    // (+0.06/test) N=500 families, hurts cost (-0.07/test); scalarisation
    // forcing (WSETS_G/E) hurts everywhere, so WSETS routing is unchanged.
    if (family != 1 && N > 1) {
        vector<int> rb(N, -1), cb(N, -1), rv(N, -1), cv(N, -1);
        vector<char> ru(N, 1), cu(N, 1);
        double rsum = 0, rsq = 0;
        for (int i = 0; i < N; i++)
            for (int j = 0; j < N; j++) {
                if (i == j) continue;
                int v = Ss[i * N + j];
                if (v > rv[i]) {
                    rv[i] = v;
                    rb[i] = j;
                    ru[i] = 1;
                } else if (v == rv[i])
                    ru[i] = 0;
                if (v > cv[j]) {
                    cv[j] = v;
                    cb[j] = i;
                    cu[j] = 1;
                } else if (v == cv[j])
                    cu[j] = 0;
                double r = Rs[i * N + j] / 1000.0;
                rsum += r;
                rsq += r * r;
            }
        int mut = 0;
        for (int i = 0; i < N; i++)
            if (ru[i] && cu[rb[i]] && cb[rb[i]] == i) mut++;
        double np = (double)N * (N - 1);
        double rmean = rsum / np, rvar = rsq / np - rmean * rmean;
        pf_ormax = 8;
        pf_chain = ((double)mut / N >= 0.12) ? 4 : 2;
        pf_polish_e = (rvar >= 0.105 || rmean >= 0.65) ? 1 : 0;
    }
    if (family == 1) lambda_pen = 4.0;
    fx_detect();

    // candidate neighbour lists
    top_succ.assign(N, {});
    top_pred.assign(N, {});
    {
        vector<int> idx(N);
        iota(idx.begin(), idx.end(), 0);
        vector<double> key(N);
        vector<int> c(N);
        iota(c.begin(), c.end(), 0);
        double rw = 0.002 * denom_s / 1000.0;
        for (int i = 0; i < N; i++) {
            for (int j = 0; j < N; j++) key[j] = Ss[i * N + j] - rw * Rs[i * N + j];
            int kk = min(N, 13);
            nth_element(c.begin(), c.begin() + kk - 1, c.end(),
                        [&](int a, int b) { return key[a] > key[b]; });
            sort(c.begin(), c.begin() + kk, [&](int a, int b) { return key[a] > key[b]; });
            for (int t = 0; t < kk; t++) {
                int j = c[t];
                if (j != i && (int)top_succ[i].size() < 12) top_succ[i].push_back(j);
            }
            for (int j = 0; j < N; j++) key[j] = Ss[j * N + i] - rw * Rs[j * N + i];
            nth_element(c.begin(), c.begin() + kk - 1, c.end(),
                        [&](int a, int b) { return key[a] > key[b]; });
            sort(c.begin(), c.begin() + kk, [&](int a, int b) { return key[a] > key[b]; });
            for (int t = 0; t < kk; t++) {
                int j = c[t];
                if (j != i && (int)top_pred[i].size() < 12) top_pred[i].push_back(j);
            }
        }
    }
    pred_mask_all.assign(N, {});
    succ_mask_all.assign(N, {});
    for (int i = 0; i < N; i++) {
        for (int p : preds[i]) pred_mask_all[i].set(p);
        for (int s : succs[i]) succ_mask_all[i].set(s);
    }

    W64 = (N + 63) / 64;
    maskL.assign(W64, 0);
    maskR.assign(W64, 0);
    pos_.assign(N, 0);
    dlb_inq.assign(N, 0);
    seen_stamp.assign(N, 0);
    preO.assign(N + 1, 0);
    preP.assign(N + 1, 0);
    adjG.assign(max(0, N - 1), 0);
    adjR.assign(max(0, N - 1), 0);

    // constructions
    vector<int> best_init;
    double best_init_v = -1e100;
    vector<int> alt_init;
    bool have_alt = false;
    auto consider = [&](const vector<int>& o) {
        LL g, e;
        i128 c;
        full_eval(o, g, e, c);
        double v = obj_of_ge(g, e, c);
        if (v > best_init_v) {
            if (!best_init.empty()) {
                alt_init = best_init;
                have_alt = true;
            }
            best_init_v = v;
            best_init = o;
        } else if (!have_alt) {
            alt_init = o;
            have_alt = true;
        }
    };
    vector<int> ord;
    // multi-basin racing: diverse constructions, cheap VND screen (<=0.5s total)
    vector<vector<int>> cand_orders;
    vector<string> cand_names;
    auto add_cand = [&](const vector<int>& o, const char* name = "") {
        if ((int)o.size() != N) return;
        for (auto& e : cand_orders)
            if (e == o) return;
        cand_orders.push_back(o);
        cand_names.push_back(name);
    };
    if (build_order(0, ord)) add_cand(ord);
    for (int mode : {1, 4, 5})
        if (build_order(mode, ord)) add_cand(ord);
    {
        double bwS, bwA, bwC, bwU;
        if (family == 1) {
            bwS = 1.2;
            bwA = 0.4;
            bwC = 1.4;
            bwU = 1.0;
        } else if (family == 2) {
            bwS = 0.1;
            bwA = 2.0;
            bwC = 0.1;
            bwU = 0.5;
        } else {
            bwS = 0.8;
            bwA = 0.9;
            bwC = 0.8;
            bwU = 0.9;
        }
        if (build_blend(bwS, bwA, bwC, bwU, 0.0, ord)) add_cand(ord);
        if (build_blend(0.8, 0.8, 0.8, 0.8, 0.15, ord)) add_cand(ord);
        if (build_blend(bwS, bwA, bwC, bwU, 0.5, ord)) add_cand(ord);
        {
            double nz[4] = {0.0, 0.002, 0.006, 0.012};
            for (int ci = 0; ci < pf_chain; ci++)
                if (build_chain(nz[ci], ord)) add_cand(ord);
        }
        if (fx_window && build_blend(0.6, 0.6, 1.2, 2.6, 0.0, ord)) add_cand(ord);
    }
    {
        vector<int> do_;
        for (int t = 0; t < 4; t++)
            if (fx_decode_biased(0.15 + 0.15 * t, do_)) add_cand(do_);
    }
    // NEH front-end: anchored insertion constructions seeded from best raw
    {
        vector<int> seed;
        double seed_v = -1e100;
        for (auto& o : cand_orders) {
            if (violations(o) != 0) continue;
            LL g, e;
            i128 c;
            full_eval(o, g, e, c);
            double v = obj_of_ge(g, e, c);
            if (v > seed_v) {
                seed_v = v;
                seed = o;
            }
        }
        if (!seed.empty() && elapsed() < 0.50) {
            vector<int> neh_out;
            if (build_neh(smith_prio_order(), seed, ord, elapsed() + 0.08)) {
                add_cand(ord);
                neh_out = ord;
            }
            if (family == 1 && elapsed() < 0.55 &&
                build_neh_regret(2, seed, ord, elapsed() + 0.12, 0.0))
                add_cand(ord);
            if (family == 1 && !neh_out.empty() && elapsed() < 0.60 &&
                build_neh_regret(2, neh_out, ord, elapsed() + 0.12, 0.0))
                add_cand(ord);
        }
    }
    if (cand_orders.empty()) {
        for (int t = 0; t < 200 && cand_orders.empty(); t++)
            if (build_order(1, ord)) add_cand(ord);
    }
    if (cand_orders.empty()) cand_orders.push_back(repair_order(topo_));
    // rank pool by raw obj; cheap screen: short VND on top-3 feasible basins
    vector<pair<double, int>> crank;
    for (int i = 0; i < (int)cand_orders.size(); i++) {
        LL g, e;
        i128 c;
        full_eval(cand_orders[i], g, e, c);
        crank.push_back({obj_of_ge(g, e, c), i});
    }
    sort(crank.begin(), crank.end(), greater<>());
    vector<pair<double, vector<int>>> screened;
    for (auto& ri : crank) {
        if ((int)screened.size() >= 3) break;
        auto& o = cand_orders[ri.second];
        if (violations(o) != 0) continue;
        order_ = o;
        rebuild();
        full_eval(order_, G, E, cost);
        cur = obj_of_ge(G, E, cost);
        vnd(min(1.0, elapsed() + 0.09), false);
        note_best();
        screened.push_back({cur, order_});
    }
    if (family == 1 && !screened.empty() && elapsed() < 0.75) {
        sort(screened.begin(), screened.end(),
             [](const pair<double, vector<int>>& a, const pair<double, vector<int>>& b) {
                 return a.first > b.first;
             });
        vector<int> nord;
        if (build_neh_regret(2, screened[0].second, nord, elapsed() + 0.12, 0.0)) {
            order_ = nord;
            rebuild();
            full_eval(order_, G, E, cost);
            cur = obj_of_ge(G, E, cost);
            vnd(min(1.2, elapsed() + 0.09), false);
            note_best();
            screened.push_back({cur, order_});
        }
    }
    if (!screened.empty()) {
        sort(screened.begin(), screened.end(),
             [](const pair<double, vector<int>>& a, const pair<double, vector<int>>& b) {
                 return a.first > b.first;
             });
        best_init = screened[0].second;
        best_init_v = screened[0].first;
        if (screened.size() > 1) {
            alt_init = screened[1].second;
            have_alt = true;
        }
        if (screened.size() > 2) {
            LL g, e;
            i128 c;
            full_eval(screened[2].second, g, e, c);
            if (c <= Bs && violations(screened[2].second) == 0)
                elites.push_back({score_of(g, e, c), screened[2].second});
        }
    } else {
        for (auto& o : cand_orders) consider(o);
    }
    order_ = best_init;
    rebuild();
    full_eval(order_, G, E, cost);
    cur = obj_of_ge(G, E, cost);
    if (violations(order_) == 0) {
        lowcost = cost;
        lowcost_order = order_;
        if (cost <= Bs) {
            best_val = score_of(G, E, cost);
            best_order = order_;
        }
    }
    if (have_alt) {
        LL g, e;
        i128 c;
        full_eval(alt_init, g, e, c);
        if (c <= Bs) elites.push_back({score_of(g, e, c), alt_init});
    }

    vnd(min(1.6, elapsed() + 0.3), true);
    note_best();
    if (have_alt) {
        vector<int> main_start = order_;
        LL mG = G, mE = E;
        i128 mc = cost;
        double mcur = cur;
        order_ = alt_init;
        rebuild();
        full_eval(order_, G, E, cost);
        cur = obj_of_ge(G, E, cost);
        vnd(min(1.8, elapsed() + 0.2), true);
        note_best();
        note_elite();
        if (cur < mcur) {
            order_ = main_start;
            rebuild();
            G = mG;
            E = mE;
            cost = mc;
            cur = mcur;
        }
    }
    vnd(min(2.0, elapsed() + 0.2), true);
    note_elite();

    bool bb_phaseB_done = false;
    if (N <= 48 && !best_order.empty()) {
        double bb_end = (N <= 32) ? 3.4 : (N <= 40 ? 2.8 : 2.4);
        bb_end = max(bb_end, elapsed() + 0.25);
        if (bnb_exact_v99(bb_end)) {
            double vf;
            if (bb_validate(best_order, vf)) {
                for (int i = 0; i < N; i++)
                    printf("%d%c", best_order[i] + 1, i + 1 == N ? '\n' : ' ');
                return 0;
            }
        }
    }

    int cycle = 0;
    bool restarted = false;
    bool restarted2 = false;
    double last_best_t = elapsed();
    double last_best_v = best_val;
    int kick_level = 0;
    const double WSETS_MIX[6][3] = {{1, 1, 1},   {1, 3, 1},   {2.5, 1, 1},
                                    {1, 1, 1.8}, {1, 0.6, 1}, {1.6, 1.6, 1}};
    const double WSETS_C[6][3] = {{1, 3, 1}, {1, 5, 1}, {1, 1, 1}, {2, 2, 1}, {1, 2, 1}, {1, 1, 1}};
    const double (*WSETS)[3] = (family == 1) ? WSETS_C : WSETS_MIX;
    int restart_idx = 0;
    while (elapsed() < 4.70) {
        cycle++;
        if (N >= 49 && N <= 80 && elapsed() > 1.30) break;
        if (N >= 81 && N <= 150 && elapsed() > 2.20) break;
        if (N >= 151 && N <= 160 && elapsed() > 2.60) break;
        if (N <= 48 && !bb_phaseB_done && elapsed() >= 2.8) {
            bb_phaseB_done = true;
            if (bnb_exact_v99(4.05)) {
                double vf;
                if (bb_validate(best_order, vf)) {
                    for (int i = 0; i < N; i++)
                        printf("%d%c", best_order[i] + 1, i + 1 == N ? '\n' : ' ');
                    return 0;
                }
            }
            if (!best_order.empty()) {
                order_ = best_order;
                rebuild();
                full_eval(order_, G, E, cost);
                cur = obj_of_ge(G, E, cost);
            }
            last_best_v = best_val;
            last_best_t = elapsed();
        }
        if (N <= 150 && cycle % 3 == 0 && cycle > 1) {
            // many short restarts with rotating constructions (small/medium N)
            vector<int> fresh;
            int rmode = restart_idx % 5;
            bool okf = false;
            if (rmode == 4 && (!best_order.empty() || !lowcost_order.empty())) {
                const vector<int>& sd = !best_order.empty() ? best_order : lowcost_order;
                okf = build_neh_regret(2, sd, fresh, elapsed() + 0.06, 0.03);
            } else if (rmode == 0) {
                okf = build_order(1, fresh);
            } else
                okf = build_order(rmode == 1 ? 1 : (rmode == 2 ? 5 : 4), fresh);
            restart_idx++;
            if (okf && violations(fresh) == 0) {
                order_ = fresh;
                rebuild();
                full_eval(order_, G, E, cost);
                vnd(min(4.70, elapsed() + 0.12), true);
                note_best();
                note_elite();
            }
        }
        const double* ws = WSETS[(cycle - 1) % 6];
        wG_mul = ws[0];
        wC_mul = ws[1];
        wE_mul = ws[2];
        if (cycle % 4 == 0 && elites.size() >= 2) {
            order_ = elites[1].second;
            rebuild();
            full_eval(order_, G, E, cost);
        }
        cur = obj_of_ge(G, E, cost);
        double cycle_bv0 = best_val;
        {
            double bv_before = best_val;
            double tabu_slice = (N <= 150) ? 0.5 : 2.3;
            tabu_search(min(4.70, elapsed() + tabu_slice));
            // adaptive extension: a productive tabu slice earns another slice
            if (best_val > bv_before + 1e-12 && elapsed() < 4.70 - 0.3)
                tabu_search(min(4.70, elapsed() + (N <= 150 ? 0.3 : 1.3)));
        }
        if (cycle % 2 == 1)
            segment_dp_sweep(min(4.70, elapsed() + 0.10), 18);
        else
            segment_dp_sweep(min(4.70, elapsed() + 0.12), 17);
        if (family == 1 || (family == 0 && cycle % 2 == 0)) {
            wC_mul = 3.0;
            cur = obj_of_ge(G, E, cost);
            segment_dp_sweep(min(4.70, elapsed() + 0.08), 14);
            wC_mul = 1.0;
            cur = obj_of_ge(G, E, cost);
        }
        // penalty oscillation as stagnation response: cycle>=2 and this
        // cycle's tabu did not improve the incumbent -> swing instead of
        // spending the rest of the cycle in the same basin
        if (family == 1 && N >= 60 && cycle >= 2 && best_val - cycle_bv0 < 0.002 &&
            elapsed() < 4.70 - 0.45) {
            tabu_search(min(4.70, elapsed() + 0.85));
        }
        wG_mul = wC_mul = wE_mul = 1.0;
        cur = obj_of_ge(G, E, cost);
        vnd(min(4.70, elapsed() + 0.08), false);
        lkh_phase(min(4.70, elapsed() + (N > 150 ? 0.30 : 0.12)), Bs);
        auto pick_q = [&]() {
            int qq;
            double u = rnd();
            if (u < 0.3)
                qq = (int)(N * (0.15 + rnd() * 0.10));
            else
                qq = (int)(N * (0.05 + rnd() * 0.08));
            return max(6, min(60, qq));
        };
        lns_round(pick_q(), 4.70 - 0.2);
        lkh_phase(min(4.70, elapsed() + (N > 150 ? 0.15 : 0.08)), Bs);
        vnd(min(4.70, elapsed() + 0.10), false);
        note_elite();
        if (best_val > last_best_v + 1e-12) {
            last_best_v = best_val;
            last_best_t = elapsed();
            kick_level = 0;
        }
        if (!restarted && elapsed() > 2.6 && cycle >= 3) {
            restarted = true;
            vector<int> fresh;
            bool okf = build_order(4, fresh);
            if (okf) {
                order_ = fresh;
                rebuild();
                full_eval(order_, G, E, cost);
                cur = obj_of_ge(G, E, cost);
                vnd(min(4.70, elapsed() + 0.25), true);
                note_best();
                note_elite();
                tabu_search(min(4.70, elapsed() + 0.4));
                note_best();
                note_elite();
                last_best_t = elapsed();
            }
        }
        if (!restarted2 && N > 150 && elapsed() > 3.3 && elapsed() < 4.70 - 0.75) {
            restarted2 = true;
            vector<int> fresh;
            bool okf = build_order(5, fresh);
            if (okf && violations(fresh) == 0) {
                order_ = fresh;
                rebuild();
                full_eval(order_, G, E, cost);
                cur = obj_of_ge(G, E, cost);
                vnd(min(4.70, elapsed() + 0.22), true);
                note_best();
                note_elite();
                tabu_search(min(4.70, elapsed() + 0.35));
                note_best();
                note_elite();
                last_best_t = elapsed();
            }
        }
        if (!best_order.empty() && elapsed() - last_best_t > 0.8) {
            // BLS-style kick: strength grows with stagnation
            kick_level++;
            last_best_t = elapsed();
            order_ = best_order;
            rebuild();
            full_eval(order_, G, E, cost);
            cur = obj_of_ge(G, E, cost);
            // cost-tight tests: alternate stagnation kicks with a penalty-
            // oscillation round (tabu cost-descent + low-penalty ascent)
            // instead of random perturbation; productive tabu time untouched
            if (family == 1 && N >= 60 && kick_level % 2 == 1 && elapsed() < 4.70 - 0.35) {
                tabu_search(min(4.70, elapsed() + 1.05));
                continue;
            }
            int kicks = min(24, 3 + kick_level * 3);
            for (int i = 0; i < kicks; i++) {
                if (N > 60 && i % 3 == 2) {
                    int L = rint(2, 4);
                    int a = rrange(N - L + 1);
                    int t = rrange(N - L + 1);
                    if (t != a) {
                        LL dG, dE;
                        i128 dc;
                        if (seg_delta(a, L, t, dG, dE, dc)) {
                            do_seg(a, L, t);
                            G += dG;
                            E += dE;
                            cost += dc;
                            cur = obj_of_ge(G, E, cost);
                        }
                    }
                    continue;
                }
                int a = rrange(N), b = rrange(N);
                if (a == b) continue;
                LL dG, dE;
                i128 dc;
                if (!ins_delta(a, b, dG, dE, dc)) continue;
                do_insert(a, b);
                G += dG;
                E += dE;
                cost += dc;
                cur = obj_of_ge(G, E, cost);
            }
            if (N <= 150 && kick_level % 3 == 0) {
                vector<int> fresh;
                if (build_order(rnd() < 0.5 ? 1 : 5, fresh) && violations(fresh) == 0) {
                    order_ = fresh;
                    rebuild();
                    full_eval(order_, G, E, cost);
                    cur = obj_of_ge(G, E, cost);
                    vnd(min(4.70, elapsed() + 0.08), false);
                    note_best();
                    note_elite();
                    order_ = best_order;
                    rebuild();
                    full_eval(order_, G, E, cost);
                    cur = obj_of_ge(G, E, cost);
                }
            }
        } else if (!best_order.empty() && cur < best_val - 0.05) {
            order_ = best_order;
            rebuild();
            full_eval(order_, G, E, cost);
            cur = obj_of_ge(G, E, cost);
        }
    }

    // final polish: feasible-only
    lambda_pen = 200.0;
    if (best_order.empty()) {
        // no feasible solution found yet: cost-descent from the cheapest seen
        order_ = !lowcost_order.empty() ? lowcost_order : order_;
        rebuild();
        full_eval(order_, G, E, cost);
        cur = obj_of_ge(G, E, cost);
        while (cost > Bs && elapsed() < 4.88 - 0.1) {
            bool moved = false;
            for (int x = 0; x < N && cost > Bs; x++) {
                int a = pos_[x];
                int bmin, bmax;
                ins_range(x, bmin, bmax);
                int best_b = -1;
                i128 best_dc = 0;
                LL bdG = 0, bdE = 0;
                for (int b = bmin; b <= bmax; b++) {
                    if (b == a) continue;
                    LL dG, dE;
                    i128 dc;
                    if (!ins_delta(a, b, dG, dE, dc)) continue;
                    if (dc < best_dc) {
                        best_dc = dc;
                        best_b = b;
                        bdG = dG;
                        bdE = dE;
                    }
                }
                if (best_b >= 0) {
                    do_insert(a, best_b);
                    G += bdG;
                    E += bdE;
                    cost += best_dc;
                    cur = obj_of_ge(G, E, cost);
                    moved = true;
                    note_best();
                }
            }
            if (!moved) break;
        }
        if (best_order.empty()) best_order = order_;
    }
    if (N >= 49 && N <= 160) {
        if (bnb_exact_v99(N <= 80 ? 4.55 : (N <= 150 ? 4.00 : 4.35))) {
            double vf;
            if (bb_validate(best_order, vf)) {
                for (int i = 0; i < N; i++)
                    printf("%d%c", best_order[i] + 1, i + 1 == N ? '\n' : ' ');
                return 0;
            }
        }
    }
    order_ = best_order;
    rebuild();
    full_eval(order_, G, E, cost);
    cur = obj_of_ge(G, E, cost);
    order_ = best_order;
    rebuild();
    full_eval(order_, G, E, cost);
    cur = obj_of_ge(G, E, cost);
    int stagnant = 0;
    while (elapsed() < 4.88) {
        double before = best_val;
        vnd(min(4.88, elapsed() + 0.2), true);
        if (elapsed() < 4.88 - 0.05) lkh_phase(min(4.88, elapsed() + 0.30), Bs);
        if (elapsed() < 4.88 - 0.05) {
            int qq = (int)(N * (0.06 + rnd() * 0.10));
            lns_round(max(6, min(100, qq)), 4.88 - 0.02);
        }
        if (elapsed() < 4.88 - 0.05) {
            segment_dp_sweep(min(4.88, elapsed() + 0.15), 18);
            if (pf_polish_e && elapsed() < 4.88 - 0.05) {
                wE_mul = 2.5;
                cur = obj_of_ge(G, E, cost);
                segment_dp_sweep(min(4.88, elapsed() + 0.12), 18);
                wE_mul = 1.0;
                cur = obj_of_ge(G, E, cost);
                order_ = best_order;
                rebuild();
                full_eval(order_, G, E, cost);
                cur = obj_of_ge(G, E, cost);
            }
            if (fx_window && elapsed() < 4.88 - 0.05)
                segment_dp_sweep(min(4.88, elapsed() + 0.08), 16);
            if (family == 1 && elapsed() < 4.88 - 0.05) {
                wC_mul = 3.0;
                cur = obj_of_ge(G, E, cost);
                segment_dp_sweep(min(4.88, elapsed() + 0.1), 14);
                wC_mul = 1.0;
                cur = obj_of_ge(G, E, cost);
                cur = obj_of_ge(G, E, cost);
                vnd(min(4.88, elapsed() + 0.08), false);
            }
        }
        if (best_val <= before + 1e-12)
            stagnant++;
        else
            stagnant = 0;
        order_ = best_order;
        rebuild();
        full_eval(order_, G, E, cost);
        cur = obj_of_ge(G, E, cost);
        if (stagnant >= 3) {
            if (elapsed() > 4.88 - 0.20) break;
            {
                vector<int> co;
                if (fx_decode_biased(0.5, co)) fx_try(co);
            }
            {
                int qq = (int)(N * (0.08 + rnd() * 0.10));
                lns_round(max(8, min(120, qq)), min(4.88 - 0.05, elapsed() + 0.25));
                tabu_search(min(4.88 - 0.02, elapsed() + 0.20));
                note_best();
            }
            order_ = best_order;
            rebuild();
            full_eval(order_, G, E, cost);
            cur = obj_of_ge(G, E, cost);
            stagnant = 0;
        }
    }
    // final validity guard: never print an invalid order
    {
        double vf;
        if (best_order.empty() || !bb_validate(best_order, vf)) {
            if (bb_validate(order_, vf))
                best_order = order_;
            else {
                vector<int> cand = repair_order(topo_);
                if (bb_validate(cand, vf))
                    best_order = cand;
                else
                    best_order = topo_;
            }
        }
    }

    for (int i = 0; i < N; i++) printf("%d%c", best_order[i] + 1, i + 1 == N ? '\n' : ' ');
    return 0;
}
