// Second, independent implementation of the rules, used only to check the game and the engine.
// make verify builds it and feeds it the positions written by tests/positions.js.
//   ./reference perft "<board> <w|b> <castling> <ep> <limit> <usedW> <usedB> <many>" <depth>
//   ./reference check < positions.txt
//
// It works differently from the other two on purpose: each move carries the list of own pieces it
// removes, and every resulting position is built from scratch.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <cctype>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
using namespace std;

struct Pos {
    char b[120];
    bool white;
    bool cr[4];
    int ep, half, limit, used[2];
    bool many;
};
struct Move {
    int f, t;
    vector<int> tr;
    char promo;
    bool ep, castle;
};  // tr: own pieces removed

static int to120(int q) { return 21 + (q / 8) * 10 + q % 8; }
static int to64(int s) { return (s / 10 - 2) * 8 + s % 10 - 1; }
static bool isW(char p) { return p >= 'A' && p <= 'Z'; }
static bool isB(char p) { return p >= 'a' && p <= 'z'; }
static bool mine(char p, bool w) { return w ? isW(p) : isB(p); }
static const int KN[8] = {-21, -19, -12, -8, 8, 12, 19, 21}, DIAG[4] = {-11, -9, 9, 11},
                 ORTH[4] = {-10, -1, 1, 10};

// First piece met in every direction decides. Trampling never reaches a king.
static bool attacked(const Pos& p, int s, bool byWhite) {
    auto is = [&](int q, char t) { return p.b[q] == (byWhite ? toupper(t) : t); };
    for (int d : KN)
        if (is(s + d, 'n')) return true;
    int pd = byWhite ? 10 : -10;
    if (is(s + pd - 1, 'p') || is(s + pd + 1, 'p')) return true;
    for (int k = 0; k < 8; k++) {
        int d = k < 4 ? DIAG[k] : ORTH[k - 4], q = s + d;
        if (is(q, 'k')) return true;
        while (p.b[q] == '.') q += d;
        if (is(q, 'q') || is(q, k < 4 ? 'b' : 'r')) return true;
    }
    return false;
}
static int king(const Pos& p, bool w) {
    for (int q = 0; q < 64; q++)
        if (p.b[to120(q)] == (w ? 'K' : 'k')) return to120(q);
    return -1;
}
static bool inCheck(const Pos& p, bool w) { return attacked(p, king(p, w), !w); }

