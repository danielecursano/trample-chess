// Trample chess research tool: forced-win finder, opening scores and self-play.
// Build: make simulate
// Put the word many before the command to let a slide trample any number of own pieces.
//   ./simulate perft <limit> <depth>
//   ./simulate mates <limit> <plies>             count checkmates reachable by any play
//   ./simulate forced <limit> <n>                White forced mate in n from the start?
//   ./simulate forcedb <limit> <n>               after each White first move, can Black force mate in n?
//   ./simulate traps <limit> <n>                 after each pair of first moves, can White force mate in n?
//   ./simulate traps <limit> <n> black           after each three first moves, can Black force mate in n?
//   ./simulate first <limit> <depth>             score of every White first move
//   ./simulate line <limit> <depth> <moves...>    score (White's view) and best continuation, moves like e2e4
//   ./simulate play <limW> <limB> <games> <nodes> <seed>   self-play from varied openings (swap=paired
//   openings)
// Limit 99 = unlimited, 0 = normal chess. Trampling through a piece never gives check.
#include "../engine/engine.hpp"

// Best move with a node budget; margin > 0 picks at random among moves within that many centipawns
// (full-width scores).
static int think(const Pos& p, U budget, int maxd, Mv& out, int margin, mt19937& g,
                 vector<pair<int, Mv>>* all = nullptr) {
    Mv m[512];
    int n = legal(p, m);
    vector<pair<int, Mv>> v;
    for (int i = 0; i < n; i++) v.push_back({gain(p, m[i]), m[i]});
    stable_sort(v.begin(), v.end(), [](auto& x, auto& y) { return x.first > y.first; });
    nodes = 0;
    cap = budget;
    stopped = false;
    int score = 0;
    out = v[0].second;
    bool wide = margin > 0 || all;
    for (int d = 1; d <= maxd; d++) {
        auto w = v;
        int a = -MATE * 2;
        rep[rn++] = p.h;
        bool done = true;
        for (size_t i = 0; i < w.size(); i++) {
            Pos c = p;
            make(c, w[i].second);
            int s;
            if (wide) {
                int lo = all ? -MATE * 2 : a == -MATE * 2 ? a : a - margin - 1;
                s = -srch(c, d - 1, -MATE * 2, -lo, 1, true);
            } else {
                if (i) {
                    s = -srch(c, d - 1, -a - 1, -a, 1, true);
                    if (!stopped && s > a)
                        s = -srch(c, d - 1, -MATE * 2, -a, 1, true);
                    else if (!stopped)
                        s = -MATE * 2 + 1;
                } else
                    s = -srch(c, d - 1, -MATE * 2, MATE * 2, 1, true);
            }
            if (stopped) {
                done = false;
                break;
            }
            w[i].first = s;
            if (s > a) {
                a = s;
                if (!wide) out = w[i].second, score = s;
            }
        }
        rn--;
        if (!done) break;
        stable_sort(w.begin(), w.end(), [](auto& x, auto& y) { return x.first > y.first; });
        v = w;
        out = v[0].second;
        score = v[0].first;
        if (abs(score) > MATE - 200) break;
    }
    if (all) *all = v;
    if (margin > 0) {
        size_t k = 1;
        while (k < v.size() && v[k].first >= v[0].first - margin) k++;
        int i = g() % k;
        out = v[i].second;
        score = v[i].first;
    }
    return score;
}
// ---- exhaustive forced mate: no pruning beyond proof, so "no" is exact within the horizon.
struct ME {
    U h;
    int8_t n;
    bool r;
};
static vector<ME> mt(1 << 22);
static bool mateIn(const Pos& p, int n, Mv* key = nullptr) {
    U h = p.h * 31 + n;
    ME& e = mt[(h ^ h >> 29) & (mt.size() - 1)];
    if (!key && e.h == p.h && e.n == n) return e.r;
    Mv m[512];
    int c = gen(p, m);
    for (int i = 0; i < c; i++) {
        Pos q = p;
        make(q, m[i]);
        m[i].sc = check(q, q.w) ? 1000 + gain(p, m[i]) : gain(p, m[i]);
    }
    bool res = false;
    for (int i = 0; i < c && !res; i++) {
        next(m, i, c);
        Pos q = p;
        make(q, m[i]);
        if (check(q, p.w)) continue;
        bool chk = check(q, q.w);
        if (n == 1 && !chk) continue;
        Mv r[512];
        int k = gen(q, r), any = 0;
        bool ok = true;
        for (int j = 0; j < k; j++) r[j].sc = gain(q, r[j]);
        for (int j = 0; j < k && ok; j++) {
            next(r, j, k);
            Pos z = q;
            make(z, r[j]);
            if (check(z, q.w)) continue;
            any++;
            if (n == 1 || !mateIn(z, n - 1)) ok = false;
        }
        if (!any) ok = chk;
        if (ok) {
            res = true;
            if (key) *key = m[i];
        }
    }
    mt[(h ^ h >> 29) & (mt.size() - 1)] = {p.h, (int8_t)n, res};
    return res;
}
static U found, shown;
static void mates(const Pos& p, int d, string line) {
    Mv m[512];
    int n = legal(p, m);
    for (int i = 0; i < n; i++) {
        Pos c = p;
        make(c, m[i]);
        if (d > 1)
            mates(c, d - 1, line + str(p, m[i]) + " ");
        else if (check(c, c.w)) {
            Mv r[512];
            if (!legal(c, r)) {
                found++;
                if (shown++ < 12) printf("  %s%s\n", line.c_str(), str(p, m[i]).c_str());
            }
        }
    }
}
static uint32_t kids(const Pos& p) {
    Mv m[512];
    int n = legal(p, m);
    uint32_t s = 0;
    for (int i = 0; i < n; i++) {
        Pos c = p;
        make(c, m[i]);
        uint32_t h = 2166136261u;
        for (unsigned char x : text(c) + " " + to_string(c.half)) {
            h ^= x;
            h *= 16777619u;
        }
        s += h;
    }
    return s;
}
static bool thin(const Pos& p) {
    int n = 0;
    for (int s : SQ) {
        int t = abs(p.b[s]);
        if (!t || t == K) continue;
        if (t != N && t != B) return false;
        n++;
    }
    return n < 2;
}

