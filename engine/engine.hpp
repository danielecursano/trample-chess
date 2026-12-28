// Trample chess engine: rules, evaluation and search.
//
// The board is a padded 10x12 array: a8 is 21, h1 is 98. Positive pieces are White's, negative Black's.
// A slide may remove one of its own pieces (MANY = false) or any number of them (MANY = true).
// Trampling never gives check: a piece attacks only what it would attack in normal chess.
#pragma once
#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <random>
#include <string>
#include <vector>
using namespace std;
typedef uint64_t U;
enum { E, P, N, B, R, Q, K, X = 99 };  // positive = White, negative = Black
struct Mv {
    uint8_t f, t, tr, pr;
    int8_t fl;
    int sc;
};  // fl 1 ep, 2 castle, 3 double push; tr 0 = none
struct Pos {
    int8_t b[120];
    int8_t w;
    uint8_t cr, ep;
    int half, lim[2], used[2], k[2];
    U h;
};
static const int KN[8] = {-21, -19, -12, -8, 8, 12, 19, 21}, DIR[8] = {-11, -9, 9, 11, -10, -1, 1, 10};
static const int VAL[7] = {0, 100, 320, 330, 500, 950, 0}, MATE = 30000;
static U Z[13][120], ZT, ZC[16], ZE[120], ZU[2][100];
static int PSM[7][120], PSE[7][120], SQ[64];  // White tables; Black mirrored
static int mir(int s) { return (11 - s / 10) * 10 + s % 10; }
static void init() {
    mt19937_64 g(7);
    for (auto& a : Z)
        for (auto& x : a) x = g();
    ZT = g();
    for (auto& x : ZC) x = g();
    for (auto& x : ZE) x = g();
    for (auto& a : ZU)
        for (auto& x : a) x = g();
    for (int q = 0; q < 64; q++) {
        int s = 21 + q / 8 * 10 + q % 8, r = 7 - q / 8, c = q % 8;
        SQ[q] = s;
        int cen = 7 - (abs(2 * c - 7) + abs(2 * r - 7)) / 2, cf = min(c, 7 - c);
        PSM[P][s] = r * 3 + (cf == 3             ? (r == 3   ? 28
                                                    : r == 2 ? 14
                                                    : r > 3  ? 30
                                                             : -12)
                             : cf == 2 && r == 3 ? 10
                                                 : 0);
        PSE[P][s] = r * r * 3;
        PSM[N][s] = cen * 9 - 30 - (r == 0 ? 10 : 0);
        PSE[N][s] = cen * 7 - 25;
        PSM[B][s] = cen * 5 - 12 - (r == 0 ? 12 : 0);
        PSE[B][s] = cen * 4 - 10;
        PSM[R][s] = (r == 6 ? 20 : 0) + (r == 0 && cf == 3 ? 8 : 0);
        PSE[R][s] = r == 6 ? 15 : 0;
        PSM[Q][s] = cen * 2 - (r > 2 ? 6 : 0);
        PSE[Q][s] = cen * 5;
        PSM[K][s] = r == 0 ? (c == 6 || c == 1 || c == 2 ? 32
                              : c == 7 || c == 0         ? 20
                              : c == 5                   ? -5
                                                         : 0)
                           : -25 * r;
        PSE[K][s] = cen * 9 - 30;
    }
}
static bool MANY = false;  // true: a slide may remove any number of own pieces, not just one
static int zi(int p) { return p + 6; }
static U hashOf(const Pos& p) {
    U h = 0;
    for (int q : SQ)
        if (p.b[q]) h ^= Z[zi(p.b[q])][q];
    if (p.w < 0) h ^= ZT;
    h ^= ZC[p.cr] ^ ZE[p.ep];
    for (int s = 0; s < 2; s++)
        if (p.lim[s] < 99) h ^= ZU[s][p.used[s]];
    return h;
}
static Pos start(int lw, int lb) {
    Pos p;
    memset(p.b, X, 120);
    const int back[8] = {R, N, B, Q, K, B, N, R};
    for (int q : SQ) p.b[q] = 0;
    for (int c = 0; c < 8; c++) {
        p.b[21 + c] = -back[c];
        p.b[31 + c] = -P;
        p.b[81 + c] = P;
        p.b[91 + c] = back[c];
    }
    p.w = 1;
    p.cr = 15;
    p.ep = 0;
    p.half = 0;
    p.lim[0] = lw;
    p.lim[1] = lb;
    p.used[0] = p.used[1] = 0;
    p.k[0] = 95;
    p.k[1] = 25;
    p.h = hashOf(p);
    return p;
}
static bool att(const Pos& p, int s, int by) {
    for (int d : KN)
        if (p.b[s + d] == by * N) return true;
    if (p.b[s + by * 10 - 1] == by * P || p.b[s + by * 10 + 1] == by * P) return true;
    for (int i = 0; i < 8; i++) {
        int d = DIR[i], q = s + d;
        if (p.b[q] == by * K) return true;
        while (!p.b[q]) q += d;
        int x = p.b[q] * by;
        if (x == Q || x == (i < 4 ? B : R)) return true;
    }
    return false;
}
static bool check(const Pos& p, int s) { return att(p, p.k[s < 0], -s); }
static uint8_t crMask(int s) {
    return s == 95 ? 12 : s == 25 ? 3 : s == 98 ? 14 : s == 91 ? 13 : s == 28 ? 11 : s == 21 ? 7 : 15;
}
// Calls fn(square) for every own piece that the move removes, in the order the slide meets them.
template <class F>
static void eachTrampled(const Pos& p, const Mv& m, F fn) {
    if (!m.tr) return;
    if (!MANY || m.tr == m.t) {
        fn(m.tr);
        return;
    }
    int dr = m.t / 10 - m.f / 10, dc = m.t % 10 - m.f % 10,
        d = (dr > 0   ? 10
             : dr < 0 ? -10
                      : 0) +
            (dc > 0) - (dc < 0);
    for (int q = m.tr;; q += d) {
        if (p.b[q] * p.w > 0) fn(q);
        if (q == m.t) return;
    }
}
static void make(Pos& p, const Mv& m) {
    int w = p.w, pc = p.b[m.f], cap = p.b[m.t], me = w < 0;
    U h = p.h ^ ZC[p.cr] ^ ZE[p.ep] ^ ZT;
    auto off = [&](int s) {
        h ^= Z[zi(p.b[s])][s];
        p.b[s] = 0;
    };
    if (m.tr) {
        int u = p.used[me];
        eachTrampled(p, m, [&](int q) {
            off(q);
            p.used[me]++;
        });
        if (cap * w > 0) cap = 0;
        if (p.lim[me] < 99) h ^= ZU[me][u] ^ ZU[me][p.used[me]];
    }
    if (p.b[m.t]) off(m.t);
    off(m.f);
    int np = m.pr ? m.pr * w : pc;
    p.b[m.t] = np;
    h ^= Z[zi(np)][m.t];
    if (m.fl == 1) off(m.t + 10 * w);
    if (m.fl == 2) {
        int r = m.t > m.f ? m.f + 3 : m.f - 4, to = m.t > m.f ? m.f + 1 : m.f - 1;
        off(r);
        p.b[to] = R * w;
        h ^= Z[zi(R * w)][to];
    }
    p.cr &= crMask(m.f) & crMask(m.t) & (m.tr ? crMask(m.tr) : 15);
    if (pc * w == K) p.k[me] = m.t;
    p.ep = m.fl == 3 ? (m.f + m.t) / 2 : 0;
    p.half = pc * w == P || cap || m.tr ? 0 : p.half + 1;
    p.w = -w;
    p.h = h ^ ZC[p.cr] ^ ZE[p.ep];
}
static int gen(const Pos& p, Mv* o) {
    int n = 0, w = p.w, left = p.lim[w < 0] - p.used[w < 0];
    bool tr = left > 0;
    auto add = [&](int f, int t, int x = 0, int pr = 0, int fl = 0) {
        o[n++] = {(uint8_t)f, (uint8_t)t, (uint8_t)x, (uint8_t)pr, (int8_t)fl, 0};
    };
    for (int f : SQ) {
        int t = p.b[f] * w;
        if (t <= 0) continue;
        if (t == P) {
            int d = -10 * w, to = f + d;
            bool last = w > 0 ? f < 40 : f > 80, first = w > 0 ? f > 80 : f < 40;
            auto pa = [&](int q, int fl) {
                if (last)
                    for (int c : {Q, N, R, B}) add(f, q, 0, c);
                else
                    add(f, q, 0, 0, fl);
            };
            if (!p.b[to]) {
                pa(to, 0);
                if (first && !p.b[to + d]) pa(to + d, 3);
            }
            for (int e : {-1, 1}) {
                int q = to + e, x = p.b[q];
                if (x != X && x * w < 0)
                    pa(q, 0);
                else if (p.ep && q == p.ep)
                    pa(q, 1);
            }
        } else if (t == N) {
            for (int d : KN) {
                int q = f + d, x = p.b[q];
                if (x == X) continue;
                if (x * w <= 0)
                    add(f, q);
                else if (tr && x * w != K)
                    add(f, q, q);
            }
        } else if (t == K) {
            for (int d : DIR) {
                int q = f + d, x = p.b[q];
                if (x != X && x * w <= 0) add(f, q);
            }
        } else
            for (int i = t == R ? 4 : 0, e = t == B ? 4 : 8; i < e; i++) {
                int d = DIR[i], q = f + d;
                while (!p.b[q]) {
                    add(f, q);
                    q += d;
                }
                int x = p.b[q];
                if (x == X) continue;
                if (x * w < 0) {
                    add(f, q);
                    continue;
                }
                if (!tr || x * w == K) continue;
                int g = q, more = left - 1;
                add(f, g, g);
                q += d;
                while (!p.b[q]) {
                    add(f, q, g);
                    q += d;
                }
                x = p.b[q];
                while (MANY && more > 0 && x != X && x * w > 0 && x * w != K) {
                    more--;
                    add(f, q, g);
                    q += d;
                    while (!p.b[q]) {
                        add(f, q, g);
                        q += d;
                    }
                    x = p.b[q];
                }
                if (x != X && x * w < 0 && x * w != -K) add(f, q, g);
            }
    }
    int k = w > 0 ? 95 : 25, c = w > 0 ? 1 : 4;
    if (p.cr & (c | c * 2) && !check(p, w)) {
        if (p.cr & c && !p.b[k + 1] && !p.b[k + 2] && !att(p, k + 1, -w)) add(k, k + 2, 0, 0, 2);
        if (p.cr & (c * 2) && !p.b[k - 1] && !p.b[k - 2] && !p.b[k - 3] && !att(p, k - 1, -w))
            add(k, k - 2, 0, 0, 2);
    }
    return n;
}
static int legal(const Pos& p, Mv* o) {
    Mv a[512];
    int n = gen(p, a), k = 0;
    for (int i = 0; i < n; i++) {
        Pos c = p;
        make(c, a[i]);
        if (!check(c, p.w)) o[k++] = a[i];
    }
    return k;
}
static string nm(int s) { return string(1, 'a' + s % 10 - 1) + char('0' + 10 - s / 10); }
[[maybe_unused]] static string uci(const Mv& m) {
    string s = nm(m.f) + nm(m.t);
    if (m.pr) s += ".pnbrq"[m.pr];
    return s;
}
[[maybe_unused]] static string str(const Pos& p, const Mv& m) {
    int t = abs(p.b[m.f]);
    string s = t == P ? "" : string(1, ".PNBRQK"[t]);
    s += nm(m.f);
    s += (p.b[m.t] * p.w < 0) || m.fl == 1 ? "x" : "-";
    s += nm(m.t);
    if (m.pr) s += string("=") + ".PNBRQK"[m.pr];
    if (m.tr) {
        string l;
        eachTrampled(p, m, [&](int q) { l += (l.empty() ? "" : ",") + nm(q); });
        s += "(-" + l + ")";
    }
    Pos c = p;
    make(c, m);
    if (check(c, c.w)) {
        Mv a[512];
        s += legal(c, a) ? "+" : "#";
    }
    return s;
}
static string text(const Pos& p) {
    string s;
    for (int q : SQ) {
        char c = ".pnbrqk"[abs(p.b[q])];
        s += p.b[q] > 0 ? toupper(c) : c;
    }
    s += p.w > 0 ? " w " : " b ";
    for (int i = 0; i < 4; i++) s += p.cr >> i & 1 ? '1' : '0';
    int e = p.ep ? (p.ep / 10 - 2) * 8 + p.ep % 10 - 1 : -1;
    return s + " " + to_string(e) + " " + to_string(p.lim[0]) + " " + to_string(p.used[0]) + " " +
           to_string(p.used[1]) + (MANY ? " 1" : " 0");
}
[[maybe_unused]] static Pos parse(istream& in) {  // the format written by text()
    Pos p;
    memset(p.b, X, 120);
    string b, t, c;
    int ep, lim, many;
    in >> b >> t >> c >> ep >> lim >> p.used[0] >> p.used[1] >> many;
    MANY = many;
    p.lim[0] = p.lim[1] = lim;
    p.w = t == "w" ? 1 : -1;
    p.half = 0;
    p.cr = 0;
    p.k[0] = p.k[1] = 0;
    for (int i = 0; i < 4; i++)
        if (c[i] == '1') p.cr |= 1 << i;
    for (int i = 0; i < 64; i++) {
        size_t k = string(".pnbrqk").find(tolower(b[i]));
        p.b[SQ[i]] = b[i] < 'a' ? k : -(int)k;
        if (k == K) p.k[b[i] >= 'a'] = SQ[i];
    }
    p.ep = ep < 0 ? 0 : SQ[ep];
    p.h = hashOf(p);
    return p;
}
// ---- evaluation: material, piece placement, pawn structure, king cover, bishop pair, tempo. No
// trample-specific terms.
static int eval(const Pos& p) {
    int mg = 0, eg = 0, ph = 0, bp[2] = {0, 0}, pf[2][10] = {}, adv[2][10] = {};
    static const int PH[7] = {0, 0, 1, 1, 2, 4, 0};
    for (int s : SQ) {
        int x = p.b[s];
        if (!x) continue;
        int t = abs(x), g = x > 0 ? 1 : -1, q = g > 0 ? s : mir(s);
        mg += g * (VAL[t] + PSM[t][q]);
        eg += g * (VAL[t] + PSE[t][q] + (t == P ? 15 : 0));
        ph += PH[t];
        if (t == B) bp[g < 0]++;
        if (t == P) {
            int c = s % 10, r = 10 - q / 10;
            pf[g < 0][c]++;
            adv[g < 0][c] = max(adv[g < 0][c], r);
        }
    }
    for (int s = 0; s < 2; s++) {
        int g = s ? -1 : 1;
        if (bp[s] > 1) {
            mg += 30 * g;
            eg += 45 * g;
        }
        for (int c = 1; c < 9; c++)
            if (pf[s][c]) {
                if (pf[s][c] > 1) {
                    mg -= 12 * g;
                    eg -= 20 * g;
                }
                if (!pf[s][c - 1] && !pf[s][c + 1]) {
                    mg -= 12 * g;
                    eg -= 12 * g;
                }
                bool pass = true;
                for (int e = -1; e < 2; e++)
                    if (pf[!s][c + e]) {  // passed: no enemy pawn ahead on this or a neighbouring file
                        for (int r = adv[s][c] + 1; r < 8; r++) {
                            int sq = (s ? r + 1 : 10 - r) * 10 + c + e;
                            if (p.b[sq] == (s ? P : -P)) pass = false;
                        }
                    }
                if (pass) {
                    int r = adv[s][c];
                    mg += g * r * r;
                    eg += g * r * r * 3;
                }
            }
        int k = p.k[s], up = s ? 10 : -10, cover = 0;
        for (int e = -1; e < 2; e++) {
            if (p.b[k + up + e] == g * P)
                cover += 12;
            else if (p.b[k + up + e] != X && p.b[k + 2 * up + e] == g * P)
                cover += 6;
        }
        mg += g * cover;
    }
    if (ph > 24) ph = 24;
    int v = (mg * ph + eg * (24 - ph)) / 24;
    return p.w * v + 10;
}
// ---- search
struct TT {
    U h;
    int16_t v;
    int8_t d, fl;
    uint8_t f, t, pr;
};
static vector<TT> tt(1 << 20);
static int hist[13][120];
static Mv kil[128][2];
static U nodes, cap;
static bool stopped;
static U rep[8192];
static int rn;
static chrono::steady_clock::time_point deadline = chrono::steady_clock::time_point::max();
static atomic<bool> halt{false};  // set from another thread to end the search
static bool outOfTime() {
    if (++nodes >= cap || halt.load(memory_order_relaxed) ||
        ((nodes & 1023) == 0 && chrono::steady_clock::now() > deadline))
        stopped = true;
    return stopped;
}
static int loss(const Pos& p, const Mv& m) {
    int v = 0;
    eachTrampled(p, m, [&](int q) { v += VAL[abs(p.b[q])]; });
    return v;
}
static int gain(const Pos& p, const Mv& m) {
    return (p.b[m.t] * p.w < 0 ? VAL[abs(p.b[m.t])]
            : m.fl == 1        ? 100
                               : 0) -
           loss(p, m) + (m.pr ? VAL[m.pr] - 100 : 0);
}
static bool same(const Mv& a, const Mv& b) { return a.f == b.f && a.t == b.t && a.pr == b.pr; }
static void next(Mv* a, int i, int n) {
    int b = i;
    for (int j = i + 1; j < n; j++)
        if (a[j].sc > a[b].sc) b = j;
    swap(a[i], a[b]);
}
static int qs(const Pos& p, int a, int b, int ply, int qd) {
    if (outOfTime()) return 0;
    bool chk = qd < 4 && check(p, p.w);
    int best = chk ? -MATE + ply : eval(p);
    if (!chk) {
        if (best >= b || ply > 100) return best;
        a = max(a, best);
    }
    int stand = best;
    Mv m[512];
    int n = gen(p, m), k = 0;
    for (int i = 0; i < n; i++) {
        int g = gain(p, m[i]);
        if (!chk && (g <= 0 || stand + g + 150 < a)) continue;
        m[i].sc = g * 16 - abs(p.b[m[i].f]);
        m[k++] = m[i];
    }
    for (int i = 0; i < k; i++) {
        next(m, i, k);
        Pos c = p;
        make(c, m[i]);
        if (check(c, p.w)) continue;
        int v = -qs(c, -b, -a, ply + 1, qd + 1);
        if (stopped) return 0;
        if (v > best) best = v;
        if (v > a) a = v;
        if (a >= b) break;
    }
    return best;
}
static int srch(const Pos& p, int d, int a, int b, int ply, bool nul) {
    if (p.half >= 100) return 0;
    for (int i = rn - 2; i >= 0 && i >= rn - p.half; i -= 2)
        if (rep[i] == p.h) return 0;
    bool chk = check(p, p.w);
    if (chk) d++;
    if (d <= 0) return qs(p, a, b, ply, 0);
    if (outOfTime()) return 0;
    if (ply > 100) return eval(p);
    TT& e = tt[p.h & (tt.size() - 1)];
    Mv tm{0, 0, 0, 0, 0, 0};
    bool pv = b - a > 1;
    if (e.h == p.h) {
        tm.f = e.f;
        tm.t = e.t;
        tm.pr = e.pr;
        int v = e.v;
        if (v > MATE - 200) v -= ply;
        if (v < -MATE + 200) v += ply;
        if (!pv && e.d >= d && (e.fl == 0 || (e.fl == 1 && v >= b) || (e.fl == 2 && v <= a))) return v;
    }
    int ev = eval(p);
    if (!pv && !chk && d <= 3 && ev - 110 * d >= b && abs(b) < MATE - 200) return ev;
    if (nul && !pv && !chk && d >= 3 && ev >= b) {
        bool big = false;
        for (int s : SQ)
            if (p.b[s] * p.w > P && p.b[s] * p.w < K) big = true;
        if (big) {
            Pos c = p;
            c.h ^= ZT ^ ZE[c.ep] ^ ZE[0];
            c.ep = 0;
            c.w = -c.w;
            c.half = 0;
            rep[rn++] = p.h;
            int v = -srch(c, d - 3 - d / 4, -b, -b + 1, ply + 1, false);
            rn--;
            if (stopped) return 0;
            if (v >= b && v < MATE - 200) return v;
        }
    }
    Mv m[512];
    int n = gen(p, m);
    for (int i = 0; i < n; i++) {
        Mv& x = m[i];
        int g = gain(p, x);
        x.sc = same(x, tm)            ? 1 << 30
               : g > 0                ? 1000000 + g * 16 - abs(p.b[x.f])
               : g < 0 || x.tr        ? -1000000 + g
               : same(x, kil[ply][0]) ? 900000
               : same(x, kil[ply][1]) ? 800000
                                      : hist[zi(p.b[x.f])][x.t];
    }
    int best = -MATE * 2, a0 = a, cnt = 0;
    Mv bm{0, 0, 0, 0, 0, 0};
    rep[rn++] = p.h;
    for (int i = 0; i < n; i++) {
        next(m, i, n);
        Mv& x = m[i];
        Pos c = p;
        make(c, x);
        if (check(c, p.w)) continue;
        cnt++;
        bool gives = check(c, c.w), quiet = x.sc < 700000 && !gives && !chk;
        int r = 0, v;
        if (quiet && !pv && d <= 3 && cnt > 6 + 6 * d * d && best > -MATE + 200) continue;
        if (x.tr && quiet && d <= 2 && !pv && best > -MATE + 200 && ev - loss(p, x) + 150 * d < a) continue;
        if (d >= 3 && cnt > 3 && quiet) {
            r = 1 + (cnt > 10) + (d > 6) + (cnt > 25);
            if (pv) r--;
            r = min(r, d - 2);
        }
        if (cnt == 1)
            v = -srch(c, d - 1, -b, -a, ply + 1, true);
        else {
            v = -srch(c, d - 1 - r, -a - 1, -a, ply + 1, true);
            if (!stopped && v > a && r) v = -srch(c, d - 1, -a - 1, -a, ply + 1, true);
            if (!stopped && v > a && v < b) v = -srch(c, d - 1, -b, -a, ply + 1, true);
        }
        if (stopped) {
            rn--;
            return 0;
        }
        if (v > best) {
            best = v;
            bm = x;
        }
        if (v > a) a = v;
        if (a >= b) {
            if (gain(p, x) <= 0) {
                if (!same(x, kil[ply][0])) {
                    kil[ply][1] = kil[ply][0];
                    kil[ply][0] = x;
                }
                int& q = hist[zi(p.b[x.f])][x.t];
                q += d * d;
                if (q > 600000)
                    for (auto& y : hist)
                        for (int& z : y) z /= 2;
            }
            break;
        }
    }
    rn--;
    if (!cnt) return chk ? -MATE + ply : 0;
    int v = best;
    if (v > MATE - 200) v += ply;
    if (v < -MATE + 200) v -= ply;
    e = {p.h,  (int16_t)v, (int8_t)min(d, 120), (int8_t)(best >= b ? 1 : best <= a0 ? 2 : 0), bm.f,
         bm.t, bm.pr};
    return best;
}
static void clearAll() {
    fill(tt.begin(), tt.end(), TT{});
    memset(hist, 0, sizeof hist);
    memset(kil, 0, sizeof kil);
}
static U perft(const Pos& p, int d) {
    Mv m[400];
    int n = legal(p, m);
    if (d == 1) return n;
    U s = 0;
    for (int i = 0; i < n; i++) {
        Pos c = p;
        make(c, m[i]);
        s += perft(c, d - 1);
    }
    return s;
}