static Pos play(const Pos& p, const Move& m) {
    Pos n = p;
    char pc = p.b[m.f];
    bool w = p.white, pawn = tolower(pc) == 'p', taken = p.b[m.t] != '.';
    n.b[m.f] = '.';
    for (int q : m.tr) {
        n.b[q] = '.';
        n.used[w ? 0 : 1]++;
    }
    n.b[m.t] = m.promo ? (w ? toupper(m.promo) : m.promo) : pc;
    if (m.ep) n.b[m.t + (w ? 10 : -10)] = '.';
    if (m.castle) {
        bool ks = m.t > m.f;
        int r = ks ? m.f + 3 : m.f - 4;
        n.b[ks ? m.f + 1 : m.f - 1] = n.b[r];
        n.b[r] = '.';
    }
    // A right survives only while king and rook are still standing where they began.
    if (n.b[95] != 'K') n.cr[0] = n.cr[1] = false;
    if (n.b[25] != 'k') n.cr[2] = n.cr[3] = false;
    const int rk[4] = {98, 91, 28, 21};
    for (int i = 0; i < 4; i++)
        if (m.f == rk[i] || m.t == rk[i] || count(m.tr.begin(), m.tr.end(), rk[i])) n.cr[i] = false;
    n.ep = pawn && abs(m.t - m.f) == 20 ? (m.t + m.f) / 2 : -1;
    n.half = pawn || taken || !m.tr.empty() ? 0 : p.half + 1;
    n.white = !w;
    return n;
}
static vector<Move> legal(const Pos& p) {
    vector<Move> v;
    bool w = p.white;
    bool may = p.used[w ? 0 : 1] < p.limit;
    auto add = [&](Move m) {
        if (!inCheck(play(p, m), w)) v.push_back(m);
    };
    for (int q = 0; q < 64; q++) {
        int s = to120(q);
        char pc = p.b[s];
        if (!mine(pc, w)) continue;
        char t = tolower(pc);
        if (t == 'p') {
            int d = w ? -10 : 10;
            bool last = w ? q / 8 == 1 : q / 8 == 6, first = w ? q / 8 == 6 : q / 8 == 1;
            auto pawn = [&](int to, bool ep) {
                if (last)
                    for (char c : {'q', 'r', 'b', 'n'}) add({s, to, {}, c, false, false});
                else
                    add({s, to, {}, 0, ep, false});
            };
            if (p.b[s + d] == '.') {
                pawn(s + d, false);
                if (first && p.b[s + 2 * d] == '.') pawn(s + 2 * d, false);
            }
            for (int e : {-1, 1}) {
                int to = s + d + e;
                if (mine(p.b[to], !w))
                    pawn(to, false);
                else if (to == p.ep)
                    pawn(to, true);
            }
        } else if (t == 'k') {
            for (int k = 0; k < 8; k++) {
                int to = s + (k < 4 ? DIAG[k] : ORTH[k - 4]);
                if (p.b[to] == '.' || mine(p.b[to], !w)) add({s, to, {}, 0, false, false});
            }
        } else if (t == 'n') {
            for (int d : KN) {
                int to = s + d;
                char o = p.b[to];
                if (o == '.' || mine(o, !w))
                    add({s, to, {}, 0, false, false});
                else if (mine(o, w) && tolower(o) != 'k' && may)
                    add({s, to, {to}, 0, false, false});
            }
        } else
            for (int k = 0; k < 8; k++) {
                if ((t == 'b' && k >= 4) || (t == 'r' && k < 4)) continue;
                int d = k < 4 ? DIAG[k] : ORTH[k - 4], to = s + d;
                // Part one: the normal chess slide.
                while (p.b[to] == '.') {
                    add({s, to, {}, 0, false, false});
                    to += d;
                }
                if (mine(p.b[to], !w)) {
                    add({s, to, {}, 0, false, false});
                    continue;
                }
                // Part two: blocked by our own piece, so trample it and slide on, as often as the rule
                // allows.
                vector<int> gone;
                int budget = p.limit - p.used[w ? 0 : 1];
                if (!p.many) budget = min(budget, 1);
                while (mine(p.b[to], w) && tolower(p.b[to]) != 'k' && (int)gone.size() < budget) {
                    gone.push_back(to);
                    add({s, to, gone, 0, false, false});
                    to += d;
                    while (p.b[to] == '.') {
                        add({s, to, gone, 0, false, false});
                        to += d;
                    }
                }
                if (!gone.empty() && mine(p.b[to], !w) && tolower(p.b[to]) != 'k')
                    add({s, to, gone, 0, false, false});
            }
    }
    int k = w ? 95 : 25, c = w ? 0 : 2;
    if (!inCheck(p, w)) {
        if (p.cr[c] && p.b[k + 1] == '.' && p.b[k + 2] == '.' && !attacked(p, k + 1, !w))
            add({k, k + 2, {}, 0, false, true});
        if (p.cr[c + 1] && p.b[k - 1] == '.' && p.b[k - 2] == '.' && p.b[k - 3] == '.' &&
            !attacked(p, k - 1, !w))
            add({k, k - 2, {}, 0, false, true});
    }
    return v;
}
static Pos parse(istream& in) {
    Pos p;
    memset(p.b, '#', 120);
    string b, t, c;
    int ep;
    in >> b >> t >> c >> ep >> p.limit >> p.used[0] >> p.used[1] >> p.many;
    for (int q = 0; q < 64; q++) p.b[to120(q)] = b[q];
    p.white = t == "w";
    for (int i = 0; i < 4; i++) p.cr[i] = c[i] == '1';
    p.ep = ep < 0 ? -1 : to120(ep);
    p.half = 0;
    return p;
}
static string text(const Pos& p) {
    string s;
    for (int q = 0; q < 64; q++) s += p.b[to120(q)];
    s += p.white ? " w " : " b ";
    for (bool x : p.cr) s += x ? '1' : '0';
    return s + " " + to_string(p.ep < 0 ? -1 : to64(p.ep)) + " " + to_string(p.limit) + " " +
           to_string(p.used[0]) + " " + to_string(p.used[1]) + (p.many ? " 1" : " 0");
}
static string label(const Move& m) {
    string gone;
    for (int q : m.tr) gone += (gone.empty() ? "" : "+") + to_string(to64(q));
    return to_string(to64(m.f)) + "," + to_string(to64(m.t)) + "," + (gone.empty() ? "-1" : gone) + "," +
           (m.promo ? string(1, m.promo) : "-");
}
static uint32_t fnv(const string& s, uint32_t h) {
    for (unsigned char c : s) {
        h ^= c;
        h *= 16777619u;
    }
    return h;
}
static uint64_t perft(const Pos& p, int d) {
    auto v = legal(p);
    if (d == 1) return v.size();
    uint64_t n = 0;
    for (auto& m : v) n += perft(play(p, m), d - 1);
    return n;
}