int main(int c, char** a) {
    init();
    if (c > 1 && !strcmp(a[1], "many")) {
        MANY = true;
        a++;
        c--;
    }
    if (c < 4) return puts("see the comments at the top of the file"), 2;
    string op = a[1];
    int L = atoi(a[2]), D = atoi(a[3]);
    Pos s = start(L, L);
    mt19937 g(1);
    setvbuf(stdout, 0, _IOLBF, 0);
    if (op == "perft")
        printf("%llu\n", (unsigned long long)perft(s, D));
    else if (op == "mates") {
        mates(s, D, "");
        printf("limit %d: %llu checkmates exactly at ply %d\n", L, (unsigned long long)found, D);
    } else if (op == "forced") {
        Mv k;
        for (int n = 1; n <= D; n++) {
            bool r = mateIn(s, n, &k);
            printf("limit %d White forces mate in %d from start: %s\n", L, n, r ? str(s, k).c_str() : "NO");
            if (r) break;
        }
    } else if (op == "forcedb" || op == "traps") {
        Mv m[512];
        int n = legal(s, m), bad = 0, tot = 0;
        for (int i = 0; i < n; i++) {
            Pos q = s;
            make(q, m[i]);
            Mv k;
            if (op == "forcedb") {
                tot++;
                for (int j = 1; j <= D; j++)
                    if (mateIn(q, j, &k)) {
                        bad++;
                        printf("  1.%s loses: %s mates in %d\n", str(s, m[i]).c_str(), str(q, k).c_str(), j);
                        break;
                    }
            } else {
                Mv r[512];
                int z = legal(q, r);
                for (int y = 0; y < z; y++) {
                    Pos t = q;
                    make(t, r[y]);
                    tot++;
                    for (int j = 1; j <= D; j++)
                        if (mateIn(t, j, &k)) {
                            bad++;
                            printf("  1.%s %s? %s mates in %d\n", str(s, m[i]).c_str(), str(q, r[y]).c_str(),
                                   str(t, k).c_str(), j);
                            break;
                        }
                }
            }
        }
        if (op == "traps" && c > 4) {
            bad = tot = 0;
            Mv r[512], u[512];
            for (int i = 0; i < n; i++) {
                Pos q = s;
                make(q, m[i]);
                int z = legal(q, r);
                for (int y = 0; y < z; y++) {
                    Pos t = q;
                    make(t, r[y]);
                    int e = legal(t, u);
                    for (int o = 0; o < e; o++) {
                        Pos b = t;
                        make(b, u[o]);
                        tot++;
                        Mv k;
                        for (int j = 1; j <= D; j++)
                            if (mateIn(b, j, &k)) {
                                bad++;
                                printf("  1.%s %s 2.%s? %s mates in %d\n", str(s, m[i]).c_str(),
                                       str(q, r[y]).c_str(), str(t, u[o]).c_str(), str(b, k).c_str(), j);
                                break;
                            }
                    }
                }
            }
        }
        printf("limit %d %s n=%d: %d of %d positions lost by force\n", L, op.c_str(), D, bad, tot);
    } else if (op == "first") {
        Mv o;
        vector<pair<int, Mv>> v;
        think(s, ~0ull, D, o, 0, g, &v);
        printf("limit %d depth %d, %zu first moves\n", L, D, v.size());
        for (auto& x : v) printf("%6d %s\n", x.first, str(s, x.second).c_str());
    } else if (op == "line") {
        string t;
        vector<Mv> h;
        for (int i = 4; i < c; i++) {
            Mv m[512];
            int n = legal(s, m), f = -1;
            for (int j = 0; j < n; j++)
                if (nm(m[j].f) + nm(m[j].t) == a[i]) {
                    f = j;
                    break;
                }
            if (f < 0) return printf("illegal: %s\n", a[i]), 1;
            rep[rn++] = s.h;
            make(s, m[f]);
        }
        for (int i = 0; i < 7; i++) {
            Mv m[512], o;
            if (!legal(s, m)) break;
            int v = think(s, ~0ull, i ? max(6, D - i) : D, o, 0, g);
            if (!i) printf("%+5d ", v * s.w);
            printf("%s ", str(s, o).c_str());
            rep[rn++] = s.h;
            make(s, o);
        }
        puts("");
    } else if (op == "play") {
        int LB = D, G = atoi(a[4]);
        U nd = atoll(a[5]);
        int seed = atoi(a[6]);
        bool dump = c > 7;
        for (int i = 0; i < G; i++) {
            g.seed(seed * 100003u + i);
            clearAll();
            Pos p = start(L, LB);
            rn = 0;
            string line;
            const char* why = "";
            int res = 0, ply = 0, tr[2] = {0, 0}, ft = -1, opn = 0;
            for (;; ply++) {
                Mv m[512];
                int n = legal(p, m);
                if (dump)
                    printf("P %s %d %d %d %d %d %u\n", text(p).c_str(), p.half, n, (int)check(p, p.w),
                           n && mateIn(p, 1), n && mateIn(p, 2), kids(p));
                if (!n) {
                    if (check(p, p.w))
                        res = -p.w, why = "mate";
                    else
                        why = "stalemate";
                    break;
                }
                int rp = 0;
                for (int j = rn - 2; j >= 0 && j >= rn - p.half; j -= 2) rp += rep[j] == p.h;
                if (rp >= 2) {
                    why = "threefold";
                    break;
                }
                if (p.half >= 100) {
                    why = "fifty";
                    break;
                }
                if (thin(p)) {
                    why = "material";
                    break;
                }
                if (ply >= 600) {
                    why = "length";
                    break;
                }
                Mv o;
                int v = think(p, nd, 60, o, ply < 8 ? 35 : 0, g);
                if (ply == 8) opn = v * p.w;
                if (o.tr) {
                    tr[p.w < 0]++;
                    if (ft < 0) ft = ply;
                }
                line += str(p, o) + " ";
                rep[rn++] = p.h;
                make(p, o);
            }
            printf("G %d %d %s %d %d %d %d %d | %s\n", i, res, why, ply, tr[0], tr[1], ft, opn, line.c_str());
        }
    }
    return 0;
}