struct Line {
    int score;
    Mv m;
    vector<Mv> pv;
};
// Best continuation after a move, read back from the transposition table.
static vector<Mv> continuation(Pos p, const Mv& first, int len) {
    vector<Mv> v{first};
    vector<U> seen{p.h};
    make(p, first);
    while ((int)v.size() < len) {
        if (find(seen.begin(), seen.end(), p.h) != seen.end()) break;
        seen.push_back(p.h);
        const TT& e = tt[p.h & (tt.size() - 1)];
        if (e.h != p.h || !e.f) break;
        Mv m[512];
        int n = legal(p, m), i = 0;
        while (i < n && !(m[i].f == e.f && m[i].t == e.t && m[i].pr == e.pr)) i++;
        if (i == n) break;
        v.push_back(m[i]);
        make(p, m[i]);
    }
    return v;
}
// Iterative deepening. Reports the best `width` lines after every depth and returns the chosen move's line.
// margin > 0 picks at random among the moves within that many centipawns of the best.
template <class F>
static Line analyse(const Pos& p, int maxd, int width, int margin, mt19937& g, F report) {
    const int INF = MATE * 2;
    Mv m[512];
    int n = legal(p, m);
    vector<Line> v;
    for (int i = 0; i < n; i++) v.push_back({gain(p, m[i]), m[i], {}});
    auto better = [](const Line& a, const Line& b) { return a.score > b.score; };
    stable_sort(v.begin(), v.end(), better);
    nodes = 0;
    stopped = false;
    width = max(1, min(width, n));
    Line out{0, v[0].m, {v[0].m}};
    int near = 1;
    for (int d = 1; d <= maxd; d++) {
        vector<Line> w = v;
        vector<int> top;
        bool done = true;
        rep[rn++] = p.h;
        for (int i = 0; i < n; i++) {
            Pos c = p;
            make(c, w[i].m);
            int s, a = (int)top.size() < width ? -INF : top[width - 1];
            if (margin > 0) a = top.empty() ? -INF : min(a, top[0] - margin - 1);
            if (a == -INF || margin > 0)
                s = -srch(c, d - 1, -INF, -a, 1, true);
            else {
                s = -srch(c, d - 1, -a - 1, -a, 1, true);
                if (!stopped && s > a) s = -srch(c, d - 1, -INF, -a, 1, true);
            }
            if (stopped) {
                done = false;
                break;
            }
            if (s > a) {
                top.insert(upper_bound(top.begin(), top.end(), s, greater<int>()), s);
                w[i].score = s;
            } else
                w[i].score = -INF;
            // The previous best is searched first, so a move that beats it is safe to play even if time runs
            // out.
            if (margin == 0 && s == top[0] && s > a) out = {s, w[i].m, {}};
        }
        rn--;
        if (!done) break;
        stable_sort(w.begin(), w.end(), better);
        v = w;
        out = v[0];
        near = 1;
        while (near < n && v[near].score >= v[0].score - margin) near++;
        for (int i = 0; i < width; i++) {
            v[i].pv = continuation(p, v[i].m, 12);
            report(d, i + 1, v[i]);
        }
        if (width == 1 && abs(v[0].score) > MATE - 200) break;
    }
    if (margin > 0) out = v[g() % near];
    return out;
}