int main(int c, char** a) {
    if (c >= 4 && !strcmp(a[1], "perft")) {
        istringstream i(a[2]);
        printf("%llu\n", (unsigned long long)perft(parse(i), atoi(a[3])));
        return 0;
    }
    if (c < 2 || strcmp(a[1], "check")) {
        puts("usage: perft \"<position>\" <depth> | check < positions.txt");
        return 2;
    }
    string line;
    uint64_t n = 0, moves = 0, bad = 0, broken = 0;
    map<string, uint64_t> seen;
    while (getline(cin, line)) {
        istringstream in(line);
        Pos p = parse(in);
        int half, cnt, chk;
        uint32_t h1, h2;
        in >> half >> cnt >> chk >> h1 >> h2;
        p.half = half;
        auto v = legal(p);
        uint32_t g1 = 0, g2 = 0;
        bool k = inCheck(p, p.white);
        int men = 0;
        for (char x : p.b) men += isalpha((unsigned char)x) ? 1 : 0;
        for (auto& m : v) {
            Pos r = play(p, m);
            string s = label(m) + ":" + text(r) + " " + to_string(r.half);
            g1 += fnv(s, 2166136261u);
            g2 += fnv(s, 84696351u);
            int left = 0, kings = 0;
            for (char x : r.b) {
                left += isalpha((unsigned char)x) ? 1 : 0;
                kings += x == 'K' || x == 'k';
            }
            bool takes = m.ep || mine(p.b[m.t], !p.white);
            if (kings != 2 || left != men - takes - (int)m.tr.size() || r.used[0] > r.limit ||
                r.used[1] > r.limit)
                broken++;
            if (m.tr.size() > 1) seen["several own pieces in one move"]++;
            if (!m.tr.empty())
                seen[m.tr.back() == m.t ? "land on own piece"
                     : takes            ? "trample and capture"
                                        : "slide through own piece"]++;
            if (m.castle) seen["castling"]++;
            if (m.ep) seen["en passant"]++;
            if (m.promo) seen["promotion"]++;
        }
        if (k) seen["positions in check"]++;
        if (v.empty()) seen[k ? "checkmates" : "stalemates"]++;
        if (cnt != (int)v.size() || chk != k || h1 != g1 || h2 != g2) {
            if (bad++ < 5) cout << "MISMATCH game=" << cnt << " cpp=" << v.size() << " | " << line << "\n";
        }
        n++;
        moves += v.size();
    }
    cout << "reference: " << n << " positions, " << moves << " moves, " << bad << " mismatches, " << broken
         << " broken invariants\n";
    for (auto& s : seen) cout << "  " << s.first << ": " << s.second << "\n";
    return bad || broken || !n ? 1 : 0;
}
